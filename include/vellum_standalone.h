/*
 * vellum_standalone.h — Zero-Dependency Portable Backend (PlutoVG + Embedded Fonts + Native X11)
 *
 * Powers completely self-contained, statically linked single-file executables
 * that require ZERO installed libraries, ZERO runtime DLLs/.so files, and ZERO
 * system fonts.
 */

#ifndef VELLUM_STANDALONE_H
#define VELLUM_STANDALONE_H

#include "vellum.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 1. PLUTOVG + EMBEDDED INTER / JETBRAINS MONO VECTOR RENDERER (Pure ISO C99)
 * ========================================================================= */

typedef struct vl_pvg_renderer vl_pvg_renderer;

vl_pvg_renderer *vl_pvg_create(void);
void             vl_pvg_destroy(vl_pvg_renderer *r);

/* Text measurement callback — assign directly to ui_config.measure_text */
ui_vec2 vl_pvg_measure_text(const char *utf8, size_t len, ui_font_family family,
                            float size_px, ui_font_weight weight, void *user_data);

/* Render a Vellum command stream into an ARGB32 (little-endian BGRA) pixel buffer */
void vl_pvg_render_buffer(vl_pvg_renderer *r, ui_cmd_list cmds,
                          uint8_t *argb32_pixels, int phys_w, int phys_h, int stride,
                          float dpi_scale);

/* Headless HiDPI PNG export (for testing / --screenshot flag) */
bool vl_pvg_export_png(vl_pvg_renderer *r, ui_cmd_list cmds,
                       float logical_w, float logical_h, float dpi_scale,
                       const char *filepath);

/* Render a crisp 48x48 ARGB32 Vellum window icon for desktop docks/taskbars */
void vl_pvg_render_app_icon(uint32_t *out_argb, int size);

/* ============================================================================
 * 2. ZERO-DEPENDENCY LINUX X11 / XWAYLAND WINDOW RUNNER
 * ========================================================================= */

typedef void (*vl_standalone_frame_fn)(ui_ctx *ctx, void *user_data);
typedef void (*vl_standalone_icon_fn)(uint32_t *out_argb, int size);

typedef struct vl_standalone_app_desc {
    const char            *title;
    const char            *wm_class_name;  /* Optional X11 instance name (default "vellum-studio") */
    const char            *wm_class_title; /* Optional X11 class title   (default "Vellum Studio") */
    int                    width;          /* Initial logical width  (default 1320) */
    int                    height;         /* Initial logical height (default 840)  */
    int                    min_width;      /* Default 680 */
    int                    min_height;     /* Default 480 */
    float                  scale;          /* 0 = auto-detect from OS DPI, else fixed (e.g. 1.25) */
    ui_color               bg_color;       /* Optional initial window clear color (avoids flash) */
    ui_theme_preset        theme;
    bool                   continuous_anim;/* true = continuous smooth 60 FPS for motion apps */
    vl_standalone_icon_fn  icon_fn;        /* Optional custom 48x48 dock/taskbar icon renderer */
    vl_standalone_frame_fn on_frame;
    void                  *user_data;
    int                    max_frames;     /* 0 = run until closed; >0 = auto-exit after N frames */
    const char            *exit_png;       /* Optional: save live window framebuffer PNG on exit  */
} vl_standalone_app_desc;

int vl_x11_standalone_run(const vl_standalone_app_desc *desc);

/* Auto-selects zero-dep native Wayland on Wayland sessions, or raw X11 on X11 sessions */
int vl_linux_auto_run(const vl_standalone_app_desc *desc);

/* Zero-dependency native Windows 10/11 (WGL OpenGL 3.3 Core + GDI fallback + DWM dark bar) */
int vl_win32_standalone_run(const vl_standalone_app_desc *desc);

#ifdef __cplusplus
}
#endif

#endif /* VELLUM_STANDALONE_H */
