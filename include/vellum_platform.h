/*
 * vellum_platform.h — Unified Cross-Platform Windowing, Native Wayland, Win32, macOS Cocoa,
 *                     Multi-Window, Native File Dialogs, System Tray & OS Drag-and-Drop
 *
 * Zero external GUI toolkits. Zero browser/Electron/WebView. Pure C99 (+ Obj-C for Cocoa).
 *   - Linux:   Raw Wayland wire protocol (zero libwayland, zero XWayland!) + raw X11 (zero libX11!)
 *   - Windows: Standalone Win32 .exe (WGL OpenGL 3.3 Core + GDI PlutoVG fallback, Per-Monitor V2 DPI)
 *   - macOS:   Standalone Cocoa .app (NSOpenGL 4.1 Core + Quartz fallback, Retina 2x, Trackpad Pinch)
 */

#ifndef VELLUM_PLATFORM_H
#define VELLUM_PLATFORM_H

#include "vellum.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 1. DISPLAY & RENDERING BACKEND SELECTION
 * ========================================================================= */

typedef enum vl_display_backend {
    VL_DISPLAY_AUTO = 0,   /* Wayland -> X11 on Linux; Win32 on Windows; Cocoa on macOS */
    VL_DISPLAY_WAYLAND,    /* Native zero-dep Linux Wayland (xdg-shell, wl_shm, wl_touch, DnD) */
    VL_DISPLAY_X11,        /* Native zero-dep Linux X11 (XDND v5, _NET_SYSTEM_TRAY, multi-win) */
    VL_DISPLAY_WIN32,      /* Native Windows Win32 (WGL GL3.3 + GDI, WM_TOUCH, WM_DROPFILES, tray) */
    VL_DISPLAY_COCOA       /* Native macOS Cocoa (NSOpenGL Core + CG, Retina, NSStatusBar, DnD) */
} vl_display_backend;

typedef enum vl_render_backend {
    VL_RENDER_AUTO = 0,    /* Prefer GPU OpenGL 3.3 Core if available, else PlutoVG CPU */
    VL_RENDER_GPU_GL,      /* Hardware-accelerated OpenGL 3.3 Core / GLES 3.0 (vellum_gl.c) */
    VL_RENDER_CPU_PVG      /* Zero-dep PlutoVG vector engine (works in 100% static musl builds) */
} vl_render_backend;

/* ============================================================================
 * 2. MULTI-WINDOW MANAGEMENT (Primary + Secondary Floating/Inspector Windows)
 * ========================================================================= */

#define VL_MAX_WINDOWS 8

typedef int32_t vl_window_id; /* 0 = invalid, 1 = primary window, 2..8 = secondary windows */

typedef struct vl_window_desc {
    const char     *title;
    const char     *app_id;       /* Wayland xdg_toplevel app_id / X11 WM_CLASS */
    int             width;
    int             height;
    int             min_width;
    int             min_height;
    ui_theme_preset theme;
    bool            resizable;    /* Default true if width > 0 */
    bool            accept_drop;  /* Accept OS file manager drag-and-drop (default true) */
    void          (*on_init)(ui_ctx *ctx, vl_window_id win, void *user_data);
    void          (*on_frame)(ui_ctx *ctx, vl_window_id win, void *user_data);
    void          (*on_close)(ui_ctx *ctx, vl_window_id win, void *user_data);
    void           *user_data;
} vl_window_desc;

typedef struct vl_tray_desc {
    bool         enable;
    const char  *tooltip;
    const uint8_t *icon_rgba;     /* Optional straight RGBA8 icon (NULL = built-in Vellum icon) */
    int          icon_size;       /* e.g. 24 or 32 */
    void       (*on_click)(int button /* 0=left, 1=right */, void *user_data);
    void        *user_data;
} vl_tray_desc;

typedef struct vl_app_desc {
    vl_display_backend display;
    vl_render_backend  renderer;
    vl_window_desc     main_window;
    vl_tray_desc       tray;
    int                target_fps;    /* Default 60 */
    float              dpi_override;  /* 0 = auto OS HiDPI */
} vl_app_desc;

/* Run the cross-platform multi-window event loop (returns 0 on clean exit) */
int          vl_platform_run(const vl_app_desc *desc);

/* Spawn/manage secondary OS windows at runtime (call from inside on_init / on_frame) */
vl_window_id vl_window_open(const vl_window_desc *desc);
void         vl_window_close(vl_window_id win);
void         vl_window_set_title(vl_window_id win, const char *title);
void         vl_window_request_quit(void);
int          vl_window_active_count(void);
const char  *vl_platform_active_backend(void);

/* Direct entry point for the zero-dependency native Linux Wayland backend */
int          vl_wayland_run(const vl_app_desc *desc);
bool         vl_wayland_available(void);

/* System tray runtime update */
void         vl_tray_set_tooltip(const char *tooltip);
void         vl_tray_set_visible(bool visible);

/* ============================================================================
 * 3. OS NATIVE FILE OPEN / SAVE / FOLDER DIALOGS + IN-APP C99 FALLBACK MODAL
 * ========================================================================= */

typedef struct vl_file_filter {
    const char *name;       /* Human label, e.g. "Images" */
    const char *patterns;   /* Semicolon-separated extensions, e.g. "*.png;*.jpg;*.webp;*.svg" */
} vl_file_filter;

typedef struct vl_file_dialog_desc {
    const char           *title;
    const char           *default_path; /* Initial directory or suggested filename */
    const vl_file_filter *filters;
    int                   filter_count;
} vl_file_dialog_desc;

/* Blocking OS-native dialogs (XDG Portal/zenity/kdialog on Linux, comdlg32 on Win32,
 * NSOpenPanel/NSSavePanel on macOS). Writes UTF-8 path to out_path; returns true if chosen. */
bool vl_dialog_open_file(const vl_file_dialog_desc *desc, char *out_path, size_t out_cap);
bool vl_dialog_save_file(const vl_file_dialog_desc *desc, char *out_path, size_t out_cap);
bool vl_dialog_pick_folder(const char *title, const char *default_path, char *out_path, size_t out_cap);

/* Zero-dependency pure C99 in-window Vellum file open/save modal (works everywhere,
 * including sandboxed/headless/static environments without zenity or portals!) */
typedef struct vl_file_modal {
    bool open;
    bool save_mode;
    char title[96];
    char cur_dir[512];
    char filename[256];
    char filter_ext[128];   /* e.g. ".png;.jpg;.webp;.svg" (empty = all files) */
    int  selected_idx;
} vl_file_modal;

void vl_file_modal_open(vl_file_modal *m, bool save_mode, const char *title,
                        const char *start_dir, const char *default_name, const char *filter_ext);
/* Renders modal when m->open is true; returns true in the frame user confirms a path */
bool ui_file_dialog(vl_file_modal *m, char *out_path, size_t out_cap);

#ifdef __cplusplus
}
#endif

#endif /* VELLUM_PLATFORM_H */
