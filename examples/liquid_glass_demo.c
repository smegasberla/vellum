/*
 * liquid_glass_demo.c — Interactive liquid-glass optics playground.
 *
 * The panels sample the already-rendered scene through the real PlutoVG/GL
 * backdrop filter, then apply saturation, tint, rounded clipping, a specular
 * inset rim, and radial edge refraction.  The same frame function is used for
 * the native Linux app and the headless PlutoVG PNG export.
 */
#include "vellum_standalone.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LG_DEFAULT_W 1360
#define LG_DEFAULT_H 900

static const ui_color LG_MINT = { 115, 245, 226, 255 };
static const ui_color LG_ICE  = { 184, 225, 255, 255 };

typedef struct liquid_glass_app {
    float blur;
    float refraction;
    float volume;
    float progress;
    bool  playing;
} liquid_glass_app;

static ui_style lg_make_glass_style(float blur, float refraction, ui_color tint) {
    ui_style style = {0};
    style.dir = UI_DIR_COL;
    style.bg = UI_RGBA(225, 239, 255, 22);
    style.border = UI_BORDER(1.0f, UI_RGBA(255, 255, 255, 118));
    style.radius = UI_RADIUS(26.0f);
    style.shadow = ui_shadow_make(0.0f, 18.0f, 40.0f, 0.0f, UI_RGBA(0, 0, 0, 112));
    style.inset_shadow = ui_shadow_inset(0.0f, -1.5f, 16.0f, 0.0f,
                                         UI_RGBA(255, 255, 255, 66));
    style.backdrop_blur = blur;
    style.backdrop_saturate = 1.48f;
    style.backdrop_refraction = refraction;
    style.backdrop_tint = tint;
    return style;
}

