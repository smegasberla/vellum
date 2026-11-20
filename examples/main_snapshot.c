/*
 * main_snapshot.c — Headless 2x HiDPI Cairo/Pango PNG & Vector SVG Renderer
 *
 * Renders every page and theme of Vellum Studio natively via Cairo + Pango
 * for visual regression checks, documentation, and crisp asset export.
 */

#include "vellum_backends.h"
#include "vellum_standalone.h"
#include "showcase_app.h"
#include <stdio.h>

static void render_view(vl_cairo_renderer *ren, ui_ctx *ctx, showcase_app *app,
                        int w, int h, float dpi, const char *png_path, const char *svg_path) {
    ui_cmd_list cmds = { NULL, 0 };
    /* Run 2 warm-up frames so retained spring/canvas rects settle cleanly */
    for (int f = 0; f < 2; f++) {
        ui_begin_frame(ctx, (float)w, (float)h, 0.016f);
        showcase_frame(ctx, app);
        cmds = ui_end_frame(ctx);
    }
    ui_stats st = ui_get_stats(ctx);
    bool ok = vl_cairo_export_png(ren, cmds, w, h, dpi, png_path);
    printf("  [%s] %-36s (%4u nodes, %4u cmds, %5zu B arena)\n",
           ok ? "OK" : "ERR", png_path, st.node_count, st.cmd_count, st.arena_used);
    if (svg_path) {
        vl_cairo_export_svg(ren, cmds, (float)w, (float)h, svg_path);
    }
}

static void render_pvg_view(vl_pvg_renderer *ren, ui_ctx *ctx, showcase_app *app,
                            int w, int h, float dpi, const char *png_path) {
    ui_cmd_list cmds = { NULL, 0 };
    /* Give the continuous dashed-path reveal time to reach its deterministic target. */
    for (int f = 0; f < 4; f++) {
        ui_begin_frame(ctx, (float)w, (float)h, 0.016f);
        showcase_frame(ctx, app);
        cmds = ui_end_frame(ctx);
    }
    ui_stats st = ui_get_stats(ctx);
    bool ok = vl_pvg_export_png(ren, cmds, (float)w, (float)h, dpi, png_path);
    printf("  [%s] %-36s (%4u nodes, %4u cmds, %5zu B arena)\n",
           ok ? "OK" : "ERR", png_path, st.node_count, st.cmd_count, st.arena_used);
}

static void render_text_script_acceptance(vl_pvg_renderer *ren) {
    static const char hindi[] =
        "Devanagari shaping: \xE0\xA4\xA8\xE0\xA4\xAE\xE0\xA4\xB8\xE0\xA5\x8D"
        "\xE0\xA4\xA4\xE0\xA5\x87 \xE0\xA4\xA6\xE0\xA5\x81\xE0\xA4\xA8"
        "\xE0\xA4\xBF\xE0\xA4\xAF\xE0\xA4\xBE | "
        "\xE0\xA4\x95\xE0\xA5\x8D\xE0\xA4\xB7\xE0\xA4\xBF | "
        "\xE0\xA4\x95\xE0\xA5\x8D\xE0\xA4\xB7 | "
        "\xE0\xA4\x9C\xE0\xA5\x8D\xE0\xA4\x9E";
    static const char mixed[] =
        "Latin text wraps with numbers 123; Hindi \xE0\xA4\xA8\xE0\xA4\xAE\xE0\xA4\xB8\xE0\xA5\x8D"
        "\xE0\xA4\xA4\xE0\xA5\x87 \xE0\xA4\x95\xE0\xA5\x8D\xE0\xA4\xB7\xE0\xA4\xBF; "
        "Hebrew \xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D (123); Arabic "
        "\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85; Japanese "
        "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E. This final sentence intentionally wraps too.";
    ui_ctx *ctx = ui_create(&(ui_config){
        .measure_text = vl_pvg_measure_text,
        .user_data = ren,
        .theme = UI_THEME_LIGHT
    });
    if (!ctx) {
        puts("  [ERR] could not create text-script snapshot context");
        return;
    }
    ui_begin_frame(ctx, 1000.0f, 680.0f, 0.016f);
    UI_COL(.id = "phase2_text_root", .width = UI_FILL, .height = UI_FILL,
           .bg = ui_get_theme()->bg_canvas, .padding = UI_PAD_ALL(36.0f), .gap = 14.0f) {
        ui_h2("Unicode shaping and mixed-script wrapping");
        ui_text_ex("PlutoVG + HarfBuzz/FriBidi with bundled static fallback fonts",
                   .size = 17.0f, .color = ui_get_theme()->text_muted,
                   .wrap = UI_WRAP_WORDS, .width = UI_FILL);
        UI_CARD(.id = "phase2_devanagari_card", .width = UI_FILL,
                .padding = UI_PAD_ALL(18.0f), .gap = 8.0f) {
            ui_label("Devanagari — conjunct, reordering, and vowel-mark sample");
            ui_text_ex(hindi, .family = UI_FONT_SANS, .size = 25.0f,
                       .line_height = 1.42f, .wrap = UI_WRAP_WORDS, .width = UI_FILL);
        }
        UI_CARD(.id = "phase2_mixed_card", .width = UI_FILL,
                .padding = UI_PAD_ALL(18.0f), .gap = 8.0f) {
            ui_label("Mixed scripts — fixed-width word wrap");
            ui_text_ex(mixed, .family = UI_FONT_SANS, .size = 21.0f,
                       .line_height = 1.45f, .wrap = UI_WRAP_WORDS, .width = UI_FILL);
        }
    }
    ui_cmd_list cmds = ui_end_frame(ctx);
    ui_stats st = ui_get_stats(ctx);
    bool ok = vl_pvg_export_png(ren, cmds, 1000.0f, 680.0f, 1.5f,
                                "snapshots/11_phase2_text_scripts_pvg.png");
    printf("  [%s] %-36s (%4u nodes, %4u cmds, %5zu B arena)\n",
           ok ? "OK" : "ERR", "snapshots/11_phase2_text_scripts_pvg.png",
           st.node_count, st.cmd_count, st.arena_used);
    ui_destroy(ctx);
}

