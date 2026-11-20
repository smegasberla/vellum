/*
 * vellum_cairo.c — High-craft Cairo + Pango 2D vector backend for Vellum UI
 *
 * Supports: subpixel-hinted Pango typography, per-corner rounded rectangles,
 * smooth multi-ring Gaussian-approximated box shadows + spread focus rings,
 * true CSS-angle linear & radial gradients, crisp hairline & per-side borders,
 * cubic Bezier vector paths, arcs, rounded scissor clips, PNG & SVG export.
 */

#include "vellum_backends.h"
#include <cairo.h>
#include <cairo-svg.h>
#include <pango/pangocairo.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

struct vl_cairo_renderer {
    char            sans_family[64];
    char            mono_family[64];
    cairo_surface_t *measure_surf;
    cairo_t         *measure_cr;
    PangoLayout     *measure_layout;
};

static void cr_set_color(cairo_t *cr, ui_color c) {
    cairo_set_source_rgba(cr, c.r / 255.0, c.g / 255.0, c.b / 255.0, c.a / 255.0);
}

static void cr_rounded_rect_path(cairo_t *cr, ui_rect r, ui_corners rad) {
    double x = r.x, y = r.y, w = r.w, h = r.h;
    if (w <= 0.0 || h <= 0.0) return;
    double max_r = fmin(w, h) * 0.5;
    double tl = fmin(fmax(rad.tl, 0.0), max_r);
    double tr = fmin(fmax(rad.tr, 0.0), max_r);
    double br = fmin(fmax(rad.br, 0.0), max_r);
    double bl = fmin(fmax(rad.bl, 0.0), max_r);

    cairo_new_sub_path(cr);
    if (tl <= 0.01 && tr <= 0.01 && br <= 0.01 && bl <= 0.01) {
        cairo_rectangle(cr, x, y, w, h);
        return;
    }
    cairo_arc(cr, x + w - tr, y + tr,     tr, -M_PI * 0.5, 0.0);
    cairo_arc(cr, x + w - br, y + h - br, br, 0.0,         M_PI * 0.5);
    cairo_arc(cr, x + bl,     y + h - bl, bl, M_PI * 0.5,  M_PI);
    cairo_arc(cr, x + tl,     y + tl,     tl, M_PI,        M_PI * 1.5);
    cairo_close_path(cr);
}

static cairo_pattern_t *cr_make_gradient(const ui_gradient *g, ui_rect bounds) {
    cairo_pattern_t *pat = NULL;
    double cx = bounds.x + bounds.w * 0.5;
    double cy = bounds.y + bounds.h * 0.5;

    if (g->type == UI_GRAD_LINEAR) {
        /* CSS angle: 0deg = bottom->top, 90deg = left->right, 180deg = top->bottom */
        double rad = (g->angle_deg - 90.0) * (M_PI / 180.0);
        double dx = cos(rad);
        double dy = sin(rad);
        double half_len = (fabs(dx) * bounds.w + fabs(dy) * bounds.h) * 0.5;
        pat = cairo_pattern_create_linear(
            cx - dx * half_len, cy - dy * half_len,
            cx + dx * half_len, cy + dy * half_len
        );
    } else if (g->type == UI_GRAD_RADIAL) {
        double r = fmax(bounds.w, bounds.h) * 0.55;
        pat = cairo_pattern_create_radial(cx, cy, 0.0, cx, cy, r);
    }
    if (!pat) return NULL;

    for (int i = 0; i < g->stop_count; i++) {
        ui_color c = g->stops[i].color;
        cairo_pattern_add_color_stop_rgba(
            pat, g->stops[i].pos,
            c.r / 255.0, c.g / 255.0, c.b / 255.0, c.a / 255.0
        );
    }
    return pat;
}

static PangoWeight cr_map_weight(ui_font_weight w) {
    if (w >= UI_WEIGHT_BOLD)     return PANGO_WEIGHT_BOLD;
    if (w >= UI_WEIGHT_SEMIBOLD) return PANGO_WEIGHT_SEMIBOLD;
    if (w >= UI_WEIGHT_MEDIUM)   return PANGO_WEIGHT_MEDIUM;
    return PANGO_WEIGHT_NORMAL;
}

