# Troubleshooting and FAQ

This chapter collects the failures most likely to cost time: linker errors,
missing text, blank windows, wrong layout, and installer problems. Each entry
names the cause and the fix.

- [1. Build and linker errors](#1-build-and-linker-errors)
- [2. Blank or black window](#2-blank-or-black-window)
- [3. Text is missing, clipped, or misaligned](#3-text-is-missing-clipped-or-misaligned)
- [4. Layout surprises](#4-layout-surprises)
- [5. Interaction and focus](#5-interaction-and-focus)
- [6. Themes and rendering](#6-themes-and-rendering)
- [7. Install and uninstall](#7-install-and-uninstall)
- [8. Windows](#8-windows)
- [9. macOS](#9-macos)
- [10. WebAssembly](#10-webassembly)
- [11. Performance](#11-performance)
- [12. Frequently asked questions](#12-frequently-asked-questions)

---

## 1. Build and linker errors

### `undefined reference to atan2f`, `expf`, `sinf`, `powf`

The math library is missing. Vellum's core uses `atan2f`, `expf`, `sinf`, `cosf`,
`powf`, and `sqrtf`.

- pkg-config: the current `install.sh` writes `-lm` in `Libs:`. If you use an
  older `.pc`, add `-lm` manually or regenerate the install.
- manual link: append `-lm` after the Vellum archives.
- CMake: `target_link_libraries(vellum PUBLIC m)` is set on UNIX; the target
  should propagate it.

```bash
cc -std=c99 app.c $(pkg-config --cflags --libs vellum) -lm -o app
```

### `undefined reference to ui_create` in a freestanding build

`ui_create` and `ui_destroy` are compiled out when `VELLUM_FREESTANDING` is
defined. Use:

```c
size_t need = ui_memory_size(&cfg);
ui_ctx *ctx = ui_create_in_memory(buffer, need, &cfg);
```

The same applies to `ui_atlas_*`, `vl_asset_cache_*`, and `ui_sprite`.

### `undefined reference to vl_gl_render` or `vl_pvg_render_buffer`

You linked the core only. Add the backend archive or pkg-config name:

- GL: `vellum-gl`
- PlutoVG/native: `vellum-platform` (includes PlutoVG) or the standalone archives
- Cairo: `vellum-sdl2-cairo`

### `undefined reference to cairo_*`, `pango_*`, `SDL_*`

The Cairo runner needs its system libraries. Use `pkg-config --cflags --libs
vellum-sdl2-cairo`, which requires `cairo`, `pangocairo`, and `sdl2`.

If `pkg-config` cannot find them, install the development packages. On Debian:

```bash
sudo apt-get install libcairo2-dev libpango1.0-dev libsdl2-dev
```

### `undefined reference to pthread_*` on older glibc

The GL and platform archives may need `-pthread`. The current `.pc` files put it
in `Libs:`. If you link manually, add `-pthread` after the archives.

### `undefined reference to dlopen` / `dlsym`

The native platform backend loads X11/Wayland/GL symbols dynamically. On older
glibc, add `-ldl`. The current `vellum-platform.pc` includes it.

### CMake cannot find a target

Targets are conditional:

- `vellum_assets` requires `VELLUM_BUILD_ASSETS=ON`
- `vellum_gl` requires assets, C++, and Python 3
- `vellum_platform` requires `vellum_gl`
- `vellum_sdl2_cairo` requires pkg-config SDL2 and Cairo

Check the configure output. If Python 3 is missing, `vellum_fonts` and
`vellum_gl` are not created. If SDL2 is missing, the Cairo target is not created.

### `make` writes to `build/`, not my `--build-dir`

The repository Makefile hardcodes `build/` and `bin/`. `install.sh --build-dir`
mirrors artifacts into the requested directory after each make step. If you
build manually with `make`, artifacts remain in `build/`.

---

## 2. Blank or black window

### No frame callbacks

For `vl_sdl2_run`, set `.on_frame`. For `vl_sdl_gl_run`, set `.on_frame`. For
`vl_platform_run`, set `.main_window.on_frame`. A null callback produces an empty
frame.

### Nothing drawn in a custom runner

You must call both:

```c
ui_begin_frame(ctx, width, height, dt);
/* UI calls */
ui_cmd_list cmds = ui_end_frame(ctx);
render(cmds);
```

If you skip `ui_end_frame`, no commands are produced. If you skip `ui_begin_frame`,
layout state is stale.

### Zero-size viewport

`ui_begin_frame(ctx, 0, 0, dt)` produces zero-size layout. Use the drawable size,
not the window size before the first resize event. Turnkey runners handle this.

### Wrong renderer

`VL_RENDER_AUTO` prefers GL if available. If the GL context fails, the app may
fall back to PlutoVG or show nothing depending on the backend. Force
`VL_RENDER_CPU_PVG` to test the software path, or `VL_RENDER_GPU_GL` to see the
GL error.

### Framebuffer size mismatch

For custom GL, pass the physical framebuffer size and DPI scale to
`vl_gl_render`. Passing the logical size draws into a corner or clips.

### Text is invisible because colors match

A common first-run issue: a white card on a white canvas. Check
`ui_get_theme()->bg_canvas`, `bg_surface`, and `text_primary`.

---

## 3. Text is missing, clipped, or misaligned

### `ui_config.measure_text` is NULL

Layout cannot measure text without it. Set the backend callback:

```c
ui_config cfg = {
    .measure_text = vl_cairo_measure_text,
    .user_data = renderer,
};
```

The GL runner, Cairo runner, and standalone runners set this for you. A custom
host must set it.

### Measurement and rendering disagree

If `measure_text` returns a different width than the renderer draws, wrapped text
clips early or leaves gaps. Use the matching callback:

- Cairo: `vl_cairo_measure_text`
- GL: `vl_gl_measure_text`
- PlutoVG: `vl_pvg_measure_text`

Do not mix, for example, Cairo measurement with GL rendering.

### Text has no width

A text node with `UI_FIT` width and a parent with no available width can measure
to zero. Give the parent a width or use `UI_FILL`.

### Text does not wrap

Set `.width` to a bounded size and `.wrap = UI_WRAP_WORDS`. With `UI_FIT`, the
text takes its unwrapped width and never needs to wrap.

### Ellipsis does not appear

`UI_WRAP_ELLIPSIS` needs a constrained width. With `UI_FIT`, the full text fits
by definition.

### Pango substituted the font

Cairo uses system fonts. If `Inter` is not installed, Pango substitutes something
wider or narrower. Install Inter/JetBrains Mono or use the GL/PlutoVG embedded
fonts for reproducibility.

### Text scale

Accessibility `text_scale` may be increasing sizes beyond the box. Check
`ui_get_accessibility_options(ctx).text_scale`.

---

## 4. Layout surprises

### `UI_FILL` in a `UI_FIT` parent

A fit parent shrink-wraps its children. A `UI_FILL` child has no remaining space.
Give the parent `UI_FILL` or a fixed width.

### Row children stack vertically

You used `UI_COL`/`UI_BOX`, not `UI_ROW`. `UI_BOX` is a column.

### `align` has no visible effect

`justify` is the main axis; `align` is the cross axis. In a row, `justify`
controls horizontal distribution and `align` controls vertical. In a column, it
is reversed.

### `align = UI_ALIGN_STRETCH` makes cards huge

Stretch fills the parent's cross-axis size. If the parent is `UI_FILL`, the child
stretches to the viewport. Give the parent a fixed height or use
`UI_ALIGN_START`/`CENTER`.

### Percent width is unexpected

Percent resolves against the parent's inner content size after padding and border,
not the viewport. Absolutely positioned elements use the parent box; fixed
elements use the viewport.

### Grid children all sit in one cell

Grid placement is 1-based, and spans of 0 or 1 mean one cell. To span two columns,
set `.col_span = 2`. Explicit `grid_col`/`grid_row` values that overlap
auto-placed items are skipped.

### Wrapped rows do not wrap

`wrap` is supported for `UI_ROW`, not columns. Also ensure the row has a bounded
width; a fit row expands to fit all children.

### Scroll container has no scrollbar

`overflow_y = UI_OVERFLOW_AUTO` hides the scrollbar when content fits. Use
`UI_OVERFLOW_SCROLL` to force it, or make the content taller than the container.

### `ui_virtual_list` shows blank rows

`item_height` must match the actual row height, and you must iterate
`range.start .. range.end`. Calling `ui_virtual_list_end` is required for the
scrollbar extent.

### `break` inside `UI_COL` leaves weird state

The builder macros are `for` loops. `break` exits the builder, not the outer
loop, and skips `ui_box_end`. Set a flag and break after the block.

### Accordion ends twice

`ui_accordion_begin` closes its own container when it returns false. Call
`ui_accordion_end` only when it returns true.

---

## 5. Interaction and focus

### Buttons never click

- The widget is disabled.
- Another widget has active capture (for example a slider drag).
- The pointer coordinates are physical pixels, not logical.
- A parent is clipped or has zero size.
- You used an unstable ID, so the state resets every frame.

### Input arrives one frame late

This is expected for widget interaction: layout for the new frame is not known
until pass 6, so interaction uses the previous frame's rectangles. Queries such
as `ui_mouse_pos` are immediate.

### Focus jumps or text selection resets

IDs are unstable. Use `ui_push_id`/`UI_ID_INDEX` or `##suffix` so each widget has
a stable ID.

### Tab does not move focus

The focusable widget must set `.focusable = true` (most widgets do). A modal traps
focus in its subtree. Disabled widgets are skipped.

### Text input receives no characters

The host must call `ui_input_text` for printable UTF-8. `ui_input_key` only
carries the enum keys (navigation, Enter, shortcuts). Without `ui_input_text`,
typing letters does nothing.

### IME candidate window is in the wrong place

Call `ui_text_input_caret_rect(ctx, &rect)` each frame and position the candidate
window at `rect`. Ensure the coordinates are logical viewport pixels.

### Wheel scrolls the wrong container

Wheel routing goes to the deepest hovered scroll container. A parent scroll
container with `overflow = AUTO` and no overflow does not consume it. Check
`overflow_x`/`overflow_y` on the intended container.

---

## 6. Themes and rendering

### Backdrop blur is just a tint

The Cairo and PlutoVG renderers have no scene texture, so `backdrop_blur` is
approximated. The GL renderer performs the real Dual-Kawase blur. Use `vellum-gl`
or the GL runner.

### Shadows differ between backends

Cairo approximates shadows with layered rects; GL evaluates a closed-form
Gaussian. For pixel-identical output, keep blur and spread moderate, or standardize
on one backend for snapshots.

### Image looks washed out or dark

- If the pixels are premultiplied, register with `UI_IMG_PREMULTIPLIED`.
- If not, do not set the flag.
- `tint` is multiplicative; a gray tint darkens. Use `UI_COLOR_WHITE` for no
  tint.
- `UI_FIT_FILL` stretches; use `UI_FIT_COVER` or `CONTAIN` for photos.

### Image is upside down

Vellum textures are top-down. If your loader produces bottom-up pixels, flip rows
before `ui_image_register`, or adjust the UV rectangle (`v0=1, v1=0`) if your
backend supports flipped sampling.

### Theme change does not stick

`ui_set_theme_preset` is global and immediate. If you call it every frame based on
a switch that is still false, it resets. Update the theme only on the frame the
switch returns true.

### High contrast is lost after a theme switch

`ui_set_accessibility_options(..., .high_contrast = true)` applies a
high-contrast theme. Calling `ui_set_theme_preset` afterward replaces it.
Re-apply the options after a theme switch.

### Colors look different on macOS

macOS may use a color-managed surface. Cairo/Pango and GL both output sRGB
values. Check the window's color space and do not apply a second gamma.

---

## 7. Install and uninstall

### `pkg-config` does not find `vellum`

Set the path:

```bash
export PKG_CONFIG_PATH="$HOME/.local/lib/pkgconfig:${PKG_CONFIG_PATH:-}"
pkg-config --modversion vellum
```

If it prints `1.1.0`, the install is visible.

### `install.sh` fails a component that `all` would skip

Explicitly requested components must build. `--components all` warns and skips
unavailable optional components. If you ask for `--components gl` on a machine
without a C++ compiler, the install fails by design.

### `--no-build` cannot find artifacts

`--no-build` installs existing outputs. Run the installer once without it, or
build the exact archives the component needs. For assets, the installer also
needs `build/install-assets/vellum_assets.o`; for GL/platform, the corresponding
object directories.

### Uninstall removes nothing

Pass the same `--prefix` and `--destdir` used at install time. The manifest is at
`<destdir><prefix>/lib/vellum/install-manifest.txt`. Use `--dry-run` to see what
would be removed.

### Uninstall leaves a directory

It prunes only empty directories. If `include/` contains your own header, it
stays. This is intentional.

### Staged install records the wrong prefix

Use `DESTDIR` for staging and `--prefix /usr` for the final path:

```bash
DESTDIR=/tmp/pkg ./install.sh --prefix /usr
```

The `.pc` file records `prefix=/usr`, which is correct for the package.

---

## 8. Windows

### `install.ps1` cannot find `cl.exe`

Open **Developer PowerShell for Visual Studio**, or run
`vcvars64.bat` first. `cl.exe` and `lib.exe` are not on the default `PATH`.

### PowerShell refuses to run the script

Use the wrapper:

```bat
install.cmd -Prefix C:\Vellum
```

or:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\install.ps1 -Prefix C:\Vellum
```

### CMake chooses the wrong generator

Specify the toolchain:

```powershell
.\install.ps1 -Toolchain MinGW -Components all
```

CMake's default may be Visual Studio, Ninja, or MinGW Makefiles depending on what
is installed. `-Toolchain` passes the compiler and, for MinGW, the generator.

### MinGW build fails in CMake with "CMAKE_MAKE_PROGRAM not found"

Install `mingw32-make` (MSYS2 `mingw-w64-x86_64-make`) or use Ninja:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
```

### Link error for `uiautomationcore` or `dwmapi`

The Win32 platform target links system libraries that are present in the Windows
SDK. Install the Desktop C++ workload and the Windows SDK. Cross-compiling from
Linux requires the MinGW import libraries.

### `cl` rejects `/std:c11`

Update Visual Studio 2019 16.7+ or use MinGW. Older MSVC only supports C89/C99
partially.

### Unicode paths in file drops

The Win32 backend converts UTF-16 paths to UTF-8. If you feed paths manually, use
UTF-8. Do not pass `wchar_t` to `ui_input_drop_file`.

---

## 9. macOS

### The Cocoa backend does not compile

The Objective-C sources were not compiled on the Linux reference host. Build on
macOS with Xcode command-line tools:

```bash
xcode-select --install
cmake -S . -B build -DVELLUM_BUILD_PLATFORM=ON
cmake --build build --parallel
```

Report compiler errors with the macOS version and Xcode version.

### `NSOpenGL` is deprecated

It is deprecated but functional. Vellum does not have a Metal backend. Silence
the warning or accept it.

### Retina looks blurry

Pass the physical framebuffer size and `dpi_scale` to the renderer. The Cocoa
backend reports 2x on Retina; do not hardcode 1.0.

### Accessibility does not appear in VoiceOver

The `NSAccessibilityElement` tree is implemented in source but has not been
validated. Treat it as incomplete. See [11-accessibility.md](11-accessibility.md).

---

## 10. WebAssembly

### `wasm` build fails with missing `clang` target

Install a Clang with the WebAssembly target (`wasm32-unknown-unknown`). The
Makefile uses `clang` directly with `--target=wasm32`, not Emscripten.

### Blank canvas

- The WASM module must export `vl_wasm_init` and `vl_wasm_frame`.
- The application must define `vl_wasm_app_init` and `vl_wasm_app_frame`.
- The JS host must fetch a valid `.wasm` path.
- Check the browser console for the imported `js_measure_text` failure.

### Text is wrong or zero-width

`vl_wasm.c` imports `js_measure_text`. If the host does not provide it, text
cannot be measured. Use `vellum_canvas.js` or implement the import.

### WebGPU falls back to Canvas2D

`mountVellumWebGPU` falls back when WebGPU is unavailable or adapter creation
fails. Check `onGPUReady` and the console. The WebGPU host is a blit presenter,
not a direct command executor.

### File serving errors

Use `python3 web/server.py 8080`. It sets the `.wasm` MIME type and CORS. A plain
`file://` open will fail to fetch the module in most browsers.

---

## 11. Performance

### High CPU in Cairo

Cairo is a software vector renderer. Large blurred shadows, many rounded paths,
and full-window repaints are expensive. Use the GL backend for effects-heavy
dashboards, or reduce shadow blur and overdraw.

### Frame arena exhaustion

`ui_fmt` and large text allocations consume the frame arena. Increase
`frame_arena_size` (default 2 MiB) if strings truncate or widgets disappear.

### Too many nodes

`max_nodes` defaults to 4096. A huge table or tree can exceed it. Use a virtual
list for long lists and raise `max_nodes` deliberately.

### Retained state table pressure

`max_widgets` defaults to 2048. Thousands of stateful rows cause evictions and
lost scroll/selection state. Virtualize long lists and use application state for
per-row values.

### Springs jitter at low frame rates

The spring integrator substeps at 4 ms, so it is stable. If your `dt` is huge,
clamp it to 0.1 s. A paused debugger can deliver multi-second deltas.

### GL first-frame hitch

Shader compilation and glyph atlas upload happen on first use. Warm up the
renderer with one offscreen frame if you need a smooth first interaction.

---

## 12. Frequently asked questions

**Is Vellum a retained or immediate-mode UI?**

Hybrid. The tree is rebuilt every frame (immediate), but widget state, layout
geometry, scroll, text editing, and animations are retained by ID.

**Does it allocate every frame?**

No. The context allocates once. The frame arena is preallocated and reset. There
are no per-frame heap allocations in the core.

**Can I use C++?**

Yes. The public API is C99 and has `extern "C"` guards. Only the shaping bridge is
C++.

**Does it depend on SDL?**

No. SDL2 is only used by the optional desktop runners. The core, Cairo renderer,
PlutoVG renderer, and native platform backends have no SDL dependency.

**Can I use it on bare metal?**

The core compiles freestanding. You provide a memory buffer and a text
measurement callback. The WASM target is the reference freestanding host.

**Can I use it with Raylib, Skia, Metal, Direct2D, or Vulkan?**

Yes. Implement a `ui_cmd_list` renderer. The command stream is small and the
Cairo/PlutoVG renderers are complete examples.

**How do I make a custom widget?**

Compose existing widgets, or create an interactive box with `ui_box_desc` and
draw with `ui_canvas_*`. Set accessibility semantics and a stable ID. See
[03-architecture.md](03-architecture.md).

**How do I persist a UI preference?**

Keep it in your application struct. Retained widget state is for interaction, not
application data. Persist to disk yourself.

**How do I theme a single card differently?**

Copy the active theme, modify the token, and pass the colors directly to that
card. There is one global theme; per-subtree themes require save/restore.

**How do I animate a gradient?**

Animate the stop colors with `ui_animate_color` and rebuild the gradient each
frame.

**How do I export a PNG?**

Cairo: `vl_cairo_export_png`. GL: `vl_gl_export_png`. PlutoVG:
`vl_pvg_export_png`. See [12-backends.md](12-backends.md).

**Why does my text button label include `##`?**

`##` separates the visible label from the ID. If you see it rendered, the backend
or a custom text path is not stripping it. Built-in widgets strip it
automatically; for custom text, split at the first `##` and render only the
prefix.

**Why does `ui_toast(..., "Clicked %d", n)` print `%d`?**

`ui_toast` takes a plain message string. Format first:

```c
ui_toast(UI_VAR_INFO, "Clicked", ui_fmt("Clicked %d time(s).", n));
```

**Why does the README show names that do not compile?**

Some README snippets predate API renames. The headers and this documentation are
normative. Common corrections:

- `ui_input_desc.leading_icon` → `.icon`
- `UI_OBJECT_FIT_*` → `UI_FIT_*`
- `ui_theme_set_accent` → `ui_theme_apply_accent`
- `ui_toast` does not take printf arguments; use `ui_fmt`

If a snippet still fails, check [17-api-reference.md](17-api-reference.md).

---

If your problem is not here, reduce it to a single frame, run it with
`ui_set_inspector(ctx, true)` (F12), and check
[03-architecture.md](03-architecture.md) for the layout and interaction
contract.
