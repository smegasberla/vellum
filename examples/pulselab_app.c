/*
 * pulselab_app.c — PULSE LAB: "Signals with a pulse." (Reactor & Vitals · MK IV)
 *
 * 100% pure ISO C99 declarative UI built on Vellum UI — showcasing CSS Flexbox,
 * 2D box transforms (tilted stickers + spring card hover wake-up), tracked
 * micro-typography (letter_spacing), volumetric radial glows, arbitrary Bezier
 * path clipping (sloshing liquid inside a beating cartoon heart), rounded
 * annular ring-wedge dials, interactive segmented bars, and 60fps spring motion.
 */

#include "pulselab_app.h"

#define PL_PI  3.14159265358979323846f
#define PL_TAU 6.28318530717958647692f

/* Freestanding-safe fast math helpers (works with both -lm and -nostdlib WASM!) */
static float pl_absf(float x) { return x < 0.0f ? -x : x; }
static float pl_minf(float a, float b) { return a < b ? a : b; }
static float pl_maxf(float a, float b) { return a > b ? a : b; }
static float pl_clampf(float x, float lo, float hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

static float pl_wrap_pi(float x) {
    while (x >  PL_PI) x -= PL_TAU;
    while (x < -PL_PI) x += PL_TAU;
    return x;
}

static float pl_sinf(float x) {
    x = pl_wrap_pi(x);
    float x2 = x * x;
    return x * (1.0f - x2 * (1.0f / 6.0f - x2 * (1.0f / 120.0f - x2 * (1.0f / 5040.0f))));
}

static float pl_cosf(float x) {
    return pl_sinf(x + PL_PI * 0.5f);
}

/* ============================================================================
 * COLOR TOKENS (Cartoon · Sci-Fi · Motion Palette)
 * ========================================================================= */

#define COL_BG_DEEP      ui_hex(0x060A13)
#define COL_CARD_TOP     ui_hex(0x101626)
#define COL_CARD_BOT     ui_hex(0x0B101D)
#define COL_CARD_AWAKE   ui_hex(0x131B2E)
#define COL_SUBCARD_BG   ui_hex(0x090E1A)
#define COL_BORDER       ui_hex(0x233148)
#define COL_BORDER_SUB   ui_hex(0x1A263A)
#define COL_INK          ui_hex(0x050811)

#define COL_TEXT_HI      ui_hex(0xF8FAFC)
#define COL_TEXT_LABEL   ui_hex(0x8FA3BE)
#define COL_TEXT_MUTED   ui_hex(0x6D819C)
#define COL_TEXT_DIM     ui_hex(0x556882)

#define COL_CYAN         ui_hex(0x36D3FF)
#define COL_CYAN_HI      ui_hex(0xB8F3FF)
#define COL_CYAN_DEEP    ui_hex(0x149CE0)

#define COL_MINT         ui_hex(0x3BE49D)
#define COL_MINT_HI      ui_hex(0xBAFAD9)
#define COL_MINT_DEEP    ui_hex(0x17B274)
#define COL_GREEN_OK     ui_hex(0x4ADE80)

#define COL_PINK         ui_hex(0xFF69C4)
#define COL_PINK_HI      ui_hex(0xFFD6EF)
#define COL_PINK_DEEP    ui_hex(0xD4439B)

#define COL_GOLD         ui_hex(0xFFBC4C)
#define COL_GOLD_HI      ui_hex(0xFFF0B3)
#define COL_GOLD_DEEP    ui_hex(0xD9871E)

#define COL_SEG_OFF      ui_hex(0x2B3446)
#define COL_SEG_OFF_RIM  ui_hex(0x566278)

/* ============================================================================
 * MODE PRESETS FOR THE 4 TOP DIALS
 * ========================================================================= */

typedef struct dial_preset {
    int         value;
    int         segs;      /* Active segments out of 10 */
    const char *status;
    const char *delta;
    bool        warn;
} dial_preset;

static const dial_preset OXY_PRESETS[4] = {
    {  77,  8, "NOMINAL",   "+3",  false },
    {  94,  9, "ENRICHED",  "+9",  false },
    {  58,  6, "ECO FLOW",  "-4",  true  },
    { 100, 10, "MAX PURGE", "+14", false },
};

static const dial_preset TRQ_PRESETS[4] = {
    { 56,  6, "NOMINAL",   "+10", false },
    { 82,  8, "HIGH LOAD", "+24", false },
    { 31,  3, "IDLE SPIN", "-8",  true  },
    { 98, 10, "OVERDRIVE", "+36", false },
};

static const dial_preset SYN_PRESETS[4] = {
    {  92,  9, "NOMINAL",    "+1", false },
    { 100, 10, "PHASE LOCK", "+4", false },
    {  69,  7, "DRIFTING",   "-5", true  },
    {  84,  8, "HARMONIC",   "+6", false },
};

typedef struct orbit_preset {
    const char *tag;
    float       dist_kkm;
    const char *status;
    const char *lock_pct;
    float       speed;
} orbit_preset;

static const orbit_preset ORB_PRESETS[4] = {
    { "L4",  12.4f, "TRACKING", "98.2%", 0.38f },
    { "L2",  18.9f, "DEEP LOCK","99.4%", 0.65f },
    { "L1",   8.6f, "SOLAR SYN","97.6%", 0.95f },
    { "LEO",  4.2f, "FAST PASS","99.9%", 1.45f },
};

static const char *const UNIT_NAMES[4] = { "UNIT 07", "UNIT 08", "UNIT 09", "UNIT 01" };
static const char *const HZ_NAMES[3]   = { "30 HZ",   "60 HZ",   "120 HZ"  };
static const float       HZ_SPEED[3]   = { 1.0f,      1.45f,     2.05f     };

/* ============================================================================
 * INITIALIZATION & ACTIONS
 * ========================================================================= */

void pulselab_init(pulselab_app *app) {
    if (!app) return;
    *app = (pulselab_app){
        .time            = 0.0f,
        .beat_phase      = 0.0f,
        .sys_state       = 0,
        .surge_energy    = 0.0f,
        .unit_idx        = 0,
        .hz_idx          = 0,
        .chip_cartoon    = true,
        .chip_scifi      = true,
        .chip_motion     = true,
        .oxy_mode        = 0,
        .trq_mode        = 0,
        .syn_mode        = 0,
        .orb_mode        = 0,
        .orbit_angle     = 0.0f,
        .reactor_pct     = 56.0f,
        .vitality        = 74.0f,
        .bpm             = 72.0f,
        .o2_vital        = 98,
        .core_deg        = 72,
        .signal_dbm      = -42.0f,
        .signal_boost    = 0.0f,
        .stamina         = 4,
        .force_wake_card = -1,
        .status_msg      = "All systems cheerful."
    };
}

static void pl_trigger_surge(pulselab_app *app) {
    app->sys_state    = 1;
    app->surge_energy = 1.0f;
    app->reactor_pct  = pl_minf(100.0f, app->reactor_pct < 82.0f ? 92.0f : 100.0f);
    app->oxy_mode     = 3;
    app->trq_mode     = 3;
    app->syn_mode     = 1;
    app->vitality     = 96.0f;
    app->bpm          = 112.0f;
    app->o2_vital     = 100;
    app->core_deg     = 84;
    app->signal_dbm   = -28.0f;
    app->signal_boost = 1.0f;
    app->stamina      = 6;
    app->robot_hop    = 1.0f;
    app->badge_kick   = 1.0f;
    app->status_msg   = "Reactor surging! Turbines humming at peak cheerfulness.";
}

static void pl_trigger_cooldown(pulselab_app *app) {
    if (app->sys_state == 1) {
        /* Step back from surge to crisp nominal baseline */
        app->sys_state    = 0;
        app->reactor_pct  = 56.0f;
        app->oxy_mode     = 0;
        app->trq_mode     = 0;
        app->syn_mode     = 0;
        app->vitality     = 74.0f;
        app->bpm          = 72.0f;
        app->o2_vital     = 98;
        app->core_deg     = 72;
        app->signal_dbm   = -42.0f;
        app->stamina      = 4;
        app->status_msg   = "All systems cheerful.";
    } else {
        /* Enter serene cryo cool-down mode */
        app->sys_state    = 2;
        app->reactor_pct  = pl_maxf(18.0f, app->reactor_pct - 24.0f);
        app->oxy_mode     = 2;
        app->trq_mode     = 2;
        app->vitality     = 64.0f;
        app->bpm          = 54.0f;
        app->o2_vital     = 97;
        app->core_deg     = 61;
        app->signal_dbm   = -48.0f;
        app->stamina      = pl_maxf(2, app->stamina - 1);
        app->status_msg   = "Cryo louvers open — reactor purring in whisper-quiet mode.";
    }
}

/* Heartbeat lub-dub envelope (0..1) from phase in [0..1) */
static float pl_heartbeat(float phase) {
    float p = phase - (float)(int)phase;
    if (p < 0.0f) p += 1.0f;
    float lub = 0.0f, dub = 0.0f;
    if (p < 0.14f) {
        float u = p / 0.14f;
        lub = pl_sinf(u * PL_PI);
    } else if (p > 0.20f && p < 0.34f) {
        float u = (p - 0.20f) / 0.14f;
        dub = 0.62f * pl_sinf(u * PL_PI);
    }
    return lub + dub;
}

/* ============================================================================
 * 1. FULL-VIEWPORT SCI-FI GRID + VOLUMETRIC NEBULA + FLOATING FIREFLIES
 * ========================================================================= */

static void draw_backdrop(pulselab_app *app, float vw, float vh) {
    UI_BOX(.position = UI_POS_ABSOLUTE, .left = 0, .top = 0,
           .width = UI_PX(vw), .height = UI_PX(vh)) {
        ui_canvas cv = ui_canvas_begin_ex("pl_bg", UI_PX(vw), UI_PX(vh), true, UI_CURSOR_DEFAULT);
        (void)cv;

        /* Deep space base fill */
        ui_canvas_rect((ui_rect){ 0, 0, vw, vh }, UI_RADIUS(0), COL_BG_DEEP);

        if (app->chip_scifi) {
            /* Subtle ambient radial cyan wash at top-left and bottom-right corners */
            ui_canvas_glow(52.0f, 56.0f, 130.0f, UI_RGBA(56, 214, 255, 58));
            ui_canvas_glow(vw * 0.54f, vh * 0.68f, 340.0f,
                           UI_RGBA(186, 88, 162, (uint8_t)(28 + (int)(app->surge_energy * 26.0f))));
            ui_canvas_glow(vw - 88.0f, vh - 32.0f, 155.0f,
                           UI_RGBA(56, 214, 255, (uint8_t)(72 + (int)(app->surge_energy * 48.0f))));

            /* Crisp blueprint sci-fi coordinate grid (42px pitch) */
            float step = 42.0f;
            ui_color grid_col  = UI_RGBA(34, 118, 152, 46);
            ui_color major_col = UI_RGBA(46, 148, 188, 62);
            int idx = 0;
            for (float x = 28.0f; x < vw; x += step, idx++) {
                ui_canvas_line(x, 0.0f, x, vh, 1.0f, (idx % 4 == 0) ? major_col : grid_col);
            }
            idx = 0;
            for (float y = 24.0f; y < vh; y += step, idx++) {
                ui_canvas_line(0.0f, y, vw, y, 1.0f, (idx % 4 == 0) ? major_col : grid_col);
            }
        }

        /* Soft drifting bioluminescent firefly orbs */
        static const float FX[6] = { 0.340f, 0.635f, 0.825f, 0.185f, 0.495f, 0.765f };
        static const float FY[6] = { 0.215f, 0.268f, 0.082f, 0.605f, 0.145f, 0.585f };
        static const float FR[6] = { 16.0f,  22.0f,  24.0f,  14.0f,  13.0f,  15.0f  };
        float t = app->time;
        for (int i = 0; i < 6; i++) {
            float ph = (float)i * 1.37f;
            float ox = app->chip_motion ? pl_sinf(t * 0.48f + ph) * 14.0f : 0.0f;
            float oy = app->chip_motion ? pl_cosf(t * 0.39f + ph * 1.3f) * 10.0f : 0.0f;
            float pulse = 0.78f + 0.22f * pl_sinf(t * 1.7f + ph);
            float x = vw * FX[i] + ox;
            float y = vh * FY[i] + oy;
            float r = FR[i] * pulse;
            ui_canvas_glow(x, y, r, UI_RGBA(115, 242, 206, (uint8_t)(66.0f * pulse)));
            ui_canvas_circle(x, y, r * 0.17f, UI_RGBA(212, 255, 242, (uint8_t)(165.0f * pulse)), 0.0f, UI_COLOR_NONE);
        }

        ui_canvas_end();
    }
}

/* ============================================================================
 * 2. CUTE CARTOON ROBOT MASCOT (Eye-Tracking + Blinking + Antenna Glow!)
 * ========================================================================= */

static void draw_robot_mascot(pulselab_app *app) {
    ui_canvas cv = ui_canvas_begin_ex("pl_robot", UI_PX(54), UI_PX(54), false, UI_CURSOR_POINTER);
    if (cv.clicked) {
        app->robot_hop  = 1.0f;
        app->badge_kick = 0.8f;
        app->status_msg = "BEEP-BOOP! MK IV mascot reports 100% good vibes.";
    }

    float t = app->time;
    float hover_s = ui_spring("rob_hov", cv.hovered ? 1.08f : 1.0f, 380.0f, 20.0f);
    float hop_y   = -pl_sinf(app->robot_hop * PL_PI) * 7.0f;
    float bob_y   = (app->chip_motion ? pl_sinf(t * 2.2f) * 1.4f : 0.0f) + hop_y;
    float tilt    = (cv.hovered ? -5.0f : -3.0f) + pl_sinf(app->robot_hop * PL_TAU) * 8.0f;

    float cx = 26.0f, cy = 30.0f + bob_y;

    /* Luminous soft cyan volumetric halo behind robot head */
    if (app->chip_scifi) {
        ui_canvas_glow(cx - 1.0f, cy - 1.0f, 52.0f, UI_RGBA(72, 212, 255, 118));
        ui_canvas_glow(cx,        cy,        30.0f, UI_RGBA(145, 238, 255, 110));
    }

    ui_canvas_transform_push(cx, cy, hover_s, tilt);

    /* Antenna stem + glowing bubblegum-pink bulb */
    float ant_sway = app->chip_motion ? pl_sinf(t * 3.6f) * 1.8f : 0.0f;
    float ax0 = cx + 2.0f, ay0 = cy - 15.0f;
    float ax1 = cx + 4.0f + ant_sway, ay1 = cy - 23.0f;
    ui_canvas_line(ax0, ay0, ax1, ay1, 2.2f, COL_INK);
    ui_canvas_line(ax0, ay0, ax1, ay1, 1.3f, ui_hex(0x94A3B8));
    ui_canvas_glow(ax1, ay1, 8.5f, UI_RGBA(255, 105, 196, 155));
    ui_canvas_circle(ax1, ay1, 3.3f, COL_PINK, app->chip_cartoon ? 1.4f : 0.8f, COL_INK);
    ui_canvas_circle(ax1 - 0.9f, ay1 - 0.9f, 1.0f, ui_hex(0xFFEAF7), 0.0f, UI_COLOR_NONE);

    /* 3D rounded isometric robot head shadow/side bevel */
    ui_rect head = { cx - 17.5f, cy - 14.5f, 35.0f, 30.0f };
    ui_corners hrad = UI_RADIUS4(10.0f, 11.0f, 10.0f, 9.0f);
    ui_gradient hgrad = ui_linear_gradient(145.0f, ui_hex(0x7BE8FF), ui_hex(0x23AEF0));
    ui_canvas_rect_grad(head, hrad, hgrad);

    /* Left 3D shaded cheek partition */
    ui_canvas_clip_rect(head, hrad);
    ui_canvas_rect((ui_rect){ head.x - 2.0f, head.y, 9.5f, head.h }, UI_RADIUS(0), UI_RGBA(12, 112, 178, 88));
    ui_canvas_line(head.x + 7.5f, head.y + 3.0f, head.x + 7.5f, head.y + head.h - 3.0f,
                   1.2f, UI_RGBA(6, 20, 40, 90));
    /* Forehead glossy cartoon highlight pill */
    if (app->chip_cartoon) {
        ui_canvas_rect((ui_rect){ head.x + 10.5f, head.y + 2.6f, 18.0f, 3.6f },
                       UI_RADIUS(2.0f), UI_RGBA(255, 255, 255, 125));
    }
    ui_canvas_clip_pop();

    /* Crisp dark cartoon ink outline */
    ui_canvas_border(head, hrad, app->chip_cartoon ? 2.2f : 1.3f, COL_INK);

    /* Subtle eye tracking toward mouse cursor + periodic blink */
    float dx = pl_clampf((cv.mouse.x - (cv.rect.x + cx)) * 0.004f, -1.6f, 1.8f);
    float dy = pl_clampf((cv.mouse.y - (cv.rect.y + cy)) * 0.004f, -1.2f, 1.4f);
    float blink_cycle = t - (float)((int)(t / 3.8f)) * 3.8f;
    bool blinking = app->chip_motion && (blink_cycle > 3.55f && blink_cycle < 3.70f);

    float ex_l = cx - 2.2f + dx, ex_r = cx + 8.2f + dx;
    float ey   = cy - 1.5f + dy;
    if (blinking) {
        ui_canvas_line(ex_l - 2.2f, ey, ex_l + 2.2f, ey, 2.0f, COL_INK);
        ui_canvas_line(ex_r - 2.2f, ey, ex_r + 2.2f, ey, 2.0f, COL_INK);
    } else {
        ui_canvas_rect((ui_rect){ ex_l - 2.1f, ey - 4.2f, 4.2f, 7.6f }, UI_RADIUS(2.1f), COL_INK);
        ui_canvas_rect((ui_rect){ ex_r - 2.1f, ey - 4.2f, 4.2f, 7.6f }, UI_RADIUS(2.1f), COL_INK);
        /* Tiny white anime eye sparkles */
        ui_canvas_circle(ex_l - 0.5f, ey - 2.0f, 1.0f, UI_COLOR_WHITE, 0.0f, UI_COLOR_NONE);
        ui_canvas_circle(ex_r - 0.5f, ey - 2.0f, 1.0f, UI_COLOR_WHITE, 0.0f, UI_COLOR_NONE);
    }

    /* Mouth: cute pill at rest, cheerful curved grin when hovered or surging! */
    float mx = cx + 3.0f + dx * 0.5f, my = cy + 7.8f + dy * 0.4f;
    if (cv.hovered || app->sys_state == 1 || app->robot_hop > 0.05f) {
        ui_canvas_arc(mx, my - 1.5f, 3.8f, 0.22f, PL_PI - 0.22f, 2.1f, COL_INK, true);
    } else {
        ui_canvas_rect((ui_rect){ mx - 3.2f, my - 1.4f, 6.4f, 2.8f }, UI_RADIUS(1.4f), COL_INK);
    }

    ui_canvas_transform_pop();
    ui_canvas_end();
}

/* ============================================================================
 * 3. HEADER STATUS PILL & STYLE TAG CHIP HELPERS
 * ========================================================================= */

static bool draw_header_pill(const char *id, const char *label, bool with_dot, ui_color dot_col) {
    ui_response r = ui_row_begin(&(ui_box_desc){
        .id          = id,
        .height      = UI_PX(30),
        .padding     = UI_PAD(0, 13),
        .gap         = 7,
        .align       = UI_ALIGN_CENTER,
        .bg          = UI_RGBA(11, 18, 32, 225),
        .border      = UI_BORDER(1.15f, ui_hex(0x2B3E59)),
        .radius      = UI_RADIUS(15),
        .interactive = true,
        .cursor      = UI_CURSOR_POINTER,
        .transition  = 0.15f,
        .hover       = { .bg = ui_hex(0x132038), .border_color = ui_alpha(COL_CYAN, 0.65f) }
    });
    if (with_dot) {
        ui_canvas dc = ui_canvas_begin_ex("dot", UI_PX(12), UI_PX(12), false, UI_CURSOR_POINTER);
        (void)dc;
        ui_canvas_glow(6.0f, 6.0f, 16.0f, ui_alpha(dot_col, 0.65f));
        ui_canvas_circle(6.0f, 6.0f, 3.8f, dot_col, 0.0f, UI_COLOR_NONE);
        ui_canvas_circle(5.2f, 5.2f, 1.4f, ui_alpha(UI_COLOR_WHITE, 0.75f), 0.0f, UI_COLOR_NONE);
        ui_canvas_end();
    }
    ui_text_ex(label, .size = 9.0f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.45f,
               .color = ui_hex(0xDCE7F5), .wrap = UI_WRAP_NONE);
    ui_box_end();
    return r.clicked;
}

static void draw_style_chip(const char *id, const char *label, bool *active,
                            pulselab_app *app, const char *msg_on, const char *msg_off) {
    bool on = *active;
    ui_response r = ui_row_begin(&(ui_box_desc){
        .id          = id,
        .height      = UI_PX(23),
        .padding     = UI_PAD(0, 10),
        .align       = UI_ALIGN_CENTER,
        .bg          = on ? UI_RGBA(13, 21, 36, 235) : UI_RGBA(8, 12, 22, 180),
        .border      = UI_BORDER(1.1f, on ? ui_hex(0x2E415C) : ui_hex(0x1A2536)),
        .radius      = UI_RADIUS(5),
        .interactive = true,
        .cursor      = UI_CURSOR_POINTER,
        .transition  = 0.14f,
        .hover       = { .border_color = COL_CYAN, .bg = ui_hex(0x14223A),
                         .translate_y = -1.5f, .has_translate_y = true }
    });
    ui_text_ex(label, .size = 8.5f, .weight = UI_WEIGHT_SEMIBOLD, .letter_spacing = 1.4f,
               .color = on ? ui_hex(0x95A9C4) : ui_hex(0x4E607A), .wrap = UI_WRAP_NONE);
    ui_box_end();
    if (r.clicked) {
        *active = !(*active);
        app->status_msg = (*active) ? msg_on : msg_off;
    }
}

/* ============================================================================
 * 4. WAKE-ON-HOVER SCI-FI CARD SHELL (Spring Lift + Accent Glow + Z-Pop!)
 * ========================================================================= */

static float pl_card_begin(const char *id, ui_size w, ui_size h, ui_color accent,
                           float pad, bool force_wake, bool *out_clicked) {
    /* Peek previous-frame hover via retained spring */
    ui_rect prev = ui_lookup_rect_str(id);
    ui_vec2 mp   = ui_mouse_pos();
    bool over = force_wake ||
                (prev.w > 0.0f && mp.x >= prev.x && mp.x <= prev.x + prev.w &&
                 mp.y >= prev.y && mp.y <= prev.y + prev.h);

    float wake = ui_spring(ui_fmt("%s_wk", id), over ? 1.0f : 0.0f, 320.0f, 24.0f);
    wake = pl_clampf(wake, 0.0f, 1.15f);
    float wc = pl_clampf(wake, 0.0f, 1.0f);

    ui_color bcol = ui_mix(COL_BORDER, ui_mix(ui_hex(0x3D5275), accent, 0.48f), wc);
    ui_gradient bg_grad = ui_linear_gradient(180.0f,
        ui_mix(COL_CARD_TOP, COL_CARD_AWAKE, wc),
        ui_mix(COL_CARD_BOT, ui_hex(0x0E1425), wc));

    ui_shadow sh = {
        .offset_x  = 0.0f,
        .offset_y  = 6.0f + wc * 10.0f,
        .blur      = 16.0f + wc * 14.0f,
        .spread    = 0.0f,
        .color     = UI_RGBA(2, 4, 10, (uint8_t)(155 + (int)(wc * 75.0f))),
        .offset_y2 = 0.0f,
        .blur2     = wc > 0.05f ? (14.0f * wc) : 0.0f,
        .color2    = ui_alpha(accent, 0.16f * wc)
    };

    ui_response r = ui_col_begin(&(ui_box_desc){
        .id          = id,
        .width       = w,
        .height      = h,
        .padding     = UI_PAD_ALL(pad),
        .justify     = UI_JUSTIFY_BETWEEN,
        .gradient    = bg_grad,
        .border      = UI_BORDER(1.15f + 0.35f * wc, bcol),
        .radius      = UI_RADIUS(14.0f),
        .shadow      = sh,
        .translate_y = -6.5f * wake,
        .scale       = 1.0f + 0.012f * wake,
        .z_index     = (wake > 0.08f) ? (int16_t)15 : (int16_t)0,
        .interactive = (out_clicked != NULL),
        .cursor      = (out_clicked != NULL) ? UI_CURSOR_POINTER : UI_CURSOR_AUTO
    });
    if (out_clicked) *out_clicked = r.clicked;
    return wc;
}

static void pl_card_end(void) {
    ui_box_end();
}

/* ============================================================================
 * 5. GLOSSY 10-SEGMENT CARTOON RADIAL DIAL (OXYGEN, TORQUE, SYNC)
 * ========================================================================= */

static void draw_dial_badge_icon(int kind, ui_color col) {
    if (kind == 0) {
        /* Crisp O₂ chemical formula with true subscript 2 */
        UI_ROW(.align = UI_ALIGN_END, .gap = 0.5f) {
            ui_text_ex("O", .size = 13.0f, .weight = UI_WEIGHT_BOLD, .color = col, .wrap = UI_WRAP_NONE);
            ui_text_ex("2", .size = 8.5f,  .weight = UI_WEIGHT_BOLD, .color = col, .wrap = UI_WRAP_NONE);
        }
    } else if (kind == 1) {
        /* Torque circular rotation arrow icon */
        ui_canvas ic = ui_canvas_begin_ex("trq_ico", UI_PX(16), UI_PX(16), false, UI_CURSOR_POINTER);
        (void)ic;
        ui_canvas_arc(8.0f, 8.5f, 5.2f, -PL_PI * 0.35f, PL_PI * 1.25f, 1.6f, col, true);
        ui_canvas_line(10.8f, 3.5f, 13.4f, 4.2f, 1.5f, col);
        ui_canvas_line(10.8f, 3.5f, 10.2f, 6.2f, 1.5f, col);
        ui_canvas_end();
    } else {
        /* Sync diamond + center core dot icon */
        ui_canvas ic = ui_canvas_begin_ex("syn_ico", UI_PX(16), UI_PX(16), false, UI_CURSOR_POINTER);
        (void)ic;
        ui_path_op dm[5] = {
            { UI_PATH_MOVE, 8.0f, 2.5f, 0,0,0,0 },
            { UI_PATH_LINE, 13.5f, 8.0f, 0,0,0,0 },
            { UI_PATH_LINE, 8.0f, 13.5f, 0,0,0,0 },
            { UI_PATH_LINE, 2.5f, 8.0f, 0,0,0,0 },
            { UI_PATH_CLOSE, 0,0,0,0,0,0 }
        };
        ui_canvas_path(dm, 5, 1.4f, col, false);
        ui_canvas_circle(8.0f, 8.0f, 1.6f, col, 0.0f, UI_COLOR_NONE);
        ui_canvas_end();
    }
}

static void draw_segment_dial_card(
    pulselab_app *app, const char *id, const char *title, int icon_kind,
    const char *unit, const dial_preset *preset,
    ui_color col_main, ui_color col_hi, ui_color col_deep,
    bool force_wake, int *mode_io, const char *cycle_msg)
{
    bool card_clicked = false;
    float wake = pl_card_begin(id, UI_GROW(1.0f), UI_FILL, col_main, 16.0f, force_wake, &card_clicked);

    /* Top header row */
    UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        ui_text_ex(title, .size = 9.5f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.6f,
                   .color = ui_mix(COL_TEXT_LABEL, COL_TEXT_HI, wake * 0.5f), .wrap = UI_WRAP_NONE);
        draw_dial_badge_icon(icon_kind, col_main);
    }

    /* Animated value & segment count via damped harmonic springs! */
    float anim_val  = ui_spring(ui_fmt("%s_v", id), (float)preset->value, 220.0f, 22.0f);
    float anim_segs = ui_spring(ui_fmt("%s_s", id), (float)preset->segs,  240.0f, 20.0f);

    /* Center 10-segment cartoon radial dial */
    ui_canvas cv = ui_canvas_begin_ex(ui_fmt("%s_cv", id), UI_FILL, UI_GROW(1.0f), false, UI_CURSOR_POINTER);
    if (cv.clicked || card_clicked) {
        *mode_io = (*mode_io + 1) & 3;
        app->status_msg = cycle_msg;
    }

    float w = cv.rect.w > 10.0f ? cv.rect.w : 240.0f;
    float h = cv.rect.h > 10.0f ? cv.rect.h : 176.0f;
    float cx = w * 0.5f, cy = h * 0.5f;
    float r_outer = pl_minf(w, h) * 0.455f;
    if (r_outer > 82.0f) r_outer = 82.0f;
    if (r_outer < 46.0f) r_outer = 46.0f;
    float r_inner = r_outer * 0.615f;
    float r_bezel = r_outer + 5.5f;

    /* Ambient neon halo behind active dial */
    if (app->chip_scifi) {
        float breath = app->chip_motion ? (0.86f + 0.14f * pl_sinf(app->time * 2.4f + (float)icon_kind * 1.4f)) : 1.0f;
        ui_canvas_glow(cx, cy, r_outer * (1.28f + 0.18f * wake),
                       ui_alpha(col_main, (0.16f + 0.18f * wake + 0.10f * app->surge_energy) * breath));
    }

    /* Recessed circular dark bezel housing + subtle metallic outer & inner rings */
    ui_canvas_circle(cx, cy, r_bezel, ui_hex(0x060A12), 1.4f,
                     ui_mix(ui_hex(0x27364E), col_main, 0.25f + 0.35f * wake));
    ui_canvas_circle(cx, cy, r_inner - 4.5f, ui_hex(0x0A101D), 1.1f,
                     ui_alpha(col_main, 0.24f + 0.22f * wake));

    /* 10 chunky rounded wedge segments clockwise from 12 o'clock (-PI/2) */
    const int NSEG = 10;
    float step_a = PL_TAU / (float)NSEG;
    float gap_a  = 0.068f; /* Crisp dark cartoon separation gap between wedges */

    for (int s = 0; s < NSEG; s++) {
        float a0 = -PL_PI * 0.5f + (float)s * step_a + gap_a * 0.5f;
        float a1 = -PL_PI * 0.5f + (float)(s + 1) * step_a - gap_a * 0.5f;

        /* Smooth fractional activation for spring transitions + subtle wake ripple */
        float lit = pl_clampf(anim_segs - (float)s, 0.0f, 1.0f);
        float pop = 0.0f;
        if (lit > 0.5f && app->chip_motion && (wake > 0.1f || app->surge_energy > 0.1f)) {
            float wave = pl_sinf(app->time * 5.0f - (float)s * 0.55f);
            pop = pl_maxf(0.0f, wave) * (2.2f * wake + 1.8f * app->surge_energy);
        }

        float ri = r_inner;
        float ro = r_outer + pop;

        ui_path_op seg_ops[40];
        uint32_t nop = ui_build_ring_segment(seg_ops, 40, cx, cy, ri, ro, a0, a1, 5.2f);
        if (nop == 0) continue;

        if (lit <= 0.04f) {
            /* Inactive dark slate cartoon segment */
            ui_canvas_path(seg_ops, nop, 0.0f, COL_SEG_OFF, true);
            ui_canvas_path(seg_ops, nop, app->chip_cartoon ? 1.8f : 1.1f, COL_SEG_OFF_RIM, false);
        } else {
            /* Soft per-segment neon glow at midpoint */
            if (app->chip_scifi) {
                float am = (a0 + a1) * 0.5f;
                float rm = (ri + ro) * 0.5f;
                ui_canvas_glow(cx + pl_cosf(am) * rm, cy + pl_sinf(am) * rm,
                               (ro - ri) * 0.95f, ui_alpha(col_main, 0.24f * lit));
            }

            /* Vibrant glossy gradient body blended smoothly from inactive state */
            ui_color body_a = ui_mix(COL_SEG_OFF, ui_mix(col_main, col_hi, 0.32f), lit);
            ui_color body_b = ui_mix(COL_SEG_OFF, ui_mix(col_main, col_deep, 0.22f), lit);
            ui_gradient sgrad = ui_linear_gradient(145.0f, body_a, body_b);
            ui_rect sb = { cx - ro, cy - ro, ro * 2.0f, ro * 2.0f };
            ui_canvas_path_grad(seg_ops, nop, sgrad, sb);

            /* Cartoon glossy white inner crescent highlight along outer/inner curve */
            if (app->chip_cartoon && lit > 0.35f) {
                ui_path_op hi_ops[40];
                uint32_t nh = ui_build_ring_segment(
                    hi_ops, 40, cx, cy, ro - (ro - ri) * 0.34f, ro - 2.6f,
                    a0 + 0.035f, a1 - 0.035f, 2.8f);
                if (nh > 0) {
                    ui_canvas_path(hi_ops, nh, 0.0f, ui_alpha(UI_COLOR_WHITE, 0.24f * lit), true);
                }
            }

            /* Bright pastel luminous inner-edge rim (signature cartoon-scifi look!) */
            ui_color rim = ui_mix(COL_SEG_OFF_RIM, col_hi, lit);
            ui_canvas_path(seg_ops, nop, app->chip_cartoon ? 2.1f : 1.2f, rim, false);
        }
    }

    /* Crisp center numeric readout + unit */
    int disp_val = (int)(anim_val + 0.5f);
    ui_canvas_text_centered(cx, cy - 5.0f, ui_fmt("%d", disp_val),
                            UI_FONT_SANS, 29.0f, UI_WEIGHT_BOLD, 0.0f, COL_TEXT_HI);
    ui_canvas_text_centered(cx, cy + 17.5f, unit,
                            UI_FONT_SANS, 8.2f, UI_WEIGHT_BOLD, 1.5f, COL_TEXT_MUTED);

    ui_canvas_end();

    /* Bottom status & delta footer row */
    UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        ui_text_ex(preset->status, .size = 9.0f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.45f,
                   .color = preset->warn ? COL_GOLD : COL_GREEN_OK, .wrap = UI_WRAP_NONE);
        ui_text_ex(preset->delta, .size = 9.5f, .weight = UI_WEIGHT_SEMIBOLD,
                   .family = UI_FONT_MONO, .color = COL_TEXT_LABEL, .wrap = UI_WRAP_NONE);
    }

    pl_card_end();
}