int main(void) {
    vl_cairo_renderer *ren = vl_cairo_create("Inter", "JetBrains Mono");
    ui_ctx *ctx = ui_create(&(ui_config){
        .measure_text = vl_cairo_measure_text,
        .user_data    = ren,
        .theme        = UI_THEME_LIGHT
    });

    showcase_app app;
    showcase_init(&app, UI_THEME_LIGHT);

    printf("Rendering Vellum Studio 2x HiDPI native Cairo+Pango snapshots:\n");

    /* 1. Overview (Daylight Light) + vector SVG */
    app.page = SC_PAGE_OVERVIEW;
    render_view(ren, ctx, &app, 1340, 860, 1.5f,
                "snapshots/01_overview_light.png", "snapshots/01_overview_light.svg");

    /* 2. Overview (Obsidian Dark) with hover over spline chart! */
    ui_set_theme_preset(UI_THEME_DARK);
    app.theme_idx = UI_THEME_DARK;
    ui_input_mouse_move(ctx, 560.0f, 380.0f);
    render_view(ren, ctx, &app, 1340, 860, 1.5f, "snapshots/02_overview_dark.png", NULL);
    ui_input_mouse_move(ctx, -1000.0f, -1000.0f);

    /* 3. Components Gallery (Daylight) */
    ui_set_theme_preset(UI_THEME_LIGHT);
    app.theme_idx = UI_THEME_LIGHT;
    app.page = SC_PAGE_COMPONENTS;
    app.comp_tab = 0;
    render_view(ren, ctx, &app, 1340, 860, 1.5f, "snapshots/03_components.png", NULL);

    /* 4. Forms & Text Editing (Atelier Paper) */
    ui_set_theme_preset(UI_THEME_PAPER);
    app.theme_idx = UI_THEME_PAPER;
    app.comp_tab = 1;
    render_view(ren, ctx, &app, 1340, 860, 1.5f, "snapshots/04_forms_paper.png", NULL);

    /* 5. Data Table (Fjord Nordic Dark) */
    ui_set_theme_preset(UI_THEME_NORDIC);
    app.theme_idx = UI_THEME_NORDIC;
    app.page = SC_PAGE_TABLE;
    render_view(ren, ctx, &app, 1340, 820, 1.5f, "snapshots/05_table_nordic.png", NULL);

    /* 6. Flexbox Lab */
    ui_set_theme_preset(UI_THEME_LIGHT);
    app.theme_idx = UI_THEME_LIGHT;
    app.page = SC_PAGE_FLEXLAB;
    render_view(ren, ctx, &app, 1340, 860, 1.5f, "snapshots/06_flexbox_lab.png", NULL);

    /* 7. Theme Studio (Botanical Forest) */
    ui_set_theme_preset(UI_THEME_FOREST);
    app.theme_idx = UI_THEME_FOREST;
    app.page = SC_PAGE_THEMES;
    render_view(ren, ctx, &app, 1340, 860, 1.5f, "snapshots/07_theme_studio.png", NULL);

    /* 8. Command Palette Overlay (Obsidian Dark) */
    ui_set_theme_preset(UI_THEME_DARK);
    app.theme_idx = UI_THEME_DARK;
    app.page = SC_PAGE_OVERVIEW;
    app.cmd_palette_open = true;
    render_view(ren, ctx, &app, 1340, 860, 1.5f, "snapshots/08_command_palette.png", NULL);

    /* 9. Full-height Phase-1 GPU/FX page via the Cairo software renderer */
    ui_set_theme_preset(UI_THEME_DARK);
    app.theme_idx = UI_THEME_DARK;
    app.page = SC_PAGE_PHASE1;
    app.cmd_palette_open = false;
    render_view(ren, ctx, &app, 1340, 1160, 1.5f,
                "snapshots/09_phase1_gpu_fx_cairo.png", NULL);

    /* 10. The same Phase-1 page through the zero-dependency PlutoVG renderer */
    vl_pvg_renderer *pvg = vl_pvg_create();
    ui_ctx *pvg_ctx = ui_create(&(ui_config){
        .measure_text = vl_pvg_measure_text,
        .user_data    = pvg,
        .theme        = UI_THEME_DARK
    });
    showcase_app pvg_app;
    showcase_init(&pvg_app, UI_THEME_DARK);
    pvg_app.page = SC_PAGE_PHASE1;
    render_pvg_view(pvg, pvg_ctx, &pvg_app, 1340, 1160, 1.5f,
                    "snapshots/10_phase1_gpu_fx_pvg.png");
    render_text_script_acceptance(pvg);
    ui_destroy(pvg_ctx);
    vl_pvg_destroy(pvg);

    ui_destroy(ctx);
    vl_cairo_destroy(ren);
    return 0;
}
