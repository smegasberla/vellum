# Input, Interaction, and Focus

Vellum does not open windows or read OS events. The platform runner translates
events into input calls between frames. The core latches them at
`ui_begin_frame` and resolves interaction against the previous frame's geometry.

- [1. Input timing](#1-input-timing)
- [2. Mouse](#2-mouse)
- [3. Keyboard and text](#3-keyboard-and-text)
- [4. Scroll](#4-scroll)
- [5. Touch and gestures](#5-touch-and-gestures)
- [6. Drag hover and file drops](#6-drag-hover-and-file-drops)
- [7. IME](#7-ime)
- [8. Clipboard](#8-clipboard)
- [9. Interaction semantics](#9-interaction-semantics)
- [10. Focus and keyboard navigation](#10-focus-and-keyboard-navigation)
- [11. Hit testing](#11-hit-testing)
- [12. Cursor](#12-cursor)
- [13. Feedback events](#13-feedback-events)
- [14. Runner integration](#14-runner-integration)

---

## 1. Input timing

Call input functions from your event loop, before the next `ui_begin_frame`:

```c
/* OS event callback */
ui_input_mouse_move(ctx, x, y);
ui_input_mouse_button(ctx, UI_MOUSE_LEFT, down);
ui_input_key(ctx, UI_KEY_ENTER, down, mods);
ui_input_text(ctx, utf8);

/* frame */
ui_begin_frame(ctx, width, height, dt);
/* UI */
ui_end_frame(ctx);
```

At `ui_begin_frame`, Vellum latches:

- mouse position and buttons
- keys pressed and released
- modifiers
- scroll delta
- touch points and gesture state
- IME preedit/commit
- drag-hover state
- dropped files

Values read through query functions (`ui_mouse_pos`, `ui_key_pressed`,
`ui_modifiers`) are available immediately. Widget interaction uses the latched
state for the frame.

Keep the mouse position in the same logical coordinate space as layout:
top-left origin, logical pixels. The backend applies the DPI scale when
rendering. Turnkey runners handle this for you.

---

## 2. Mouse

```c
ui_input_mouse_move(ctx, x, y);
ui_input_mouse_button(ctx, UI_MOUSE_LEFT, true);
ui_input_mouse_button(ctx, UI_MOUSE_LEFT, false);
```

Buttons: `UI_MOUSE_LEFT`, `UI_MOUSE_RIGHT`, `UI_MOUSE_MIDDLE`.

Queries:

```c
ui_vec2 p = ui_mouse_pos();
bool enter = ui_key_pressed(UI_KEY_ENTER);
uint32_t mods = ui_modifiers();
```

Widgets consume clicks through `ui_response`. For a custom interactive region,
use `ui_box_desc.interactive = true` and inspect `ui_response`, or call
`ui_point_in_node_str`:

```c
if (ui_mouse_pos().x > 10 && ui_point_in_node_str("custom-zone", x, y)) {
    /* hit */
}
```

Right clicks are reported by `ui_response.right_clicked`. Double clicks are
reported by `ui_response.double_clicked` on widgets that support them.

### Cursor shape

Containers and canvases can request a cursor:

```c
UI_CARD(.interactive = true, .cursor = UI_CURSOR_POINTER) { /* ... */ }
```

`ui_get_cursor(ctx)` returns the cursor the platform should apply this frame.
Turnkey runners map it to an OS cursor.

---

## 3. Keyboard and text

```c
ui_input_key(ctx, UI_KEY_TAB, true, UI_MOD_NONE);
ui_input_key(ctx, UI_KEY_TAB, false, UI_MOD_NONE);
ui_input_modifiers(ctx, UI_MOD_CTRL | UI_MOD_SHIFT);
ui_input_text(ctx, "é");
```

`ui_key` covers navigation, editing, and shortcut keys:

`NONE`, `TAB`, `ENTER`, `ESCAPE`, `SPACE`, `BACKSPACE`, `DELETE`, `LEFT`,
`RIGHT`, `UP`, `DOWN`, `HOME`, `END`, `PAGE_UP`, `PAGE_DOWN`, `A`, `C`, `K`,
`V`, `X`, `Y`, `Z`, `F12`.

It is not a full keyboard enum. Printable characters arrive through
`ui_input_text` as UTF-8. Shortcut letters exist as keys because the UI uses
them for copy/cut/paste/undo/redo/command palette.

Modifiers:

```c
UI_MOD_NONE
UI_MOD_SHIFT
UI_MOD_CTRL
UI_MOD_ALT
UI_MOD_SUPER   /* Cmd on macOS, Windows key on Windows */
```

Combine with bitwise OR. `ui_modifiers()` returns the current latched set.

`ui_input_key` requires the modifier set at the time of the event, so a key-down
for `Ctrl+K` is reported with `UI_MOD_CTRL | UI_MOD_SUPER` as appropriate.

### Keyboard consumption

Widgets consume keys they use:

- text editors consume printable text, navigation, selection, clipboard, undo
- the command palette consumes arrows, Enter, Escape, and text while open
- the modal consumes Escape and traps focus
- `Tab` is reserved for focus traversal
- F12 toggles the inspector

`ui_wants_keyboard(ctx)` is true when a text editor is focused; a mobile host
should show its IME then.

---

## 4. Scroll

```c
ui_input_scroll(ctx, dx, dy);
```

Units are logical pixels. Positive `dy` scrolls down. The SDL2/Cairo runner maps
wheel deltas as `dx * 42` and `-dy * 48`.

Routing:

- The wheel goes to the deepest hovered scroll container.
- If that container cannot scroll on the requested axis, an ancestor may handle
  it.
- Kinetic flicks decay as `exp(-dt * 5.2)`.
- Smooth scroll uses a damped speed of 22.
- Scrollbars auto-hide when content fits.

Horizontal carousels need `overflow_x = UI_OVERFLOW_SCROLL` or `AUTO`; the wheel
`dx` is routed to them.

---

## 5. Touch and gestures

Feed touch points:

```c
ui_input_touch(ctx, touch_id, UI_TOUCH_DOWN, x, y);
ui_input_touch(ctx, touch_id, UI_TOUCH_MOVE, x, y);
ui_input_touch(ctx, touch_id, UI_TOUCH_UP, x, y);
ui_input_touch(ctx, touch_id, UI_TOUCH_CANCEL, x, y);
```

Up to 10 simultaneous touch points (`UI_MAX_TOUCH_POINTS`).

Two-finger pinch and twist can be fed directly:

```c
ui_input_pinch(ctx, cx, cy, scale_delta, rotate_delta_rad);
```

or derived from touch points by the core.

Query the gesture:

```c
ui_gesture g = ui_get_gesture();
if (g.tapped) open_details();
if (g.long_pressed) show_context_menu();
if (g.pinching) zoom *= g.pinch_delta;
if (g.flicked) scroll_by(g.velocity);
```

`ui_gesture` fields:

| Field | Meaning |
| --- | --- |
| `active_touches` | fingers currently down |
| `tapped` | quick single-finger tap this frame |
| `long_pressed` | held steady at least 0.48 s this frame |
| `panning` | drag active |
| `pinching` | two-finger pinch/twist active |
| `flicked` | high-velocity release |
| `center` | gesture centroid |
| `pan_delta` | centroid delta this frame |
| `velocity` | smoothed pixels per second |
| `pinch_scale` | cumulative ratio since two-finger start |
| `pinch_delta` | per-frame multiplicative scale |
| `rotate_delta` | per-frame twist in radians |

`ui_gesture_in_rect(rect)` reports a gesture only if its center is inside the
rectangle, which is useful for per-area gestures.

Single-finger taps are also delivered as mouse clicks by most runners, so
widgets work without gesture-specific code.

---

## 6. Drag hover and file drops

Before feeding a mouse button or move while a drag is hovering, call:

```c
ui_input_drag_hover(ctx, active, x, y);
```

The order matters: drag-hover state must be set before the button/move that it
affects. Runners call it on drag enter, drag move, and drag leave.

Drop a file:

```c
ui_input_drop_file(ctx, path, x, y);
```

Up to 16 files per frame (`UI_MAX_DROPPED_FILES`). Paths are UTF-8.

Query:

```c
int count = 0;
const char *const *all = ui_dropped_files(&count);

ui_rect zone = ui_lookup_rect_str("files");
const char *const *inside = ui_dropped_files_in_rect(zone, &count);

bool hovering = ui_is_drag_hovering();
ui_vec2 pos = ui_drag_hover_pos();
```

`ui_drop_zone` combines the query and a visual target:

```c
const char *const *files = NULL;
int n = ui_drop_zone("drop", UI_FILL, UI_PX(160),
                     "Drop assets", "PNG, SVG, WebP", &files);
```

The returned array is valid for the current frame.

The browser host exports `vl_wasm_drag_hover` and `vl_wasm_drop_file`; the
JavaScript bridge wires HTML5 drag-and-drop to them.

---

## 7. IME

```c
ui_input_ime_preedit(ctx, utf8, cursor_byte, selection_len_bytes);
ui_input_ime_commit(ctx, utf8);
ui_input_ime_cancel(ctx);
```

Lifecycle:

1. The host starts composition and calls `preedit` repeatedly.
2. Preedit text is temporary and rendered with the selection highlight.
3. `commit` replaces the selection that was active when preedit began.
4. `cancel` discards the preedit without modifying the buffer.

`ui_text_input_caret_rect(ctx, &rect)` returns the focused editor's caret
rectangle in logical viewport coordinates, for positioning a native candidate
window.

`ui_wants_keyboard(ctx)` reports whether a text editor is focused.

Runners translate OS composition events automatically. Custom hosts must call
these functions.

---

## 8. Clipboard

```c
ui_set_clipboard("copied text");
const char *text = ui_get_clipboard();
```

The core stores a process-local clipboard. Turnkey runners override it with OS
clipboard hooks through `ui_config.clipboard_set` and `ui_config.clipboard_get`.
Text editing uses these functions for copy, cut, and paste.

`ui_get_clipboard` may return `NULL` when the host has no clipboard. Treat it as
optional.

---

## 9. Interaction semantics

For a button, checkbox, slider, or any interactive box:

- **hover** requires `hovered_id == id` and (`active_id == 0` or
  `active_id == id`). While dragging a slider, other widgets do not hover.
- **press** sets focus and active capture.
- **release inside** the widget produces `clicked`.
- **release outside** cancels the click but may still commit a slider drag.
- **Enter/Space** activates a focused non-text widget.
- **disabled** clears active and focus, and suppresses all interaction.
- **hover_t**, **active_t**, and **focus_t** are smoothed 0..1 values.

Mouse capture means a drag that starts on a slider keeps updating even when the
pointer leaves the widget's rectangle.

Text selection uses click-drag and double/triple click. Focused text fields
consume printable text and editing keys.

A click on a modal backdrop closes the modal. A click outside a select popover
closes the popover. These are handled before your widget code sees the click.

### `ui_response`

```c
typedef struct ui_response {
    ui_id  id;
    ui_rect rect;
    bool   hovered;
    bool   held;
    bool   pressed;
    bool   clicked;
    bool   right_clicked;
    bool   double_clicked;
    bool   focused;
    bool   changed;
    float  hover_t;
    float  active_t;
    float  focus_t;
} ui_response;
```

`rect` is from the previous frame and is valid for anchored popovers and input
handling.

---

## 10. Focus and keyboard navigation

Focus is retained per context by `ui_id`.

- Clicking a focusable widget focuses it.
- `Tab` moves forward through focusable widgets; `Shift+Tab` moves backward.
- `Enter` and `Space` activate focused non-text widgets.
- `Escape` blurs a text field and closes modals/popovers.
- Arrow keys navigate spatially among focusable widgets at the end of the frame,
  unless the focused widget consumed the arrow keys.
- A modal traps focus inside its subtree.
- Disabled widgets are skipped.
- `ui_accessibility_focus(ctx, id)` focuses programmatically.

`ui_wants_keyboard(ctx)` is true when the focused widget is a text editor.

Focus is restored by ID. Use stable IDs.

Spatial arrow navigation uses the resolved rectangles to pick the nearest
candidate in the pressed direction. It runs in `ui_end_frame`, so a custom
widget can consume arrow keys by handling them during the frame.

---

## 11. Hit testing

```c
bool inside = ui_point_in_node(id, x, y);
bool inside_str = ui_point_in_node_str("save", x, y);
ui_rect r = ui_lookup_rect_str("save");
```

Hit testing:

- uses the previous frame's resolved rectangle
- respects clip rectangles and rounded corners
- inverts scale and rotation transforms
- returns false for clipped-out points

`ui_lookup_rect` returns the resolved rectangle for the current node, which is
useful for anchoring a dropdown, tooltip, or canvas overlay.

Do not use application-side rectangles for hit testing if the widget can be
clipped, scrolled, or transformed. Use the core query.

---

## 12. Cursor

```c
UI_BOX(.interactive = true, .cursor = UI_CURSOR_GRAB) { /* ... */ }
```

Cursors: `UI_CURSOR_AUTO`, `DEFAULT`, `POINTER`, `TEXT`, `EW_RESIZE`,
`NS_RESIZE`, `GRAB`, `NOT_ALLOWED`.

The deepest hovered interactive widget wins. `ui_get_cursor(ctx)` returns the
effective cursor for the frame; the runner applies it.

`ui_canvas_begin_ex` also accepts a cursor.

---

## 13. Feedback events

Hosts can receive haptic or audio feedback requests:

```c
typedef enum ui_feedback_event {
    /* hover, press, activate, value change, ... */
} ui_feedback_event;

void ui_set_feedback_callback(ui_ctx *ctx, ui_feedback_fn cb, void *ud);
void ui_feedback_emit(ui_ctx *ctx, ui_feedback_event event, float intensity_01);
```

Built-in widgets emit feedback for hover, press, activation, and value changes.
A mobile host can map them to haptics; a desktop host can ignore them. See the
enum in `include/vellum.h` for the exact event list.

---

## 14. Runner integration

### SDL2 + Cairo

`vl_sdl2_run` handles mouse, wheel (`dx*42`, `-dy*48`), keyboard, text input, IME,
touch, multigesture, drop files, clipboard, and cursors. You do not feed input.

### SDL2 + OpenGL

`vl_sdl_gl_run` handles the same event set and calls your `on_frame(ctx, dt, ud)`.
It owns begin/end frame and rendering.

### Native standalone

`vl_linux_auto_run`, `vl_x11_standalone_run`, `vl_win32_standalone_run`, and the
Cocoa runner translate native events. Wayland touch, pointer, keyboard, and
data-device (file drop) events are wired by `vellum_wayland.c`.

### WASM

`backends/vellum_wasm.c` exports:

```text
vl_wasm_mouse_move
vl_wasm_mouse_button
vl_wasm_scroll
vl_wasm_key
vl_wasm_text
vl_wasm_paste
vl_wasm_touch
vl_wasm_pinch
vl_wasm_drag_hover
vl_wasm_drop_file
```

`vellum_canvas.js` and `vellum_webgpu.js` wire browser pointer, wheel, keyboard,
touch, and drag-and-drop events to them. The JS host also handles HiDPI scaling.

### Custom host

Call the input functions in this order per event:

1. modifiers (if changed)
2. mouse move / drag hover
3. mouse button / scroll / touch
4. key / text / IME

At minimum, a desktop host needs mouse move, mouse button, scroll, key, text, and
modifiers. Everything else is optional.

Next: [11-accessibility.md](11-accessibility.md).
