# Vellum UI — Modern Declarative C99 UI Framework

**Vellum UI** (`libvellum` / `single_header/vellum.h`) is a portable, zero-dependency **ISO C99** hybrid declarative UI framework designed to make native C interfaces as expressive, fluid, and visually refined as modern HTML/CSS — at a fraction of a megabyte and with **zero per-frame heap allocations**.

```
Pure ISO C99 Core (~190 KB WASM / ~260 KB static lib / 1 drop-in header)
  ├── Declarative Scoped Builder Macros  (UI_ROW, UI_COL, UI_CARD, UI_SCROLL, UI_MODAL)
  ├── 6-Pass CSS Flexbox Layout Engine   (px / % / fit / grow / shrink / min / max / wrap / abs / fixed)
  ├── Retained State & Spring Physics    (damped harmonic springs, CSS transitions, smooth scroll)
  ├── Design Token & Theme Engine        (5 curated themes, dual-layer shadows, linear/radial gradients)
  ├── 30+ Accessible Widgets & Charts    (UTF-8 inputs w/ undo & clipboard, selects, tables, charts, Ctrl+K)
  └── Backend-Agnostic 2D Command Stream (OpenGL, PlutoVG, Cairo/Pango, Canvas2D/WebGPU, Wayland/X11/Win32/Cocoa)
```

---

## Quickstart (Complete Native Desktop App in 35 Lines)

Drop `single_header/vellum.h` into any C99 project — or link `libvellum.a` with the SDL2 + Cairo/Pango backend:

```c
#include "vellum.h"
#include "vellum_backends.h"

typedef struct { char name[64]; float volume; bool dark; int count; } app_state;

static void on_frame(ui_ctx *ctx, void *ud) {
    app_state *s = (app_state *)ud;

    UI_COL(.width = UI_FILL, .height = UI_FILL, .bg = ui_get_theme()->bg_canvas,
           .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER, .padding = UI_PAD_ALL(32)) {

        UI_CARD(.width = UI_PX(420), .padding = UI_PAD_ALL(24), .gap = 16,
                .shadow = ui_get_theme()->shadow_lg) {
            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                ui_h2("Hello, Vellum UI");
                if (ui_switch("dark", "Dark mode", &s->dark))
                    ui_set_theme_preset(s->dark ? UI_THEME_DARK : UI_THEME_LIGHT);
            }

            ui_input_ex("name", s->name, sizeof(s->name),
                        .placeholder = "Your name...", .leading_icon = UI_ICON_USER, .clearable = true);
            ui_slider_ex("vol", &s->volume, 0.0f, 100.0f, .label = "Master Volume", .fmt = "%.0f%%");

            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_END, .gap = 10) {
                if (ui_button_ex("Reset", .variant = UI_VAR_OUTLINE)) s->count = 0;
                if (ui_button_ex("Trigger Toast", .icon = UI_ICON_SPARKLES)) {
                    s->count++;
                    ui_toast(UI_VAR_SUCCESS, "Saved!", "Clicked %d time(s).", s->count);
                }
            }
        }
    }
}

int main(void) {
    app_state state = { .name = "World", .volume = 72.0f };
    return vl_sdl2_run(&(vl_sdl2_app_desc){
        .title = "Hello Vellum", .width = 860, .height = 600,
        .on_frame = on_frame, .user_data = &state
    });
}
```

---

## Key Capabilities

### 1. Zero-Dependency C99 Core & Fixed-Memory Operation
- Compiles cleanly under `gcc` and `clang` with `-std=c99 -Wall -Wextra -Werror -Wpedantic`.
- Supports **`#define VELLUM_FREESTANDING`** — compiles with `-nostdlib -ffreestanding` (zero `<stdlib.h>`, `<string.h>`, `<stdio.h>`, or `<math.h>` required) for bare-metal WebAssembly and embedded targets.
- Call `ui_memory_size(&cfg)` + `ui_create_in_memory(buf, size, &cfg)` for **zero dynamic memory allocation** across the entire application lifetime (typically ~5–12 KB of scratch arena used per frame for a rich 300-node dashboard).
- Also ships as an amalgamated single-header file: **`single_header/vellum.h`** (`#define VELLUM_IMPLEMENTATION`).