static PangoFontDescription *cr_make_font(const vl_cairo_renderer *r, ui_font_family fam,
                                          float size, ui_font_weight weight, bool italic) {
    PangoFontDescription *fd = pango_font_description_new();
    const char *family = (fam == UI_FONT_MONO) ? r->mono_family : r->sans_family;
    pango_font_description_set_family(fd, family);
    pango_font_description_set_weight(fd, cr_map_weight(weight));
    pango_font_description_set_style(fd, italic ? PANGO_STYLE_ITALIC : PANGO_STYLE_NORMAL);
    pango_font_description_set_absolute_size(fd, (double)size * PANGO_SCALE);
    return fd;
}

vl_cairo_renderer *vl_cairo_create(const char *sans_font, const char *mono_font) {
    vl_cairo_renderer *r = (vl_cairo_renderer *)calloc(1, sizeof(*r));
    if (!r) return NULL;
    snprintf(r->sans_family, sizeof(r->sans_family), "%s",
             (sans_font && sans_font[0]) ? sans_font : "Inter, DejaVu Sans, sans-serif");
    snprintf(r->mono_family, sizeof(r->mono_family), "%s",
             (mono_font && mono_font[0]) ? mono_font : "JetBrains Mono, DejaVu Sans Mono, monospace");

    r->measure_surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 8, 8);
    r->measure_cr = cairo_create(r->measure_surf);
    r->measure_layout = pango_cairo_create_layout(r->measure_cr);
    return r;
}

void vl_cairo_destroy(vl_cairo_renderer *r) {
    if (!r) return;
    if (r->measure_layout) g_object_unref(r->measure_layout);
    if (r->measure_cr) cairo_destroy(r->measure_cr);
    if (r->measure_surf) cairo_surface_destroy(r->measure_surf);
    free(r);
}

ui_vec2 vl_cairo_measure_text(const char *text, size_t len, ui_font_family family,
                              float font_size, ui_font_weight weight, void *user_data) {
    vl_cairo_renderer *r = (vl_cairo_renderer *)user_data;
    if (!r || !text || len == 0) return (ui_vec2){ 0.0f, font_size };

    PangoFontDescription *fd = cr_make_font(r, family, font_size, weight, false);
    pango_layout_set_font_description(r->measure_layout, fd);
    pango_layout_set_text(r->measure_layout, text, (int)len);

    int pw = 0, ph = 0;
    pango_layout_get_size(r->measure_layout, &pw, &ph);
    pango_font_description_free(fd);

    return (ui_vec2){
        (float)((double)pw / (double)PANGO_SCALE),
        (float)((double)ph / (double)PANGO_SCALE)
    };
}

static void cr_draw_shadow(cairo_t *cr, const ui_cmd *c) {
    float blur = c->u.shadow.blur;
    float spread = c->u.shadow.spread;
    float ox = c->u.shadow.offset_x;
    float oy = c->u.shadow.offset_y;
    ui_color col = c->color;
    if (col.a == 0) return;

    /* Crisp zero-blur spread ring (used for CSS box-shadow: 0 0 0 3px focus-ring!) */
    if (blur <= 0.5f && spread > 0.0f) {
        ui_rect sr = {
            c->rect.x + ox - spread, c->rect.y + oy - spread,
            c->rect.w + spread * 2.0f, c->rect.h + spread * 2.0f
        };
        ui_corners srad = {
            c->radius.tl + spread, c->radius.tr + spread,
            c->radius.br + spread, c->radius.bl + spread
        };
        cairo_new_path(cr);
        cr_rounded_rect_path(cr, sr, srad);
        cr_set_color(cr, col);
        cairo_fill(cr);
        return;
    }

    /* Smooth Gaussian-weighted multi-shell soft drop shadow */
    int layers = blur < 6.0f ? 6 : (blur < 18.0f ? 10 : 14);
    double base_a = (double)col.a / 255.0;
    /* Gaussian cumulative ring opacity so total center alpha == base_a */
    double layer_a = 1.0 - pow(1.0 - fmin(0.95, base_a), 1.0 / (double)layers);

    for (int i = layers; i >= 1; i--) {
        double t = (double)i / (double)layers;
        /* Quadratic spacing puts denser rings near core and soft feather at outer edge */
        double expand = (double)spread + (double)blur * (t * t) * 1.15;
        ui_rect sr = {
            (float)(c->rect.x + ox - expand),
            (float)(c->rect.y + oy - expand),
            (float)(c->rect.w + expand * 2.0),
            (float)(c->rect.h + expand * 2.0)
        };
        if (sr.w <= 0.5f || sr.h <= 0.5f) continue;
        float radd = (float)fmax(0.0, expand * 0.85);
        ui_corners srad = {
            c->radius.tl + radd, c->radius.tr + radd,
            c->radius.br + radd, c->radius.bl + radd
        };
        cairo_new_path(cr);
        cr_rounded_rect_path(cr, sr, srad);
        cairo_set_source_rgba(cr, col.r / 255.0, col.g / 255.0, col.b / 255.0, layer_a);
        cairo_fill(cr);
    }
}

