/*
 * main_pulselab.c — Pulse Lab (Reactor & Vitals · MK IV)
 *
 * Standalone zero-dependency statically linked Linux x86_64 desktop demo
 * built on Vellum UI + PlutoVG + embedded Inter/JetBrains Mono + native
 * X11/XWayland MIT-SHM. Just `chmod +x` and run — zero libraries or framework
 * installation needed.
 */

#include "vellum_standalone.h"
#include "pulselab_app.h"
#include <plutovg.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void on_pulselab_frame(ui_ctx *ctx, void *user_data) {
    pulselab_frame(ctx, (pulselab_app *)user_data);
}

/* Custom 48x48 ARGB32 window & dock icon: the glowing cyan Pulse Lab MK IV robot! */
static void render_pulselab_icon(uint32_t *out_argb, int size) {
    if (!out_argb || size <= 0) return;
    plutovg_surface_t *surf = plutovg_surface_create_for_data(
        (uint8_t *)out_argb, size, size, size * 4);
    if (!surf) return;
    memset(out_argb, 0, (size_t)size * (size_t)size * 4u);
    plutovg_canvas_t *cv = plutovg_canvas_create(surf);
    float s = (float)size / 48.0f;
    plutovg_canvas_scale(cv, s, s);

    /* Deep space navy squircle tile with cyan neon border */
    plutovg_canvas_round_rect(cv, 1.5f, 1.5f, 45.0f, 45.0f, 11.5f, 11.5f);
    plutovg_canvas_set_rgba(cv, 0.035f, 0.059f, 0.110f, 1.0f);
    plutovg_canvas_fill_preserve(cv);
    plutovg_canvas_set_rgba(cv, 0.212f, 0.827f, 1.0f, 0.55f);
    plutovg_canvas_set_line_width(cv, 1.5f);
    plutovg_canvas_stroke(cv);

    /* Soft cyan radial glow behind mascot */
    plutovg_gradient_stop_t gstops[2] = {
        { 0.0f, { 0.27f, 0.85f, 1.0f, 0.45f } },
        { 1.0f, { 0.27f, 0.85f, 1.0f, 0.00f } },
    };
    plutovg_canvas_circle(cv, 24.0f, 26.0f, 20.0f);
    plutovg_canvas_set_radial_gradient(cv, 24.0f, 26.0f, 20.0f, 24.0f, 26.0f, 0.0f,
                                       PLUTOVG_SPREAD_METHOD_PAD, gstops, 2, NULL);
    plutovg_canvas_fill(cv);

    /* Antenna stem + pink bulb */
    plutovg_canvas_set_line_cap(cv, PLUTOVG_LINE_CAP_ROUND);
    plutovg_canvas_move_to(cv, 25.0f, 14.0f);
    plutovg_canvas_line_to(cv, 27.5f, 7.5f);
    plutovg_canvas_set_rgba(cv, 0.72f, 0.82f, 0.92f, 1.0f);
    plutovg_canvas_set_line_width(cv, 2.0f);
    plutovg_canvas_stroke(cv);

    plutovg_canvas_circle(cv, 27.8f, 7.2f, 3.2f);
    plutovg_canvas_set_rgba(cv, 1.0f, 0.41f, 0.77f, 1.0f);
    plutovg_canvas_fill_preserve(cv);
    plutovg_canvas_set_rgba(cv, 0.02f, 0.03f, 0.07f, 1.0f);
    plutovg_canvas_set_line_width(cv, 1.3f);
    plutovg_canvas_stroke(cv);

    /* Glossy cyan robot head */
    plutovg_gradient_stop_t hstops[2] = {
        { 0.0f, { 0.50f, 0.92f, 1.0f, 1.0f } },
        { 1.0f, { 0.14f, 0.69f, 0.95f, 1.0f } },
    };
    plutovg_canvas_round_rect(cv, 9.5f, 14.0f, 29.0f, 25.0f, 8.5f, 8.5f);
    plutovg_canvas_set_linear_gradient(cv, 10.0f, 14.0f, 38.0f, 39.0f,
                                       PLUTOVG_SPREAD_METHOD_PAD, hstops, 2, NULL);
    plutovg_canvas_fill_preserve(cv);
    plutovg_canvas_set_rgba(cv, 0.02f, 0.03f, 0.07f, 1.0f);
    plutovg_canvas_set_line_width(cv, 2.2f);
    plutovg_canvas_stroke(cv);

    /* Expressive pill eyes + mouth */
    plutovg_canvas_set_rgba(cv, 0.02f, 0.03f, 0.07f, 1.0f);
    plutovg_canvas_round_rect(cv, 19.5f, 21.0f, 3.8f, 6.8f, 1.9f, 1.9f);
    plutovg_canvas_round_rect(cv, 28.5f, 21.0f, 3.8f, 6.8f, 1.9f, 1.9f);
    plutovg_canvas_round_rect(cv, 23.0f, 31.8f, 5.6f, 2.5f, 1.2f, 1.2f);
    plutovg_canvas_fill(cv);

    plutovg_canvas_destroy(cv);
    plutovg_surface_destroy(surf);
}

