# Native Platform Layer

`vellum_platform.h` provides native windows, multi-window management, a system
tray, OS file dialogs, and an in-window C99 file modal. It is optional and sits
above the core and renderers.

- [1. Backend selection](#1-backend-selection)
- [2. The application descriptor](#2-the-application-descriptor)
- [3. Running the platform loop](#3-running-the-platform-loop)
- [4. Windows and callbacks](#4-windows-and-callbacks)
- [5. System tray](#5-system-tray)
- [6. File dialogs](#6-file-dialogs)
- [7. In-app file modal](#7-in-app-file-modal)
- [8. Linux: Wayland and X11](#8-linux-wayland-and-x11)
- [9. Windows](#9-windows)
- [10. macOS](#10-macos)
- [11. Building platform applications](#11-building-platform-applications)
- [12. Validation status](#12-validation-status)

---

## 1. Backend selection

```c
typedef enum vl_display_backend {
    VL_DISPLAY_AUTO = 0,
    VL_DISPLAY_WAYLAND,
    VL_DISPLAY_X11,
    VL_DISPLAY_WIN32,
    VL_DISPLAY_COCOA
} vl_display_backend;

typedef enum vl_render_backend {
    VL_RENDER_AUTO = 0,
    VL_RENDER_GPU_GL,
    VL_RENDER_CPU_PVG
} vl_render_backend;
```

| Display | Host |
| --- | --- |
| `AUTO` | Wayland if available on Linux, else X11; Win32 on Windows; Cocoa on macOS |
| `WAYLAND` | native Wayland wire protocol |
| `X11` | raw X11 |
| `WIN32` | Win32 |
| `COCOA` | macOS Cocoa |

| Renderer | Behavior |
| --- | --- |
| `AUTO` | prefer GPU OpenGL 3.3 Core, fall back to PlutoVG |
| `GPU_GL` | force OpenGL |
| `CPU_PVG` | PlutoVG software renderer |

On Linux, `VL_BACKEND=wayland` or `VL_BACKEND=x11` forces the display backend
for one process. This is useful when autodetection is wrong under a nested
compositor.

`vl_platform_active_backend()` reports the active display backend as a string.
`vl_wayland_available()` probes Wayland availability.

---

## 2. The application descriptor

```c
typedef struct vl_window_desc {
    const char *title;
    const char *app_id;
    int width, height;
    int min_width, min_height;
    ui_theme_preset theme;
    bool resizable;
    bool accept_drop;
    void (*on_init)(ui_ctx *ctx, vl_window_id win, void *user_data);
    void (*on_frame)(ui_ctx *ctx, vl_window_id win, void *user_data);
    void (*on_close)(ui_ctx *ctx, vl_window_id win, void *user_data);
    void *user_data;
} vl_window_desc;

typedef struct vl_tray_desc {
    bool enable;
    const char *tooltip;
    const uint8_t *icon_rgba;
    int icon_size;
    void (*on_click)(int button, void *user_data);
    void *user_data;
} vl_tray_desc;

typedef struct vl_app_desc {
    vl_display_backend display;
    vl_render_backend renderer;
    vl_window_desc main_window;
    vl_tray_desc tray;
    int target_fps;       /* default 60 */
    float dpi_override;   /* 0 = OS DPI */
} vl_app_desc;
```

`app_id` is the Wayland `xdg_toplevel.app_id` and the X11 `WM_CLASS`. Use a
reverse-DNS identifier such as `"com.example.myapp"`.

`resizable` defaults to true when `width > 0`. `accept_drop` defaults to true and
enables OS file-manager drag-and-drop.

`target_fps` is a hint to the event loop. `0` uses the backend default.

`dpi_override` forces a scale factor; 0 detects from the OS.

---

## 3. Running the platform loop

```c
#include "vellum.h"
#include "vellum_platform.h"

static void on_init(ui_ctx *ctx, vl_window_id win, void *ud) {
    (void)ctx; (void)win; (void)ud;
}

static void on_frame(ui_ctx *ctx, vl_window_id win, void *ud) {
    (void)ctx; (void)win; (void)ud;

    UI_COL(.width = UI_FILL, .height = UI_FILL,
           .padding = UI_PAD_ALL(24), .gap = 12) {
        ui_h1("Native Vellum");
        ui_text("PlutoVG or OpenGL, one event loop.");
    }
}

static void on_close(ui_ctx *ctx, vl_window_id win, void *ud) {
    (void)ctx; (void)win; (void)ud;
}

int main(void) {
    return vl_platform_run(&(vl_app_desc){
        .display = VL_DISPLAY_AUTO,
        .renderer = VL_RENDER_AUTO,
        .target_fps = 60,
        .main_window = {
            .title = "My App",
            .app_id = "com.example.myapp",
            .width = 1280,
            .height = 820,
            .min_width = 640,
            .min_height = 480,
            .theme = UI_THEME_LIGHT,
            .resizable = true,
            .accept_drop = true,
            .on_init = on_init,
            .on_frame = on_frame,
            .on_close = on_close,
        },
    });
}
```

`vl_platform_run` returns 0 on a clean exit.

Callbacks run between `ui_begin_frame` and `ui_end_frame`. `on_init` runs once
after the context and renderer are ready. `on_close` runs before the window's
context is destroyed.

If you use the native platform layer, do not also call `vl_sdl2_run` or
`vl_sdl_gl_run`; they are alternative event loops.

---

## 4. Windows and callbacks

```c
vl_window_id inspector = vl_window_open(&(vl_window_desc){
    .title = "Inspector",
    .app_id = "com.example.myapp.inspector",
    .width = 360,
    .height = 520,
    .theme = UI_THEME_DARK,
    .on_frame = inspector_frame,
});

if (inspector) {
    vl_window_set_title(inspector, "Inspector — Live");
    /* ... */
    vl_window_close(inspector);
}
```

API:

| Function | Purpose |
| --- | --- |
| `vl_window_open(desc)` | create a secondary window, returns ID or 0 |
| `vl_window_close(id)` | close and destroy a window |
| `vl_window_set_title(id, title)` | change title |
| `vl_window_request_quit()` | quit the whole loop |
| `vl_window_active_count()` | number of live windows |

`VL_MAX_WINDOWS` is 8. Window IDs: 0 invalid, 1 primary, 2..8 secondary. Open and
close windows from `on_init` or `on_frame`, not from arbitrary threads.

Each window has its own `on_init`, `on_frame`, and `on_close` and `user_data`.
The UI context is shared unless the backend creates one per window; check the
backend if you depend on cross-window widget state. Keep per-window state in the
descriptor's `user_data`.

Window titles are UTF-8. On Wayland, `app_id` also determines taskbar grouping.

---

## 5. System tray

```c
.tray = {
    .enable = true,
    .tooltip = "My App",
    .icon_rgba = icon_pixels,   /* straight RGBA8, or NULL for built-in */
    .icon_size = 24,
    .on_click = tray_click,
    .user_data = &app,
},
```

```c
static void tray_click(int button, void *ud) {
    app *a = ud;
    if (button == 0) a->show_window = true;
    else a->menu_open = true;
}
```

Runtime updates:

```c
vl_tray_set_tooltip("3 unread");
vl_tray_set_visible(false);
```

Tray support depends on the desktop environment. On Linux, X11 uses
`_NET_SYSTEM_TRAY`; Wayland uses the compositor's status-notifier protocol if
available. If the desktop has no tray, the calls are no-ops.

The built-in icon is the Vellum mark. Supply `icon_rgba` for a custom icon; the
pixels are straight RGBA8, not premultiplied.

---

## 6. File dialogs

```c
typedef struct vl_file_filter {
    const char *name;      /* "Images" */
    const char *patterns;  /* "*.png;*.jpg;*.webp;*.svg" */
} vl_file_filter;

typedef struct vl_file_dialog_desc {
    const char *title;
    const char *default_path;
    const vl_file_filter *filters;
    int filter_count;
} vl_file_dialog_desc;

char path[1024];
if (vl_dialog_open_file(&(vl_file_dialog_desc){
        .title = "Open image",
        .default_path = last_dir,
        .filters = filters,
        .filter_count = 1,
    }, path, sizeof path)) {
    load(path);
}
```

Functions:

| Function | Result |
| --- | --- |
| `vl_dialog_open_file(desc, out, cap)` | true if a file was chosen |
| `vl_dialog_save_file(desc, out, cap)` | true if a path was chosen |
| `vl_dialog_pick_folder(title, start, out, cap)` | true if a folder was chosen |

Implementation per platform:

- Linux: XDG desktop portal, then `zenity`, then `kdialog`.
- Windows: `comdlg32` (`GetOpenFileName`, `GetSaveFileName`, `SHBrowseForFolder`).
- macOS: `NSOpenPanel` / `NSSavePanel`.

The dialogs are blocking. Call them from the UI thread, usually in response to a
button click, not from a render callback while a frame is mid-flight if your
platform cannot nest event loops. On most backends it is safe to call after
`ui_end_frame`; check the backend.

Paths are UTF-8. `out_cap` is in bytes; a too-small buffer returns false.

---

## 7. In-app file modal

Some environments have no portal, no zenity, or no native dialog. Vellum includes
a pure C99 file browser modal:

```c
static vl_file_modal modal;
static char chosen[1024];

if (ui_button("Open..."))
    vl_file_modal_open(&modal, false, "Open project", ".", NULL, ".vellum;.json");

if (ui_file_dialog(&modal, chosen, sizeof chosen)) {
    load(chosen);
}
```

`vl_file_modal` fields:

| Field | Meaning |
| --- | --- |
| `open` | modal visibility |
| `save_mode` | save vs open |
| `title[96]` | dialog title |
| `cur_dir[512]` | current directory |
| `filename[256]` | file name |
| `filter_ext[128]` | semicolon-separated extensions, empty for all |
| `selected_idx` | selected row |

`vl_file_modal_open` initializes the struct. `ui_file_dialog` renders it when
`open` is true and returns true in the frame the user confirms a path. Draw it at
the top level of the frame, after your normal UI.

The modal uses the Vellum widget set, so it works in headless/static builds
without zenity or xdg-desktop-portal. It does not implement a full filesystem
browser with thumbnails; it lists directories and matching files.

---

## 8. Linux: Wayland and X11

### Wayland

`backends/vellum_wayland.c` implements the wire protocol directly, with no
libwayland dependency. It supports:

- `xdg-shell` toplevels
- `wl_shm` buffers
- pointer, keyboard, touch
- file drag-and-drop (`wl_data_device`)
- multi-window
- HiDPI
- system tray where the compositor exposes it

Limitations:

- No XWayland dependency; it is pure Wayland.
- Server-side decorations depend on the compositor. The client cannot force them.
- Some compositors do not implement status-notifier; the tray is a no-op there.
- Fractional scaling is approximated through buffer scale and logical size.

### X11

`backends/vellum_x11_standalone.c` implements raw X11 with no libX11
dependency. It supports:

- window creation and resizing
- `WM_DELETE_WINDOW`
- XDND v5 file drops
- `_NET_SYSTEM_TRAY`
- multi-window
- keyboard, mouse, touch where the server exposes it
- screenshots via `--screenshot`/`exit_png`

### Auto-selection

`vl_linux_auto_run` (standalone API) and `vl_platform_run` choose:

- Wayland if `WAYLAND_DISPLAY` is set and `DISPLAY` is unset, or
  `VL_BACKEND=wayland`
- X11 otherwise, or `VL_BACKEND=x11`
- screenshot paths force X11 for deterministic capture

Standalone descriptor fields are documented in [12-backends.md](12-backends.md).

### Static standalone binaries

`make standalone` and `make pulselab` build with `musl-gcc -static`. These
binaries have no shared-library dependencies, including the text stack. Use them
for distribution on Linux where glibc versions vary.

---

## 9. Windows

`backends/vellum_win32.c` provides:

- Win32 window and message loop
- WGL OpenGL 3.3 Core, with a GDI PlutoVG fallback
- per-monitor V2 DPI awareness
- `WM_TOUCH`
- `WM_DROPFILES`
- system tray
- `comdlg32` file dialogs
- DWM dark title bar
- UI Automation provider (`vellum_win32_a11y.inc`)

Cross-compile the demo:

```bash
make win64
# produces bin/VellumStudio-windows-x86_64.exe
```

The Makefile uses `x86_64-w64-mingw32-gcc`/`g++` and links `user32`, `gdi32`,
`shell32`, `comdlg32`, `ole32`, `oleaut32`, `uiautomationcore`, `uuid`,
`opengl32`, `dwmapi`, and `m`. The result is a GUI subsystem executable
(`-mwindows`).

Native build with MSVC or MinGW:

```powershell
cmake -S . -B build -DVELLUM_BUILD_PLATFORM=ON -DVELLUM_BUILD_GL=ON
cmake --build build --config Release --parallel
```

Or use `install.ps1 -Components all` and link `vellum_platform` plus
`vellum_gl`/`vellum_assets`.

Windows notes:

- The window is per-monitor DPI aware; the renderer receives the physical size
  and scale.
- `WM_DROPFILES` delivers file paths as UTF-16; the backend converts to UTF-8.
- The UI Automation provider is the most complete native accessibility adapter,
  but it has not been exercised with Narrator on the reference Linux host.
- The GDI/PlutoVG fallback is slower than WGL but works without a GPU driver.

---

## 10. macOS

`backends/vellum_macos.m` provides:

- Cocoa `NSWindow`
- `NSOpenGL` 4.1 Core context with a Quartz/PlutoVG fallback
- Retina 2x backing scale
- trackpad pinch
- `NSStatusBar` tray
- `NSOpenPanel` / `NSSavePanel`
- an `NSAccessibilityElement` tree

Build with CMake:

```bash
cmake -S . -B build-macos \
  -DVELLUM_BUILD_PLATFORM=ON \
  -DVELLUM_BUILD_GL=ON \
  -DVELLUM_BUILD_ASSETS=ON
cmake --build build-macos --parallel
```

The Makefile also has a `macos` target (`bin/VellumStudio-macos`).

Caveats:

- The Objective-C sources were not compiled on the Linux reference host. Treat
  the macOS backend as source-complete but not validated here.
- Accessibility has not been tested with VoiceOver.
- Code signing, app bundles, and notarization are outside the repository build.
- `NSOpenGL` is deprecated by Apple but still functional; a Metal backend is not
  implemented.

---

## 11. Building platform applications

### pkg-config

```bash
cc -std=c99 app.c $(pkg-config --cflags --libs vellum-platform) -o app
```

This links the native backend, PlutoVG renderer, text shaper, fonts, and their
system libraries. Add `vellum-gl` if you force `VL_RENDER_GPU_GL`.

### CMake

```cmake
add_subdirectory(vellum)
target_link_libraries(my_app PRIVATE vellum_platform vellum_gl vellum_assets vellum)
```

### Makefile targets

| Target | Output |
| --- | --- |
| `make standalone` | `VellumStudio-linux-x86_64` |
| `make pulselab` | `PulseLab-linux-x86_64` |
| `make liquid-glass` | `LiquidGlass-linux-x86_64` |
| `make glass-prism` | `GlassPrismHero-linux-x86_64` |
| `make win64` | `bin/VellumStudio-windows-x86_64.exe` |
| `make macos` | `bin/VellumStudio-macos` |

All Linux standalone outputs use `musl-gcc -static`.

### Installing

Unix: `./install.sh --components platform` (Linux only).

Windows: `install.ps1 -Components platform` requires CMake.

macOS: use CMake `--install`; the shell installer skips `platform`.

---

## 12. Validation status

Validated on the Linux reference host:

- `install.sh --components core,platform` built and installed
  `libvellum_platform.a`; a program referencing `vl_platform_run` linked and ran
  through `pkg-config --cflags --libs vellum-platform`.
- `make test` built and ran `test_phase1_backends`, including a live EGL GL
  context.
- The standalone, PulseLab, Liquid Glass, and Glass Prism targets are wired in the
  Makefile; `make standalone` and `make pulselab` are the documented paths.

Not validated on this host:

- Win32 runtime behavior and UI Automation with Narrator.
- macOS Cocoa compilation and VoiceOver.
- Wayland compositor-specific decoration and tray behavior (the code is compiled
  and linked, not exercised on every compositor).
- X11 tray on desktops without a system tray.

The Windows and macOS scripts/sources should be treated as requiring a platform
smoke test before release.

Next: [14-assets.md](14-assets.md).