/* ============================================================================
 * 6. ORBIT LAGRANGE TRACKING RADAR CARD
 * ========================================================================= */

static void draw_orbit_card(pulselab_app *app, bool force_wake) {
    const orbit_preset *op = &ORB_PRESETS[app->orb_mode & 3];
    bool card_clicked = false;
    float wake = pl_card_begin("card_orb", UI_GROW(0.73f), UI_FILL, COL_GOLD, 16.0f, force_wake, &card_clicked);

    UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        ui_text_ex("ORBIT", .size = 9.5f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.6f,
                   .color = ui_mix(COL_TEXT_LABEL, COL_TEXT_HI, wake * 0.5f), .wrap = UI_WRAP_NONE);
        ui_text_ex(op->tag, .size = 10.0f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.0f,
                   .color = COL_GOLD, .wrap = UI_WRAP_NONE);
    }

    float anim_dist = ui_spring("orb_dist", op->dist_kkm, 200.0f, 22.0f);

    ui_canvas cv = ui_canvas_begin_ex("orb_cv", UI_FILL, UI_GROW(1.0f), false, UI_CURSOR_POINTER);
    if (cv.clicked || card_clicked) {
        app->orb_mode = (app->orb_mode + 1) & 3;
        app->status_msg = "Orbital beacon locked onto new Lagrange vector.";
    }

    float w = cv.rect.w > 10.0f ? cv.rect.w : 185.0f;
    float h = cv.rect.h > 10.0f ? cv.rect.h : 176.0f;
    float cx = w * 0.5f, cy = h * 0.5f;
    float r_ring = pl_minf(w, h) * 0.415f;
    if (r_ring > 68.0f) r_ring = 68.0f;
    float r_core = r_ring * 0.53f;

    /* 12 subtle orbital waypoint dots around the track */
    for (int i = 0; i < 12; i++) {
        float a = -PL_PI * 0.5f + (float)i * (PL_TAU / 12.0f);
        float dx = cx + pl_cosf(a) * r_ring;
        float dy = cy + pl_sinf(a) * r_ring;
        ui_canvas_circle(dx, dy, 1.6f, ui_hex(0x3B4C66), 0.0f, UI_COLOR_NONE);
    }
    /* Faint dashed-feel orbital hairline on wake */
    if (wake > 0.04f) {
        ui_canvas_arc(cx, cy, r_ring, 0.0f, PL_TAU, 1.0f, ui_alpha(COL_GOLD, 0.22f * wake), false);
    }

    /* 4 glowing golden relay satellites at cardinal orbital slots (rotating smoothly!) */
    float rot = app->orbit_angle;
    for (int i = 0; i < 4; i++) {
        float a = -PL_PI * 0.5f + (float)i * (PL_PI * 0.5f) + rot;
        float sx = cx + pl_cosf(a) * r_ring;
        float sy = cy + pl_sinf(a) * r_ring;
        ui_canvas_glow(sx, sy, 14.0f, UI_RGBA(255, 184, 72, 130));
        ui_canvas_circle(sx, sy, 4.4f, COL_GOLD, 0.0f, UI_COLOR_NONE);
        ui_canvas_circle(sx, sy, 2.0f, COL_GOLD_HI, 0.0f, UI_COLOR_NONE);
    }

    /* Primary locked golden probe with wide solar bloom halo & crisp dark-inked core */
    float pa = 0.34f + rot * 1.35f;
    float px = cx + pl_cosf(pa) * (r_ring * 0.96f);
    float py = cy + pl_sinf(pa) * (r_ring * 0.96f);
    ui_canvas_glow(px, py, 30.0f + wake * 6.0f, UI_RGBA(255, 188, 76, 175));
    ui_canvas_circle(px, py, 4.6f, COL_GOLD_HI, app->chip_cartoon ? 1.8f : 1.1f, COL_INK);

    /* Central translucent amber gravity-well sphere + distance readout */
    ui_canvas_glow(cx, cy, r_core * 1.45f, UI_RGBA(245, 166, 48, 65));
    ui_gradient cgrad = ui_radial_gradient(UI_RGBA(215, 145, 45, 62), UI_RGBA(92, 60, 20, 42));
    ui_canvas_rect_grad((ui_rect){ cx - r_core, cy - r_core, r_core * 2.0f, r_core * 2.0f },
                        UI_RADIUS(r_core), cgrad);
    ui_canvas_circle(cx, cy, r_core, UI_COLOR_NONE, 1.25f,
                     ui_mix(ui_hex(0x9E6F2B), COL_GOLD, 0.35f + 0.45f * wake));

    int whole = (int)anim_dist;
    int tenth = (int)((anim_dist - (float)whole) * 10.0f + 0.5f);
    if (tenth >= 10) { whole++; tenth = 0; }
    ui_canvas_text_centered(cx, cy - 5.0f, ui_fmt("%d.%d", whole, tenth),
                            UI_FONT_SANS, 18.5f, UI_WEIGHT_BOLD, 0.0f, COL_TEXT_HI);
    ui_canvas_text_centered(cx, cy + 12.0f, "k KM",
                            UI_FONT_SANS, 7.8f, UI_WEIGHT_BOLD, 1.3f, ui_hex(0xBCA07A));

    ui_canvas_end();

    UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        ui_text_ex(op->status, .size = 9.0f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.45f,
                   .color = COL_GREEN_OK, .wrap = UI_WRAP_NONE);
        ui_text_ex(op->lock_pct, .size = 9.5f, .weight = UI_WEIGHT_SEMIBOLD,
                   .family = UI_FONT_MONO, .color = COL_TEXT_LABEL, .wrap = UI_WRAP_NONE);
    }

    pl_card_end();
}