### 2. Full 6-Pass CSS Flexbox Layout Engine (`src/vl_layout.c`)
1. **Bottom-up intrinsic widths** (`UI_FIT`, multi-line text measurement, padding, gap, `min_w`/`max_w`).
2. **Top-down width resolution** (`UI_PX`, `UI_PCT`, `UI_GROW(weight)`, `UI_FILL`, iterative CSS freeze-clamping for `min_w`/`max_w`, proportional `flex-shrink`, multi-line `flex-wrap`, and `UI_POS_ABSOLUTE`/`UI_POS_FIXED`).
3. **UTF-8 text wrapping & truncation** (`UI_WRAP_WORD`, `UI_WRAP_ELLIPSIS`, and explicit `\n` line preservation).
4. **Bottom-up intrinsic heights** across single-line and wrapped flex rows and columns.
5. **Top-down height resolution & cross-axis `stretch`**.
6. **Final coordinate placement, smooth scroll clamping, auto-hiding scrollbars, z-index stacking contexts, and DevTools Box-Model Inspector**.

### 3. Design Tokens, Themes & Spring Animations (`src/vl_style.c`, `src/vl_anim.c`)
- **5 Built-In Themes**: *Daylight* (cool slate + indigo), *Obsidian* (layered dark), *Atelier Paper* (warm editorial cream + terracotta), *Fjord* (Nordic dark sapphire + sky), and *Botanical* (deep forest + emerald).
- Live brand accent switching (`ui_theme_set_accent`) and global corner-radius scaling (`ui_theme_set_radius_scale`) with automatic WCAG contrast foreground calculation (`ui_contrast_text`).
- Dual-layer ambient + key CSS box shadows (`shadow_xs`..`shadow_xl`), focus spread rings, per-corner radii, and multi-stop linear & radial gradients.
- Frame-rate-independent animations: `ui_animate()` (6 easing curves), `ui_spring()` (sub-stepped damped harmonic oscillator), and `ui_animate_color()`.

### 4. Complete Modern Widget & Data Visualization Suite
- **Typography & Media**: `ui_h1`, `ui_h2`, `ui_h3`, `ui_text`, `ui_label`, `ui_code`, `ui_kbd`, `ui_divider`, and **50 built-in crisp Lucide-style vector icons** (`ui_icon`).
- **Buttons & Identity**: `ui_button` / `ui_button_ex` (6 variants × 3 sizes + icons + loading spinner + disabled), `ui_icon_button`, `ui_badge`, `ui_status_badge`, `ui_tag` (dismissible), `ui_avatar` (with presence dot), `ui_color_swatch`.
- **Form Controls**: `ui_checkbox`, `ui_switch`, `ui_switch_card`, `ui_radio`, `ui_slider`, `ui_range_slider` (dual-handle), `ui_stepper`, `ui_select` (auto-flipping floating popover with checkmarks).
- **UTF-8 Text Editing**: `ui_input` (leading icon, password eye toggle, clear button, validation state, `Enter` submit) and multi-line `ui_textarea` — with click/drag selection, double-click word / triple-click line, word-jump (`Ctrl+Left/Right`), `Ctrl+A/C/X/V` OS clipboard integration, and 16-level `Ctrl+Z` / `Ctrl+Y` undo/redo.
- **Navigation & Disclosure**: `ui_tabs` (underline & pill segmented control), `ui_sidebar_item` (icon + active indicator + counter badge), `ui_breadcrumbs`, `UI_ACCORDION`, `UI_TREE_NODE`, `UI_SCROLL`.
- **Feedback & Overlays**: `ui_progress`, `ui_progress_ring`, `ui_spinner`, `ui_alert`, `ui_tooltip`, `UI_MODAL` (backdrop blur-dim, focus/click isolation, `Esc` dismiss), `ui_toast` (auto-dismissing stacked notifications), and `ui_command_palette` (`Ctrl+K` fuzzy filter + keyboard navigation).
- **Data Tables & Charts**: `ui_table_begin`/`header`/`row_begin`/`end` (sortable columns, zebra/hover/selected states, custom widget cells), `ui_line_chart` (multi-series Catmull-Rom splines + gradient fill + interactive hover crosshair popover), `ui_bar_chart`, `ui_donut_chart`, `ui_sparkline`, and `UI_CANVAS` (custom 2D vector drawing).
- **Built-In DevTools**: Toggle `ui_set_inspector(ctx, true)` (or press `F12`) to inspect any widget's live margin (orange), padding (green), content box (blue), dimensions, and ID — just like Chrome DevTools.