static void lg_draw_ambience(float w, float h, float time) {
    ui_canvas cv = ui_canvas_begin_ex("liquid_ambience", UI_FILL, UI_FILL, false, UI_CURSOR_AUTO);
    (void)cv;

    ui_canvas_rect_grad((ui_rect){ 0.0f, 0.0f, w, h }, UI_RADIUS(0.0f),
        ui_linear_gradient3(135.0f, ui_hex(0x050817), 0.48f,
                            ui_hex(0x11183B), ui_hex(0x061C2C)));

    float orb = fminf(w * 0.56f, h * 0.78f);
    if (orb < 260.0f) orb = 260.0f;
    float ox = w * 0.08f + 24.0f * sinf(time * 0.35f);
    float oy = h * 0.06f + 18.0f * cosf(time * 0.29f);
    ui_canvas_rect_grad((ui_rect){ ox, oy, orb, orb }, UI_RADIUS_FULL,
        ui_radial_gradient(UI_RGBA(61, 109, 255, 118), UI_RGBA(62, 80, 226, 0)));

    float orb2 = fminf(w * 0.50f, h * 0.66f);
    if (orb2 < 240.0f) orb2 = 240.0f;
    ui_canvas_rect_grad((ui_rect){ w - orb2 * 0.84f + 22.0f * sinf(time * 0.23f),
                                   h - orb2 * 0.88f, orb2, orb2 }, UI_RADIUS_FULL,
        ui_radial_gradient(UI_RGBA(255, 91, 164, 98), UI_RGBA(255, 88, 145, 0)));

    float orb3 = fminf(w * 0.34f, h * 0.52f);
    if (orb3 < 190.0f) orb3 = 190.0f;
    ui_canvas_rect_grad((ui_rect){ w * 0.54f - orb3 * 0.45f,
                                   h * 0.03f + 15.0f * sinf(time * 0.41f), orb3, orb3 }, UI_RADIUS_FULL,
        ui_radial_gradient(UI_RGBA(54, 232, 219, 100), UI_RGBA(45, 213, 206, 0)));

    /* Fine-line contour field and bright points make the refraction visible. */
    for (int i = 0; i < 12; i++) {
        float yy = h * 0.12f + (float)i * h * 0.075f;
        float sway = 22.0f * sinf(time * 0.27f + (float)i * 0.42f);
        ui_canvas_line(-20.0f, yy + sway, w * 0.42f, yy - sway * 0.4f,
                       1.0f, UI_RGBA(191, 223, 255, 18));
        ui_canvas_line(w * 0.55f, yy - sway * 0.3f, w + 20.0f, yy + sway,
                       1.0f, UI_RGBA(177, 230, 255, 16));
    }
    for (int i = 0; i < 42; i++) {
        float x = fmodf((float)i * 137.43f + 43.0f, w);
        float y = fmodf((float)i * 83.17f + 21.0f, h);
        float r = (i % 7 == 0) ? 2.0f : 1.1f;
        ui_canvas_circle(x, y, r, UI_RGBA(225, 246, 255, (uint8_t)(24 + (i % 5) * 7)),
                         0.0f, UI_COLOR_NONE);
    }

    ui_path_op ribbon_a[3] = {
        { UI_PATH_MOVE, -20.0f, h * 0.72f, 0, 0, 0, 0 },
        { UI_PATH_CUBIC, w * 0.22f, h * 0.40f, w * 0.42f, h * 0.91f, w * 0.66f, h * 0.56f },
        { UI_PATH_CUBIC, w * 0.88f, h * 0.26f, w * 0.92f, h * 0.93f, w + 24.0f, h * 0.58f }
    };
    ui_canvas_path(ribbon_a, 3, 34.0f, UI_RGBA(105, 231, 255, 30), false);
    ui_path_op ribbon_b[3] = {
        { UI_PATH_MOVE, -10.0f, h * 0.28f, 0, 0, 0, 0 },
        { UI_PATH_CUBIC, w * 0.29f, h * 0.64f, w * 0.55f, h * 0.12f, w * 0.76f, h * 0.43f },
        { UI_PATH_CUBIC, w * 0.94f, h * 0.71f, w * 0.90f, h * 0.19f, w + 15.0f, h * 0.36f }
    };
    ui_canvas_path(ribbon_b, 2, 18.0f, UI_RGBA(251, 143, 200, 24), false);

    /* This low-opacity type is genuinely sampled and bent below the glass panels. */
    ui_canvas_text_ex(w * 0.08f, h * 0.44f, "FORM / FLOW", UI_FONT_SANS,
                      74.0f, UI_WEIGHT_BOLD, 2.4f, UI_RGBA(226, 241, 255, 24));
    ui_canvas_text_ex(w * 0.09f, h * 0.51f, "LIGHT BENDS AROUND THE SURFACE", UI_FONT_SANS,
                      13.0f, UI_WEIGHT_SEMIBOLD, 3.4f, UI_RGBA(182, 225, 255, 40));
    ui_canvas_end();
}

