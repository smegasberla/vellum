/*
 * main_sdl2.c — Native Desktop Launcher for Vellum Studio (Linux / macOS / Windows)
 *
 * Build & run:  make sdl2 && ./bin/vellum_studio
 */

#include "vellum_backends.h"
#include "showcase_app.h"

static void on_frame(ui_ctx *ctx, void *user_data) {
    showcase_frame(ctx, (showcase_app *)user_data);
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    showcase_app app;
    showcase_init(&app, UI_THEME_LIGHT);

    return vl_sdl2_run(&(vl_sdl2_app_desc){
        .title     = "Vellum UI Studio — C99 Hybrid Declarative Framework",
        .width     = 1340,
        .height    = 840,
        .theme     = UI_THEME_LIGHT,
        .sans_font = "Inter",
        .mono_font = "JetBrains Mono",
        .on_frame  = on_frame,
        .user_data = &app,
    });
}