/* ============================================================================
 * 7. REACTOR CORE CARD (Interactive 18-Cell Glossy Fuel Bar + 3 Metric Boxes)
 * ========================================================================= */

static void draw_submetric_box(const char *label, const char *val, ui_size w) {
    UI_COL(.width = w, .padding = UI_PAD(9, 12), .gap = 3,
           .bg = COL_SUBCARD_BG, .border = UI_BORDER(1.0f, COL_BORDER_SUB),
           .radius = UI_RADIUS(9)) {
        ui_text_ex(label, .size = 7.8f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.2f,
                   .color = COL_TEXT_DIM, .wrap = UI_WRAP_NONE);
        ui_text_ex(val, .size = 13.5f, .weight = UI_WEIGHT_BOLD,
                   .color = COL_TEXT_HI, .wrap = UI_WRAP_NONE);
    }
}

static void draw_reactor_card(pulselab_app *app, bool force_wake) {
    float wake = pl_card_begin("card_reactor", UI_GROW(1.13f), UI_FILL, COL_MINT, 18.0f, force_wake, NULL);

    const char *st_lbl = (app->sys_state == 1) ? "SURGING" : (app->sys_state == 2 ? "COOLING" : "STABLE");
    ui_color    st_col = (app->sys_state == 1) ? COL_CYAN  : (app->sys_state == 2 ? ui_hex(0x7DD3FC) : COL_GREEN_OK);

    UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        ui_text_ex("REACTOR CORE", .size = 9.5f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.6f,
                   .color = ui_mix(COL_TEXT_LABEL, COL_TEXT_HI, wake * 0.5f), .wrap = UI_WRAP_NONE);
        ui_text_ex(st_lbl, .size = 9.0f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.4f,
                   .color = st_col, .wrap = UI_WRAP_NONE);
    }

    float anim_pct = ui_spring("rc_pct", app->reactor_pct, 210.0f, 22.0f);
    anim_pct = pl_clampf(anim_pct, 0.0f, 100.0f);
    int pct_int = (int)(anim_pct + 0.5f);

    /* Big percentage readout: "56 %" */
    UI_ROW(.align = UI_ALIGN_CENTER, .gap = 5) {
        ui_text_ex(ui_fmt("%d", pct_int), .size = 34.0f, .weight = UI_WEIGHT_BOLD,
                   .line_height = 1.05f, .color = COL_TEXT_HI, .wrap = UI_WRAP_NONE);
        ui_text_ex("%", .size = 11.5f, .weight = UI_WEIGHT_BOLD,
                   .color = COL_MINT, .wrap = UI_WRAP_NONE);
    }

    /* Interactive 18-cell glossy cartoon segmented power bar (click or drag!) */
    ui_canvas cv = ui_canvas_begin_ex("rc_bar", UI_FILL, UI_PX(38), false, UI_CURSOR_EW_RESIZE);
    float bw = cv.rect.w > 20.0f ? cv.rect.w : 380.0f;
    float bh = cv.rect.h > 10.0f ? cv.rect.h : 38.0f;

    if (cv.held && cv.rect.w > 10.0f) {
        float rel = pl_clampf((cv.mouse.x - cv.rect.x) / cv.rect.w, 0.06f, 1.0f);
        app->reactor_pct = (float)(int)(rel * 100.0f + 0.5f);
        app->sys_state   = (app->reactor_pct > 80.0f) ? 1 : (app->reactor_pct < 38.0f ? 2 : 0);
        app->bpm         = 52.0f + app->reactor_pct * 0.42f;
        app->vitality    = pl_clampf(48.0f + app->reactor_pct * 0.46f, 30.0f, 99.0f);
        app->status_msg  = "Manual throttle engaged — reactor core responding smoothly.";
    }

    const int CELLS = 18;
    float pad = 3.0f, gap = 4.0f;
    ui_canvas_rect((ui_rect){ 0, 0, bw, bh }, UI_RADIUS(8.0f), ui_hex(0x060A12));
    ui_canvas_border((ui_rect){ 0, 0, bw, bh }, UI_RADIUS(8.0f), 1.0f, ui_hex(0x182336));

    float cw = (bw - pad * 2.0f - gap * (float)(CELLS - 1)) / (float)CELLS;
    float ch = bh - pad * 2.0f;
    float lit_cells = (anim_pct / 100.0f) * (float)CELLS;

    /* Ambient green glow across lit span */
    if (app->chip_scifi && lit_cells > 0.5f) {
        float lit_w = pl_minf(bw, lit_cells * (cw + gap));
        ui_canvas_glow(lit_w * 0.5f, bh * 0.5f, lit_w * 0.52f, UI_RGBA(59, 228, 157, 42));
    }

    for (int i = 0; i < CELLS; i++) {
        float cx = pad + (float)i * (cw + gap);
        float cy = pad;
        ui_rect cr = { cx, cy, cw, ch };
        float lit = pl_clampf(lit_cells - (float)i, 0.0f, 1.0f);

        if (lit <= 0.08f) {
            ui_gradient off_g = ui_linear_gradient(180.0f, ui_hex(0x3A4458), ui_hex(0x283142));
            ui_canvas_rect_grad(cr, UI_RADIUS(4.5f), off_g);
            if (app->chip_cartoon) {
                ui_canvas_rect((ui_rect){ cx + 1.5f, cy + 1.5f, cw - 3.0f, 4.0f },
                               UI_RADIUS(2.0f), UI_RGBA(255, 255, 255, 22));
            }
            ui_canvas_border(cr, UI_RADIUS(4.5f), 1.0f, COL_INK);
        } else {
            float shimmer = (app->chip_motion && (wake > 0.05f || app->surge_energy > 0.05f))
                ? (0.92f + 0.08f * pl_sinf(app->time * 6.0f - (float)i * 0.42f))
                : 1.0f;
            ui_color top_c = ui_mix(ui_hex(0x344052), ui_hex(0x7CF7C4), lit * shimmer);
            ui_color bot_c = ui_mix(ui_hex(0x283142), ui_hex(0x28CE88), lit);
            ui_canvas_rect_grad(cr, UI_RADIUS(4.5f), ui_linear_gradient(180.0f, top_c, bot_c));
            if (app->chip_cartoon) {
                ui_canvas_rect((ui_rect){ cx + 1.5f, cy + 1.5f, cw - 3.0f, 5.5f },
                               UI_RADIUS(2.2f), ui_alpha(UI_COLOR_WHITE, 0.36f * lit));
            }
            ui_canvas_border(cr, UI_RADIUS(4.5f), 1.1f, ui_mix(COL_INK, COL_MINT_HI, 0.35f * lit));
        }
    }
    ui_canvas_end();

    /* Dynamic reactor telemetry sub-cards (exact 4.2 GW / 1,204 K / 0.38 at default 56%!) */
    float gw   = anim_pct * (4.2f / 56.0f);
    int   gw_i = (int)gw;
    int   gw_d = (int)((gw - (float)gw_i) * 10.0f + 0.5f);
    if (gw_d >= 10) { gw_i++; gw_d = 0; }

    int temp_k = 560 + (int)(anim_pct * (644.0f / 56.0f) + 0.5f);
    const char *temp_str = (temp_k >= 1000)
        ? ui_fmt("%d,%03d K", temp_k / 1000, temp_k % 1000)
        : ui_fmt("%d K", temp_k);

    int flux_h = (int)(anim_pct * (38.0f / 56.0f) + 0.5f);
    const char *flux_str = ui_fmt("%d.%02d", flux_h / 100, flux_h % 100);

    UI_ROW(.width = UI_FILL, .gap = 10) {
        draw_submetric_box("OUTPUT",    ui_fmt("%d.%d GW", gw_i, gw_d), UI_GROW(1.0f));
        draw_submetric_box("CORE TEMP", temp_str,                       UI_GROW(1.1f));
        draw_submetric_box("FLUX",      flux_str,                       UI_GROW(0.82f));
    }

    pl_card_end();
}

