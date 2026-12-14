# Quickstart

This chapter takes you from an empty source file to a running Vellum window and
explains the frame model. It assumes Vellum is installed or available in the
include path; see [01-installation.md](01-installation.md).

- [1. A complete SDL2 + Cairo application](#1-a-complete-sdl2--cairo-application)
- [2. The lifecycle](#2-the-lifecycle)
- [3. What happens during a frame](#3-what-happens-during-a-frame)
- [4. Application state](#4-application-state)
- [5. A custom renderer loop](#5-a-custom-renderer-loop)
- [6. OpenGL runner](#6-opengl-runner)
- [7. Native standalone runner](#7-native-standalone-runner)
- [8. WebAssembly](#8-webassembly)
- [9. Where to go next](#9-where-to-go-next)

---

## 1. A complete SDL2 + Cairo application

`hello_world.c` in the repository is this program. Save it as `app.c`, then:

```bash
cc -std=c99 app.c $(pkg-config --cflags --libs vellum-sdl2-cairo) -o app
./app
```

```c
#include "vellum.h"
#include "vellum_backends.h"

typedef struct {
    char  name[64];
    float volume;
    bool  dark;
    int   count;
} app_state;

static void on_frame(ui_ctx *ctx, void *user_data) {
    app_state *s = (app_state *)user_data;
    (void)ctx;

    UI_COL(.width = UI_FILL, .height = UI_FILL,
           .bg = ui_get_theme()->bg_canvas,
           .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
           .padding = UI_PAD_ALL(32)) {

        UI_CARD(.width = UI_PX(420), .padding = UI_PAD_ALL(24), .gap = 16,
                .shadow = ui_get_theme()->shadow_lg) {

            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN,
                   .align = UI_ALIGN_CENTER) {
                ui_h2("Hello, Vellum UI");
                if (ui_switch("dark", "Dark mode", &s->dark))
                    ui_set_theme_preset(s->dark ? UI_THEME_DARK : UI_THEME_LIGHT);
            }

            ui_input_ex("name", s->name, sizeof s->name,
                        .placeholder = "Your name...",
                        .icon = UI_ICON_USERS,
                        .clearable = true);

            ui_slider_ex("vol", &s->volume, 0.0f, 100.0f,
                         .label = "Master Volume", .fmt = "%.0f%%");

            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_END, .gap = 10) {
                if (ui_button_ex("Reset", .variant = UI_BTN_OUTLINE))
                    s->count = 0;

                if (ui_button_ex("Trigger Toast", .icon = UI_ICON_SPARKLES)) {
                    s->count++;
                    ui_toast(UI_VAR_SUCCESS, "Saved!",
                             ui_fmt("Clicked %d time(s).", s->count));
                }
            }
        }
    }
}

int main(void) {
    app_state state = { .name = "World", .volume = 72.0f };
    return vl_sdl2_run(&(vl_sdl2_app_desc){
        .title = "Hello Vellum",
        .width = 860,
        .height = 600,
        .theme = UI_THEME_LIGHT,
        .on_frame = on_frame,
        .user_data = &state,
    });
}
```

The runner owns the window, SDL event loop, DPI scaling, input translation,
clipboard, cursor, and rendering. You own the UI description and application
state.

---

## 2. The lifecycle

### Hosted allocation

```c
ui_config cfg = {0};
ui_ctx *ctx = ui_create(&cfg);
/* ... frames ... */
ui_destroy(ctx);
```

`ui_create` allocates with the C allocator. This is convenient for desktop and
server tools. It is unavailable when `VELLUM_FREESTANDING` is defined.

### Caller-owned memory

```c
ui_config cfg = {0};
size_t need = ui_memory_size(&cfg);
void *buffer = malloc(need);
ui_ctx *ctx = ui_create_in_memory(buffer, need, &cfg);
/* ... frames ... */
free(buffer);
```

This is the portable path. `ui_memory_size` includes the frame arena, node
storage, widget state table, image table, and alignment padding. If the buffer
is too small, `ui_create_in_memory` returns `NULL`. The buffer must stay alive
for the lifetime of the context.

Typical values:

| Setting | Default | Notes |
| --- | --- | --- |
| `frame_arena_size` | 2 MiB | Strings and temporary data allocated per frame |
| `max_nodes` | 4096 | Widgets and containers in one frame |
| `max_cmds` | 12288 | Internal command capacity |
| `max_widgets` | 2048 | Retained widget states; rounded up to a power of two |
| `max_images` | 256 | Registered image slots |

A 300-node dashboard typically uses 5 to 12 KiB of the frame arena. The default
settings leave generous headroom.

### Configuration

```c
ui_config cfg = {
    .frame_arena_size = 2 * 1024 * 1024,
    .max_nodes = 4096,
    .max_cmds = 12288,
    .max_widgets = 2048,
    .max_images = 256,
    .measure_text = my_measure_fn,   /* required for text layout */
    .user_data = my_renderer,
    .clipboard_set = my_clipboard_set,
    .clipboard_get = my_clipboard_get,
    .theme = UI_THEME_LIGHT,
    .accessibility = {
        .high_contrast = false,
        .reduced_motion = false,
        .text_scale = 1.0f,          /* clamped to 0.75 .. 2.0 */
    },
};
```

If you embed Vellum yourself, provide `measure_text`; otherwise text cannot be
sized or wrapped. Turnkey runners configure it for you.

### The global context

Most widget APIs take no context. They use the current global context:

```c
ui_set_context(ctx);       /* install */
ui_ctx *current = ui_get_context();
```

Turnkey runners set the context for you. If you host multiple contexts, set the
desired one at the start of each frame group. Widget calls outside a frame are
invalid.

---

## 3. What happens during a frame

A frame has three phases:

```text
input events  ->  ui_begin_frame()  ->  UI description  ->  ui_end_frame()  ->  renderer
```

1. **Input is latched.** Events may arrive at any time before
   `ui_begin_frame`. At `begin_frame`, Vellum latches mouse, keys, modifiers,
   scroll, touch, IME, drag, and drop state. Input delivered between
   `begin_frame` and `end_frame` applies to the next frame, except values read
   directly through `ui_mouse_pos`, `ui_key_pressed`, and friends.
2. **The UI is rebuilt.** Your code calls `ui_*` and `UI_*` builders. Vellum
   creates a node tree in the frame arena, measures it, lays it out, resolves
   interaction against the previous frame's rectangles, and appends draw
   commands.
3. **The frame is submitted.** `ui_end_frame` performs focus navigation, arrow
   key navigation, scroll physics, z-order composition, scrollbar geometry, and
   the inspector overlay, then returns a `ui_cmd_list` valid until the next
   `ui_begin_frame`.

Turnkey runners do steps 2 and 3 around your callback:

```c
/* inside vl_sdl2_run / vl_sdl_gl_run / standalone runners */
ui_begin_frame(ctx, width, height, dt);
on_frame(ctx, user_data);
ui_cmd_list cmds = ui_end_frame(ctx);
render(cmds);
```

If you write your own runner, do the same. Do not call `ui_begin_frame` or
`ui_end_frame` from inside a turnkey `on_frame` callback.

### Command list lifetime

```c
typedef struct ui_cmd_list {
    const ui_cmd *cmds;
    uint32_t      count;
} ui_cmd_list;
```

The pointers are valid until the next `ui_begin_frame`. Render immediately, or
copy the commands if you need to defer rendering.

### Frame delta

`dt` is seconds since the previous frame. It drives:

- transitions (`ui_animate`)
- springs (`ui_spring`)
- smooth hover/press/focus progress
- kinetic scrolling and smooth scroll
- toast timers
- tooltip hover delay
- cursor blink
- chart hover animation

Clamp `dt` to a sane maximum (for example 0.1 s) after a debugger pause or
window drag. Turnkey runners do this for you.

---

## 4. Application state

Vellum retains **widget** state (scroll position, focus, text selection, popover
open state, animation progress), not application state. Keep application data in
your own struct and pass it through `user_data`:

```c
typedef struct {
    char name[64];
    bool notifications;
    float volume;
} settings;

static void frame(ui_ctx *ctx, void *ud) {
    settings *s = ud;
    ui_input_ex("name", s->name, sizeof s->name, .placeholder = "Name");
    ui_switch("notify", "Notifications", &s->notifications);
    ui_slider("volume", &s->volume, 0.0f, 1.0f);
}
```

For per-widget retained data that is not application state (for example a
persistent command-palette query or a custom canvas animation), use the same
stable widget ID and Vellum keeps it internally. See
[03-architecture.md](03-architecture.md).

### IDs

Every stateful widget needs a stable ID. Prefer string IDs:

```c
ui_input("email", buf, sizeof buf, "Email");
ui_checkbox("terms", "I accept", &accepted);
```

IDs are 64-bit FNV-1a hashes. In loops, push a scope or an index:

```c
for (int i = 0; i < count; i++) {
    ui_push_id_int(i);
    ui_checkbox("row", labels[i], &values[i]);
    ui_pop_id();
}
```

or use the scoped builders:

```c
UI_ID_SCOPE("settings") {
    ui_switch("notify", "Notifications", &s->notifications);
    ui_switch("sound", "Sound", &s->sound);
}

for (int i = 0; i < count; i++) {
    UI_ID_INDEX(i) {
        ui_checkbox("row", labels[i], &values[i]);
    }
}
```

`##suffix` is supported for visible labels:

```c
ui_button("Save##settings");  /* ID "Save##settings", label "Save" */
```

See [17-api-reference.md](17-api-reference.md) for `ui_hash_id`, `ui_push_id`,
and `ui_push_id_int`.

---

## 5. A custom renderer loop

If you do not use a turnkey runner, drive the frame yourself and implement a
renderer for `ui_cmd_list`:

```c
#include "vellum.h"

typedef struct {
    int width;
    int height;
} app;

static ui_vec2 measure(const char *text, size_t len, ui_font_family family,
                       float size, ui_font_weight weight, void *ud) {
    (void)text; (void)len; (void)family; (void)weight; (void)ud;
    return (ui_vec2){ size * 0.55f * (float)len, size * 1.25f };
}

int main(void) {
    ui_config cfg = {
        .measure_text = measure,
        .theme = UI_THEME_LIGHT,
    };
    ui_ctx *ctx = ui_create(&cfg);
    ui_set_context(ctx);

    for (int frame_index = 0; frame_index < 600; frame_index++) {
        float dt = 1.0f / 60.0f;
        bool quit = false;

        /* Feed input here: ui_input_mouse_move, ui_input_key, ... */

        ui_begin_frame(ctx, 1280.0f, 800.0f, dt);
        UI_COL(.width = UI_FILL, .height = UI_FILL, .padding = UI_PAD_ALL(24)) {
            ui_h1("Custom renderer");
            ui_text("Replace draw_commands() with your backend.");
            if (ui_button("Quit")) quit = true;
        }
        ui_cmd_list cmds = ui_end_frame(ctx);

        draw_commands(cmds); /* your renderer */
        if (quit) break;
    }

    ui_destroy(ctx);
    return 0;
}
```

`draw_commands` must handle the command types documented in
[12-backends.md](12-backends.md). The Cairo, GL, and PlutoVG backends are
reference implementations; `vellum_cairo.c` is the shortest complete one.

---

## 6. OpenGL runner

`vl_sdl_gl_run` creates an SDL2 window and a GL 3.3 Core (or GLES 3.0) context,
creates the renderer, and calls your callbacks:

```c
#include "vellum.h"
#include "vellum_gpu.h"

static void on_init(ui_ctx *ctx, vl_gl_renderer *gl, void *ud) {
    (void)ctx; (void)gl; (void)ud;
}

static void on_frame(ui_ctx *ctx, float dt, void *ud) {
    (void)ctx; (void)dt; (void)ud;
    UI_COL(.width = UI_FILL, .height = UI_FILL, .padding = UI_PAD_ALL(32)) {
        ui_h1("GPU accelerated");
        ui_text("Dual-Kawase backdrop blur and analytic SDFs are available here.");
    }
}

static void on_shutdown(ui_ctx *ctx, void *ud) {
    (void)ctx; (void)ud;
}

int main(void) {
    return vl_sdl_gl_run(&(vl_sdl_gl_config){
        .title = "Vellum GL",
        .width = 1280,
        .height = 820,
        .theme = UI_THEME_DARK,
        .vsync = true,
        .allow_hidpi = true,
        .on_init = on_init,
        .on_frame = on_frame,
        .on_shutdown = on_shutdown,
    });
}
```

Unlike `vl_sdl2_run`, the GL runner's `on_frame` signature includes `dt`. The
runner still calls `ui_begin_frame`/`ui_end_frame` around it.

For a headless GL render (CI, thumbnails), create an EGL context:

```c
vl_egl_ctx *egl = vl_egl_create_headless(1920, 1080);
if (egl && vl_egl_make_current(egl)) {
    vl_gl_renderer *gl = vl_gl_create(vl_egl_get_proc_loader());
    /* build a frame, then: */
    vl_gl_export_png(gl, cmds, 1280, 800, 2.0f, "frame.png");
    vl_gl_destroy(gl);
}
vl_egl_destroy(egl);
```

See [12-backends.md](12-backends.md).

---

## 7. Native standalone runner

The standalone API uses PlutoVG and a native window (Wayland, X11, Win32, or
Cocoa), with no SDL or Cairo:

```c
#include "vellum.h"
#include "vellum_standalone.h"

static void on_frame(ui_ctx *ctx, void *ud) {
    (void)ctx; (void)ud;
    UI_COL(.width = UI_FILL, .height = UI_FILL, .padding = UI_PAD_ALL(32)) {
        ui_h1("Standalone");
        ui_button("Native window");
    }
}

int main(void) {
    return vl_linux_auto_run(&(vl_standalone_app_desc){
        .title = "Standalone",
        .width = 1000,
        .height = 700,
        .theme = UI_THEME_LIGHT,
        .on_frame = on_frame,
        .continuous_anim = true,
    });
}
```

On Linux, `vl_linux_auto_run` selects Wayland when `DISPLAY` is unset or
`VL_BACKEND=wayland`, otherwise X11. `--screenshot` and `exit_png` force the X11
path so the capture is deterministic. Windows uses `vl_win32_standalone_run`;
macOS uses the Cocoa platform runner.

Full details: [13-platform.md](13-platform.md).

---

## 8. WebAssembly

A WASM application defines two symbols instead of `main`:

```c
#include "vellum.h"

void vl_wasm_app_init(ui_ctx *ctx) {
    (void)ctx;
}

void vl_wasm_app_frame(ui_ctx *ctx) {
    (void)ctx;
    UI_COL(.width = UI_FILL, .height = UI_FILL, .padding = UI_PAD_ALL(24)) {
        ui_h1("Hello from WASM");
        ui_button("Click me");
    }
}
```

The C host exports `vl_wasm_init`, `vl_wasm_frame`, and input hooks. The browser
side mounts it with Canvas2D or WebGPU:

```js
import { mountVellum } from "./vellum_canvas.js";
mountVellum(canvas, "./app.wasm", { theme: 0 });
```

```js
import { mountVellumWebGPU } from "./vellum_webgpu.js";
mountVellumWebGPU(canvas, "./app.wasm", { theme: 0 });
```

`make wasm` builds `web/showcase.wasm` and `web/pulselab.wasm`. Serve `web/` with
`python3 web/server.py 8080`. See [12-backends.md](12-backends.md).

---

## 9. Where to go next

- Learn layout: [04-layout.md](04-layout.md)
- Learn theming: [05-styling.md](05-styling.md)
- Learn widgets: [08-widgets.md](08-widgets.md)
- Learn input and focus: [10-input-interaction.md](10-input-interaction.md)
- Pick a backend: [12-backends.md](12-backends.md)
- Look up a function: [17-api-reference.md](17-api-reference.md)
