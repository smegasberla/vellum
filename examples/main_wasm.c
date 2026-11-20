/*
 * main_wasm.c — WebAssembly Entry Point for Vellum Studio
 *
 * Compiles with standard Clang to a ~70 KB zero-libc .wasm module.
 */

#include "showcase_app.h"

static showcase_app g_app;

void vl_wasm_app_init(ui_ctx *ctx) {
    (void)ctx;
    showcase_init(&g_app, UI_THEME_LIGHT);
}

void vl_wasm_app_frame(ui_ctx *ctx) {
    showcase_frame(ctx, &g_app);
}