/* ============================================================================
 * 8. VITALS CARD (Beating Liquid-Filled Cartoon Heart + Stats + 16-Bar Pulse EQ)
 * ========================================================================= */

static uint32_t build_heart_path(ui_path_op out[8], float cx, float cy, float s) {
    /* Classic plump cartoon heart centered at (cx, cy), half-width ~s, height ~1.82*s */
    float top_dip = cy - s * 0.48f;
    float bot_tip = cy + s * 0.92f;
    out[0] = (ui_path_op){ UI_PATH_MOVE,  cx,            bot_tip, 0, 0, 0, 0 };
    /* Left lower cheek up to left outer bulge */
    out[1] = (ui_path_op){ UI_PATH_CUBIC, cx - s * 0.18f, cy + s * 0.72f,
                                          cx - s * 1.04f, cy + s * 0.22f,
                                          cx - s * 1.00f, cy - s * 0.30f };
    /* Left top lobe arching into center cleft */
    out[2] = (ui_path_op){ UI_PATH_CUBIC, cx - s * 0.96f, cy - s * 0.92f,
                                          cx - s * 0.16f, cy - s * 0.94f,
                                          cx,             top_dip };
    /* Right top lobe arching out to right bulge */
    out[3] = (ui_path_op){ UI_PATH_CUBIC, cx + s * 0.16f, cy - s * 0.94f,
                                          cx + s * 0.96f, cy - s * 0.92f,
                                          cx + s * 1.00f, cy - s * 0.30f };
    /* Right lower cheek tapering crisply to bottom point */
    out[4] = (ui_path_op){ UI_PATH_CUBIC, cx + s * 1.04f, cy + s * 0.22f,
                                          cx + s * 0.18f, cy + s * 0.72f,
                                          cx,             bot_tip };
    out[5] = (ui_path_op){ UI_PATH_CLOSE, 0, 0, 0, 0, 0, 0 };
    return 6;
}