static void print_help(const char *argv0) {
    printf(
        "Pulse Lab · Reactor & Vitals MK IV — Standalone Zero-Dependency C99 Demo\n"
        "Powered by Vellum UI (static x86_64 Linux build — no external libs or fonts)\n\n"
        "Usage: %s [options]\n\n"
        "Options:\n"
        "  --scale <factor>     UI DPI scale factor, e.g. 1.0, 1.25, 1.5, 2.0 (default: auto)\n"
        "  --size <WxH>         Initial logical window size (default: 1360x765)\n"
        "  --wake <0..7>        Spotlight-wake a card (e.g. 5 = VITALS)\n"
        "  --surge              Start in SURGE CORE overdrive state\n"
        "  --screenshot <png>   Render a lossless HiDPI PNG headlessly and exit\n"
        "  --test-x11 <png>     Run 24 live X11/XWayland frames, capture window PNG, exit\n"
        "  --version            Print version and build info\n"
        "  -h, --help           Show this help message\n\n"
        "Interactive controls:\n"
        "  Hover any card       Wakes the card up with spring lift, glow & live ripple\n"
        "  Click dials / orbit  Cycles OXYGEN, TORQUE, SYNC, and ORBIT operating modes\n"
        "  Drag reactor bar     Manually throttle reactor power (6%%–100%%)\n"
        "  Click heart / cells  Boost vitality plasma or set stamina battery cells\n"
        "  Click robot / NEW    Cheerful hop & sticker wiggle\n"
        "  Click header pills   Cycle UNIT bay, carrier HZ, or reset NOMINAL\n"
        "  Click style chips    Toggle CARTOON outlines, SCI-FI holo grid, or MOTION\n"
        "  Space / C / Esc      SURGE CORE / COOL DOWN / Reset nominal\n"
        "  Ctrl+= / Ctrl+-      Live HiDPI zoom in / out (Ctrl+0 resets)\n"
        "  F12                  Toggle Vellum CSS Flexbox Box-Model Inspector\n",
        argv0);
}

