/*
 * main_pulselab_wasm.c — Zero-libc Freestanding WASM entry point for Pulse Lab
 */

#include "pulselab_app.h"

static pulselab_app g_pulselab;

void vl_wasm_app_init(ui_ctx *ctx) {
    (void)ctx;
    ui_set_theme_preset(UI_THEME_DARK);
    pulselab_init(&g_pulselab);
}

void vl_wasm_app_frame(ui_ctx *ctx) {
    pulselab_frame(ctx, &g_pulselab);
}