static void draw_vital_kv(const char *k, const char *v, bool o2_sub) {
    UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        if (o2_sub) {
            UI_ROW(.align = UI_ALIGN_END, .gap = 0.5f) {
                ui_text_ex("O", .size = 8.5f, .weight = UI_WEIGHT_BOLD, .color = COL_TEXT_MUTED, .wrap = UI_WRAP_NONE);
                ui_text_ex("2", .size = 6.5f, .weight = UI_WEIGHT_BOLD, .color = COL_TEXT_MUTED, .wrap = UI_WRAP_NONE);
            }
        } else {
            ui_text_ex(k, .size = 8.2f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.25f,
                       .color = COL_TEXT_MUTED, .wrap = UI_WRAP_NONE);
        }
        ui_text_ex(v, .size = 9.5f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 0.6f,
                   .color = COL_TEXT_HI, .wrap = UI_WRAP_NONE);
    }
}

static void draw_vitals_card(pulselab_app *app, bool force_wake) {
    float wake = pl_card_begin("card_vitals", UI_GROW(1.02f), UI_FILL, COL_PINK, 18.0f, force_wake, NULL);

    float anim_vit = ui_spring("vt_val", app->vitality, 200.0f, 22.0f);
    float anim_bpm = ui_spring("vt_bpm", app->bpm,      180.0f, 22.0f);
    float beat     = app->chip_motion ? pl_heartbeat(app->beat_phase) : 0.0f;

    /* Header: VITALS ... ♥ 72 BPM */
    UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        ui_text_ex("VITALS", .size = 9.5f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.6f,
                   .color = ui_mix(COL_TEXT_LABEL, COL_TEXT_HI, wake * 0.5f), .wrap = UI_WRAP_NONE);
        UI_ROW(.align = UI_ALIGN_CENTER, .gap = 5) {
            ui_canvas hc = ui_canvas_begin_ex("bpm_h", UI_PX(12), UI_PX(12), false, UI_CURSOR_DEFAULT);
            (void)hc;
            ui_path_op mini_h[8];
            uint32_t mn = build_heart_path(mini_h, 6.0f, 6.2f, 4.4f * (1.0f + 0.14f * beat));
            ui_canvas_path(mini_h, mn, 0.0f, COL_PINK, true);
            ui_canvas_end();
            ui_text_ex(ui_fmt("%d BPM", (int)(anim_bpm + 0.5f)),
                       .size = 9.0f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.1f,
                       .color = COL_PINK, .wrap = UI_WRAP_NONE);
        }
    }

    /* Center split: Sculpted Liquid Heart on left + Vitality stats on right */
    UI_ROW(.width = UI_FILL, .gap = 16, .align = UI_ALIGN_CENTER) {
        ui_canvas hc = ui_canvas_begin_ex("vt_heart", UI_PX(124), UI_PX(112), false, UI_CURSOR_POINTER);
        if (hc.clicked) {
            app->vitality   = (app->vitality > 90.0f) ? 74.0f : pl_minf(99.0f, app->vitality + 11.0f);
            app->bpm        = 60.0f + (app->vitality - 50.0f) * 0.85f;
            app->status_msg = "Heart vessel topped up with fresh strawberry plasma!";
        }

        float hcx = 62.0f, hcy = 58.0f;
        float hs  = 49.0f;
        float hscale = 1.0f + beat * (0.055f + 0.03f * wake);

        if (app->chip_scifi) {
            ui_canvas_glow(hcx, hcy + 6.0f, 64.0f,
                           ui_alpha(COL_PINK, 0.20f + 0.15f * wake + 0.12f * beat));
        }

        ui_canvas_transform_push(hcx, hcy, hscale, 0.0f);

        ui_path_op hops[8];
        uint32_t hn = build_heart_path(hops, hcx, hcy, hs);

        /* Dark sculpted glass heart reservoir */
        ui_canvas_path(hops, hn, 0.0f, ui_hex(0x211D33), true);

        /* Clip animated sloshing pink liquid strictly inside the Bezier heart! */
        ui_canvas_clip_path(hops, hn);

        /* Subtle glass top-lobe reflections in empty chamber */
        ui_canvas_circle(hcx - hs * 0.48f, hcy - hs * 0.34f, hs * 0.40f,
                         UI_RGBA(255, 190, 235, 14), 1.0f, UI_RGBA(255, 190, 235, 22));
        ui_canvas_circle(hcx + hs * 0.48f, hcy - hs * 0.34f, hs * 0.40f,
                         UI_RGBA(255, 190, 235, 14), 1.0f, UI_RGBA(255, 190, 235, 22));

        float fill_frac = pl_clampf(anim_vit / 100.0f, 0.08f, 0.98f);
        float y_top = hcy - hs * 0.82f;
        float y_bot = hcy + hs * 0.92f;
        float level_y = y_bot - fill_frac * (y_bot - y_top);

        /* Smooth sinusoidal sloshing liquid wave */
        ui_path_op wave[20];
        uint32_t wn = 0;
        float x0 = hcx - hs * 1.15f, x1 = hcx + hs * 1.15f;
        float amp = app->chip_motion ? (2.2f + 2.5f * wake + 2.0f * beat) : 0.0f;
        wave[wn++] = (ui_path_op){ UI_PATH_MOVE, x0, y_bot + 10.0f, 0,0,0,0 };
        for (int k = 0; k <= 14; k++) {
            float u = (float)k / 14.0f;
            float wx = x0 + (x1 - x0) * u;
            float wy = level_y + pl_sinf(u * PL_TAU * 1.1f + app->time * 3.8f) * amp;
            wave[wn++] = (ui_path_op){ UI_PATH_LINE, wx, wy, 0,0,0,0 };
        }
        wave[wn++] = (ui_path_op){ UI_PATH_LINE, x1, y_bot + 10.0f, 0,0,0,0 };
        wave[wn++] = (ui_path_op){ UI_PATH_CLOSE, 0,0,0,0,0,0 };

        ui_gradient lgrad = ui_linear_gradient(180.0f, ui_hex(0xFF74CC), ui_hex(0xF64CB6));
        ui_canvas_path_grad(wave, wn, lgrad, (ui_rect){ x0, level_y - 6.0f, x1 - x0, y_bot - level_y + 12.0f });

        /* Crisp luminous white-pink liquid meniscus surface line */
        for (int k = 0; k < 14; k++) {
            float u0 = (float)k / 14.0f, u1 = (float)(k + 1) / 14.0f;
            float wx0 = x0 + (x1 - x0) * u0, wx1 = x0 + (x1 - x0) * u1;
            float wy0 = level_y + pl_sinf(u0 * PL_TAU * 1.1f + app->time * 3.8f) * amp;
            float wy1 = level_y + pl_sinf(u1 * PL_TAU * 1.1f + app->time * 3.8f) * amp;
            ui_canvas_line(wx0, wy0, wx1, wy1, 1.8f, ui_hex(0xFFD9F2));
        }

        /* Cute diagonal white glass specular reflection inside left lobe */
        if (app->chip_cartoon) {
            ui_canvas_line(hcx - hs * 0.58f, level_y + 4.0f,
                           hcx - hs * 0.44f, level_y - 4.0f, 3.0f, UI_RGBA(255, 255, 255, 195));
        }

        ui_canvas_clip_pop();

        /* Crisp sculpted dark ink outline around heart vessel */
        ui_canvas_path(hops, hn, app->chip_cartoon ? 2.4f : 1.4f, COL_INK, false);
        ui_canvas_transform_pop();
        ui_canvas_end();

        /* Right vitality readout + key-value table */
        const char *mood = (app->sys_state == 1) ? "HYPED"
                         : (app->sys_state == 2) ? "CHILL" : "CALM";

        UI_COL(.width = UI_GROW(1.0f), .gap = 7) {
            UI_COL(.gap = 2) {
                ui_text_ex(ui_fmt("%d", (int)(anim_vit + 0.5f)),
                           .size = 28.0f, .weight = UI_WEIGHT_BOLD, .line_height = 1.05f,
                           .color = COL_TEXT_HI, .wrap = UI_WRAP_NONE);
                ui_text_ex("VITALITY", .size = 8.0f, .weight = UI_WEIGHT_BOLD,
                           .letter_spacing = 1.4f, .color = COL_TEXT_MUTED, .wrap = UI_WRAP_NONE);
            }
            UI_BOX(.width = UI_FILL, .height = UI_PX(1), .bg = ui_hex(0x1F2D44)) {}
            draw_vital_kv("O2",   ui_fmt("%d%%", app->o2_vital), true);
            draw_vital_kv("CORE", ui_fmt("%d\xC2\xB0", app->core_deg), false);
            draw_vital_kv("MOOD", mood, false);
        }
    }

    /* Bottom 16-bar symmetric pink cartoon pulse equalizer */
    ui_canvas eq = ui_canvas_begin_ex("vt_eq", UI_FILL, UI_PX(38), false, UI_CURSOR_DEFAULT);
    float ew = eq.rect.w > 20.0f ? eq.rect.w : 340.0f;
    float eh = eq.rect.h > 10.0f ? eq.rect.h : 38.0f;
    static const float BASE_EQ[16] = {
        0.17f, 0.17f, 0.25f, 0.32f, 0.72f, 1.00f, 0.52f, 0.22f,
        0.62f, 0.82f, 0.36f, 0.20f, 0.30f, 0.20f, 0.32f, 0.20f
    };
    float egap = 4.5f;
    float bw = (ew - egap * 15.0f) / 16.0f;
    float mid_y = eh * 0.52f;

    for (int i = 0; i < 16; i++) {
        float amp = BASE_EQ[i];
        if (app->chip_motion) {
            float env = 1.0f - pl_absf(((float)i - 6.5f) / 9.5f) * 0.50f;
            float osc = 0.76f + 0.28f * pl_cosf(app->time * (4.4f + app->surge_energy * 3.5f) - (float)i * 0.65f);
            amp = BASE_EQ[i] * osc + beat * 0.18f * env;
            amp = pl_clampf(amp, 0.16f, 1.0f);
        }
        float bh = pl_maxf(5.5f, amp * eh);
        float bx = (float)i * (bw + egap);
        float by = mid_y - bh * 0.5f;

        if (app->chip_scifi && amp > 0.55f) {
            ui_canvas_glow(bx + bw * 0.5f, mid_y, bh * 0.65f, UI_RGBA(255, 105, 196, 52));
        }
        ui_gradient bgrad = ui_linear_gradient(180.0f, ui_hex(0xFF8CD3), ui_hex(0xBF488E));
        ui_canvas_rect_grad((ui_rect){ bx, by, bw, bh }, UI_RADIUS(3.5f), bgrad);
        if (app->chip_cartoon && bh > 8.0f) {
            ui_canvas_rect((ui_rect){ bx + 1.5f, by + 1.2f, bw - 3.0f, 2.5f },
                           UI_RADIUS(1.2f), UI_RGBA(255, 235, 248, 130));
        }
        ui_canvas_border((ui_rect){ bx, by, bw, bh }, UI_RADIUS(3.5f), 0.9f, COL_INK);
    }
    ui_canvas_end();

    pl_card_end();
}

