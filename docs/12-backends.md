# Backends and the Command Stream

Vellum's core is renderer-agnostic. `ui_end_frame` returns a `ui_cmd_list`, and a
backend turns it into pixels, SVG, PNG, or a GPU submission. This chapter covers
the shipped backends and the contract for writing your own.

- [1. The command list](#1-the-command-list)
- [2. Cairo + Pango](#2-cairo--pango)
- [3. OpenGL 3.3 / GLES 3.0](#3-opengl-33--gles-30)
- [4. PlutoVG](#4-plutovg)
- [5. WebAssembly Canvas2D and WebGPU](#5-webassembly-canvas2d-and-webgpu)
- [6. Native platform backends](#6-native-platform-backends)
- [7. Headless rendering and snapshots](#7-headless-rendering-and-snapshots)
- [8. Writing a custom backend](#8-writing-a-custom-backend)
- [9. Backend capability matrix](#9-backend-capability-matrix)

---

## 1. The command list

```c
typedef struct ui_cmd_list {
    const ui_cmd *cmds;
    uint32_t      count;
} ui_cmd_list;
```

The array is owned by the context and valid until the next `ui_begin_frame`.
Commands are emitted in paint order. The backend iterates once and must maintain
its own clip and transform stacks.

Command types (`ui_cmd_type`):

| Type | Payload purpose |
| --- | --- |
| `UI_CMD_CLIP_PUSH` | rectangle clip with rounded corners |
| `UI_CMD_CLIP_POP` | pop the clip stack |
| `UI_CMD_SHADOW` | ambient/key shadow |
| `UI_CMD_INSET_SHADOW` | inner cavity shadow |
| `UI_CMD_BACKDROP_BLUR` | blur, saturate, refraction, tint |
| `UI_CMD_BLEND_MODE` | set compositing mode |
| `UI_CMD_RECT` | filled rectangle or rounded rectangle |
| `UI_CMD_BORDER` | border, possibly per-side or dashed |
| `UI_CMD_TEXT` | shaped text run |
| `UI_CMD_LINE` | line segment |
| `UI_CMD_ARC` | arc |
| `UI_CMD_PATH` | vector path |
| `UI_CMD_IMAGE` | texture, UV, or nine-slice |
| `UI_CMD_CUSTOM` | backend-specific custom draw |
| `UI_CMD_TRANSFORM_PUSH` | scale/rotate around a pivot |
| `UI_CMD_TRANSFORM_POP` | pop the transform |
| `UI_CMD_CLIP_PATH` | arbitrary path clip |

`ui_cmd` is a tagged union. The exact fields are in `include/vellum.h`; the
Cairo and PlutoVG renderers are complete, readable consumers.

### Text

A text command carries:

- UTF-8 string and byte length
- resolved screen rectangle
- family, weight, size
- color
- alignment and clipping information
- letter spacing

The backend shapes or measures the text and draws it. The layout engine used the
same `measure_text` callback, so the rectangle must match the backend's metrics.

### Images

`ui_image_register` returns a generation-tagged `ui_image_id`. Backends cache GPU
or surface textures by ID and generation. If an image is updated or unregistered,
the generation changes, and the backend must invalidate its cache entry.
`vl_gl_invalidate_image` does this explicitly for GL.

### Custom draws

`UI_CMD_CUSTOM` carries a function pointer and user data:

```c
typedef void (*ui_custom_draw_fn)(ui_rect rect, void *user_data);
```

Use it for backend-specific drawing that is not expressible in the command set.
The core never calls it; your backend does. If your backend cannot support it,
skip it or provide a fallback.

---

## 2. Cairo + Pango

Files: `backends/vellum_cairo.c`, `backends/vellum_sdl2_cairo.c`
Header: `include/vellum_backends.h`
pkg-config: `vellum-sdl2-cairo`

### Renderer

```c
vl_cairo_renderer *r = vl_cairo_create("Inter", "JetBrains Mono");

vl_cairo_render(r, cairo_ctx, cmds);   /* any cairo_t */
vl_cairo_destroy(r);
```

- `vl_cairo_create(sans_font, mono_font)` accepts family names. Pass `NULL` for
  the defaults `"Inter, DejaVu Sans, sans-serif"` and
  `"JetBrains Mono, DejaVu Sans Mono, monospace"`.
- `vl_cairo_render(r, cairo_ctx, cmds)` renders onto an existing Cairo context.
  The `void *` avoids forcing `<cairo.h>` into your headers.
- `vl_cairo_measure_text(text, len, family, size, weight, r)` is the matching
  measure callback. Set `cfg.measure_text = vl_cairo_measure_text` and
  `cfg.user_data = r`.
- `vl_cairo_export_png(r, cmds, logical_w, logical_h, dpi_scale, path)` creates a
  HiDPI PNG.
- `vl_cairo_export_svg(r, cmds, logical_w, logical_h, path)` creates an SVG.

Text is drawn with a vertical adjustment of half the difference between the font
size and the Pango layout height. Borders with non-uniform widths are drawn as
rectangles. Shadows are layered rounded rectangles. There is no scene texture, so
`UI_CMD_BACKDROP_BLUR` is approximated with the tint only.

### Turnkey SDL2 application

```c
int vl_sdl2_run(const vl_sdl2_app_desc *desc);
```

`vl_sdl2_run`:

- creates an SDL2 window and an ARGB32 streaming texture
- creates the Cairo renderer and sets the measure callback
- handles HiDPI drawable scaling
- maps SDL system cursors
- wires clipboard, mouse, wheel (`dx*42`, `-dy*48`), touch, multigesture, file
  drop, keyboard, text, and IME events
- calls `on_frame` between `ui_begin_frame` and `ui_end_frame`
- presents the frame

Descriptor fields: `title`, `width` (1280), `height` (820), `min_width` (640),
`min_height` (480), `theme`, `sans_font`, `mono_font`, `on_frame`, `user_data`.

This is the shortest path to a desktop application.

---

## 3. OpenGL 3.3 / GLES 3.0

Files: `backends/vellum_gl.c`, `vellum_egl.c`, `vellum_sdl2_gl.c`
Header: `include/vellum_gpu.h`
pkg-config: `vellum-gl`

### Context and renderer

```c
vl_gl_renderer *gl = vl_gl_create(loader);   /* current GL context required */
vl_gl_render(gl, cmds, phys_w, phys_h, dpi_scale, 0);
vl_gl_destroy(gl);
```

`loader` is a `void *(*)(const char *)` compatible with `eglGetProcAddress`,
`glXGetProcAddress`, `SDL_GL_GetProcAddress`, `glfwGetProcAddress`, and custom
WGL/CGL wrappers. Vellum loads every GL symbol through it.

Renderer features:

- batched analytic SDF shader for per-corner rounded rects, circles, arcs,
  borders, gradients, dashed strokes, image masks, and nine-slice sampling
- closed-form Gaussian ambient shadows and inset shadows
- multi-pass Dual-Kawase mipmap blur for backdrop filters and full-scene blur
- all seven W3C blend modes
- adaptive De Casteljau Bezier tessellation and stencil-then-cover concave paths
- dynamic skyline glyph atlas for the embedded fonts
- RGBA8 texture cache with mipmaps, repeat/clamp, nearest/linear
- GL 3.3 Core with GLES 3.0 fallback

### API

| Function | Purpose |
| --- | --- |
| `vl_gl_create(loader)` | create the renderer |
| `vl_gl_destroy(r)` | release GL objects |
| `vl_gl_measure_text(...)` | exact glyph-atlas metrics |
| `vl_gl_render(r, cmds, w, h, dpi, fbo)` | render to `fbo` (0 = backbuffer) |
| `vl_gl_render_ex(..., blur_px)` | render and blur the whole scene |
| `vl_gl_read_rgba(r, out, w, h)` | read top-down straight RGBA8 |
| `vl_gl_export_png(...)` | render and save PNG |
| `vl_gl_invalidate_image(r, id)` | evict a texture |
| `vl_gl_get_stats(r)` | draw calls, vertices, blur passes, textures, glyphs, driver |

```c
vl_gl_stats s = vl_gl_get_stats(gl);
printf("%s | %s: %u draws, %u verts, %u blur passes, %u textures, %u glyphs\n",
       s.gl_version, s.gl_renderer, s.draw_calls, s.vertices,
       s.blur_passes, s.active_textures, s.cached_glyphs);
```

On the reference NVIDIA RTX 3060 / driver 620, a representative frame reported
107 draws, 42,780 vertices, 5 blur passes, 3 textures, and 489 glyphs.

### Headless EGL

```c
vl_egl_ctx *egl = vl_egl_create_headless(1920, 1080);
if (egl && vl_egl_make_current(egl)) {
    vl_gl_renderer *gl = vl_gl_create(vl_egl_get_proc_loader());
    /* build and render frames */
    vl_gl_export_png(gl, cmds, 1280, 800, 2.0f, "frame.png");
    vl_gl_destroy(gl);
}
vl_egl_destroy(egl);
```

`vl_egl_create_headless` tries surfaceless Mesa first and falls back to a
pbuffer. It negotiates GL 3.3 Core, then GLES 3.0. This is used by
`tests/test_phase1_backends.c` and `make test`.

### Turnkey SDL2 GL application

```c
typedef struct vl_sdl_gl_config {
    const char *title;
    int width, height, min_width, min_height;
    ui_theme_preset theme;
    bool vsync;
    bool allow_hidpi;
    void (*on_init)(ui_ctx *, vl_gl_renderer *, void *);
    void (*on_frame)(ui_ctx *, float dt, void *);
    void (*on_shutdown)(ui_ctx *, void *);
    void *user_data;
} vl_sdl_gl_config;

int vl_sdl_gl_run(const vl_sdl_gl_config *cfg);
```

The runner creates the SDL GL context, calls `on_init` after renderer creation,
`on_frame` between begin/end, and `on_shutdown` before teardown.

### Limitations

- Requires a current GL 3.3 Core or GLES 3.0 context.
- The first frame compiles shaders and builds the glyph atlas; expect a one-time
  cost.
- `target_fbo` must be a framebuffer with the expected dimensions.
- Backdrop blur needs the scene FBO; it works when rendering through the runner
  or when you render the full frame in one call.

---

## 4. PlutoVG

Files: `backends/vellum_plutovg.c`, `vellum_standalone.c`
Header: `include/vellum_standalone.h`
pkg-config: `vellum-platform` or link `libplutovg.a` and the text stack

### Renderer

```c
vl_pvg_renderer *pvg = vl_pvg_create();

vl_pvg_render_buffer(pvg, cmds, argb32, phys_w, phys_h, stride, dpi_scale);
vl_pvg_export_png(pvg, cmds, logical_w, logical_h, dpi_scale, "frame.png");
vl_pvg_destroy(pvg);
```

- `vl_pvg_measure_text(...)` is the matching measure callback.
- `vl_pvg_render_buffer` writes ARGB32 (little-endian BGRA) into the caller's
  buffer. `stride` is in bytes and may include padding.
- `vl_pvg_export_png` creates a HiDPI PNG.
- `vl_pvg_render_app_icon(out_argb, size)` generates the application icon used by
  the standalone windows.

PlutoVG is a pure C99 software rasterizer. It has no GPU dependency and no
external shared libraries. It uses the vendored HarfBuzz/FriBidi bridge for
shaping and the embedded fonts, so text is consistent across machines.

### Native standalone applications

```c
typedef struct vl_standalone_app_desc {
    const char *title;
    const char *wm_class_name;
    const char *wm_class_title;
    int width, height;
    int min_width, min_height;
    float scale;
    ui_color bg_color;
    ui_theme_preset theme;
    bool continuous_anim;
    void (*icon_fn)(uint32_t *argb, int size);
    void (*on_frame)(ui_ctx *, void *);
    void *user_data;
    int max_frames;
    const char *exit_png;
} vl_standalone_app_desc;
```

Entry points:

| Function | Platform |
| --- | --- |
| `vl_x11_standalone_run(desc)` | X11 |
| `vl_linux_auto_run(desc)` | Wayland or X11 |
| `vl_win32_standalone_run(desc)` | Win32/WGL |
| Cocoa runner | macOS, in `vellum_macos.m` |

`vl_linux_auto_run` chooses Wayland when `DISPLAY` is unset or
`VL_BACKEND=wayland`; otherwise X11. `--screenshot` and `exit_png` force the X11
path so captures are deterministic. `max_frames` stops after N frames, which is
useful for tests.

The standalone binaries are statically linked with `musl-gcc` in the Makefile, so
they run without system HarfBuzz, FriBidi, or a C++ runtime.

### Limitations

- No real backdrop blur (no scene texture).
- Software rasterization is slower at large resolutions than GL.
- The text stack is the vendored one, not the system font stack.

---

## 5. WebAssembly Canvas2D and WebGPU

File: `backends/vellum_wasm.c`, `backends/vellum_canvas.js`,
`backends/vellum_webgpu.js`

### C host

The WASM target is compiled with:

```text
--target=wasm32 -nostdlib -ffreestanding -fno-builtin
-DVELLUM_FREESTANDING
-Wl,--no-entry,--export-memory,--initial-memory=16777216,--max-memory=33554432,--allow-undefined
```

It uses a 12 MiB static pool, a 1.5 MiB frame arena, 4096 nodes, 12288 commands,
and 2048 widget states. The application defines:

```c
#include "vellum.h"

void vl_wasm_app_init(ui_ctx *ctx);
void vl_wasm_app_frame(ui_ctx *ctx);
```

The host imports:

- `js_measure_text`
- `js_set_clipboard`

Exports:

| Export | Purpose |
| --- | --- |
| `vl_wasm_init(theme)` | create the context |
| `vl_wasm_accessibility(hc, rm, scale)` | apply preferences |
| `vl_wasm_frame(w, h, dt)` | build a frame, returns float-stream length |
| `vl_wasm_stream_ptr()` | command stream pointer |
| `vl_wasm_cursor()` | cursor request |
| `vl_wasm_wants_keyboard()` | IME visibility |
| `vl_wasm_scratch_ptr()`, `vl_wasm_scratch_cap()` | JS text measurement scratch |
| `vl_wasm_mouse_move/button/scroll/key/text/paste` | input |
| `vl_wasm_touch/pinch/drag_hover/drop_file` | touch and files |

The command stream is serialized as floats with a cap of 262,144 floats.

### Canvas2D host

```js
import { mountVellum } from "./vellum_canvas.js";

mountVellum(canvas, "./app.wasm", {
  theme: 0,                 /* ui_theme_preset */
  presentFrame: null,       /* optional custom presenter */
});
```

`mountVellum`:

- fetches and instantiates the WASM module
- sets up the scratch buffer for text measurement
- maps pointer, wheel, keyboard, touch, pinch, and drag/drop events
- applies devicePixelRatio and canvas resizing
- decodes command opcodes 1..15 with Canvas2D
- draws its own font stacks and a refraction blur helper where possible

The Canvas2D path is the reference browser renderer. It is immediate-mode and
does not require WebGPU.

### WebGPU host

```js
import { mountVellumWebGPU } from "./vellum_webgpu.js";

mountVellumWebGPU(canvas, "./app.wasm", {
  theme: 0,
  onGPUReady: (info) => console.log(info),
});
```

`vellum_webgpu.js`:

- exports `createVellumWebGPUPipelines(device, format)`
- exports `mountVellumWebGPU(canvas, wasmUrl, options)`
- renders the Canvas2D surface into a GPU texture and blits it
- falls back to Canvas2D when WebGPU is unavailable

WGSL analytic UI and blur pipelines are included as the foundation for a future
direct command executor. Today the WebGPU path is a presenter/blit, not a
full command renderer.

### Serving

`web/index.html` boots the WebGPU host with `./showcase.wasm`. Serve the folder:

```bash
python3 web/server.py 8080
```

`web/server.py` is a threaded static server with `.wasm` MIME and CORS headers.
Open `http://localhost:8080`.

`make wasm` produces `web/showcase.wasm` and `web/pulselab.wasm`.

### Limitations

- No threads, no libc, no dynamic allocation outside the static pool.
- Canvas2D text measurement must go through the imported `js_measure_text`.
- WebGPU does not yet execute the command stream directly.
- File drops and touch work only in browsers that expose the corresponding
  pointer events.

---

## 6. Native platform backends

These are covered in [13-platform.md](13-platform.md). In short:

- `vellum_wayland.c` — raw Wayland, multi-window, touch, file drop, tray.
- `vellum_x11_standalone.c` — X11 window, CPU renderer.
- `vellum_win32.c` — Win32/WGL, UI Automation, dialogs, tray.
- `vellum_macos.m` — Cocoa, `NSAccessibilityElement` tree.

All of them own an event loop and call `ui_begin_frame`/`ui_end_frame`
internally. They are platform runners, not renderers; the renderer is PlutoVG or
GL.

---

## 7. Headless rendering and snapshots

Cairo:

```c
cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
                                                      1280, 800);
cairo_t *cr = cairo_create(surface);
vl_cairo_render(renderer, cr, cmds);
cairo_surface_write_to_png(surface, "frame.png");
```

PlutoVG:

```c
vl_pvg_renderer *pvg = vl_pvg_create();
vl_pvg_export_png(pvg, cmds, 1280, 800, 2.0f, "frame.png");
```

GL/EGL:

```c
vl_egl_ctx *egl = vl_egl_create_headless(1920, 1080);
vl_egl_make_current(egl);
vl_gl_renderer *gl = vl_gl_create(vl_egl_get_proc_loader());
vl_gl_export_png(gl, cmds, 1280, 800, 2.0f, "frame.png");
```

`make snapshots` writes the gallery, including GPU effect comparisons. See
[16-testing.md](16-testing.md).

---

## 8. Writing a custom backend

A minimal backend needs about 250 lines:

1. **Measure text.** Implement `ui_measure_text_fn` and set it in `ui_config`.
   It must return the same metrics your renderer uses.
2. **Create a renderer state.** Font cache, image cache, clip stack, transform
   stack.
3. **Iterate commands.** Switch on `cmd->type` and draw.
4. **Maintain state.** Clip and transform pushes/pops must be balanced and apply
   to subsequent commands.
5. **Handle images.** Look up `ui_image_id` in the context registry with
   `ui_image_info`; upload or decode lazily; key the cache by ID and generation.
6. **Handle text.** Shape UTF-8, apply family/weight/size/letter spacing, draw at
   the command rectangle. Clip and transform as needed.
7. **Handle shadows and blur.** Approximate if the platform has no scene texture,
   but document the limitation.
8. **Skip custom draws** you cannot implement, or provide a hook.

Skeleton:

```c
static ui_vec2 measure(const char *text, size_t len, ui_font_family family,
                       float size, ui_font_weight weight, void *ud) {
    MyRenderer *r = ud;
    return my_renderer_measure(r, text, len, family, size, weight);
}

static void draw(MyRenderer *r, ui_cmd_list cmds) {
    for (uint32_t i = 0; i < cmds.count; i++) {
        const ui_cmd *c = &cmds.cmds[i];
        switch (c->type) {
        case UI_CMD_CLIP_PUSH:      my_clip_push(r, c->rect, c->radius); break;
        case UI_CMD_CLIP_POP:       my_clip_pop(r); break;
        case UI_CMD_RECT:           my_rect(r, c->rect, c->radius, c->color); break;
        case UI_CMD_TEXT:           my_text(r, c); break;
        case UI_CMD_IMAGE:          my_image(r, c); break;
        /* ... every type you can receive ... */
        default: break;
        }
    }
}
```

Set up the context:

```c
ui_config cfg = {
    .measure_text = measure,
    .user_data = r,
};
ui_ctx *ctx = ui_create(&cfg);
```

Test with the same pages as the reference backends: text, gradients, shadows,
dashed borders, clip, transform, images, and blend modes. If your measurements
disagree even slightly, wrapped text will clip.

### Clip and transform rules

- `UI_CMD_CLIP_PUSH` intersects the current clip.
- `UI_CMD_CLIP_POP` restores the previous clip.
- `UI_CMD_CLIP_PATH` intersects with an arbitrary path; pop restores.
- `UI_CMD_TRANSFORM_PUSH` applies scale/rotation around a pivot to subsequent
  drawing; pop restores.
- Text, images, shadows, and paths all honor the current clip and transform.
- Nested clips and transforms compose in stack order.

### Image registry

```c
ui_image_info_t info;
if (ui_image_info(ctx, id, &info)) {
    /* info.pixels, info.width, info.height, info.flags, info.generation */
}
```

`generation` changes when the image is updated. Use it to invalidate cached
textures. `ui_image_unregister` removes the slot; a backend may keep a stale
texture until it notices the generation or an invalidate call.

---

## 9. Backend capability matrix

| Capability | Cairo | GL | PlutoVG | Canvas2D | WebGPU host |
| --- | --- | --- | --- | --- | --- |
| Rounded rects | yes | yes | yes | yes | via Canvas2D |
| Gradients | yes | yes | yes | yes | via Canvas2D |
| Per-corner radii | yes | yes | yes | yes | via Canvas2D |
| Dashed borders | yes | yes | yes | yes | via Canvas2D |
| Ambient shadows | yes | analytic | yes | yes | via Canvas2D |
| Inset shadows | approximate | analytic | approximate | approximate | via Canvas2D |
| Real backdrop blur | no (tint) | Dual-Kawase | no | helper | via Canvas2D |
| Blend modes | source-over fallback | all 7 | approximate | Canvas2D | via Canvas2D |
| Vector paths | yes | tessellated | yes | yes | via Canvas2D |
| Images / UV / 9-slice | yes | yes | yes | yes | via Canvas2D |
| Shaped text | Pango | HarfBuzz | HarfBuzz | JS measure | via Canvas2D |
| Headless export | PNG/SVG | PNG/EGL | buffer/PNG | no | no |
| HiDPI | yes | yes | yes | yes | yes |
| Zero system deps | no (Cairo/Pango) | GL only | yes | browser | browser |

Next: [13-platform.md](13-platform.md).
