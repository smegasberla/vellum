/*
 * main_sdl2_gl.c — Hardware-Accelerated OpenGL 3.3 Core / GLES 3.0 Launcher
 *
 * Build & run:  make gl && ./bin/vellum_studio_gl
 */

#include "vellum_gpu.h"
#include "showcase_app.h"
#include <string.h>

static void on_frame(ui_ctx *ctx, float dt, void *user_data) {
    (void)dt;
    showcase_frame(ctx, (showcase_app *)user_data);
}

int main(int argc, char **argv) {
    ui_theme_preset theme = UI_THEME_DARK;
    int page = SC_PAGE_PHASE1;
    bool vsync = true;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--light") == 0)        theme = UI_THEME_LIGHT;
        else if (strcmp(argv[i], "--dark") == 0)    theme = UI_THEME_DARK;
        else if (strcmp(argv[i], "--novsync") == 0) vsync = false;
        else if (strcmp(argv[i], "--overview") == 0) page = SC_PAGE_OVERVIEW;
    }

    showcase_app app;
    showcase_init(&app, theme);
    app.page = page;

    return vl_sdl_gl_run(&(vl_sdl_gl_config){
        .title       = "Vellum UI Studio — OpenGL 3.3 Core GPU Engine",
        .width       = 1340,
        .height      = 840,
        .min_width   = 680,
        .min_height  = 480,
        .theme       = theme,
        .vsync       = vsync,
        .allow_hidpi = true,
        .on_frame    = on_frame,
        .user_data   = &app,
    });
}