static void cr_apply_dash(cairo_t *cr, const ui_dash *d) {
    if (d && d->count > 0) {
        double pat[6];
        int cnt = d->count > 6 ? 6 : d->count;
        for (int i = 0; i < cnt; i++) pat[i] = (double)d->pattern[i];
        cairo_set_dash(cr, pat, cnt, (double)d->offset);
    } else {
        cairo_set_dash(cr, NULL, 0, 0.0);
    }
}

static cairo_operator_t cr_map_blend(ui_blend_mode m) {
    switch (m) {
        case UI_BLEND_ADD:      return CAIRO_OPERATOR_ADD;
        case UI_BLEND_SCREEN:   return CAIRO_OPERATOR_SCREEN;
        case UI_BLEND_MULTIPLY: return CAIRO_OPERATOR_MULTIPLY;
        case UI_BLEND_OVERLAY:  return CAIRO_OPERATOR_OVERLAY;
        case UI_BLEND_LIGHTEN:  return CAIRO_OPERATOR_LIGHTEN;
        case UI_BLEND_DARKEN:   return CAIRO_OPERATOR_DARKEN;
        default:                return CAIRO_OPERATOR_OVER;
    }
}

static void cr_draw_image_cmd(cairo_t *cr, const ui_cmd *c) {
    const uint8_t *src = c->u.image.pixels;
    int tw = (int)c->u.image.tex_w, th = (int)c->u.image.tex_h;
    ui_color tint = c->color;
    if (!src || tw <= 0 || th <= 0 || tint.a == 0 || c->rect.w <= 0.1f || c->rect.h <= 0.1f) return;

    cairo_surface_t *img = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, tw, th);
    uint8_t *dst = cairo_image_surface_get_data(img);
    int stride = cairo_image_surface_get_stride(img);
    bool premul = (c->u.image.flags & UI_IMG_PREMULTIPLIED) != 0;
    for (int y = 0; y < th; y++) {
        uint32_t *drow = (uint32_t *)(void *)(dst + y * stride);
        const uint8_t *srow = src + (size_t)y * (size_t)tw * 4u;
        for (int x = 0; x < tw; x++) {
            uint32_t r = (srow[0] * tint.r + 127u) / 255u;
            uint32_t g = (srow[1] * tint.g + 127u) / 255u;
            uint32_t b = (srow[2] * tint.b + 127u) / 255u;
            uint32_t a = srow[3];
            if (!premul && a < 255u) {
                r = (r * a + 127u) / 255u; g = (g * a + 127u) / 255u; b = (b * a + 127u) / 255u;
            }
            drow[x] = (a << 24) | (r << 16) | (g << 8) | b;
            srow += 4;
        }
    }
    cairo_surface_mark_dirty(img);
    float alpha = (float)tint.a / 255.0f;

    if (c->u.image.is_9slice) {
        const ui_9slice *ns = &c->u.image.nine;
        float bsc = ns->border_scale > 0.01f ? ns->border_scale : 1.0f;
        float sl = fminf(ns->slice.left, (float)tw * 0.49f), sr = fminf(ns->slice.right,  (float)tw * 0.49f);
        float st = fminf(ns->slice.top,  (float)th * 0.49f), sb = fminf(ns->slice.bottom, (float)th * 0.49f);
        float sx[4] = { 0, sl, (float)tw - sr, (float)tw };
        float sy[4] = { 0, st, (float)th - sb, (float)th };
        float dx[4] = { c->rect.x, c->rect.x + sl*bsc, c->rect.x + c->rect.w - sr*bsc, c->rect.x + c->rect.w };
        float dy[4] = { c->rect.y, c->rect.y + st*bsc, c->rect.y + c->rect.h - sb*bsc, c->rect.y + c->rect.h };
        for (int row = 0; row < 3; row++) {
            for (int col = 0; col < 3; col++) {
                float psw = sx[col+1] - sx[col], psh = sy[row+1] - sy[row];
                float pdw = dx[col+1] - dx[col], pdh = dy[row+1] - dy[row];
                if (psw <= 0.1f || psh <= 0.1f || pdw <= 0.1f || pdh <= 0.1f) continue;
                cairo_save(cr);
                cairo_rectangle(cr, dx[col], dy[row], pdw, pdh);
                cairo_clip(cr);
                cairo_translate(cr, dx[col], dy[row]);
                cairo_scale(cr, pdw / psw, pdh / psh);
                cairo_set_source_surface(cr, img, -sx[col], -sy[row]);
                cairo_paint_with_alpha(cr, alpha);
                cairo_restore(cr);
            }
        }
    } else {
        float sx = c->u.image.uv.u0 * (float)tw, sy = c->u.image.uv.v0 * (float)th;
        float sw = fmaxf(1.0f, (c->u.image.uv.u1 - c->u.image.uv.u0) * (float)tw);
        float sh = fmaxf(1.0f, (c->u.image.uv.v1 - c->u.image.uv.v0) * (float)th);
        cairo_save(cr);
        cairo_new_path(cr);
        cr_rounded_rect_path(cr, c->rect, c->radius);
        cairo_clip(cr);
        cairo_translate(cr, c->rect.x, c->rect.y);
        cairo_scale(cr, c->rect.w / sw, c->rect.h / sh);
        cairo_set_source_surface(cr, img, -sx, -sy);
        if (c->u.image.flags & UI_IMG_NEAREST)
            cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_NEAREST);
        if (c->u.image.flags & UI_IMG_REPEAT)
            cairo_pattern_set_extend(cairo_get_source(cr), CAIRO_EXTEND_REPEAT);
        cairo_paint_with_alpha(cr, alpha);
        cairo_restore(cr);
    }
    cairo_surface_destroy(img);
}

