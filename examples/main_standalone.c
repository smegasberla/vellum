/*
 * main_standalone.c — Zero-Dependency Self-Contained Desktop Executable for Vellum Studio
 *
 * Compiles with `musl-gcc -static` into a single universal Linux x86_64 binary
 * with ZERO external runtime dependencies (fonts, vector rasterizer, UI engine,
 * and X11/XWayland windowing are all compiled right into the executable).
 */

#include "vellum_standalone.h"
#include "showcase_app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void on_studio_frame(ui_ctx *ctx, void *user_data) {
    showcase_frame(ctx, (showcase_app *)user_data);
}

static ui_theme_preset parse_theme(const char *s) {
    if (!s) return UI_THEME_LIGHT;
    if (strcmp(s, "dark")   == 0 || strcmp(s, "obsidian")  == 0) return UI_THEME_DARK;
    if (strcmp(s, "paper")  == 0 || strcmp(s, "atelier")   == 0) return UI_THEME_PAPER;
    if (strcmp(s, "nordic") == 0 || strcmp(s, "fjord")     == 0) return UI_THEME_NORDIC;
    if (strcmp(s, "forest") == 0 || strcmp(s, "botanical") == 0) return UI_THEME_FOREST;
    return UI_THEME_LIGHT;
}

static void print_help(const char *argv0) {
    printf(
        "Vellum UI Studio v1.1.0 — Standalone Zero-Dependency C99 Desktop App\n\n"
        "Usage: %s [options]\n\n"
        "Options:\n"
        "  --theme <name>       Initial theme: light, dark, paper, nordic, forest (default: light)\n"
        "  --scale <factor>     UI DPI scale factor, e.g. 1.0, 1.25, 1.5, 2.0 (default: auto)\n"
        "  --size <WxH>         Initial logical window size (default: 1320x840)\n"
        "  --screenshot <png>   Render a lossless HiDPI PNG headlessly and exit\n"
        "  --version            Print version and build info\n"
        "  -h, --help           Show this help message\n\n"
        "Shortcuts inside app:\n"
        "  Ctrl+K               Open Command Palette\n"
        "  Ctrl+= / Ctrl+-      Zoom UI scale in / out (Ctrl+0 resets)\n"
        "  F12                  Toggle live CSS Box-Model Inspector\n"
        "  Ctrl+A/C/X/V/Z/Y     Select all, copy, cut, paste, undo, redo in text fields\n",
        argv0);
}

int main(int argc, char **argv) {
    ui_theme_preset theme = UI_THEME_LIGHT;
    float scale = 0.0f;
    int width = 1320, height = 840;
    int initial_page = -1;
    const char *screenshot_path = NULL;

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (strcmp(a, "-h") == 0 || strcmp(a, "--help") == 0) {
            print_help(argv[0]);
            return 0;
        } else if (strcmp(a, "--version") == 0) {
            printf("Vellum UI Studio 1.1.0 (ISO C99 — Phase 1 GPU, Grid, Assets, Wayland/X11/Win32/Cocoa/WASM)\n");
            return 0;
        } else if (strcmp(a, "--theme") == 0 && i + 1 < argc) {
            theme = parse_theme(argv[++i]);
        } else if (strcmp(a, "--page") == 0 && i + 1 < argc) {
            initial_page = atoi(argv[++i]);
        } else if (strcmp(a, "--scale") == 0 && i + 1 < argc) {
            scale = strtof(argv[++i], NULL);
        } else if (strcmp(a, "--size") == 0 && i + 1 < argc) {
            if (sscanf(argv[++i], "%dx%d", &width, &height) != 2) {
                width = 1320; height = 840;
            }
        } else if (strcmp(a, "--screenshot") == 0 && i + 1 < argc) {
            screenshot_path = argv[++i];
        } else {
            fprintf(stderr, "Unknown option: %s (try --help)\n", a);
            return 1;
        }
    }

    showcase_app app;
    showcase_init(&app, theme);
    if (initial_page >= 0 && initial_page < SC_PAGE_COUNT) app.page = initial_page;

    /* Headless PNG export mode (works even over SSH with no display server!) */
    if (screenshot_path) {
        vl_pvg_renderer *ren = vl_pvg_create();
        if (!ren) return 1;
        ui_ctx *ctx = ui_create(&(ui_config){
            .frame_arena_size = 2u * 1024u * 1024u,
            .max_nodes = 4096u, .max_cmds = 16384u, .max_widgets = 2048u,
            .measure_text = vl_pvg_measure_text, .user_data = ren,
            .theme = theme
        });
        ui_cmd_list cmds = {0};
        for (int f = 0; f < 4; f++) {
            ui_begin_frame(ctx, (float)width, (float)height, 0.016f);
            showcase_frame(ctx, &app);
            cmds = ui_end_frame(ctx);
        }
        float s = scale > 0.25f ? scale : 1.5f;
        bool ok = vl_pvg_export_png(ren, cmds, (float)width, (float)height, s, screenshot_path);
        ui_destroy(ctx);
        vl_pvg_destroy(ren);
        if (ok) printf("Saved %s (%dx%d @ %.2fx)\n", screenshot_path, width, height, s);
        return ok ? 0 : 1;
    }

    vl_standalone_app_desc desc = {
        .title      = "Vellum UI Studio",
        .width      = width,
        .height     = height,
        .min_width  = 680,
        .min_height = 480,
        .scale      = scale,
        .theme      = theme,
        .on_frame   = on_studio_frame,
        .user_data  = &app
    };
#ifdef _WIN32
    return vl_win32_standalone_run(&desc);
#else
    return vl_linux_auto_run(&desc);
#endif
}