### 5. Pluggable Backends (`backends/`)
| Backend | Files / API | Highlights |
|---|---|---|
| **OpenGL Core / GLES** | `vellum_gpu.h`, `vellum_gl.c`, `vellum_egl.c`, `vellum_sdl2_gl.c` | GL 3.3 Core / GLES 3.0; batched SDF shader, glyph/texture caches, Dual-Kawase blur, blend modes, headless EGL, and SDL2 runner |
| **PlutoVG standalone** | `vellum_standalone.h`, `vellum_plutovg.c` | C99 vector renderer with a private C++ HarfBuzz/FriBidi shaping bridge, embedded fallback fonts, and headless PNG/buffer rendering for static Linux apps |
| **Native OS windows** | `vellum_platform.h`, `vellum_wayland.c`, `vellum_x11_standalone.c`, `vellum_win32.c`, `vellum_macos.m` | Multi-window native event loops, HiDPI, touch/gestures, OS file drop, tray, and native or in-app dialogs |
| **Cairo + Pango / SDL2** | `vellum_cairo.c`, `vellum_sdl2_cairo.c` | HarfBuzz/Pango typography, shadows, gradients, PNG/SVG export, desktop events, clipboard, IME, and cursors |
| **WASM + Canvas2D / WebGPU** | `vellum_wasm.c`, `vellum_canvas.js`, `vellum_webgpu.js` | Freestanding `wasm32` host; Canvas2D executes the command stream, with an optional WebGPU presentation/blit path and automatic 2D fallback; multi-touch and file drag-and-drop |
| **Custom renderer** | `ui_cmd_type` in `include/vellum.h` | Implement the command stream for Skia, CoreGraphics, Direct2D, NanoVG, sokol_gfx, Metal, Vulkan, or Raylib |

---

## Phase 1: GPU, Assets, Grid & Native Platform APIs

Phase 1 extends the core command stream without adding platform dependencies to `vellum.h`. The optional headers below keep GPU, image-decoder, and OS APIs separate from the freestanding core.

### GPU rendering and visual effects — `include/vellum_gpu.h`

- `vl_gl_create(load_proc)` / `vl_gl_destroy()` use a current GL 3.3 Core or GLES 3.0 context. The renderer loads GL symbols through the supplied callback, batches the UI command list, caches glyphs and textures, and exposes telemetry through `vl_gl_get_stats()`.
- `vl_gl_render()` targets a window framebuffer; `vl_gl_render_ex()` also accepts a full-scene blur radius. `vl_gl_read_rgba()` reads the last frame, and `vl_gl_export_png()` renders and saves a HiDPI PNG.
- Backdrop blur uses an internal scene FBO and a multi-pass Dual-Kawase pyramid. CSS-like `ui_canvas_backdrop_blur()`, `ui_canvas_inset_shadow()`, `ui_canvas_blend_push()` / `ui_canvas_blend_pop()`, and the seven `UI_BLEND_*` modes are recorded in the backend-neutral command stream.
- The analytic shader covers per-corner rounded geometry, gradients, dashed strokes, image masks and 9-slice sampling. `vl_egl_create_headless()` provides a surfaceless EGL context for CI; `vl_sdl_gl_run()` is the turnkey SDL2/OpenGL runner.

### Images, SVG, sprite atlases and caching — `include/vellum_assets.h`