static void lg_on_frame(ui_ctx *ctx, void *user_data) {
    liquid_glass_app *app = (liquid_glass_app *)user_data;
    ui_stats stats = ui_get_stats(ctx);
    float w = stats.viewport_w > 0.0f ? stats.viewport_w : (float)LG_DEFAULT_W;
    float h = stats.viewport_h > 0.0f ? stats.viewport_h : (float)LG_DEFAULT_H;
    float time = ui_time();
    float dt = stats.dt > 0.0f ? stats.dt : 0.016f;
    if (app->playing) {
        app->progress += dt * 0.035f;
        if (app->progress > 1.0f) app->progress -= 1.0f;
    }

    ui_style nav_glass = lg_make_glass_style(app->blur * 0.70f,
                                              app->refraction * 0.35f,
                                              UI_RGBA(196, 225, 255, 42));
    ui_style hero_glass = lg_make_glass_style(app->blur,
                                               app->refraction,
                                               UI_RGBA(185, 221, 255, 48));
    ui_style tile_glass = lg_make_glass_style(app->blur * 0.68f,
                                               app->refraction * 0.42f,
                                               UI_RGBA(169, 224, 255, 40));
    ui_style player_glass = lg_make_glass_style(app->blur + 5.0f,
                                                 app->refraction + 3.0f,
                                                 UI_RGBA(191, 218, 255, 60));

    UI_COL(.id = "liquid_demo_root", .width = UI_FILL, .height = UI_FILL,
           .bg = ui_hex(0x050817)) {
        UI_BOX(.id = "liquid_ambience_layer", .position = UI_POS_ABSOLUTE,
               .width = UI_PX(w), .height = UI_PX(h), .clip = true) {
            lg_draw_ambience(w, h, time);
        }

        UI_COL(.id = "liquid_demo_content", .width = UI_FILL, .height = UI_FILL,
               .padding = UI_PAD_ALL(30.0f), .gap = 17.0f) {
            UI_BOX(.id = "liquid_topbar", .cls = &nav_glass,
                   .width = UI_FILL, .height = UI_PX(68.0f), .padding = UI_PAD(0.0f, 18.0f)) {
                UI_ROW(.width = UI_FILL, .height = UI_FILL,
                       .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_BETWEEN) {
                    UI_ROW(.width = UI_FIT, .height = UI_FILL, .align = UI_ALIGN_CENTER, .gap = 11.0f) {
                        UI_BOX(.id = "liquid_brand_mark", .width = UI_PX(38.0f), .height = UI_PX(38.0f),
                               .radius = UI_RADIUS(14.0f),
                               .gradient = ui_linear_gradient(135.0f, ui_hex(0x5CE1D6), ui_hex(0x6366F1)),
                               .shadow = ui_shadow_glow(UI_RGBA(96, 225, 233, 74), 0.0f, 8.0f),
                               .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER) {
                            ui_icon(UI_ICON_SPARKLES, 18.0f, UI_RGBA(255, 255, 255, 244));
                        }
                        UI_COL(.width = UI_FIT, .height = UI_FILL, .justify = UI_JUSTIFY_CENTER, .gap = 2.0f) {
                            ui_text_ex("A U R A   /   L I Q U I D   G L A S S", .size = 12.0f,
                                       .weight = UI_WEIGHT_BOLD, .color = UI_RGBA(244, 249, 255, 248));
                            ui_text_ex("MATERIAL PLAYGROUND     ·     BUILD 01", .size = 9.0f,
                                       .weight = UI_WEIGHT_MEDIUM, .color = UI_RGBA(191, 213, 238, 204));
                        }
                    }
                    UI_ROW(.width = UI_FIT, .height = UI_FILL, .align = UI_ALIGN_CENTER, .gap = 22.0f) {
                        ui_text_ex("SURFACE", .size = 10.0f, .weight = UI_WEIGHT_SEMIBOLD,
                                   .color = UI_RGBA(237, 246, 255, 218));
                        ui_text_ex("OPTICS", .size = 10.0f, .weight = UI_WEIGHT_SEMIBOLD,
                                   .color = UI_RGBA(173, 198, 226, 190));
                        ui_text_ex("MOTION", .size = 10.0f, .weight = UI_WEIGHT_SEMIBOLD,
                                   .color = UI_RGBA(173, 198, 226, 190));
                    }
                    UI_ROW(.width = UI_FIT, .height = UI_FILL, .align = UI_ALIGN_CENTER, .gap = 10.0f) {
                        ui_status_badge("LIVE REFRACTION", UI_VAR_INFO);
                        ui_avatar("AG", 34.0f, UI_RGBA(126, 119, 255, 255), 1);
                    }
                }
            }

            UI_ROW(.id = "liquid_demo_main", .width = UI_FILL, .height = UI_GROW(1.0f), .gap = 17.0f) {
                UI_COL(.width = UI_GROW(1.65f), .height = UI_FILL, .gap = 17.0f) {
                    UI_BOX(.id = "liquid_hero_glass", .cls = &hero_glass,
                           .width = UI_FILL, .height = UI_GROW(1.0f),
                           .padding = UI_PAD_ALL(28.0f), .clip = true) {
                        UI_ROW(.width = UI_FILL, .height = UI_FILL, .align = UI_ALIGN_CENTER, .gap = 18.0f) {
                            UI_COL(.width = UI_GROW(1.0f), .height = UI_FILL,
                                   .justify = UI_JUSTIFY_CENTER, .gap = 14.0f) {
                                UI_ROW(.width = UI_FIT, .align = UI_ALIGN_CENTER, .gap = 8.0f) {
                                    ui_icon(UI_ICON_ZAP, 14.0f, LG_MINT);
                                    ui_text_ex("REAL-TIME OPTICAL MATERIAL", .size = 10.0f,
                                               .weight = UI_WEIGHT_BOLD,
                                               .color = UI_RGBA(190, 248, 239, 235));
                                }
                                ui_text_ex("Liquid glass.\nAlive in light.", .size = 39.0f,
                                           .weight = UI_WEIGHT_BOLD, .line_height = 1.12f,
                                           .color = UI_RGBA(248, 251, 255, 255), .wrap = UI_WRAP_WORDS,
                                           .width = UI_FILL);
                                ui_text_ex("Not a static overlay: each pane samples the scene behind it,\nsoftens detail, enriches color, then bends the image at its edge.",
                                           .size = 14.0f, .line_height = 1.55f,
                                           .color = UI_RGBA(220, 232, 247, 224), .wrap = UI_WRAP_WORDS,
                                           .width = UI_FILL);
                                UI_ROW(.width = UI_FILL, .align = UI_ALIGN_CENTER, .gap = 10.0f) {
                                    if (ui_button_ex(app->playing ? "PAUSE MATERIAL" : "PLAY MATERIAL",
                                            .id = "liquid_play", .variant = UI_BTN_PRIMARY,
                                            .size = UI_SZ_LG, .icon = UI_ICON_ZAP)) {
                                        app->playing = !app->playing;
                                    }
                                    if (ui_button_ex("RESET OPTICS", .id = "liquid_reset",
                                            .variant = UI_BTN_GHOST, .size = UI_SZ_MD,
                                            .icon = UI_ICON_REFRESH)) {
                                        app->blur = 20.0f;
                                        app->refraction = 11.0f;
                                    }
                                }
                                ui_spacer();
                                UI_ROW(.width = UI_FILL, .align = UI_ALIGN_CENTER, .gap = 8.0f) {
                                    ui_badge("BACKDROP SAMPLE", UI_VAR_INFO);
                                    ui_badge("EDGE LENS", UI_VAR_PRIMARY);
                                    ui_badge("SPECULAR RIM", UI_VAR_NEUTRAL);
                                }
                            }
                            UI_BOX(.id = "liquid_lens_orb", .width = UI_PX(190.0f), .height = UI_PX(190.0f),
                                   .radius = UI_RADIUS_FULL, .bg = UI_RGBA(223, 242, 255, 18),
                                   .border = UI_BORDER(1.2f, UI_RGBA(255, 255, 255, 142)),
                                   .shadow = ui_shadow_make(0.0f, 14.0f, 38.0f, 0.0f, UI_RGBA(0, 0, 0, 112)),
                                   .inset_shadow = ui_shadow_inset(0.0f, -2.0f, 18.0f, 0.0f,
                                                                  UI_RGBA(255, 255, 255, 90)),
                                   .backdrop_blur = app->blur + 6.0f,
                                   .backdrop_saturate = 1.6f,
                                   .backdrop_refraction = app->refraction + 7.0f,
                                   .backdrop_tint = UI_RGBA(193, 229, 255, 52),
                                   .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER) {
                                UI_COL(.width = UI_FILL, .height = UI_FILL, .align = UI_ALIGN_CENTER,
                                       .justify = UI_JUSTIFY_CENTER, .gap = 6.0f) {
                                    ui_progress_ring("liquid_optic_index", 0.83f, 126.0f, 5.0f,
                                                     LG_MINT, "83");
                                    ui_text_ex("LENS INDEX", .size = 9.0f, .weight = UI_WEIGHT_BOLD,
                                               .color = UI_RGBA(228, 242, 255, 220));
                                }
                            }
                        }
                    }

                    UI_ROW(.width = UI_FILL, .height = UI_PX(132.0f), .gap = 17.0f) {
                        UI_BOX(.id = "liquid_tile_lens", .cls = &tile_glass,
                               .width = UI_GROW(1.0f), .height = UI_FILL,
                               .padding = UI_PAD_ALL(18.0f)) {
                            UI_ROW(.width = UI_FILL, .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_BETWEEN) {
                                UI_COL(.width = UI_FIT, .gap = 5.0f) {
                                    ui_text_ex("EDGE REFRACTION", .size = 9.0f,
                                               .weight = UI_WEIGHT_BOLD, .color = UI_RGBA(188, 221, 249, 207));
                                    ui_text_ex(ui_fmt("%.0f px", (double)app->refraction), .size = 25.0f,
                                               .weight = UI_WEIGHT_BOLD, .color = UI_RGBA(248, 251, 255, 255));
                                }
                                ui_icon(UI_ICON_ZAP, 24.0f, LG_MINT);
                            }
                            ui_progress("liquid_refraction_meter", app->refraction / 18.0f, 4.0f, LG_MINT);
                            ui_text_ex("RADIAL LENSING  ·  CLAMPED TO THE RIM", .size = 8.0f,
                                       .weight = UI_WEIGHT_MEDIUM, .color = UI_RGBA(177, 203, 230, 184));
                        }
                        UI_BOX(.id = "liquid_tile_vibrancy", .cls = &tile_glass,
                               .width = UI_GROW(1.0f), .height = UI_FILL,
                               .padding = UI_PAD_ALL(18.0f)) {
                            UI_ROW(.width = UI_FILL, .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_BETWEEN) {
                                UI_COL(.width = UI_FIT, .gap = 5.0f) {
                                    ui_text_ex("VIBRANCY", .size = 9.0f,
                                               .weight = UI_WEIGHT_BOLD, .color = UI_RGBA(188, 221, 249, 207));
                                    ui_text_ex("1.48×", .size = 25.0f,
                                               .weight = UI_WEIGHT_BOLD, .color = UI_RGBA(248, 251, 255, 255));
                                }
                                ui_icon(UI_ICON_SUN, 24.0f, UI_RGBA(255, 195, 121, 255));
                            }
                            ui_progress("liquid_saturation_meter", 0.74f, 4.0f, UI_RGBA(255, 193, 127, 255));
                            ui_text_ex("SATURATION LIFT  ·  LUMA PRESERVED", .size = 8.0f,
                                       .weight = UI_WEIGHT_MEDIUM, .color = UI_RGBA(177, 203, 230, 184));
                        }
                    }
                }

                UI_BOX(.id = "liquid_player_glass", .cls = &player_glass,
                       .width = UI_PX(332.0f), .height = UI_FILL,
                       .padding = UI_PAD_ALL(19.0f), .gap = 12.0f, .clip = true) {
                    UI_ROW(.width = UI_FILL, .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_BETWEEN) {
                        ui_text_ex("NOW / PLAYING", .size = 10.0f, .weight = UI_WEIGHT_BOLD,
                                   .color = UI_RGBA(232, 243, 255, 234));
                        ui_badge("HI-RES", UI_VAR_INFO);
                    }
                    UI_BOX(.id = "liquid_cover_art", .width = UI_FILL, .height = UI_PX(168.0f),
                           .radius = UI_RADIUS(19.0f), .clip = true,
                           .gradient = ui_linear_gradient3(135.0f, ui_hex(0x183D6C), 0.52f,
                                                          ui_hex(0x6B4AB7), ui_hex(0xE5779D)),
                           .border = UI_BORDER(1.0f, UI_RGBA(255, 255, 255, 86))) {
                        UI_BOX(.id = "cover_glow", .position = UI_POS_ABSOLUTE,
                               .left = 147.0f, .top = 8.0f, .width = UI_PX(114.0f), .height = UI_PX(114.0f),
                               .radius = UI_RADIUS_FULL,
                               .gradient = ui_radial_gradient(UI_RGBA(147, 244, 255, 218),
                                                              UI_RGBA(86, 118, 255, 0))) {}
                        UI_BOX(.id = "cover_orbit", .position = UI_POS_ABSOLUTE,
                               .left = 188.0f, .top = 28.0f, .width = UI_PX(94.0f), .height = UI_PX(94.0f),
                               .radius = UI_RADIUS_FULL,
                               .border = UI_BORDER(1.2f, UI_RGBA(255, 255, 255, 132)),
                               .bg = UI_RGBA(255, 255, 255, 12)) {}
                        UI_COL(.width = UI_FILL, .height = UI_FILL, .padding = UI_PAD_ALL(15.0f),
                               .justify = UI_JUSTIFY_BETWEEN) {
                            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN) {
                                ui_text_ex("AURA   /   003", .size = 9.0f, .weight = UI_WEIGHT_BOLD,
                                           .color = UI_RGBA(255, 255, 255, 232));
                                ui_icon(UI_ICON_SPARKLES, 16.0f, UI_RGBA(255, 255, 255, 235));
                            }
                            UI_COL(.width = UI_FILL, .gap = 2.0f) {
                                ui_text_ex("CHROMA\nTIDE", .size = 20.0f, .weight = UI_WEIGHT_BOLD,
                                           .line_height = 0.98f, .color = UI_RGBA(255, 255, 255, 250));
                                ui_text_ex("FIELD RECORDING  /  03:18", .size = 8.0f,
                                           .weight = UI_WEIGHT_SEMIBOLD,
                                           .color = UI_RGBA(248, 239, 255, 222));
                            }
                        }
                    }
                    UI_COL(.width = UI_FILL, .gap = 3.0f) {
                        ui_text_ex("Chroma Tide", .size = 18.0f, .weight = UI_WEIGHT_BOLD,
                                   .color = UI_RGBA(248, 251, 255, 255));
                        ui_text_ex("AURA  ·  Material Studies", .size = 11.0f,
                                   .color = UI_RGBA(191, 211, 235, 211));
                    }
                    ui_progress("liquid_track_progress", app->progress, 3.0f, LG_ICE);
                    UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN) {
                        ui_text_ex("1:24", .size = 9.0f, .color = UI_RGBA(182, 203, 229, 190));
                        ui_text_ex("3:18", .size = 9.0f, .color = UI_RGBA(182, 203, 229, 190));
                    }
                    UI_ROW(.width = UI_FILL, .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER, .gap = 12.0f) {
                        (void)ui_icon_button("glass_previous", UI_ICON_CHEVRON_LEFT, UI_BTN_GHOST, "Previous");
                        if (ui_button_ex(app->playing ? "PAUSE" : "PLAY",
                                         .id = "glass_track_play", .variant = UI_BTN_PRIMARY,
                                         .size = UI_SZ_LG, .icon = UI_ICON_ZAP)) {
                            app->playing = !app->playing;
                        }
                        (void)ui_icon_button("glass_next", UI_ICON_CHEVRON_RIGHT, UI_BTN_GHOST, "Next");
                    }
                    ui_divider();
                    ui_text_ex("LIVE OPTICS", .size = 9.0f, .weight = UI_WEIGHT_BOLD,
                               .color = UI_RGBA(195, 220, 247, 220));
                    (void)ui_slider_ex("glass_blur", &app->blur, 6.0f, 30.0f,
                                       .label = "BACKDROP BLUR", .step = 1.0f, .fmt = "%.0f px");
                    (void)ui_slider_ex("glass_refraction", &app->refraction, 0.0f, 18.0f,
                                       .label = "EDGE LENS", .step = 1.0f, .fmt = "%.0f px");
                    (void)ui_slider_ex("glass_volume", &app->volume, 0.0f, 100.0f,
                                       .label = "VOLUME", .step = 1.0f, .fmt = "%.0f%%");
                }
            }
        }
    }
}

