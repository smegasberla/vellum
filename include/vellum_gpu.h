/*
 * vellum_gpu.h — Hardware-Accelerated GPU Backend (OpenGL 3.3 Core / GLES 3.0 + EGL + SDL2-GL)
 *
 * Features:
 *  - Zero-header-dependency dynamic GL 3.3 Core / GLES 3.0 loader (GLX, EGL, WGL, CGL, SDL2)
 *  - Batched analytic SDF uber-shader (per-corner rounded rects, circles/arcs, borders,
 *    closed-form erf() Gaussian drop & inset shadows, SVG dashed strokes, multi-stop gradients)
 *  - Multi-pass Dual-Kawase FBO mipmap pyramid blur (sub-0.2ms 4K full-screen & backdrop-filter)
 *  - All 7 W3C blend modes (Normal, Add, Screen, Multiply, Overlay, Lighten, Darken)
 *  - Adaptive De Casteljau Bezier tessellator + stencil-then-cover concave vector paths
 *  - Dynamic HiDPI skyline GPU glyph atlas (embedded Inter & JetBrains Mono, zero system fonts)
 *  - Hardware RGBA8 texture cache with mipmaps, repeat/clamp, nearest/linear, UV atlas & 9-slice
 */

#ifndef VELLUM_GPU_H
#define VELLUM_GPU_H

#include "vellum.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Generic GL symbol loader signature (compatible with eglGetProcAddress, glXGetProcAddress,
 * SDL_GL_GetProcAddress, glfwGetProcAddress, and custom WGL/CGL wrappers). */
typedef void *(*vl_gl_load_fn)(const char *name);

typedef struct vl_gl_renderer vl_gl_renderer;

typedef struct vl_gl_stats {
    uint32_t draw_calls;
    uint32_t vertices;
    uint32_t triangles;
    uint32_t blur_passes;
    uint32_t active_textures;
    uint32_t cached_glyphs;
    float    glyph_atlas_occupancy; /* 0.0 .. 1.0 */
    bool     is_gles;
    char     gl_version[64];
    char     gl_renderer[96];
} vl_gl_stats;

/* Lifecycle (requires a current OpenGL 3.3+ Core or OpenGL ES 3.0+ context) */
vl_gl_renderer *vl_gl_create(vl_gl_load_fn load_proc);
void            vl_gl_destroy(vl_gl_renderer *r);

/* Exact font metrics matching the GPU glyph atlas (pass as ui_config.measure_text) */
ui_vec2         vl_gl_measure_text(const char *utf8, size_t len, ui_font_family family,
                                   float size_px, ui_font_weight weight, void *user_data);

/* Render a Vellum command list into target_fbo (0 = default window backbuffer).
 * Uses internal offscreen scene FBO + Dual-Kawase mipmap chain for backdrop-filter blur. */
void            vl_gl_render(vl_gl_renderer *r, ui_cmd_list cmds,
                             int phys_w, int phys_h, float dpi_scale, uint32_t target_fbo);

/* Optional: blur the entire rendered scene FBO with the GPU Dual-Kawase mipmap pyramid */
void            vl_gl_render_ex(vl_gl_renderer *r, ui_cmd_list cmds,
                                int phys_w, int phys_h, float dpi_scale,
                                uint32_t target_fbo, float fullscreen_blur_px);

/* Read back last rendered frame as top-down straight RGBA8 or export directly to PNG */
bool            vl_gl_read_rgba(vl_gl_renderer *r, uint8_t *out_rgba, int phys_w, int phys_h);
bool            vl_gl_export_png(vl_gl_renderer *r, ui_cmd_list cmds,
                                 float logical_w, float logical_h, float dpi_scale,
                                 const char *filepath);

/* Evict GPU texture for a destroyed/updated ui_image_id (also auto-detected via generation) */
void            vl_gl_invalidate_image(vl_gl_renderer *r, ui_image_id id);

/* Query last-frame GPU telemetry & driver info */
vl_gl_stats     vl_gl_get_stats(const vl_gl_renderer *r);

/* ============================================================================
 * HEADLESS / SURFACED EGL CONTEXT HELPER (Linux GPU / DRM / Wayland / CI)
 * ========================================================================= */

typedef struct vl_egl_ctx vl_egl_ctx;

vl_egl_ctx     *vl_egl_create_headless(int max_w, int max_h);
void            vl_egl_destroy(vl_egl_ctx *egl);
bool            vl_egl_make_current(vl_egl_ctx *egl);
vl_gl_load_fn   vl_egl_get_proc_loader(void);

/* ============================================================================
 * TURNKEY SDL2 + OPENGL 3.3 HARDWARE-ACCELERATED WINDOW RUNNER
 * ========================================================================= */

typedef struct vl_sdl_gl_config {
    const char     *title;
    int             width;
    int             height;
    int             min_width;
    int             min_height;
    ui_theme_preset theme;
    bool            vsync;
    bool            allow_hidpi;
    void          (*on_init)(ui_ctx *ctx, vl_gl_renderer *gl, void *user_data);
    void          (*on_frame)(ui_ctx *ctx, float dt, void *user_data);
    void          (*on_shutdown)(ui_ctx *ctx, void *user_data);
    void           *user_data;
} vl_sdl_gl_config;

int vl_sdl_gl_run(const vl_sdl_gl_config *cfg);

#ifdef __cplusplus
}
#endif

#endif /* VELLUM_GPU_H */