void vl_cairo_render(vl_cairo_renderer *r, void *cairo_ctx, ui_cmd_list cmds) {
    if (!r || !cairo_ctx) return;
    cairo_t *cr = (cairo_t *)cairo_ctx;
    cairo_set_antialias(cr, CAIRO_ANTIALIAS_BEST);

    PangoLayout *layout = pango_cairo_create_layout(cr);
    cairo_font_options_t *fopts = cairo_font_options_create();
    cairo_font_options_set_antialias(fopts, CAIRO_ANTIALIAS_GRAY);
    cairo_font_options_set_hint_style(fopts, CAIRO_HINT_STYLE_SLIGHT);
    cairo_font_options_set_hint_metrics(fopts, CAIRO_HINT_METRICS_OFF);
    pango_cairo_context_set_font_options(pango_layout_get_context(layout), fopts);
    cairo_font_options_destroy(fopts);

    int clip_depth = 0;

    for (uint32_t i = 0; i < cmds.count; i++) {
        const ui_cmd *c = &cmds.items[i];
        switch (c->type) {
            case UI_CMD_CLIP_PUSH:
                cairo_save(cr);
                cairo_new_path(cr);
                cr_rounded_rect_path(cr, c->rect, c->radius);
                cairo_clip(cr);
                clip_depth++;
                break;

            case UI_CMD_CLIP_PATH:
                cairo_save(cr);
                cairo_new_path(cr);
                for (uint32_t k = 0; k < c->u.path.op_count; k++) {
                    const ui_path_op *op = &c->u.path.ops[k];
                    switch (op->op) {
                        case UI_PATH_MOVE:  cairo_move_to(cr, op->x1, op->y1); break;
                        case UI_PATH_LINE:  cairo_line_to(cr, op->x1, op->y1); break;
                        case UI_PATH_CUBIC: cairo_curve_to(cr, op->x1, op->y1, op->x2, op->y2, op->x, op->y); break;
                        case UI_PATH_CLOSE: cairo_close_path(cr); break;
                    }
                }
                cairo_clip(cr);
                clip_depth++;
                break;

            case UI_CMD_CLIP_POP:
            case UI_CMD_TRANSFORM_POP:
                if (clip_depth > 0) {
                    cairo_restore(cr);
                    clip_depth--;
                }
                break;

            case UI_CMD_TRANSFORM_PUSH:
                cairo_save(cr);
                cairo_translate(cr, c->u.xform.origin_x, c->u.xform.origin_y);
                if (fabsf(c->u.xform.rotate_rad) > 0.0001f)
                    cairo_rotate(cr, c->u.xform.rotate_rad);
                if (fabsf(c->u.xform.scale - 1.0f) > 0.0001f)
                    cairo_scale(cr, c->u.xform.scale, c->u.xform.scale);
                cairo_translate(cr, -c->u.xform.origin_x, -c->u.xform.origin_y);
                clip_depth++;
                break;

            case UI_CMD_SHADOW:
                cr_draw_shadow(cr, c);
                break;

            case UI_CMD_RECT: {
                cairo_new_path(cr);
                cr_rounded_rect_path(cr, c->rect, c->radius);
                if (c->u.rect_fill.gradient.type != UI_GRAD_NONE) {
                    cairo_pattern_t *pat = cr_make_gradient(&c->u.rect_fill.gradient, c->rect);
                    if (pat) {
                        cairo_set_source(cr, pat);
                        cairo_fill(cr);
                        cairo_pattern_destroy(pat);
                        break;
                    }
                }
                cr_set_color(cr, c->color);
                cairo_fill(cr);
                break;
            }

            case UI_CMD_INSET_SHADOW: {
                cairo_save(cr);
                cairo_new_path(cr);
                cr_rounded_rect_path(cr, c->rect, c->radius);
                cairo_clip(cr);
                int steps = c->u.shadow.blur > 1.0f ? 8 : 1;
                float step_a = ((float)c->color.a / 255.0f) / (float)steps * 1.45f;
                for (int s = 0; s < steps; s++) {
                    float t = (float)(s + 1) / (float)steps;
                    float ins = c->u.shadow.spread + c->u.shadow.blur * t * 0.5f;
                    float lw  = fmaxf(1.5f, c->u.shadow.blur * t);
                    ui_rect ir = { c->rect.x + c->u.shadow.offset_x - lw * 0.5f + ins,
                                   c->rect.y + c->u.shadow.offset_y - lw * 0.5f + ins,
                                   c->rect.w + lw - ins * 2.0f, c->rect.h + lw - ins * 2.0f };
                    cairo_new_path(cr);
                    cr_rounded_rect_path(cr, ir, c->radius);
                    cairo_set_source_rgba(cr, c->color.r/255.0, c->color.g/255.0, c->color.b/255.0, step_a);
                    cairo_set_line_width(cr, lw);
                    cairo_stroke(cr);
                }
                cairo_restore(cr);
                break;
            }

            case UI_CMD_BACKDROP_BLUR: {
                if (c->color.a > 0) {
                    cairo_new_path(cr);
                    cr_rounded_rect_path(cr, c->rect, c->radius);
                    cr_set_color(cr, c->color);
                    cairo_fill(cr);
                }
                break;
            }

            case UI_CMD_BLEND_MODE:
                cairo_set_operator(cr, cr_map_blend(c->u.blend.mode));
                break;

            case UI_CMD_IMAGE:
                cr_draw_image_cmd(cr, c);
                break;

            case UI_CMD_BORDER: {
                const ui_border *b = &c->u.border.border;
                bool uniform = (fabsf(b->top - b->right) < 0.01f &&
                                fabsf(b->top - b->bottom) < 0.01f &&
                                fabsf(b->top - b->left) < 0.01f && b->top > 0.0f);
                cr_set_color(cr, b->color);
                if (uniform) {
                    float hw = b->top * 0.5f;
                    ui_rect ir = { c->rect.x + hw, c->rect.y + hw,
                                   fmaxf(0.0f, c->rect.w - b->top), fmaxf(0.0f, c->rect.h - b->top) };
                    ui_corners irad = {
                        fmaxf(0.0f, c->radius.tl - hw), fmaxf(0.0f, c->radius.tr - hw),
                        fmaxf(0.0f, c->radius.br - hw), fmaxf(0.0f, c->radius.bl - hw)
                    };
                    cairo_new_path(cr);
                    cr_rounded_rect_path(cr, ir, irad);
                    cairo_set_line_width(cr, b->top);
                    cr_apply_dash(cr, &c->u.border.dash);
                    cairo_stroke(cr);
                    if (c->u.border.dash.count > 0) cr_apply_dash(cr, NULL);
                } else {
                    if (b->top > 0)    { cairo_rectangle(cr, c->rect.x, c->rect.y, c->rect.w, b->top); cairo_fill(cr); }
                    if (b->bottom > 0) { cairo_rectangle(cr, c->rect.x, c->rect.y + c->rect.h - b->bottom, c->rect.w, b->bottom); cairo_fill(cr); }
                    if (b->left > 0)   { cairo_rectangle(cr, c->rect.x, c->rect.y, b->left, c->rect.h); cairo_fill(cr); }
                    if (b->right > 0)  { cairo_rectangle(cr, c->rect.x + c->rect.w - b->right, c->rect.y, b->right, c->rect.h); cairo_fill(cr); }
                }
                break;
            }

            case UI_CMD_TEXT: {
                PangoFontDescription *fd = cr_make_font(
                    r, c->u.text.family, c->u.text.size, c->u.text.weight, c->u.text.italic);
                pango_layout_set_font_description(layout, fd);
                PangoAttrList *attrs = NULL;
                if (fabsf(c->u.text.letter_spacing) > 0.02f) {
                    attrs = pango_attr_list_new();
                    pango_attr_list_insert(attrs,
                        pango_attr_letter_spacing_new((int)(c->u.text.letter_spacing * PANGO_SCALE)));
                }
                pango_layout_set_attributes(layout, attrs);
                pango_layout_set_text(layout, c->u.text.str, (int)c->u.text.len);

                int pw = 0, ph = 0;
                pango_layout_get_size(layout, &pw, &ph);
                double lh = (double)ph / (double)PANGO_SCALE;
                double y_adj = (c->u.text.size - lh) * 0.5;

                cr_set_color(cr, c->color);
                cairo_move_to(cr, c->rect.x, c->rect.y + y_adj);
                pango_cairo_show_layout(cr, layout);
                if (attrs) {
                    pango_layout_set_attributes(layout, NULL);
                    pango_attr_list_unref(attrs);
                }
                pango_font_description_free(fd);
                break;
            }

            case UI_CMD_LINE: {
                cairo_new_path(cr);
                cr_set_color(cr, c->color);
                cairo_set_line_width(cr, c->u.line.width);
                cairo_set_line_cap(cr, c->u.line.cap == UI_CAP_ROUND ? CAIRO_LINE_CAP_ROUND :
                                       (c->u.line.cap == UI_CAP_SQUARE ? CAIRO_LINE_CAP_SQUARE : CAIRO_LINE_CAP_BUTT));
                cairo_move_to(cr, c->u.line.x0, c->u.line.y0);
                cairo_line_to(cr, c->u.line.x1, c->u.line.y1);
                cr_apply_dash(cr, &c->u.line.dash);
                cairo_stroke(cr);
                if (c->u.line.dash.count > 0) cr_apply_dash(cr, NULL);
                break;
            }

            case UI_CMD_ARC: {
                cairo_new_path(cr);
                cr_set_color(cr, c->color);
                if (c->u.arc.width <= 0.0f) {
                    bool full = fabsf(c->u.arc.a1 - c->u.arc.a0) >= 6.28f;
                    if (!full) cairo_move_to(cr, c->u.arc.cx, c->u.arc.cy);
                    cairo_arc(cr, c->u.arc.cx, c->u.arc.cy, c->u.arc.r, c->u.arc.a0, c->u.arc.a1);
                    cairo_close_path(cr);
                    cairo_fill(cr);
                } else {
                    cairo_set_line_width(cr, c->u.arc.width);
                    cairo_set_line_cap(cr, c->u.arc.round_cap ? CAIRO_LINE_CAP_ROUND : CAIRO_LINE_CAP_BUTT);
                    cairo_arc(cr, c->u.arc.cx, c->u.arc.cy, c->u.arc.r, c->u.arc.a0, c->u.arc.a1);
                    cr_apply_dash(cr, &c->u.arc.dash);
                    cairo_stroke(cr);
                    if (c->u.arc.dash.count > 0) cr_apply_dash(cr, NULL);
                }
                break;
            }

            case UI_CMD_PATH: {
                cairo_new_path(cr);
                for (uint32_t k = 0; k < c->u.path.op_count; k++) {
                    const ui_path_op *op = &c->u.path.ops[k];
                    switch (op->op) {
                        case UI_PATH_MOVE:  cairo_move_to(cr, op->x1, op->y1); break;
                        case UI_PATH_LINE:  cairo_line_to(cr, op->x1, op->y1); break;
                        case UI_PATH_CUBIC: cairo_curve_to(cr, op->x1, op->y1, op->x2, op->y2, op->x, op->y); break;
                        case UI_PATH_CLOSE: cairo_close_path(cr); break;
                    }
                }
                if (c->u.path.filled) {
                    if (c->u.path.gradient.type != UI_GRAD_NONE) {
                        cairo_pattern_t *pat = cr_make_gradient(&c->u.path.gradient, c->u.path.grad_bounds);
                        if (pat) {
                            cairo_set_source(cr, pat);
                            cairo_fill(cr);
                            cairo_pattern_destroy(pat);
                            break;
                        }
                    }
                    cr_set_color(cr, c->color);
                    cairo_fill(cr);
                } else {
                    cr_set_color(cr, c->color);
                    cairo_set_line_width(cr, c->u.path.stroke_width > 0 ? c->u.path.stroke_width : 1.5);
                    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
                    cairo_set_line_cap(cr, c->u.path.cap == UI_CAP_ROUND ? CAIRO_LINE_CAP_ROUND : CAIRO_LINE_CAP_BUTT);
                    cr_apply_dash(cr, &c->u.path.dash);
                    cairo_stroke(cr);
                    if (c->u.path.dash.count > 0) cr_apply_dash(cr, NULL);
                }
                break;
            }

            case UI_CMD_CUSTOM:
                if (c->u.custom.fn) c->u.custom.fn(c->rect, c->u.custom.user_data);
                break;

            default:
                break;
        }
    }

    while (clip_depth > 0) {
        cairo_restore(cr);
        clip_depth--;
    }
    g_object_unref(layout);
}