static void lg_print_help(const char *argv0) {
    printf("Liquid Glass Lab — Vellum UI standalone demo\n\n"
           "Usage: %s [--size WxH] [--scale factor] [--screenshot path.png]\n"
           "Controls: drag the Backdrop Blur and Edge Lens sliders; Play animates the field.\n",
           argv0);
}

int main(int argc, char **argv) {
    int width = LG_DEFAULT_W, height = LG_DEFAULT_H;
    float scale = 0.0f;
    const char *screenshot = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            lg_print_help(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "--size") == 0 && i + 1 < argc) {
            if (sscanf(argv[++i], "%dx%d", &width, &height) != 2) {
                width = LG_DEFAULT_W; height = LG_DEFAULT_H;
            }
        } else if (strcmp(argv[i], "--scale") == 0 && i + 1 < argc) {
            scale = strtof(argv[++i], NULL);
        } else if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            screenshot = argv[++i];
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            lg_print_help(argv[0]);
            return 2;
        }
    }

    liquid_glass_app app = { .blur = 20.0f, .refraction = 11.0f,
                             .volume = 72.0f, .progress = 0.42f, .playing = false };
    if (screenshot) {
        vl_pvg_renderer *renderer = vl_pvg_create();
        if (!renderer) return 1;
        ui_ctx *ctx = ui_create(&(ui_config){
            .frame_arena_size = 3u * 1024u * 1024u,
            .max_nodes = 2048u, .max_cmds = 12000u, .max_widgets = 512u,
            .measure_text = vl_pvg_measure_text, .user_data = renderer,
            .theme = UI_THEME_DARK
        });
        if (!ctx) { vl_pvg_destroy(renderer); return 1; }
        ui_cmd_list cmds = {0};
        for (int f = 0; f < 3; f++) {
            ui_begin_frame(ctx, (float)width, (float)height, 0.016f);
            lg_on_frame(ctx, &app);
            cmds = ui_end_frame(ctx);
        }
        float dpi = scale > 0.25f ? scale : 1.25f;
        bool ok = vl_pvg_export_png(renderer, cmds, (float)width, (float)height, dpi, screenshot);
        ui_destroy(ctx);
        vl_pvg_destroy(renderer);
        if (ok) printf("Saved true-backdrop liquid-glass render: %s (%dx%d @ %.2fx)\n",
                       screenshot, width, height, dpi);
        return ok ? 0 : 1;
    }

#ifndef VL_LIQUID_GLASS_HEADLESS_ONLY
    vl_standalone_app_desc desc = {
        .title = "Liquid Glass Lab",
        .width = width, .height = height,
        .min_width = 980, .min_height = 680,
        .scale = scale,
        .theme = UI_THEME_DARK,
        .continuous_anim = true,
        .on_frame = lg_on_frame,
        .user_data = &app
    };
#ifdef _WIN32
    return vl_win32_standalone_run(&desc);
#else
    return vl_linux_auto_run(&desc);
#endif
#else
    fprintf(stderr, "Headless snapshot executable requires --screenshot <path.png>\\n");
    return 2;
#endif
}