/* ============================================================================
 * 9. RIGHT STACKED COLUMN: SIGNAL UPLINK + STAMINA BATTERY PACK
 * ========================================================================= */

static void draw_signal_card(pulselab_app *app, bool force_wake) {
    bool clicked = false;
    float wake = pl_card_begin("card_signal", UI_FILL, UI_GROW(1.04f), COL_CYAN, 15.0f, force_wake, &clicked);

    float dbm = ui_spring("sig_dbm", app->signal_dbm, 200.0f, 22.0f);
    UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        ui_text_ex("SIGNAL", .size = 9.5f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.6f,
                   .color = ui_mix(COL_TEXT_LABEL, COL_TEXT_HI, wake * 0.5f), .wrap = UI_WRAP_NONE);
        ui_text_ex(ui_fmt("%d dBm", (int)(dbm - 0.5f)), .size = 9.0f, .weight = UI_WEIGHT_SEMIBOLD,
                   .family = UI_FONT_MONO, .color = COL_TEXT_LABEL, .wrap = UI_WRAP_NONE);
    }

    ui_canvas cv = ui_canvas_begin_ex("sig_cv", UI_FILL, UI_PX(34), false, UI_CURSOR_POINTER);
    if (cv.clicked || clicked) {
        app->signal_dbm   = (app->signal_dbm > -35.0f) ? -42.0f : -31.0f;
        app->signal_boost = 1.0f;
        app->status_msg   = "Subspace uplink pinged — crystal-clear telemetry lock.";
    }

    float sw = cv.rect.w > 20.0f ? cv.rect.w : 210.0f;
    float sh = cv.rect.h > 10.0f ? cv.rect.h : 34.0f;
    ui_canvas_rect((ui_rect){ 0, 0, sw, sh }, UI_RADIUS(7.0f), ui_hex(0x060A12));
    ui_canvas_border((ui_rect){ 0, 0, sw, sh }, UI_RADIUS(7.0f), 1.0f, ui_hex(0x182538));

    if (app->chip_scifi) {
        ui_canvas_glow(sw * 0.5f, sh * 0.5f, sw * 0.45f, UI_RGBA(54, 211, 255, 48));
    }

    static const float SBAR[11] = {
        0.74f, 0.96f, 0.72f, 0.80f, 0.94f, 0.68f, 0.86f, 0.88f, 0.66f, 0.82f, 0.86f
    };
    const int NB = 11;
    float pad = 4.0f, gap = 3.5f;
    float bw = (sw - pad * 2.0f - gap * (float)(NB - 1)) / (float)NB;
    float max_h = sh - pad * 2.0f;

    for (int i = 0; i < NB; i++) {
        float h_frac = SBAR[i];
        if (app->chip_motion) {
            float wv = pl_sinf(app->time * 4.6f + (float)i * 0.92f);
            h_frac = pl_clampf(SBAR[i] + wv * (0.12f + 0.12f * wake + 0.14f * app->signal_boost), 0.38f, 1.0f);
        }
        float bh = h_frac * max_h;
        float bx = pad + (float)i * (bw + gap);
        float by = pad + (max_h - bh) * 0.5f;

        ui_gradient g = ui_linear_gradient(180.0f, ui_hex(0x98F0FF), ui_hex(0x1DA8E8));
        ui_canvas_rect_grad((ui_rect){ bx, by, bw, bh }, UI_RADIUS(2.8f), g);
        if (app->chip_cartoon) {
            ui_canvas_rect((ui_rect){ bx + 1.0f, by + 1.0f, bw - 2.0f, 4.0f },
                           UI_RADIUS(1.5f), UI_RGBA(255, 255, 255, 145));
        }
    }
    ui_canvas_end();

    UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        ui_text_ex("UPLINK", .size = 8.2f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.4f,
                   .color = COL_TEXT_MUTED, .wrap = UI_WRAP_NONE);
        ui_text_ex("LOCKED", .size = 8.8f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.4f,
                   .color = COL_GREEN_OK, .wrap = UI_WRAP_NONE);
    }

    pl_card_end();
}

