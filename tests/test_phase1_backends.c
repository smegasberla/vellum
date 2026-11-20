/*
 * test_phase1_backends.c — Asset Pipeline, PlutoVG/OpenGL, and shaped-text backend integration tests
 */

#include "vellum.h"
#include "vellum_assets.h"
#include "vellum_gpu.h"
#include "vellum_standalone.h"
#include "vellum_platform.h"
#include "showcase_app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static int g_run = 0, g_fail = 0;
#define CHECK(cond) do { \
    g_run++; \
    if (!(cond)) { \
        fprintf(stderr, "  [FAIL] %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        g_fail++; \
    } \
} while (0)

/* Minimal valid 1x1 lossless VP8L WebP image */
static const uint8_t k_tiny_webp[] = {
    'R','I','F','F', 0x1A,0x00,0x00,0x00, 'W','E','B','P',
    'V','P','8','L', 0x0D,0x00,0x00,0x00,
    0x2F, 0x00, 0x00, 0x00, 0x10, 0x07, 0x10, 0x11, 0x11, 0x88, 0x88, 0xFE, 0x07, 0x00
};

static const char *k_test_svg =
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 64 64'>"
    "  <defs><linearGradient id='g' x1='0' y1='0' x2='1' y2='1'>"
    "    <stop offset='0%' stop-color='#6366f1'/>"
    "    <stop offset='100%' stop-color='#ec4899'/>"
    "  </linearGradient></defs>"
    "  <rect x='4' y='4' width='56' height='56' rx='14' fill='url(#g)'/>"
    "  <circle cx='32' cy='32' r='14' fill='#ffffff'/>"
    "</svg>";

static void test_assets_png_webp_svg_lru(void) {
    ui_ctx *ctx = ui_create(NULL);

    /* 1. PNG lossless save + file decode roundtrip */
    uint8_t src[8 * 8 * 4];
    for (int i = 0; i < 8 * 8; i++) {
        src[i*4+0] = 220; src[i*4+1] = 80; src[i*4+2] = 140; src[i*4+3] = 255;
    }
    ui_image_id seed = ui_image_register(ctx, src, 8, 8, UI_IMG_DEFAULT, false);
    const char *tmp_png = "/tmp/vl_test_roundtrip.png";
    CHECK(vl_image_save_png(ctx, seed, tmp_png));

    int dw = 0, dh = 0;
    uint8_t *dec = vl_decode_rgba_file(tmp_png, &dw, &dh);
    CHECK(dec != NULL && dw == 8 && dh == 8);
    if (dec) {
        CHECK(dec[0] == 220 && dec[1] == 80 && dec[2] == 140 && dec[3] == 255);
        vl_free_rgba(dec);
    }

    /* 2. Google VP8L lossless WebP memory decode (standard 1x1 transparent VP8L test vector) */
    int ww = 0, wh = 0;
    uint8_t *wpx = vl_decode_rgba_mem(k_tiny_webp, sizeof(k_tiny_webp), &ww, &wh);
    CHECK(wpx != NULL && ww == 1 && wh == 1);
    if (wpx) {
        CHECK(wpx[0] == 0 && wpx[1] == 0 && wpx[2] == 0 && wpx[3] == 0);
        vl_free_rgba(wpx);
    }

    /* 3. W3C <svg> DOM + linearGradient + rounded rect + circle rasterization (PlutoSVG) */
    vl_svg *svg = vl_svg_load_mem(k_test_svg, strlen(k_test_svg));
    CHECK(svg != NULL);
    ui_vec2 sz = vl_svg_size(svg);
    CHECK(sz.x == 64.0f && sz.y == 64.0f);
    int sw = 0, sh = 0;
    uint8_t *spx = vl_svg_rasterize_rgba(svg, NULL, 128, 128, UI_COLOR_WHITE, &sw, &sh);
    CHECK(spx != NULL && sw == 128 && sh == 128);
    if (spx) {
        const uint8_t *cp = &spx[(64 * 128 + 64) * 4];
        CHECK(cp[0] > 250 && cp[1] > 250 && cp[2] > 250 && cp[3] == 255);
        CHECK(spx[3] == 0); /* rounded outer corner is cleanly transparent */
        vl_free_rgba(spx);
    }
    vl_svg_destroy(svg);

    /* 4. Pack PNG + WebP + SVG into a single Sprite Atlas */
    ui_atlas *atl = ui_atlas_create(ctx, 256, 256, UI_IMG_DEFAULT);
    CHECK(atl != NULL);
    CHECK(vl_atlas_add_file(atl, tmp_png) >= 0);
    CHECK(vl_atlas_add_mem(atl, k_tiny_webp, sizeof(k_tiny_webp)) >= 0);
    CHECK(vl_atlas_add_svg(atl, k_test_svg, 48, 48, UI_COLOR_WHITE) >= 0);
    CHECK(ui_atlas_sprite_count(atl) == 3);
    ui_atlas_destroy(atl);

    /* 5. O(1) Hashed LRU Asset Cache: hits + byte-budget eviction */
    vl_asset_cache *cache = vl_asset_cache_create(ctx, 24u * 1024u);
    CHECK(cache != NULL);
    ui_image_id c1 = vl_cache_image(cache, tmp_png, UI_IMG_DEFAULT);
    ui_image_id c2 = vl_cache_image(cache, tmp_png, UI_IMG_DEFAULT);
    CHECK(c1 != 0 && c1 == c2);
    ui_image_id s1 = vl_cache_svg_inline(cache, "svg_a", k_test_svg, 64, 64, UI_COLOR_WHITE); /* 16 KB */
    ui_image_id s2 = vl_cache_svg_inline(cache, "svg_b", k_test_svg, 64, 64, UI_COLOR_WHITE); /* 16 KB -> evicts! */
    vl_cache_stats cs = vl_asset_cache_get_stats(cache);
    CHECK(s1 != 0 && s2 != 0 && cs.hits >= 1 && cs.evictions >= 1 && cs.bytes_used <= 24u * 1024u);
    vl_asset_cache_destroy(cache);

    /* 6. Procedural 9-slice frame + C99 modal file browser smoke test */
    ui_image_info_t iinf = {0};
    ui_image_id f9 = vl_image_make_9slice_frame(ctx, 48, 12.0f, 2.0f,
                                                ui_hex(0x1E293B), ui_hex(0x0F172A),
                                                ui_hex(0x6366F1), UI_RGBA(255, 255, 255, 48));
    CHECK(f9 != 0 && ui_image_info(ctx, f9, &iinf) && iinf.width == 48);

    vl_file_modal dlg;
    memset(&dlg, 0, sizeof(dlg));
    vl_file_modal_open(&dlg, false, "Open Asset", "/tmp", "asset.png", "png;svg;webp");
    char picked[256] = {0};
    ui_begin_frame(ctx, 900.0f, 640.0f, 0.016f);
    (void)ui_file_dialog(&dlg, picked, sizeof(picked));
    ui_cmd_list dcmds = ui_end_frame(ctx);
    CHECK(dcmds.count > 15);

    ui_destroy(ctx);
    remove(tmp_png);
}

static ui_ctx *make_shaped_mixed_script_frame(ui_measure_text_fn measure_text,
                                                 void *measure_data,
                                                 ui_cmd_list *out_cmds) {
    static const char text[] =
        "Vellum text wraps: English mixed with Hindi "
        "\xE0\xA4\xA8\xE0\xA4\xAE\xE0\xA4\xB8\xE0\xA5\x8D"
        "\xE0\xA4\xA4\xE0\xA5\x87 "
        "\xE0\xA4\x95\xE0\xA5\x8D\xE0\xA4\xB7\xE0\xA4\xBF; "
        "Hebrew \xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D (123); "
        "Arabic \xD8\xB3\xD9\x84\xD8\xA7\xD9\x85; "
        "Japanese \xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E.";
    ui_ctx *ctx = ui_create(&(ui_config){
        .measure_text = measure_text, .user_data = measure_data, .theme = UI_THEME_LIGHT
    });
    CHECK(ctx != NULL);
    if (!ctx) return NULL;

    ui_begin_frame(ctx, 600.0f, 420.0f, 0.016f);
    UI_COL(.id = "script_wrap_box", .width = UI_PX(340.0f), .height = UI_PX(380.0f),
           .padding = UI_PAD_ALL(12.0f)) {
        ui_text_ex(text, .family = UI_FONT_SANS, .size = 20.0f,
                   .line_height = 1.4f, .wrap = UI_WRAP_WORDS, .width = UI_FILL);
    }
    *out_cmds = ui_end_frame(ctx);
    ui_rect box = ui_lookup_rect_str("script_wrap_box");
    int text_lines = 0;
    float previous_y = -10000.0f;
    for (uint32_t i = 0; i < out_cmds->count; i++) {
        const ui_cmd *cmd = &out_cmds->items[i];
        if (cmd->type != UI_CMD_TEXT || cmd->u.text.size != 20.0f) continue;
        if (text_lines == 0 || fabsf(cmd->rect.y - previous_y) > 0.5f) text_lines++;
        previous_y = cmd->rect.y;
        ui_vec2 measured = measure_text(cmd->u.text.str, cmd->u.text.len,
                                        cmd->u.text.family, cmd->u.text.size,
                                        cmd->u.text.weight, measure_data);
        CHECK(cmd->rect.x + measured.x <= box.x + box.w - 11.5f);
    }
    CHECK(text_lines >= 3);
    return ctx;
}

static void test_plutovg_and_egl_opengl_phase1(void) {
    /* 1. PlutoVG software Phase-1 studio verification */
    vl_pvg_renderer *pvg = vl_pvg_create();
    CHECK(pvg != NULL);
    if (pvg) {
        ui_cmd_list script_cmds = {0};
        ui_ctx *script_ctx = make_shaped_mixed_script_frame(vl_pvg_measure_text, pvg,
                                                            &script_cmds);
        CHECK(script_ctx != NULL);
        if (script_ctx) {
            uint8_t *script_px = (uint8_t *)calloc(600u * 420u, 4u);
            CHECK(script_px != NULL);
            if (script_px) {
                vl_pvg_render_buffer(pvg, script_cmds, script_px, 600, 420, 600 * 4, 1.0f);
                size_t visible = 0;
                for (size_t i = 0; i < 600u * 420u; i++)
                    if (script_px[i * 4u + 3u] > 0) visible++;
                CHECK(visible > 500u);
                free(script_px);
            }
            ui_destroy(script_ctx);
        }
    }
    ui_ctx *c1 = ui_create(&(ui_config){
        .measure_text = vl_pvg_measure_text, .user_data = pvg, .theme = UI_THEME_DARK
    });
    showcase_app app1;
    showcase_init(&app1, UI_THEME_DARK);
    app1.page = SC_PAGE_PHASE1;
    ui_cmd_list cmds1 = {0};
    for (int f = 0; f < 3; f++) {
        ui_begin_frame(c1, 1340.0f, 860.0f, 0.016f);
        showcase_frame(c1, &app1);
        cmds1 = ui_end_frame(c1);
    }
    uint8_t *fb = (uint8_t *)calloc(1340u * 860u, 4u);
    CHECK(fb != NULL);
    vl_pvg_render_buffer(pvg, cmds1, fb, 1340, 860, 1340 * 4, 1.0f);
    size_t lit = 0;
    for (size_t i = 0; i < 1340u * 860u; i++) {
        if (fb[i*4+0] > 30 || fb[i*4+1] > 30 || fb[i*4+2] > 30) lit++;
    }
    CHECK(lit > 150000u);
    free(fb);
    ui_destroy(c1);
    vl_pvg_destroy(pvg);

    /* 2. Hardware EGL OpenGL 3.3+ Core Phase-1 GPU verification */
    vl_egl_ctx *egl = vl_egl_create_headless(2048, 1400);
    if (!egl) {
        printf("  [SKIP] Headless EGL unavailable in this environment.\n");
        return;
    }
    vl_gl_renderer *gl = vl_gl_create(vl_egl_get_proc_loader());
    CHECK(gl != NULL);
    if (gl) {
        ui_cmd_list script_cmds = {0};
        ui_ctx *script_ctx = make_shaped_mixed_script_frame(vl_gl_measure_text, gl,
                                                            &script_cmds);
        CHECK(script_ctx != NULL);
        if (script_ctx) {
            vl_gl_render(gl, script_cmds, 600, 420, 1.0f, 0u);
            vl_gl_stats script_stats = vl_gl_get_stats(gl);
            CHECK(script_stats.draw_calls > 0 && script_stats.vertices > 0);
            CHECK(script_stats.cached_glyphs > 20);
            ui_destroy(script_ctx);
        }
    }
    ui_ctx *c2 = ui_create(&(ui_config){
        .measure_text = vl_gl_measure_text, .user_data = gl, .theme = UI_THEME_DARK
    });
    showcase_app app2;
    showcase_init(&app2, UI_THEME_DARK);
    app2.page = SC_PAGE_PHASE1;
    ui_cmd_list cmds2 = {0};
    for (int f = 0; f < 4; f++) {
        ui_begin_frame(c2, 1340.0f, 1160.0f, 0.016f);
        showcase_frame(c2, &app2);
        cmds2 = ui_end_frame(c2);
    }
    vl_gl_render(gl, cmds2, 1340, 1160, 1.0f, 0u);
    vl_gl_stats gst = vl_gl_get_stats(gl);
    CHECK(gst.draw_calls > 10 && gst.vertices > 500 && gst.cached_glyphs > 40);
    CHECK(gst.blur_passes >= 2); /* Proves multi-pass Dual-Kawase backdrop blur ran on GPU! */
    CHECK(gst.active_textures >= 3); /* Proves aurora + 9-slice + sprite atlas uploaded to GPU! */

    uint8_t *gl_px = (uint8_t *)calloc(1340u * 1160u, 4u);
    CHECK(vl_gl_read_rgba(gl, gl_px, 1340, 1160));
    size_t gl_lit = 0;
    for (size_t i = 0; i < 1340u * 1160u; i++) {
        if (gl_px[i*4+0] > 30 || gl_px[i*4+1] > 30 || gl_px[i*4+2] > 30) gl_lit++;
    }
    CHECK(gl_lit > 150000u);
    /* Also save a real OpenGL Core 1.5x HiDPI PNG snapshot of Phase 1 GPU & FX Studio! */
    CHECK(vl_gl_export_png(gl, cmds2, 1340.0f, 1160.0f, 1.5f, "snapshots/08_phase1_gpu_fx_gl.png"));
    printf("  [PASS] OpenGL GPU (%s | %s): %u draws, %u verts, %u blur passes, %u textures, %u glyphs!\n",
           gst.gl_version, gst.gl_renderer, gst.draw_calls, gst.vertices,
           gst.blur_passes, gst.active_textures, gst.cached_glyphs);
    free(gl_px);
    ui_destroy(c2);
    vl_gl_destroy(gl);
    vl_egl_destroy(egl);
}

int main(void) {
    printf("Running Vellum asset, PlutoVG/OpenGL, and shaped-text backend tests...\n");
    test_assets_png_webp_svg_lru();
    test_plutovg_and_egl_opengl_phase1();
    if (g_fail == 0) {
        printf("  [PASS] All %d backend assertions passed with zero errors!\n", g_run);
        return 0;
    }
    fprintf(stderr, "  [FAIL] %d / %d Phase 1 backend assertions failed.\n", g_fail, g_run);
    return 1;
}