bool vl_cairo_export_png(vl_cairo_renderer *r, ui_cmd_list cmds,
                         int logical_w, int logical_h, float dpi_scale, const char *filepath) {
    if (!r || !filepath || logical_w <= 0 || logical_h <= 0) return false;
    if (dpi_scale <= 0.1f) dpi_scale = 1.0f;
    int pw = (int)lroundf((float)logical_w * dpi_scale);
    int ph = (int)lroundf((float)logical_h * dpi_scale);

    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, pw, ph);
    cairo_t *cr = cairo_create(surf);
    cairo_scale(cr, dpi_scale, dpi_scale);
    vl_cairo_render(r, cr, cmds);
    cairo_surface_flush(surf);

    cairo_status_t st = cairo_surface_write_to_png(surf, filepath);
    cairo_destroy(cr);
    cairo_surface_destroy(surf);
    return (st == CAIRO_STATUS_SUCCESS);
}

bool vl_cairo_export_svg(vl_cairo_renderer *r, ui_cmd_list cmds,
                         float logical_w, float logical_h, const char *filepath) {
    if (!r || !filepath || logical_w <= 0.0f || logical_h <= 0.0f) return false;
    cairo_surface_t *surf = cairo_svg_surface_create(filepath, logical_w, logical_h);
    cairo_t *cr = cairo_create(surf);
    vl_cairo_render(r, cr, cmds);
    cairo_surface_finish(surf);
    cairo_status_t st = cairo_surface_status(surf);
    cairo_destroy(cr);
    cairo_surface_destroy(surf);
    return (st == CAIRO_STATUS_SUCCESS);
}