static void draw_stamina_card(pulselab_app *app, bool force_wake) {
    float wake = pl_card_begin("card_stamina", UI_FILL, UI_GROW(0.96f), COL_GOLD, 15.0f, force_wake, NULL);

    UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        ui_text_ex("STAMINA", .size = 9.5f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.6f,
                   .color = ui_mix(COL_TEXT_LABEL, COL_TEXT_HI, wake * 0.5f), .wrap = UI_WRAP_NONE);
        UI_ROW(.align = UI_ALIGN_CENTER, .gap = 4) {
            ui_icon(UI_ICON_ZAP, 11.5f, COL_GOLD);
            ui_text_ex(ui_fmt("%d/6", app->stamina), .size = 9.5f, .weight = UI_WEIGHT_BOLD,
                       .letter_spacing = 0.8f, .color = COL_GOLD, .wrap = UI_WRAP_NONE);
        }
    }

    float anim_st = ui_spring("stam_v", (float)app->stamina, 240.0f, 20.0f);

    /* Cartoon 6-cell battery capsule with positive terminal nub (click to set cells!) */
    ui_canvas cv = ui_canvas_begin_ex("stam_cv", UI_FILL, UI_PX(32), false, UI_CURSOR_POINTER);
    float sw = cv.rect.w > 20.0f ? cv.rect.w : 210.0f;
    float sh = cv.rect.h > 10.0f ? cv.rect.h : 32.0f;
    float body_w = sw - 7.0f;

    if (cv.clicked && body_w > 10.0f) {
        float rel = (cv.mouse.x - cv.rect.x) / body_w;
        int pick = (int)(rel * 6.0f) + 1;
        pick = pick < 1 ? 1 : (pick > 6 ? 6 : pick);
        app->stamina = (pick == app->stamina) ? ((app->stamina % 6) + 1) : pick;
        app->status_msg = (app->stamina == 6)
            ? "Battery pack at 6/6 — full golden charge!"
            : "Stamina cells rebalanced.";
    }

    /* Battery casing + positive right terminal nub */
    ui_canvas_rect((ui_rect){ 0, 1.0f, body_w, sh - 2.0f }, UI_RADIUS(7.0f), ui_hex(0x070C16));
    ui_canvas_border((ui_rect){ 0, 1.0f, body_w, sh - 2.0f }, UI_RADIUS(7.0f), 1.3f,
                     ui_mix(ui_hex(0x364760), COL_GOLD, 0.35f * wake));
    ui_canvas_rect((ui_rect){ body_w + 2.0f, sh * 0.5f - 5.5f, 3.8f, 11.0f },
                   UI_RADIUS(1.8f), ui_hex(0x526480));

    float pad = 4.5f, gap = 4.0f;
    float cw = (body_w - pad * 2.0f - gap * 5.0f) / 6.0f;
    float ch = sh - 2.0f - pad * 2.0f;

    for (int i = 0; i < 6; i++) {
        float cx = pad + (float)i * (cw + gap);
        float cy = 1.0f + pad;
        float lit = pl_clampf(anim_st - (float)i, 0.0f, 1.0f);
        ui_rect cr = { cx, cy, cw, ch };

        if (lit <= 0.08f) {
            ui_canvas_rect(cr, UI_RADIUS(3.5f), ui_hex(0x2B3547));
            ui_canvas_border(cr, UI_RADIUS(3.5f), 0.9f, COL_INK);
        } else {
            if (app->chip_scifi) {
                ui_canvas_glow(cx + cw * 0.5f, cy + ch * 0.5f, cw * 0.7f, ui_alpha(COL_GOLD, 0.25f * lit));
            }
            ui_gradient g = ui_linear_gradient(180.0f, ui_hex(0xFFE082), ui_hex(0xEE9D24));
            ui_canvas_rect_grad(cr, UI_RADIUS(3.5f), g);
            if (app->chip_cartoon) {
                ui_canvas_rect((ui_rect){ cx + 1.5f, cy + 1.3f, cw - 3.0f, 4.0f },
                               UI_RADIUS(1.8f), ui_alpha(UI_COLOR_WHITE, 0.42f * lit));
            }
            ui_canvas_border(cr, UI_RADIUS(3.5f), 1.0f, COL_INK);
        }
    }
    ui_canvas_end();

    pl_card_end();
}

/* ============================================================================
 * 10. FOOTER ACTION BUTTONS (COOL DOWN + GLOWING CYAN SURGE CORE)
 * ========================================================================= */

static bool draw_surge_button(pulselab_app *app) {
    ui_canvas cv = ui_canvas_begin_ex("btn_surge", UI_PX(124), UI_PX(38), false, UI_CURSOR_POINTER);
    float s = ui_spring("surge_sc", cv.held ? 0.95f : (cv.hovered ? 1.045f : 1.0f), 420.0f, 22.0f);
    float w = 124.0f, h = 38.0f;

    /* Iconic wide cyan volumetric outer glow bloom */
    if (app->chip_scifi) {
        float pulse = app->chip_motion ? (0.90f + 0.10f * pl_sinf(app->time * 3.0f)) : 1.0f;
        float boost = (cv.hovered ? 0.25f : 0.0f) + app->surge_energy * 0.30f;
        ui_canvas_glow(w * 0.5f, h * 0.5f, 88.0f * pulse,
                       ui_alpha(ui_hex(0x4AD8FF), pl_minf(0.85f, 0.48f + boost)));
        ui_canvas_glow(w * 0.5f, h * 0.5f, 52.0f,
                       ui_alpha(ui_hex(0x9EF0FF), pl_minf(0.75f, 0.36f + boost)));
    }

    ui_canvas_transform_push(w * 0.5f, h * 0.5f, s, 0.0f);
    ui_rect br = { 1.0f, 1.0f, w - 2.0f, h - 2.0f };
    ui_gradient bg = ui_linear_gradient(180.0f,
        cv.hovered ? ui_hex(0x9CF3FF) : ui_hex(0x7DEAFF),
        cv.hovered ? ui_hex(0x46D0FF) : ui_hex(0x36BEF4));
    ui_canvas_rect_grad(br, UI_RADIUS(10.0f), bg);

    if (app->chip_cartoon) {
        ui_canvas_rect((ui_rect){ 5.0f, 3.0f, w - 10.0f, 6.0f },
                       UI_RADIUS(3.0f), UI_RGBA(255, 255, 255, 115));
    }
    ui_canvas_border(br, UI_RADIUS(10.0f), app->chip_cartoon ? 1.8f : 1.1f, ui_hex(0x07263A));
    ui_canvas_border((ui_rect){ 2.5f, 2.5f, w - 5.0f, h - 5.0f },
                     UI_RADIUS(8.5f), 1.0f, UI_RGBA(224, 251, 255, 165));

    ui_canvas_text_centered(w * 0.5f, h * 0.5f + 0.5f, "SURGE CORE",
                            UI_FONT_SANS, 9.2f, UI_WEIGHT_BOLD, 1.35f, ui_hex(0x072436));
    ui_canvas_transform_pop();
    ui_canvas_end();
    return cv.clicked;
}

/* ============================================================================
 * MAIN DECLARATIVE PULSE LAB FRAME
 * ========================================================================= */

