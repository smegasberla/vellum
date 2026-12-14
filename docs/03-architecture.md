# Architecture and Internals

This chapter explains how a Vellum frame is built, measured, stored, and turned
into rendering commands. It is intended for integrators, backend authors, and
anyone debugging layout or state behavior.

- [1. Layers](#1-layers)
- [2. Memory model](#2-memory-model)
- [3. Nodes](#3-nodes)
- [4. IDs and scopes](#4-ids-and-scopes)
- [5. Retained state](#5-retained-state)
- [6. The six layout passes](#6-the-six-layout-passes)
- [7. Interaction and hit testing](#7-interaction-and-hit-testing)
- [8. Focus](#8-focus)
- [9. Paint order and z-index](#9-paint-order-and-z-index)
- [10. The command stream](#10-the-command-stream)
- [11. Frame arena strings](#11-frame-arena-strings)
- [12. Freestanding mode](#12-freestanding-mode)
- [13. Limits and failure behavior](#13-limits-and-failure-behavior)
- [14. Source map](#14-source-map)

---

## 1. Layers

```text
Application
  │  UI_COL, ui_button, ui_input, ui_canvas_* ...
  ▼
Public core API                     include/vellum.h
  │  nodes, retained state, layout, widgets, charts
  ▼
Internal engine                     src/*.c, src/vl_internal.h
  │  ui_cmd_list
  ▼
Backend                             backends/*
  │  Cairo | OpenGL | PlutoVG | Canvas2D | your renderer
  ▼
Pixels
```

Optional layers sit beside the core:

- `vellum_assets.h` — image/SVG/atlas/cache, no OS dependency.
- `vellum_gpu.h` — OpenGL renderer and EGL context helper.
- `vellum_backends.h` — Cairo renderer and SDL2/Cairo runner.
- `vellum_standalone.h` — PlutoVG renderer and native standalone runners.
- `vellum_platform.h` — multi-window native platform, tray, and dialogs.

The public API is C99. Only `backends/vellum_text_shaper.cpp` is C++; it exposes
a C ABI (`vellum_text_shaper.h`) and is confined to the GL/PlutoVG text stack.

---

## 2. Memory model

Vellum has three memory regions:

| Region | Lifetime | Contents |
| --- | --- | --- |
| Context block | `ui_create` to `ui_destroy` | configuration, arrays, state table, image table |
| Frame arena | one frame | nodes, strings, temporary vectors, wrap runs |
| Retained state table | across frames | scroll, focus, text selection, animation values |

`ui_memory_size(&cfg)` computes the context block size. `ui_create_in_memory`
places everything in one caller-owned buffer and performs no allocation
afterward.

Defaults:

```c
#define VL_DEFAULT_ARENA   (2u * 1024u * 1024u)  /* 2 MiB */
#define VL_DEFAULT_NODES   4096u
#define VL_DEFAULT_CMDS    12288u
#define VL_DEFAULT_WIDGETS 2048u
#define VL_DEFAULT_IMAGES  256u
```

`ui_memory_size` also includes the `ui_cmd` array and alignment. A typical
desktop application that creates a context with `ui_create` allocates once; the
frame loop does not call `malloc`.

The frame arena resets at `ui_begin_frame`. Nothing allocated from it survives to
the next frame. This is why `ui_fmt` strings must be consumed in the same frame.

`max_widgets` is rounded up to a power of two internally because the retained
state table is open-addressed. Requesting 1000 widgets allocates for 2048.

---

## 3. Nodes

A node is one widget or container in the current frame. The internal node stores:

- widget kind and flags
- `ui_id` identity
- `ui_box_desc` style and layout fields
- resolved rectangle, content rectangle, margin and padding
- parent, first child, next sibling
- text pointer and text layout metadata
- scroll state, clip rectangle, transform
- z-index and layer information
- painter/registration hooks used by widget builders
- accessibility semantics

You never allocate nodes yourself. `UI_COL`, `ui_card_begin`, `ui_button`, and
the other builders create them through the frame arena.

A node is valid only during the frame in which it was created. `ui_lookup_rect`
returns resolved geometry for the **previous** frame during layout and the
current frame after resolution; use it for anchored popovers, tooltips, and
custom hit regions. `ui_point_in_node` also uses the previous frame's resolved
geometry during the frame, which matches what the user sees.

### Containers

Container builders return a `ui_response`; most callers ignore it:

```c
ui_response r = ui_card_begin(NULL);
ui_text("Content");
ui_box_end();
```

The scoped macros wrap begin/end in a `for` loop that executes exactly once:

```c
UI_CARD(.width = UI_PX(320)) {
    ui_text("Inside");
}
```

Do not `break` out of a builder block to leave an outer loop. The block is itself
a loop. Set a flag, then break after the block. `continue` is also unsafe inside
a builder block.

Nesting is explicit. A builder opened with `UI_COL {` must be closed with `}`;
a function-style builder opened with `ui_col_begin` must be closed with
`ui_box_end`.

---

## 4. IDs and scopes

IDs are 64-bit FNV-1a hashes. The hash mixes the current ID scope so identical
labels in different scopes do not collide.

```c
ui_id id = ui_hash_id("save");
ui_push_id("dialog");
ui_button("save");        /* hash("dialog" + separator + "save") */
ui_pop_id();
```

Helpers:

| Function | Purpose |
| --- | --- |
| `ui_hash_id(str)` | Hash a string without pushing a scope |
| `ui_push_id(str)` | Push a string scope |
| `ui_push_id_int(index)` | Push an integer scope |
| `ui_pop_id()` | Pop the most recent scope |
| `UI_ID_SCOPE("name") { ... }` | Scoped push/pop |
| `UI_ID_INDEX(i) { ... }` | Scoped integer push/pop |

### Visible labels and `##`

A string ID may contain `##`. Everything after `##` is part of the ID; everything
before is the visible label:

```c
ui_button("Save##editor");
```

Two buttons labeled "Save" in different sections get different IDs without
changing their text. the widget layer strips the suffix for rendering and
accessibility.

### Stable IDs

A stateful widget's ID must be stable across frames. Do not build IDs from
transient values such as a changing index in a reordered list unless that index
is the identity. For dynamic lists, use a stable key:

```c
ui_push_id(task->uuid);
ui_checkbox("done", task->title, &task->done);
ui_pop_id();
```

Unstable IDs cause focus loss, scroll resets, and animation restarts.

---

## 5. Retained state

The retained state table stores per-widget data keyed by `ui_id`. It is separate
from application state and is used for:

- hover, press, focus, and active progress
- scroll offset and kinetic velocity
- text selection, caret, undo stack, and IME preedit
- select/popover/tree/accordion open state
- tabs, slider drag state, table sort state
- command-palette query
- animation and spring values

### Eviction

An entry is stale after 120 frames without access, unless it is focused. Stale
entries are evicted to keep the table bounded. Practically:

- Widgets that disappear are forgotten after roughly two seconds at 60 fps.
- Focused widgets keep their state.
- Scroll and text state survive normal interaction.

If you need permanent per-item state, keep it in your application struct, not in
the widget state table.

### State keying

State is keyed by the hashed ID. Two widgets with the same ID in the same frame
share state and interaction, which is almost never what you want. Use scopes or
`##suffix` to disambiguate.

---

## 6. The six layout passes

`src/vl_layout.c` implements a CSS flexbox-like engine in six passes.

### Pass 1 — bottom-up intrinsic widths

For every node, compute the width implied by its content:

- padding and border
- gap between children
- text measurement for `UI_FIT`
- intrinsic child widths for rows and columns
- `min_w` / `max_w` clamps
- aspect-ratio-derived axes

### Pass 2 — top-down width resolution

Resolve each child against the parent's content width:

- `UI_PX(n)` fixed logical pixels
- `UI_PCT(p)` percent of the parent's inner size
- `UI_GROW(weight)` distributes remaining space by weight
- `UI_FILL` is `UI_GROW(1)` shorthand
- `UI_FIT` uses intrinsic content width

The engine iterates freeze-clamping for `min_w` / `max_w`: a child that hits its
minimum or maximum is frozen, remaining space is redistributed, and the pass
repeats up to four times. Flex shrink reduces oversized children proportionally.

For rows, `flex-wrap` partitions children into lines until the available width is
exhausted. Text is wrapped later, but line partition uses intrinsic widths.

Grid placement uses separate auto-placement passes for row-major and sparse
tracks. `col_span` and `row_span` affect both placement and sizing.

Absolute and fixed positioning use the parent or viewport reference as
documented in [04-layout.md](04-layout.md).

### Pass 3 — text wrapping and truncation

UTF-8 text is broken into grapheme clusters, measured, and wrapped by word or
truncated with an ellipsis. Explicit `\n` is preserved. Wrapping uses the width
resolved in pass 2 and honors `letter_spacing`, font family, weight, and
`text_scale`.

### Pass 4 — bottom-up intrinsic heights

Compute the height implied by content:

- text line count
- padding and border
- child heights in columns
- row line height (the tallest child on each line)
- grid track heights

### Pass 5 — top-down height resolution

Resolve heights against the parent, apply `min_h` / `max_h`, stretch children on
the cross axis, and shrink columns when the content is taller than the available
space. `UI_GROW`, `UI_FILL`, percent, fit, and fixed heights behave symmetrically
to widths.

### Pass 6 — positioning, scroll, and paint order

- compute final child rectangles from alignment, justification, margin, and gap
- apply transforms (`scale`, `rotate_deg`)
- clamp and smooth scroll offsets
- update kinetic scroll velocity
- compute scrollbar tracks, thumbs, and auto-hide state
- resolve z-index and stacking contexts
- emit draw commands
- build the accessibility snapshot
- run the DevTools inspector overlay last

The final rectangle is what `ui_lookup_rect` returns after the frame.

---

## 7. Interaction and hit testing

Interaction is resolved against the **previous** frame's rectangles, because the
new frame's layout is not known until pass 6. This one-frame relationship is
intentional and invisible at normal frame rates.

For each interactive node:

1. If the pointer is inside the node's clip rectangle and rounded corners, it is
   a hover candidate.
2. Transforms are inverted for rotated/scaled nodes.
3. The deepest hovered node wins, except that an active widget keeps capture.
4. If a button is pressed, Vellum sets `active_id`, gives focus, and records the
   press.
5. On release inside the same widget, `clicked` is true.
6. If the widget is disabled, active and focus are cleared.

`vl_interact` also updates smoothed progress values:

- hover progress, default 0.15 s
- active progress
- focus progress, default 0.14 s

With reduced motion enabled, progress jumps to its target.

### Clipping

A node clipped by a scroll container or `ui_canvas_clip_rect` does not receive
input outside the clip. Rounded corners are considered. `ui_point_in_node`
performs the same test and can be called by application code.

### Scroll routing

The mouse wheel is routed to the deepest hovered scroll container. Kinetic
flick velocity decays as `exp(-dt * 5.2)`, and smooth scrolling uses a damped
speed of 22. A scroll container with no overflow does not consume the wheel.

---

## 8. Focus

Focus is a single retained `ui_id` per context, plus a modal focus trap when a
modal is open.

- Clicking a focusable widget focuses it.
- `Tab` moves to the next focusable widget; `Shift+Tab` moves backward.
- `Enter` and `Space` activate a focused non-text widget.
- Text inputs consume text keys while focused.
- `Escape` blurs a text field and closes modals/popovers.
- Spatial arrow-key navigation runs at the end of the frame unless a widget
  consumed the arrow keys.
- `ui_wants_keyboard(ctx)` reports whether an IME should be shown.
- A modal restricts focus to its subtree (`top_overlay_z`).
- Disabled widgets are removed from the focus order.

Focus is restored by ID, not by pointer or index. Stable IDs matter.

---

## 9. Paint order and z-index

The command stream is emitted in tree order, with explicit layers for overlays.
Conventional z values from `vl_internal.h`:

| Layer | Value |
| --- | --- |
| Base content | 0 |
| Dropdown / select popover | 250 |
| Modal backdrop | 400 |
| Modal content | 410 |
| Command-palette backdrop | 500 |
| Command palette | 510 |
| Toast | 650 |
| Tooltip | 750 |
| Inspector | 900 |

Scroll containers emit a clip push, their children, and a clip pop. Overlay
widgets emit their own backdrop and content after the base tree.

Canvas drawing is recorded in the command stream at the point `ui_canvas_*` is
called. It is not a separate retained scene. `ui_canvas_begin_ex` translates
local coordinates by `rect - canvas_origin` so drawing stays inside the resolved
canvas.

---

## 10. The command stream

`ui_end_frame` returns:

```c
typedef struct ui_cmd_list {
    const ui_cmd *cmds;
    uint32_t      count;
} ui_cmd_list;
```

`ui_cmd` is a tagged union. Backends switch on `type` and consume the matching
payload. The command types cover:

- filled and gradient rectangles with per-corner radii
- borders, dashed borders, and lines
- ambient and inset shadows
- text runs with family, weight, size, letter spacing, and color
- circles, arcs, rings, and vector paths
- images, UV sub-rectangles, and nine-slice images
- clip rectangles and clip paths
- transforms
- backdrop blur and tint
- blend mode push/pop
- glow
- blur passes for the GL backend

A backend must implement every command it can receive. The GL backend handles
the full set; Cairo approximates backdrop blur with a tint because Cairo has no
scene texture. See [12-backends.md](12-backends.md) for the porting contract.

Commands are valid until the next `ui_begin_frame`. `ui_cmd_list` is a view into
the context, not an owned allocation.

---

## 11. Frame arena strings

Formatting a string during a frame is common:

```c
ui_text(ui_fmt("%d items", count));
ui_toast(UI_VAR_INFO, "Updated", ui_fmt("Saved %s", name));
```

- `ui_fmt(fmt, ...)` formats into the frame arena.
- `ui_vfmt(fmt, ap)` is the `va_list` variant.
- `ui_frame_alloc(size, align)` returns aligned temporary storage.

All three return pointers valid until the next `ui_begin_frame`. Do not store
them in application state. If the arena is exhausted, the allocation returns
`NULL` or a truncated string depending on the helper; increase
`frame_arena_size` if you format large payloads.

For persistent strings, copy into your own buffer.

---

## 12. Freestanding mode

Define `VELLUM_FREESTANDING` before including `vellum.h`:

```c
#define VELLUM_FREESTANDING
#include "vellum.h"
```

The core then uses no libc headers and no allocation. Compiled out:

- `ui_create` and `ui_destroy`
- `ui_atlas_create/destroy` and sprite helpers that allocate
- `vl_asset_cache_*`
- hosted image loading helpers

Available:

- `ui_memory_size` and `ui_create_in_memory`
- all layout, widgets, text editing, canvas, charts
- `ui_image_register` / `update` / `unregister` / `info`
- frame arena and formatting with the project's own formatting implementation
- accessibility snapshots

The WASM target is compiled with `-nostdlib -ffreestanding -fno-builtin
-DVELLUM_FREESTANDING`.

The freestanding build still needs a memory buffer and a text measurement
callback. `backends/vellum_wasm.c` supplies both for the browser host.

---

## 13. Limits and failure behavior

| Limit | Constant | Behavior |
| --- | --- | --- |
| Nodes per frame | `max_nodes` | Additional nodes are rejected; layout remains stable |
| Commands | `max_cmds` | Additional commands are dropped |
| Retained widgets | `max_widgets` | State table full; new widgets may not retain state |
| Images | `max_images` | Registration fails or reuses slots |
| Grid columns | `UI_MAX_GRID_COLS` (12) | Extra columns are clamped |
| Grid rows | `VL_MAX_GRID_ROWS` (64) | Extra rows are clamped |
| Text input | `VL_MAX_TEXT_INPUT` (4096) | Input stops accepting bytes |
| Undo levels | `VL_MAX_UNDO` (16) | Oldest undo entries are dropped |
| Chart points | 64 | Extra points are ignored |
| Chart series | 6 | Extra series are ignored |
| Command palette actions | 64 | Extra actions are ignored |
| Table columns | 16 | Extra columns are ignored |

These are compile-time or configuration limits, not recoverable errors. Size the
context intentionally for your application, and check `ui_get_stats(ctx)` during
development.

```c
ui_stats stats = ui_get_stats(ctx);
printf("nodes=%u cmds=%u widgets=%u arena=%zu\n",
       stats.node_count, stats.cmd_count, stats.widget_state_count, stats.arena_used);
```

(The exact `ui_stats` field names are in `include/vellum.h`.)

---

## 14. Source map

| File | Responsibility |
| --- | --- |
| `src/vl_internal.h` | internal node, arena, retained state, paint hooks, z constants |
| `src/vl_core.c` | allocation, IDs, state table, input, hit testing, command stream, accessibility snapshot |
| `src/vl_style.c` | color/HSL/WCAG math, gradients, shadows, themes |
| `src/vl_anim.c` | easing, smooth damp, damped springs |
| `src/vl_layout.c` | six layout passes, scroll, inspector |
| `src/vl_icons.c` | procedural icon paths |
| `src/vl_textedit.c` | UTF-8 editor, clipboard, undo, grapheme movement |
| `src/vl_widgets.c` | widget library, overlays, tables, command palette |
| `src/vl_charts.c` | canvas command helpers, gestures, images, charts |
| `src/vl_unicode_grapheme.h` | generated grapheme break tables |
| `include/vellum.h` | public core API and types |
| `backends/vellum_gl.c` | OpenGL renderer |
| `backends/vellum_cairo.c` | Cairo renderer |
| `backends/vellum_plutovg.c` | PlutoVG renderer |
| `backends/vellum_wayland.c` | native Wayland platform |
| `backends/vellum_x11_standalone.c` | native X11 platform |
| `backends/vellum_win32.c` | native Win32 platform |
| `backends/vellum_macos.m` | native Cocoa platform |
| `backends/vellum_wasm.c` | freestanding WASM host |
| `backends/vellum_assets.c` | image/SVG/atlas/cache implementation |
| `backends/vellum_text_shaper.cpp` | HarfBuzz/FriBidi C ABI bridge |

Next: [04-layout.md](04-layout.md).