```c
#include "vellum_assets.h"

int w = 0, h = 0;
uint8_t *rgba = vl_decode_rgba_file("assets/photo.webp", &w, &h);
if (rgba) {
    ui_image_id image = ui_image_register(ctx, rgba, (uint16_t)w, (uint16_t)h,
                                          UI_IMG_DEFAULT, false);
    vl_free_rgba(rgba);
    (void)image;
}
```

`vl_decode_rgba_mem/file()` returns caller-owned straight RGBA8 pixels for PNG, JPEG, WebP (VP8/VP8L), GIF, BMP, TGA, HDR, or SVG; release the buffer with `vl_free_rgba()`. `vl_image_load_mem/file()` registers decoded images in a context, `vl_image_save_png()` exports a registered image, and `vl_image_make_9slice_frame()` creates a reusable rounded frame texture. SVG parsing, rasterization, and inline `currentColor` are provided by the vendored PlutoSVG/PlutoVG code.

The core `ui_image_register/update/unregister/info()` registry works in freestanding builds. The optional skyline atlas API (`ui_atlas_create/add_rgba`, `vl_atlas_add_mem/file/svg`, `ui_atlas_uv`, `ui_sprite`) packs assets into a shared texture. `vl_asset_cache` adds a byte-budgeted LRU for raster files and DPI-sized SVGs; inspect hits, misses, bytes, and evictions with `vl_asset_cache_get_stats()`.

For widgets, use `ui_image_ex()` for object-fit, UV sub-rectangles, tint, radius, rotation, and scale; `ui_image_9slice()` / `ui_canvas_image_9slice()` for scalable frames; and `ui_svg_file()` / `ui_svg_inline()` for cached vector assets. `ui_drop_zone()` and `ui_dropped_files_in_rect()` connect the widgets to OS/browser file-drop input.

### Layout, gestures and native services

- `UI_GRID(n, ...)` is the equal fractional-column shorthand; `UI_GRID_EX(...)` supports explicit `UI_GRID_PX`, `UI_FR`, `UI_GRID_AUTO`, and min/max tracks. Set `.col_span` and `.row_span` on children for bento-style placement.
- `ui_box_desc.scale` / `.rotate_deg` transform a widget and its subtree. `ui_point_in_node_str()` performs inverse-transform hit testing; `ui_get_gesture()` exposes touch/pinch gesture state.
- `ui_canvas_line_dashed()`, `ui_canvas_path_dashed()`, `ui_canvas_arc_dashed()`, and `ui_path_length()` support SVG-like dash arrays and animated path-length reveals.
- `vellum_platform.h` exposes `vl_platform_run()` and the raw `vl_wayland_run()` entry point, secondary windows (`vl_window_open/close`), tray helpers, OS dialogs, and the cross-platform `vl_file_modal` fallback. The standalone API in `vellum_standalone.h` supports native Linux Wayland/X11 selection, Win32, and Cocoa.
- Input adapters must call `ui_input_drag_hover(ctx, active, x, y)` in that order; file delivery uses `ui_input_drop_file(ctx, path, x, y)`. The WASM host exports touch/pinch/drag/drop hooks, and `vellum_canvas.js` wires them to browser events. The browser serializes command opcodes 1–15; Canvas2D currently rasterizes them, while the optional WebGPU path presents that HiDPI surface with a GPU texture/blit pass (direct Canvas2D fallback when unavailable). WGSL analytic UI/blur pipelines are included as the foundation for a future direct WebGPU command executor.

---

## Phase 2: Internationalization, Pro Widgets, Accessibility & Feedback (in progress)

The Phase 2 request is tracked in [`docs/phase2-implementation.md`](docs/phase2-implementation.md). In addition to spatial focus, fixed-height virtual lists, feedback hooks and accessibility preferences, the core now exposes semantic roles/state/actions and a queryable accessibility snapshot. Selectable static text reports selection and can be copied; text fields support queued accessibility value replacement. The Win32 backend has a UI Automation provider for tree navigation, bounds, focus/structure/property events and common invoke, value, toggle, range and expand/collapse patterns; it cross-compiles for Win64. The macOS backend source implements an `NSAccessibilityElement` tree with roles, values, state and actions, but it has not been compiled on this host.

