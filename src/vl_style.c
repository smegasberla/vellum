/*
 * vl_style.c — Color math, CSS gradients, shadows & curated design-system themes
 */

#include "vl_internal.h"

/* ============================================================================
 * COLOR UTILITIES
 * ========================================================================= */

ui_color ui_hex(uint32_t rgb) {
    return UI_RGBA((rgb >> 16) & 0xFFu, (rgb >> 8) & 0xFFu, rgb & 0xFFu, 255u);
}

ui_color ui_hexa(uint32_t rgba) {
    return UI_RGBA((rgba >> 24) & 0xFFu, (rgba >> 16) & 0xFFu, (rgba >> 8) & 0xFFu, rgba & 0xFFu);
}

static float vl_hue2rgb(float p, float q, float t) {
    if (t < 0.0f) t += 1.0f;
    if (t > 1.0f) t -= 1.0f;
    if (t < 1.0f / 6.0f) return p + (q - p) * 6.0f * t;
    if (t < 0.5f)        return q;
    if (t < 2.0f / 3.0f) return p + (q - p) * (2.0f / 3.0f - t) * 6.0f;
    return p;
}

ui_color ui_hsl(float h_deg, float s, float l, float a) {
    float h = vl_fmodf(h_deg, 360.0f);
    if (h < 0.0f) h += 360.0f;
    h /= 360.0f;
    s = vl_clampf(s, 0.0f, 1.0f);
    l = vl_clampf(l, 0.0f, 1.0f);
    a = vl_clampf(a, 0.0f, 1.0f);

    float r, g, b;
    if (s <= 0.0001f) {
        r = g = b = l;
    } else {
        float q = l < 0.5f ? l * (1.0f + s) : (l + s - l * s);
        float p = 2.0f * l - q;
        r = vl_hue2rgb(p, q, h + 1.0f / 3.0f);
        g = vl_hue2rgb(p, q, h);
        b = vl_hue2rgb(p, q, h - 1.0f / 3.0f);
    }
    return UI_RGBA(
        (uint8_t)vl_roundf(r * 255.0f),
        (uint8_t)vl_roundf(g * 255.0f),
        (uint8_t)vl_roundf(b * 255.0f),
        (uint8_t)vl_roundf(a * 255.0f)
    );
}

ui_color ui_alpha(ui_color c, float alpha_01) {
    float a = ((float)c.a / 255.0f) * vl_clampf(alpha_01, 0.0f, 1.0f);
    c.a = (uint8_t)vl_roundf(a * 255.0f);
    return c;
}

ui_color ui_mix(ui_color a, ui_color b, float t) {
    t = vl_clampf(t, 0.0f, 1.0f);
    /* If interpolating from full transparent, adopt target RGB to avoid dark fringe */
    if (a.a == 0 && b.a > 0) { a.r = b.r; a.g = b.g; a.b = b.b; }
    else if (b.a == 0 && a.a > 0) { b.r = a.r; b.g = a.g; b.b = a.b; }
    return UI_RGBA(
        (uint8_t)vl_roundf(vl_lerpf((float)a.r, (float)b.r, t)),
        (uint8_t)vl_roundf(vl_lerpf((float)a.g, (float)b.g, t)),
        (uint8_t)vl_roundf(vl_lerpf((float)a.b, (float)b.b, t)),
        (uint8_t)vl_roundf(vl_lerpf((float)a.a, (float)b.a, t))
    );
}

ui_color ui_lighten(ui_color c, float amount_01) {
    ui_color white = UI_RGBA(255, 255, 255, c.a);
    return ui_mix(c, white, vl_clampf(amount_01, 0.0f, 1.0f));
}

ui_color ui_darken(ui_color c, float amount_01) {
    ui_color black = UI_RGBA(0, 0, 0, c.a);
    return ui_mix(c, black, vl_clampf(amount_01, 0.0f, 1.0f));
}

ui_color ui_contrast_text(ui_color bg) {
    /* Perceived relative luminance (WCAG sRGB approx) */
    float lum = (0.2126f * (float)bg.r + 0.7152f * (float)bg.g + 0.0722f * (float)bg.b) / 255.0f;
    return lum > 0.58f ? ui_hex(0x0F172A) : UI_COLOR_WHITE;
}

