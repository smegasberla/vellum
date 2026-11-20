/*
 * vellum_backends.h — Ready-to-use Platform & Rendering Backends for Vellum UI
 *
 * Included backends:
 *   1. Cairo + Pango 2D Vector Renderer (Linux/macOS/Windows; screen, PNG, SVG, PDF)
 *   2. SDL2 + Cairo Native Desktop Window Runner (window, HiDPI, input, cursors, clipboard)
 *   3. WebAssembly + HTML5 Canvas2D Bridge (60fps zero-libc browser target)
 *
 * Writing your own backend (Raylib, Skia, NanoVG, Metal, Direct2D, SDL3_GPU):
 *   Simply provide a `ui_measure_text_fn` and iterate `ui_cmd_list` (~250 LOC).
 */

#ifndef VELLUM_BACKENDS_H
#define VELLUM_BACKENDS_H

#include "vellum.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 1. CAIRO + PANGO VECTOR BACKEND
 * ========================================================================= */

typedef struct vl_cairo_renderer vl_cairo_renderer;

vl_cairo_renderer *vl_cairo_create(const char *sans_font, const char *mono_font);
void               vl_cairo_destroy(vl_cairo_renderer *r);

/* Plug directly into ui_config.measure_text (with user_data = renderer) */
ui_vec2 vl_cairo_measure_text(
    const char    *text,
    size_t         len,
    ui_font_family family,
    float          font_size,
    ui_font_weight weight,
    void          *user_data
);

/* Render a Vellum command list onto any cairo_t context (pass void* to avoid forcing <cairo.h>) */
void vl_cairo_render(vl_cairo_renderer *r, void *cairo_ctx, ui_cmd_list cmds);

/* Convenience exporters for headless snapshots, visual tests & vector asset output */
bool vl_cairo_export_png(vl_cairo_renderer *r, ui_cmd_list cmds,
                         int logical_w, int logical_h, float dpi_scale, const char *filepath);
bool vl_cairo_export_svg(vl_cairo_renderer *r, ui_cmd_list cmds,
                         float logical_w, float logical_h, const char *filepath);

/* ============================================================================
 * 2. SDL2 + CAIRO NATIVE DESKTOP APPLICATION RUNNER
 * ========================================================================= */

typedef void (*vl_app_frame_fn)(ui_ctx *ctx, void *user_data);

typedef struct vl_sdl2_app_desc {
    const char     *title;
    int             width;          /* Default: 1280 */
    int             height;         /* Default: 820 */
    int             min_width;      /* Default: 640 */
    int             min_height;     /* Default: 480 */
    ui_theme_preset theme;
    const char     *sans_font;      /* Default: "Inter" */
    const char     *mono_font;      /* Default: "JetBrains Mono" */
    vl_app_frame_fn on_frame;       /* Called every frame between ui_begin_frame & ui_end_frame */
    void           *user_data;
} vl_sdl2_app_desc;

/* Opens a native HiDPI desktop window and runs the app until closed. Returns 0 on success. */
int vl_sdl2_run(const vl_sdl2_app_desc *desc);

#ifdef __cplusplus
}
#endif

#endif /* VELLUM_BACKENDS_H */