Phase 2 is **still in progress**. PlutoVG and OpenGL use the vendored static HarfBuzz/FriBidi bridge for shaping, bidi runs, and bundled DejaVu/Noto fallback fonts, including a Noto Sans Devanagari subset; tests cover Latin, Arabic/Hebrew directionality, Japanese, monochrome emoji, Devanagari conjunct shaping, and mixed-script wrapping. A PlutoVG visual regression image is generated at `snapshots/11_phase2_text_scripts_pvg.png`. The core API remains C99, and the Linux standalone targets remain statically linked. The Unicode 17.0 GraphemeBreakTest passes all 766 vectors / 1,391 boundary checks. Regressions verify selected-preedit highlighting in both single-line input and multiline textarea. Broader script-by-script visual acceptance and color emoji remain outstanding. The macOS Objective-C changes have not been compiled on this Linux host, and neither native accessibility adapter has been exercised with VoiceOver or Narrator. UIA TextPattern/NSAccessibility text-range selection, browser semantic-DOM export, Linux AT-SPI, rich inline text, several advanced widgets, and end-to-end platform acceptance tests also remain outstanding.

---

## Repository Structure

```
vellum/
├── include/
│   ├── vellum.h              # Zero-dependency core API, layout, widgets, canvas & input
│   ├── vellum_assets.h       # Image decoders, SVG, atlas and LRU cache APIs
│   ├── vellum_gpu.h          # OpenGL/GLES renderer, EGL and SDL2-GL runner
│   ├── vellum_platform.h     # Native windows, dialogs, tray and file-modal APIs
│   ├── vellum_standalone.h   # PlutoVG and standalone platform entry points
│   └── vellum_backends.h     # Cairo/Pango + SDL2 Cairo runner API
├── single_header/
│   └── vellum.h              # Amalgamated drop-in single-header release
├── src/
│   ├── vl_internal.h         # Internal node, arena, retained state & paint hooks
│   ├── vl_core.c             # Arena, FNV-1a IDs, state map, input, hit-testing, cmd stream
│   ├── vl_style.c            # Color/HSL/WCAG math, gradients, shadows & 5 themes
│   ├── vl_anim.c             # Easing functions, smooth damp & damped harmonic springs
│   ├── vl_layout.c           # CSS Flexbox + 2D Grid, word wrap, scroll & Inspector
│   ├── vl_icons.c            # 50 procedural Lucide-style vector stroke icons
│   ├── vl_textedit.c         # Single & multi-line UTF-8 text editor w/ clipboard & undo
│   ├── vl_widgets.c          # Full modern widget library, tables, modals, toasts & Ctrl+K
│   └── vl_charts.c           # Custom canvas, gestures, image commands & interactive charts
├── backends/
│   ├── vellum_gl.c           # OpenGL 3.3 Core / GLES 3.0 renderer and FX pipeline
│   ├── vellum_assets.c       # Raster/SVG decoders, atlas packer and LRU cache
│   ├── vellum_plutovg.c      # C99 vector software renderer and PNG export
│   ├── vellum_text_shaper.{h,cpp} # Private C ABI over static HarfBuzz/FriBidi shaping
│   ├── vellum_wayland.c      # Raw Wayland native, multi-window platform backend
│   ├── vellum_x11_standalone.c # Raw X11 standalone backend
│   ├── vellum_win32.c        # Win32/WGL backend; vellum_macos.m provides Cocoa
│   ├── vellum_cairo.c        # Cairo/Pango renderer and PNG/SVG exporters
│   ├── vellum_sdl2_{gl,cairo}.c # SDL2 window/event loops for GL and Cairo
│   ├── vellum_wasm.c         # Zero-libc freestanding C99 -> WebAssembly bridge
│   ├── vellum_canvas.js      # Browser HiDPI Canvas2D command executor
│   └── vellum_webgpu.js      # WebGPU blit presenter with Canvas2D fallback
├── examples/
│   ├── hello_world.c         # Minimal starter desktop app
│   ├── showcase_app.{h,c}    # Six-page Vellum Studio app shared by desktop, WASM and snapshots
│   ├── main_sdl2.c           # SDL2 + Cairo launcher
│   ├── main_sdl2_gl.c        # SDL2 + OpenGL 3.3 Core launcher
│   ├── main_standalone.c     # Static Linux/Win32 launcher
│   ├── main_wasm.c           # WebAssembly launcher for Vellum Studio
│   └── main_snapshot.c       # Cairo + PlutoVG HiDPI PNG/SVG snapshots
├── tests/
│   ├── test_vellum.c         # 290-assertion C99 core suite (GCC + Clang ASan/UBSan)
│   ├── test_text_shaper.c    # HarfBuzz/BiDi, fallback-font and measurement regression tests
│   ├── test_grapheme_break.c # Unicode 17.0 official grapheme-boundary conformance harness
│   └── test_phase1_backends.c # Assets, PlutoVG/GL shaping, mixed-script wrapping, and EGL integration tests (48 assertions)
├── tools/
│   └── amalgamate.py         # Generates single_header/vellum.h
├── web/fonts/                # Embedded UI/fallback fonts, attributions and license notices
├── snapshots/                # Cairo/PlutoVG/GL HiDPI PNGs and vector SVG export
├── third_party/              # PlutoVG/PlutoSVG, WebP decoder, HarfBuzz and FriBidi sources
├── docs/API_GUIDE.md         # CSS-to-Vellum mapping, widget cookbook & backend porting guide
├── Makefile                  # Build/test/snapshot targets, including static and WASM outputs
└── CMakeLists.txt            # Cross-platform core/assets/GL/platform CMake build + CTest
```