bool ui_color_eq(ui_color a, ui_color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

/* ============================================================================
 * GRADIENTS & SHADOWS
 * ========================================================================= */

ui_gradient ui_linear_gradient(float angle_deg, ui_color from, ui_color to) {
    ui_gradient g;
    vl_memset(&g, 0, sizeof(g));
    g.type = UI_GRAD_LINEAR;
    g.angle_deg = angle_deg;
    g.stop_count = 2;
    g.stops[0] = (ui_gradient_stop){ 0.0f, from };
    g.stops[1] = (ui_gradient_stop){ 1.0f, to };
    return g;
}

ui_gradient ui_linear_gradient3(float angle_deg, ui_color c0, float mid_pos, ui_color c1, ui_color c2) {
    ui_gradient g;
    vl_memset(&g, 0, sizeof(g));
    g.type = UI_GRAD_LINEAR;
    g.angle_deg = angle_deg;
    g.stop_count = 3;
    g.stops[0] = (ui_gradient_stop){ 0.0f, c0 };
    g.stops[1] = (ui_gradient_stop){ vl_clampf(mid_pos, 0.01f, 0.99f), c1 };
    g.stops[2] = (ui_gradient_stop){ 1.0f, c2 };
    return g;
}

ui_gradient ui_radial_gradient(ui_color inner, ui_color outer) {
    ui_gradient g;
    vl_memset(&g, 0, sizeof(g));
    g.type = UI_GRAD_RADIAL;
    g.stop_count = 2;
    g.stops[0] = (ui_gradient_stop){ 0.0f, inner };
    g.stops[1] = (ui_gradient_stop){ 1.0f, outer };
    return g;
}

ui_shadow ui_shadow_make(float ox, float oy, float blur, float spread, ui_color color) {
    ui_shadow s;
    vl_memset(&s, 0, sizeof(s));
    s.offset_x = ox;
    s.offset_y = oy;
    s.blur = blur;
    s.spread = spread;
    s.color = color;
    return s;
}

ui_shadow ui_shadow_glow(ui_color color, float blur, float spread) {
    return ui_shadow_make(0.0f, 0.0f, blur, spread, color);
}

ui_inset_shadow ui_shadow_inset(float ox, float oy, float blur, float spread, ui_color color) {
    ui_inset_shadow s;
    s.offset_x = ox;
    s.offset_y = oy;
    s.blur     = blur > 0.0f ? blur : 0.0f;
    s.spread   = spread;
    s.color    = color;
    return s;
}

/* ============================================================================
 * CURATED DESIGN-SYSTEM THEMES
 * ========================================================================= */

static void vl_init_common_metrics(ui_theme *t) {
    ui_theme_apply_radius(t, 1.0f);

    t->font_size_xs   = 11.0f;
    t->font_size_sm   = 12.0f;
    t->font_size_base = 13.5f;
    t->font_size_md   = 15.0f;
    t->font_size_lg   = 17.5f;
    t->font_size_xl   = 21.0f;
    t->font_size_2xl  = 26.0f;

    if (!t->is_dark) {
        /* Crisp Tailwind/Stripe dual-layer soft shadows for light mode */
        t->shadow_xs = (ui_shadow){
            0.0f, 1.0f, 2.0f, 0.0f, UI_RGBA(15, 23, 42, 13),
            0.0f, 0.0f, UI_COLOR_NONE
        };
        t->shadow_sm = (ui_shadow){
            0.0f, 1.0f, 3.0f, 0.0f, UI_RGBA(15, 23, 42, 18),
            1.0f, 2.0f, UI_RGBA(15, 23, 42, 10)
        };
        t->shadow_md = (ui_shadow){
            0.0f, 4.0f, 10.0f, -1.0f, UI_RGBA(15, 23, 42, 22),
            2.0f, 4.0f, UI_RGBA(15, 23, 42, 12)
        };
        t->shadow_lg = (ui_shadow){
            0.0f, 12.0f, 24.0f, -3.0f, UI_RGBA(15, 23, 42, 28),
            4.0f, 8.0f, UI_RGBA(15, 23, 42, 14)
        };
        t->shadow_xl = (ui_shadow){
            0.0f, 22.0f, 42.0f, -6.0f, UI_RGBA(15, 23, 42, 38),
            8.0f, 14.0f, UI_RGBA(15, 23, 42, 18)
        };
        t->overlay         = UI_RGBA(15, 23, 42, 115);
        t->scrollbar       = UI_RGBA(100, 116, 139, 72);
        t->scrollbar_hover = UI_RGBA(71, 85, 105, 135);
        t->tooltip_bg      = ui_hex(0x0F172A);
        t->tooltip_text    = ui_hex(0xF8FAFC);
    } else {
        /* Rich deep shadows for dark surfaces */
        t->shadow_xs = (ui_shadow){
            0.0f, 1.0f, 2.0f, 0.0f, UI_RGBA(0, 0, 0, 64),
            0.0f, 0.0f, UI_COLOR_NONE
        };
        t->shadow_sm = (ui_shadow){
            0.0f, 2.0f, 5.0f, 0.0f, UI_RGBA(0, 0, 0, 82),
            1.0f, 2.0f, UI_RGBA(0, 0, 0, 48)
        };
        t->shadow_md = (ui_shadow){
            0.0f, 6.0f, 14.0f, -1.0f, UI_RGBA(0, 0, 0, 110),
            2.0f, 5.0f, UI_RGBA(0, 0, 0, 60)
        };
        t->shadow_lg = (ui_shadow){
            0.0f, 14.0f, 28.0f, -3.0f, UI_RGBA(0, 0, 0, 138),
            5.0f, 10.0f, UI_RGBA(0, 0, 0, 72)
        };
        t->shadow_xl = (ui_shadow){
            0.0f, 24.0f, 48.0f, -6.0f, UI_RGBA(0, 0, 0, 168),
            8.0f, 16.0f, UI_RGBA(0, 0, 0, 90)
        };
        t->overlay         = UI_RGBA(2, 6, 14, 168);
        t->scrollbar       = UI_RGBA(148, 163, 184, 65);
        t->scrollbar_hover = UI_RGBA(148, 163, 184, 125);
        t->tooltip_bg      = ui_hex(0xF8FAFC);
        t->tooltip_text    = ui_hex(0x0F172A);
    }
}

void ui_theme_apply_radius(ui_theme *t, float scale) {
    if (!t) return;
    scale = vl_clampf(scale, 0.0f, 2.0f);
    t->radius_scale = scale;
    t->radius_xs = vl_roundf(4.0f  * scale);
    t->radius_sm = vl_roundf(6.0f  * scale);
    t->radius_md = vl_roundf(8.0f  * scale);
    t->radius_lg = vl_roundf(12.0f * scale);
    t->radius_xl = vl_roundf(16.0f * scale);
}

void ui_theme_apply_accent(ui_theme *t, ui_color accent) {
    if (!t) return;
    t->accent = accent;
    if (t->is_dark) {
        t->accent_hover  = ui_lighten(accent, 0.10f);
        t->accent_active = ui_darken(accent, 0.08f);
        t->accent_soft   = ui_alpha(accent, 0.16f);
        t->accent_border = ui_alpha(accent, 0.38f);
        t->focus_ring    = ui_alpha(accent, 0.34f);
        t->selection     = ui_alpha(accent, 0.32f);
    } else {
        t->accent_hover  = ui_darken(accent, 0.09f);
        t->accent_active = ui_darken(accent, 0.16f);
        t->accent_soft   = ui_alpha(accent, 0.10f);
        t->accent_border = ui_alpha(accent, 0.30f);
        t->focus_ring    = ui_alpha(accent, 0.24f);
        t->selection     = ui_alpha(accent, 0.20f);
    }
    t->text_on_accent = ui_contrast_text(accent);
    t->chart[0] = accent;
}

ui_theme ui_theme_make(ui_theme_preset preset) {
    ui_theme t;
    vl_memset(&t, 0, sizeof(t));

    switch (preset) {
        case UI_THEME_DARK:
            t.name           = "Obsidian";
            t.is_dark        = true;
            t.bg_canvas      = ui_hex(0x0B0E14);
            t.bg_sidebar     = ui_hex(0x0E121A);
            t.bg_surface     = ui_hex(0x131822);
            t.bg_elevated    = ui_hex(0x1A202E);
            t.bg_subtle      = ui_hex(0x171D29);
            t.bg_hover       = ui_hex(0x1E2636);
            t.bg_active      = ui_hex(0x252F42);
            t.bg_input       = ui_hex(0x0F131C);
            t.border         = ui_hex(0x232B3B);
            t.border_subtle  = ui_hex(0x1B2230);
            t.border_strong  = ui_hex(0x333F56);
            t.text_primary   = ui_hex(0xF1F5F9);
            t.text_secondary = ui_hex(0xB4C0D3);
            t.text_muted     = ui_hex(0x76839A);
            t.success        = ui_hex(0x22C55E);
            t.warning        = ui_hex(0xF59E0B);
            t.danger         = ui_hex(0xEF4444);
            t.info           = ui_hex(0x38BDF8);
            t.chart[0]       = ui_hex(0x6366F1);
            t.chart[1]       = ui_hex(0x22D3EE);
            t.chart[2]       = ui_hex(0x34D399);
            t.chart[3]       = ui_hex(0xFBBF24);
            t.chart[4]       = ui_hex(0xF472B6);
            t.chart[5]       = ui_hex(0xA78BFA);
            ui_theme_apply_accent(&t, ui_hex(0x6366F1));
            break;

        case UI_THEME_PAPER:
            t.name           = "Atelier Paper";
            t.is_dark        = false;
            t.bg_canvas      = ui_hex(0xF6F2EA);
            t.bg_sidebar     = ui_hex(0xEFEAE0);
            t.bg_surface     = ui_hex(0xFFFDFA);
            t.bg_elevated    = ui_hex(0xFFFFFF);
            t.bg_subtle      = ui_hex(0xF1ECE2);
            t.bg_hover       = ui_hex(0xEAE3D6);
            t.bg_active      = ui_hex(0xE1D8C8);
            t.bg_input       = ui_hex(0xFFFDFA);
            t.border         = ui_hex(0xE2DACB);
            t.border_subtle  = ui_hex(0xECE6DA);
            t.border_strong  = ui_hex(0xC9BFAE);
            t.text_primary   = ui_hex(0x1C1917);
            t.text_secondary = ui_hex(0x44403C);
            t.text_muted     = ui_hex(0x78716C);
            t.success        = ui_hex(0x15803D);
            t.warning        = ui_hex(0xB45309);
            t.danger         = ui_hex(0xB91C1C);
            t.info           = ui_hex(0x0369A1);
            t.chart[0]       = ui_hex(0xC2512A);
            t.chart[1]       = ui_hex(0x2A7B6F);
            t.chart[2]       = ui_hex(0xD98A2B);
            t.chart[3]       = ui_hex(0x52658F);
            t.chart[4]       = ui_hex(0x9E4770);
            t.chart[5]       = ui_hex(0x6B8E4E);
            ui_theme_apply_accent(&t, ui_hex(0xC2512A));
            break;

        case UI_THEME_NORDIC:
            t.name           = "Fjord";
            t.is_dark        = true;
            t.bg_canvas      = ui_hex(0x0D1525);
            t.bg_sidebar     = ui_hex(0x101A2D);
            t.bg_surface     = ui_hex(0x152238);
            t.bg_elevated    = ui_hex(0x1C2D48);
            t.bg_subtle      = ui_hex(0x192740);
            t.bg_hover       = ui_hex(0x213352);
            t.bg_active      = ui_hex(0x283E63);
            t.bg_input       = ui_hex(0x101B2E);
            t.border         = ui_hex(0x253855);
            t.border_subtle  = ui_hex(0x1D2D46);
            t.border_strong  = ui_hex(0x365077);
            t.text_primary   = ui_hex(0xECF3FC);
            t.text_secondary = ui_hex(0xB3C5DE);
            t.text_muted     = ui_hex(0x7A91B0);
            t.success        = ui_hex(0x34D399);
            t.warning        = ui_hex(0xFBBF24);
            t.danger         = ui_hex(0xF87171);
            t.info           = ui_hex(0x38BDF8);
            t.chart[0]       = ui_hex(0x38BDF8);
            t.chart[1]       = ui_hex(0x818CF8);
            t.chart[2]       = ui_hex(0x34D399);
            t.chart[3]       = ui_hex(0xFBBF24);
            t.chart[4]       = ui_hex(0xFB7185);
            t.chart[5]       = ui_hex(0x2DD4BF);
            ui_theme_apply_accent(&t, ui_hex(0x38BDF8));
            break;

        case UI_THEME_FOREST:
            t.name           = "Botanical";
            t.is_dark        = true;
            t.bg_canvas      = ui_hex(0x0B1210);
            t.bg_sidebar     = ui_hex(0x0E1714);
            t.bg_surface     = ui_hex(0x131F1B);
            t.bg_elevated    = ui_hex(0x192924);
            t.bg_subtle      = ui_hex(0x16241F);
            t.bg_hover       = ui_hex(0x1E302A);
            t.bg_active      = ui_hex(0x253B33);
            t.bg_input       = ui_hex(0x0F1815);
            t.border         = ui_hex(0x233830);
            t.border_subtle  = ui_hex(0x1B2B25);
            t.border_strong  = ui_hex(0x325045);
            t.text_primary   = ui_hex(0xECFDF5);
            t.text_secondary = ui_hex(0xB2CFC2);
            t.text_muted     = ui_hex(0x739587);
            t.success        = ui_hex(0x10B981);
            t.warning        = ui_hex(0xF59E0B);
            t.danger         = ui_hex(0xF87171);
            t.info           = ui_hex(0x38BDF8);
            t.chart[0]       = ui_hex(0x10B981);
            t.chart[1]       = ui_hex(0x2DD4BF);
            t.chart[2]       = ui_hex(0xA3E635);
            t.chart[3]       = ui_hex(0xFBBF24);
            t.chart[4]       = ui_hex(0x60A5FA);
            t.chart[5]       = ui_hex(0xF472B6);
            ui_theme_apply_accent(&t, ui_hex(0x10B981));
            break;

        case UI_THEME_LIGHT:
        default:
            t.name           = "Daylight";
            t.is_dark        = false;
            t.bg_canvas      = ui_hex(0xF6F8FB);
            t.bg_sidebar     = ui_hex(0xFFFFFF);
            t.bg_surface     = ui_hex(0xFFFFFF);
            t.bg_elevated    = ui_hex(0xFFFFFF);
            t.bg_subtle      = ui_hex(0xF1F4F9);
            t.bg_hover       = ui_hex(0xEDF1F7);
            t.bg_active      = ui_hex(0xE2E8F0);
            t.bg_input       = ui_hex(0xFFFFFF);
            t.border         = ui_hex(0xE2E8F0);
            t.border_subtle  = ui_hex(0xEEF2F7);
            t.border_strong  = ui_hex(0xCBD5E1);
            t.text_primary   = ui_hex(0x0F172A);
            t.text_secondary = ui_hex(0x334155);
            t.text_muted     = ui_hex(0x64748B);
            t.success        = ui_hex(0x10B981);
            t.warning        = ui_hex(0xD97706);
            t.danger         = ui_hex(0xE11D48);
            t.info           = ui_hex(0x0284C7);
            t.chart[0]       = ui_hex(0x4F46E5);
            t.chart[1]       = ui_hex(0x0EA5E9);
            t.chart[2]       = ui_hex(0x10B981);
            t.chart[3]       = ui_hex(0xF59E0B);
            t.chart[4]       = ui_hex(0xEC4899);
            t.chart[5]       = ui_hex(0x8B5CF6);
            ui_theme_apply_accent(&t, ui_hex(0x4F46E5));
            break;
    }

    float soft_a = t.is_dark ? 0.16f : 0.11f;
    t.success_soft = ui_alpha(t.success, soft_a);
    t.warning_soft = ui_alpha(t.warning, soft_a);
    t.danger_soft  = ui_alpha(t.danger, soft_a);
    t.info_soft    = ui_alpha(t.info, soft_a);

    vl_init_common_metrics(&t);
    return t;
}

const ui_theme *ui_get_theme(void) {
    static ui_theme fallback;
    static bool init = false;
    ui_ctx *ctx = vl_ctx();
    if (ctx) return &ctx->theme;
    if (!init) { fallback = ui_theme_make(UI_THEME_LIGHT); init = true; }
    return &fallback;
}

ui_theme *ui_get_theme_mut(void) {
    ui_ctx *ctx = vl_ctx();
    return ctx ? &ctx->theme : NULL;
}

void vl_apply_accessibility_theme(ui_ctx *ctx) {
    if (!ctx) return;
    ctx->theme = ctx->base_theme;
    if (!ctx->accessibility.high_contrast) return;

    bool dark = ctx->base_theme.is_dark;
    ui_color bg = dark ? UI_RGB(0, 0, 0) : UI_RGB(255, 255, 255);
    ui_color raised = dark ? UI_RGB(8, 8, 8) : UI_RGB(255, 255, 255);
    ui_color text = dark ? UI_RGB(255, 255, 255) : UI_RGB(0, 0, 0);
    ui_color border = dark ? UI_RGB(255, 255, 255) : UI_RGB(0, 0, 0);
    ui_color accent = dark ? ui_hex(0xFFFF00) : ui_hex(0x0033CC);
    ui_color focus = dark ? ui_hex(0x00FFFF) : ui_hex(0x0000CC);

    ctx->theme.bg_canvas = bg;
    ctx->theme.bg_sidebar = bg;
    ctx->theme.bg_surface = raised;
    ctx->theme.bg_elevated = raised;
    ctx->theme.bg_subtle = raised;
    ctx->theme.bg_input = raised;
    ctx->theme.bg_hover = dark ? ui_hex(0x303000) : ui_hex(0xDDE7FF);
    ctx->theme.bg_active = dark ? ui_hex(0x505000) : ui_hex(0xB8CCFF);
    ctx->theme.border = border;
    ctx->theme.border_subtle = border;
    ctx->theme.border_strong = border;
    ctx->theme.text_primary = text;
    ctx->theme.text_secondary = text;
    ctx->theme.text_muted = text;
    ctx->theme.accent = accent;
    ctx->theme.accent_hover = dark ? ui_hex(0xFFFF80) : ui_hex(0x002699);
    ctx->theme.accent_active = dark ? ui_hex(0xFFFFB0) : ui_hex(0x001F7A);
    ctx->theme.accent_soft = ui_alpha(accent, dark ? 0.28f : 0.16f);
    ctx->theme.accent_border = accent;
    ctx->theme.focus_ring = focus;
    ctx->theme.selection = ui_alpha(focus, 0.55f);
    ctx->theme.text_on_accent = ui_contrast_text(accent);
    ctx->theme.scrollbar = border;
    ctx->theme.scrollbar_hover = accent;
    ctx->theme.tooltip_bg = dark ? UI_RGB(0, 0, 0) : UI_RGB(255, 255, 255);
    ctx->theme.tooltip_text = text;
}

void ui_set_accessibility_options(ui_ctx *ctx, ui_accessibility_options options) {
    if (!ctx) return;
    if (options.text_scale <= 0.0f) options.text_scale = 1.0f;
    options.text_scale = vl_clampf(options.text_scale, 0.75f, 2.0f);
    ctx->accessibility = options;
    vl_apply_accessibility_theme(ctx);
}

ui_accessibility_options ui_get_accessibility_options(const ui_ctx *ctx) {
    if (ctx) return ctx->accessibility;
    return (ui_accessibility_options){ false, false, 1.0f };
}

void ui_set_theme(ui_theme theme) {
    ui_ctx *ctx = vl_ctx();
    if (ctx) {
        ctx->base_theme = theme;
        vl_apply_accessibility_theme(ctx);
    }
}

void ui_set_theme_preset(ui_theme_preset preset) {
    ui_ctx *ctx = vl_ctx();
    if (ctx) {
        float prev_scale = ctx->base_theme.radius_scale;
        ctx->base_theme = ui_theme_make(preset);
        ui_theme_apply_radius(&ctx->base_theme, prev_scale);
        vl_apply_accessibility_theme(ctx);
    }
}

float ui_r(float base_radius) {
    const ui_theme *t = ui_get_theme();
    return vl_roundf(base_radius * t->radius_scale);
}