int main(int argc, char **argv) {
    float scale = 0.0f;
    int width = 1360, height = 765;
    int wake_card = -1;
    bool start_surge = false;
    const char *screenshot_path = NULL;
    const char *test_x11_path = NULL;

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (strcmp(a, "-h") == 0 || strcmp(a, "--help") == 0) {
            print_help(argv[0]);
            return 0;
        } else if (strcmp(a, "--version") == 0) {
            printf("Pulse Lab MK IV 1.0.0 — Built on Vellum UI (ISO C99, static x86_64 Linux)\n");
            return 0;
        } else if (strcmp(a, "--scale") == 0 && i + 1 < argc) {
            scale = strtof(argv[++i], NULL);
        } else if (strcmp(a, "--size") == 0 && i + 1 < argc) {
            if (sscanf(argv[++i], "%dx%d", &width, &height) != 2) {
                width = 1360; height = 765;
            }
        } else if (strcmp(a, "--wake") == 0 && i + 1 < argc) {
            wake_card = atoi(argv[++i]);
        } else if (strcmp(a, "--surge") == 0) {
            start_surge = true;
        } else if (strcmp(a, "--screenshot") == 0 && i + 1 < argc) {
            screenshot_path = argv[++i];
        } else if (strcmp(a, "--test-x11") == 0 && i + 1 < argc) {
            test_x11_path = argv[++i];
        } else {
            fprintf(stderr, "Unknown option: %s (try --help)\n", a);
            return 1;
        }
    }

    pulselab_app app;
    pulselab_init(&app);
    app.force_wake_card = wake_card;

    /* Headless PNG export mode (works anywhere with zero X server) */
    if (screenshot_path) {
        vl_pvg_renderer *ren = vl_pvg_create();
        if (!ren) return 1;
        ui_ctx *ctx = ui_create(&(ui_config){
            .frame_arena_size = 2u * 1024u * 1024u,
            .max_nodes = 4096u, .max_cmds = 16384u, .max_widgets = 2048u,
            .measure_text = vl_pvg_measure_text, .user_data = ren,
            .theme = UI_THEME_DARK
        });
        if (start_surge) {
            ui_input_key(ctx, UI_KEY_SPACE, true, UI_MOD_NONE);
        }
        ui_cmd_list cmds = {0};
        /* Warm up layout + settle damped springs */
        int settle_frames = (wake_card >= 0 || start_surge) ? 32 : 24;
        for (int f = 0; f < settle_frames; f++) {
            ui_begin_frame(ctx, (float)width, (float)height, 0.016f);
            float saved_t = app.time, saved_orb = app.orbit_angle;
            pulselab_frame(ctx, &app);
            if (!start_surge) {
                /* Keep orbital satellites aligned cleanly near t=0 for crisp reference shot */
                app.time = saved_t + 0.002f;
                app.orbit_angle = saved_orb;
            }
            cmds = ui_end_frame(ctx);
            if (f == 0 && start_surge) {
                ui_input_key(ctx, UI_KEY_SPACE, false, UI_MOD_NONE);
            }
        }
        float s = scale > 0.25f ? scale : 1.5f;
        bool ok = vl_pvg_export_png(ren, cmds, (float)width, (float)height, s, screenshot_path);
        ui_destroy(ctx);
        vl_pvg_destroy(ren);
        if (ok) printf("Saved %s (%dx%d @ %.2fx)\n", screenshot_path, width, height, s);
        return ok ? 0 : 1;
    }

    if (start_surge) {
        app.sys_state    = 1;
        app.surge_energy = 1.0f;
        app.reactor_pct  = 92.0f;
        app.oxy_mode     = 3;
        app.trq_mode     = 3;
        app.syn_mode     = 1;
        app.vitality     = 96.0f;
        app.bpm          = 112.0f;
        app.o2_vital     = 100;
        app.core_deg     = 84;
        app.signal_dbm   = -28.0f;
        app.stamina      = 6;
        app.status_msg   = "Reactor surging! Turbines humming at peak cheerfulness.";
    }

    vl_standalone_app_desc desc = {
        .title           = "Pulse Lab — Reactor & Vitals · MK IV",
        .wm_class_name   = "pulse-lab",
        .wm_class_title  = "Pulse Lab",
        .width           = width,
        .height          = height,
        .min_width       = 920,
        .min_height      = 580,
        .scale           = scale,
        .bg_color        = ui_hex(0x060A13),
        .theme           = UI_THEME_DARK,
        .continuous_anim = true,
        .icon_fn         = render_pulselab_icon,
        .on_frame        = on_pulselab_frame,
        .user_data       = &app,
        .max_frames      = test_x11_path ? 24 : 0,
        .exit_png        = test_x11_path
    };
#ifdef _WIN32
    return vl_win32_standalone_run(&desc);
#else
    return vl_linux_auto_run(&desc);
#endif
}