void pulselab_frame(ui_ctx *ctx, pulselab_app *app) {
    if (!ctx || !app) return;

    /* Advance procedural sci-fi motion clocks from actual clamped frame dt */
    ui_stats fst = ui_get_stats(ctx);
    float dt = (fst.dt > 0.0001f && fst.dt <= 0.1f) ? fst.dt : (1.0f / 60.0f);

    /* Quick keyboard controls: Space = Surge Core, C = Cool Down, Esc = Nominal Reset */
    if (!ui_wants_keyboard(ctx)) {
        uint32_t mods = ui_modifiers();
        if (mods == UI_MOD_NONE) {
            if (ui_key_pressed(UI_KEY_SPACE))  pl_trigger_surge(app);
            if (ui_key_pressed(UI_KEY_C))      pl_trigger_cooldown(app);
            if (ui_key_pressed(UI_KEY_ESCAPE)) {
                pulselab_init(app);
                app->status_msg = "Nominal telemetry restored. All systems cheerful.";
            }
        }
    }

    float spd = HZ_SPEED[app->hz_idx % 3];
    if (app->chip_motion) {
        app->time        += dt * spd;
        app->beat_phase  += dt * (app->bpm / 60.0f);
        app->orbit_angle += dt * ORB_PRESETS[app->orb_mode & 3].speed * (1.0f + app->surge_energy * 0.8f);
    }
    if (app->robot_hop    > 0.0f) app->robot_hop    = pl_maxf(0.0f, app->robot_hop    - dt * 2.2f);
    if (app->badge_kick   > 0.0f) app->badge_kick   = pl_maxf(0.0f, app->badge_kick   - dt * 2.0f);
    if (app->signal_boost > 0.0f) app->signal_boost = pl_maxf(0.0f, app->signal_boost - dt * 1.4f);
    if (app->sys_state != 1 && app->surge_energy > 0.0f) {
        app->surge_energy = pl_maxf(0.0f, app->surge_energy - dt * 1.5f);
    }

    /* Full-window responsive Flexbox container */
    UI_COL(.id = "pl_root", .width = UI_FILL, .height = UI_FILL,
           .padding = UI_PAD4(18, 28, 16, 28), .gap = 14,
           .bg = COL_BG_DEEP) {

        ui_rect root_r = ui_lookup_rect_str("pl_root");
        float vw = root_r.w > 100.0f ? root_r.w : 1320.0f;
        float vh = root_r.h > 100.0f ? root_r.h : 760.0f;

        /* Layer 0: Blueprint grid + ambient glows + drifting fireflies */
        draw_backdrop(app, vw, vh);

        /* Layer 1: Top Header Bar (Robot Mascot + PULSE LAB ... Status Pills) */
        UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
            UI_ROW(.align = UI_ALIGN_CENTER, .gap = 12) {
                draw_robot_mascot(app);
                UI_COL(.gap = 3) {
                    ui_text_ex("PULSE LAB", .size = 12.5f, .weight = UI_WEIGHT_BOLD,
                               .letter_spacing = 2.4f, .color = COL_TEXT_HI, .wrap = UI_WRAP_NONE);
                    ui_text_ex("REACTOR & VITALS \xC2\xB7 MK IV", .size = 8.2f, .weight = UI_WEIGHT_SEMIBOLD,
                               .letter_spacing = 1.65f, .color = COL_TEXT_MUTED, .wrap = UI_WRAP_NONE);
                }
            }

            UI_ROW(.align = UI_ALIGN_CENTER, .gap = 10) {
                const char *sys_lbl = (app->sys_state == 1) ? "SURGING"
                                    : (app->sys_state == 2) ? "COOLING" : "NOMINAL";
                ui_color sys_col    = (app->sys_state == 1) ? COL_CYAN
                                    : (app->sys_state == 2) ? ui_hex(0x7DD3FC) : COL_GREEN_OK;
                if (draw_header_pill("pill_nom", sys_lbl, true, sys_col)) {
                    pulselab_init(app);
                    app->status_msg = "Nominal telemetry restored. All systems cheerful.";
                }
                if (draw_header_pill("pill_unit", UNIT_NAMES[app->unit_idx & 3], false, COL_CYAN)) {
                    app->unit_idx = (app->unit_idx + 1) & 3;
                    app->status_msg = "Switched active telemetry bay.";
                }
                if (draw_header_pill("pill_hz", HZ_NAMES[app->hz_idx % 3], false, COL_CYAN)) {
                    app->hz_idx = (app->hz_idx + 1) % 3;
                    app->status_msg = "Sampling carrier frequency updated.";
                }
            }
        }

        /* Layer 2: Hero Headline + Rotated Cartoon "NEW" Sticker + Style Chips */
        UI_COL(.width = UI_FILL, .gap = 4, .margin = UI_PAD4(2, 0, 2, 0)) {
            UI_ROW(.align = UI_ALIGN_CENTER, .gap = 14) {
                ui_text_ex("Signals with a pulse.", .size = 33.0f, .weight = UI_WEIGHT_BOLD,
                           .line_height = 1.12f, .color = COL_TEXT_HI, .wrap = UI_WRAP_NONE);

                /* Tilted golden cartoon sticker using Vellum's native CSS rotate_deg + scale! */
                float wig = pl_sinf(app->badge_kick * PL_TAU * 2.0f) * 14.0f * app->badge_kick;
                float idle_tilt = app->chip_motion ? pl_sinf(app->time * 1.9f) * 1.5f : 0.0f;
                ui_response br = ui_row_begin(&(ui_box_desc){
                    .id          = "badge_new",
                    .padding     = UI_PAD(4.5f, 10),
                    .align       = UI_ALIGN_CENTER,
                    .gradient    = ui_linear_gradient(160.0f, ui_hex(0xFFCD6B), ui_hex(0xFFB13D)),
                    .border      = UI_BORDER(app->chip_cartoon ? 1.8f : 1.0f, COL_INK),
                    .radius      = UI_RADIUS(6.0f),
                    .shadow      = ui_shadow_make(0.0f, 3.0f, 8.0f, 0.0f, UI_RGBA(0, 0, 0, 140)),
                    .rotate_deg  = 8.5f + idle_tilt + wig,
                    .scale       = 1.0f + app->badge_kick * 0.16f,
                    .interactive = true,
                    .cursor      = UI_CURSOR_POINTER,
                    .hover       = { .translate_y = -2.0f, .has_translate_y = true }
                });
                ui_text_ex("NEW", .size = 8.2f, .weight = UI_WEIGHT_BOLD, .letter_spacing = 1.35f,
                           .color = ui_hex(0x18202E), .wrap = UI_WRAP_NONE);
                ui_box_end();
                if (br.clicked) {
                    app->badge_kick = 1.0f;
                    app->robot_hop  = 0.7f;
                    app->status_msg = "Freshly forged in zero-dependency ISO C99!";
                }
            }

            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                ui_text_ex("Hover the cards to wake them up. Click a dial to cycle its mode.",
                           .size = 12.2f, .color = COL_TEXT_MUTED, .wrap = UI_WRAP_NONE);

                UI_ROW(.align = UI_ALIGN_CENTER, .gap = 8) {
                    draw_style_chip("ch_cart", "CARTOON", &app->chip_cartoon, app,
                                    "Cartoon ink outlines & specular highlights enabled.",
                                    "Minimal flat stroke mode enabled.");
                    draw_style_chip("ch_scifi", "SCI-FI", &app->chip_scifi, app,
                                    "Sci-fi holo grid & volumetric glows online.",
                                    "Holo grid & ambient glows dimmed.");
                    draw_style_chip("ch_mot", "MOTION", &app->chip_motion, app,
                                    "Live 60fps pulse motion resumed.",
                                    "Telemetry motion freeze-framed.");
                }
            }
        }

        /* Layer 3: Upper Row — 3 Glossy 10-Segment Radial Dials + Orbital Radar */
        UI_ROW(.width = UI_FILL, .height = UI_GROW(1.06f), .gap = 14) {
            draw_segment_dial_card(
                app, "card_oxy", "OXYGEN", 0, "SAT",
                &OXY_PRESETS[app->oxy_mode & 3],
                COL_CYAN, COL_CYAN_HI, COL_CYAN_DEEP,
                app->force_wake_card == 0, &app->oxy_mode,
                "Oxygen manifold cycled to next saturation profile.");

            draw_segment_dial_card(
                app, "card_trq", "TORQUE", 1, "NM",
                &TRQ_PRESETS[app->trq_mode & 3],
                COL_MINT, COL_MINT_HI, COL_MINT_DEEP,
                app->force_wake_card == 1, &app->trq_mode,
                "Flywheel torque limiter switched mode.");

            draw_segment_dial_card(
                app, "card_syn", "SYNC", 2, "%",
                &SYN_PRESETS[app->syn_mode & 3],
                COL_PINK, COL_PINK_HI, COL_PINK_DEEP,
                app->force_wake_card == 2, &app->syn_mode,
                "Harmonic phase sync recalibrated.");

            draw_orbit_card(app, app->force_wake_card == 3);
        }

        /* Layer 4: Lower Row — Reactor Core + Beating Vitals Heart + Signal/Stamina Stack */
        UI_ROW(.width = UI_FILL, .height = UI_GROW(0.98f), .gap = 14) {
            draw_reactor_card(app, app->force_wake_card == 4);
            draw_vitals_card(app,  app->force_wake_card == 5);

            UI_COL(.width = UI_GROW(0.62f), .height = UI_FILL, .gap = 12) {
                draw_signal_card(app,  app->force_wake_card == 6);
                draw_stamina_card(app, app->force_wake_card == 7);
            }
        }

        /* Layer 5: Footer Status + COOL DOWN / SURGE CORE Buttons */
        UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER,
               .margin = UI_PAD4(2, 0, 0, 0)) {
            ui_text_ex(app->status_msg, .size = 11.5f, .color = COL_TEXT_LABEL, .wrap = UI_WRAP_NONE);

            UI_ROW(.align = UI_ALIGN_CENTER, .gap = 12) {
                ui_response cd = ui_row_begin(&(ui_box_desc){
                    .id          = "btn_cool",
                    .width       = UI_PX(112),
                    .height      = UI_PX(36),
                    .justify     = UI_JUSTIFY_CENTER,
                    .align       = UI_ALIGN_CENTER,
                    .bg          = ui_hex(0x0D1524),
                    .border      = UI_BORDER(1.25f, ui_hex(0x314968)),
                    .radius      = UI_RADIUS(10.0f),
                    .interactive = true,
                    .cursor      = UI_CURSOR_POINTER,
                    .transition  = 0.14f,
                    .hover       = { .bg = ui_hex(0x142238), .border_color = COL_CYAN,
                                     .translate_y = -1.5f, .has_translate_y = true },
                    .active      = { .translate_y = 1.0f, .has_translate_y = true }
                });
                ui_text_ex("COOL DOWN", .size = 9.0f, .weight = UI_WEIGHT_BOLD,
                           .letter_spacing = 1.35f, .color = ui_hex(0xE2ECF8), .wrap = UI_WRAP_NONE);
                ui_box_end();
                if (cd.clicked) pl_trigger_cooldown(app);

                if (draw_surge_button(app)) pl_trigger_surge(app);
            }
        }
    }
}