---

## Building & Running

`make all` builds the core and vendored asset/text-shaping libraries, regenerates the single header, compiles both WASM demos, the SDL2/OpenGL and SDL2/Cairo apps, the hello-world app, static Linux apps, all snapshots, and the test suites. The PlutoVG/GL backends bundle HarfBuzz 10.2.0 and FriBidi 1.0.16; the standalone targets embed Inter, JetBrains Mono, DejaVu Sans, Noto Sans JP and Devanagari subsets, and Noto Emoji, with notices in `web/fonts/ATTRIBUTIONS.md` and license files beside the fonts. Linux system dependencies for optional apps are discovered with `pkg-config` (Cairo/Pango, SDL2 and EGL); the zero-dependency standalone targets use `musl-gcc` and the bundled static text stack, without a system HarfBuzz/FriBidi or C++ runtime dependency.

```bash
# Main SDL2 + Cairo/Pango desktop app and minimal starter
make sdl2 hello
./bin/vellum_studio
./bin/hello_world

# GPU accelerated desktop runner, WASM demos, and headless visual snapshots
make gl wasm snapshots

# Zero-shared-library Linux executables (Wayland/X11) and PulseLab demo
make standalone pulselab
./VellumStudio-linux-x86_64

# Windows PE32+ cross-build (requires MinGW-w64 C and C++ cross-compilers)
make win64

# Strict C99 core + Clang ASan/UBSan + single-header + assets/PlutoVG/EGL GPU tests
make test

# Serve the interactive WebAssembly demo from web/
python3 web/server.py 8080
```

For CMake, use a separate build directory. `VELLUM_BUILD_GL`, `VELLUM_BUILD_ASSETS`, `VELLUM_BUILD_PLATFORM`, `VELLUM_BUILD_SDL2`, and `VELLUM_BUILD_TESTS` can be toggled independently when optional dependencies are unavailable.

```bash
cmake -S . -B build-cmake
cmake --build build-cmake --parallel
ctest --test-dir build-cmake --output-on-failure
```

`make snapshots` writes the established gallery plus `09_phase1_gpu_fx_cairo.png` and `10_phase1_gpu_fx_pvg.png`; `make test` exports the live EGL OpenGL capture as `08_phase1_gpu_fx_gl.png`. The three Phase-1 screenshots exercise the same page through the software and GPU renderers.
