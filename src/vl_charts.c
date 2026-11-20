/*
 * vl_charts.c — Custom 2D Vector Canvas & Interactive Data-Viz Suite
 */

#include "vl_internal.h"

/* ============================================================================
 * 1. USER 2D VECTOR CANVAS API
 * ========================================================================= */

static void vl_canvas_record(ui_ctx *ctx, const ui_cmd *cmd) {
    if (!ctx || ctx->active_canvas_node < 0) return;
    vl_node *n = &ctx->nodes[ctx->active_canvas_node];
    vl_canvas_op *op = (vl_canvas_op *)vl_arena_alloc(&ctx->arena, sizeof(*op), 8);
    if (!op) return;
    op->cmd = *cmd;
    op->next = NULL;
    if (!n->canvas_tail) {
        n->canvas_head = n->canvas_tail = op;
    } else {
        n->canvas_tail->next = op;
        n->canvas_tail = op;
    }
}

ui_canvas ui_canvas_begin_ex(const char *id, ui_size width, ui_size height, bool clip, ui_cursor cursor) {
    ui_canvas cv;
    vl_memset(&cv, 0, sizeof(cv));
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return cv;

    ui_id cid = vl_id(id ? id : "canvas");
    ui_response r = vl_interact(ctx, cid, false, false, 0.16f);
    vl_widget_state *ws = vl_state_get(ctx, cid, true);

    int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
    if (idx < 0) return cv;
    vl_node *n = &ctx->nodes[idx];
    n->id = cid;
    n->debug_id = (ctx->inspector && id) ? vl_arena_strdup(&ctx->arena, id, vl_strlen(id)) : NULL;
    n->state = ws;
    n->interactive = true;
    n->cursor = cursor;
    n->style.width = width;
    n->style.height = height;
    n->style.clip = clip;

    ui_rect rc = r.rect;
    if (rc.w <= 0.0f && width.kind == UI_SIZE_PX)  rc.w = width.value;
    if (rc.h <= 0.0f && height.kind == UI_SIZE_PX) rc.h = height.value;
    /* Local (0,0)..(w,h) coordinate space — auto-translated to resolved n->rect! */
    n->canvas_origin = (ui_vec2){ 0.0f, 0.0f };

    ctx->active_canvas_node = idx;

    cv.id       = cid;
    cv.rect     = rc;
    cv.mouse    = ctx->mouse;
    cv.hovered  = r.hovered;
    cv.held     = r.held;
    cv.pressed  = r.pressed;
    cv.clicked  = r.clicked;
    cv.hover_t  = r.hover_t;
    cv.active_t = r.active_t;
    return cv;
}

ui_canvas ui_canvas_begin(const char *id, ui_size width, ui_size height) {
    ui_canvas cv = ui_canvas_begin_ex(id, width, height, true, UI_CURSOR_AUTO);
    ui_ctx *ctx = vl_ctx();
    if (ctx && ctx->active_canvas_node >= 0) {
        /* Screen-space coordinates (cv.rect.x, cv.rect.y) */
        ctx->nodes[ctx->active_canvas_node].canvas_origin = (ui_vec2){ cv.rect.x, cv.rect.y };
    }
    return cv;
}

void ui_canvas_end(void) {
    ui_ctx *ctx = vl_ctx();
    if (ctx) ctx->active_canvas_node = -1;
}

void ui_canvas_rect(ui_rect rect, ui_corners radius, ui_color color) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || color.a == 0) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_RECT; c.rect = rect; c.radius = radius; c.color = color;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_rect_grad(ui_rect rect, ui_corners radius, ui_gradient grad) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || grad.type == UI_GRAD_NONE) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_RECT; c.rect = rect; c.radius = radius;
    c.color = grad.stops[0].color;
    c.u.rect_fill.gradient = grad;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_border_dashed(ui_rect rect, ui_corners radius, float width, ui_color color, ui_dash dash) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || color.a == 0 || width <= 0.0f) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_BORDER; c.rect = rect; c.radius = radius;
    c.color = color; c.u.border.border = UI_BORDER(width, color);
    c.u.border.dash = dash;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_border(ui_rect rect, ui_corners radius, float width, ui_color color) {
    ui_canvas_border_dashed(rect, radius, width, color, UI_DASH_NONE);
}

void ui_canvas_line_dashed(float x0, float y0, float x1, float y1, float width, ui_color color, ui_dash dash) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || color.a == 0 || width <= 0.0f) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_LINE; c.color = color;
    c.u.line.x0 = x0; c.u.line.y0 = y0; c.u.line.x1 = x1; c.u.line.y1 = y1;
    c.u.line.width = width; c.u.line.cap = UI_CAP_ROUND; c.u.line.dash = dash;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_line(float x0, float y0, float x1, float y1, float width, ui_color color) {
    ui_canvas_line_dashed(x0, y0, x1, y1, width, color, UI_DASH_NONE);
}

void ui_canvas_circle(float cx, float cy, float r, ui_color fill, float stroke_w, ui_color stroke) {
    if (fill.a > 0) ui_canvas_arc(cx, cy, r, 0.0f, VL_TAU, 0.0f, fill, false);
    if (stroke_w > 0.0f && stroke.a > 0) ui_canvas_arc(cx, cy, r, 0.0f, VL_TAU, stroke_w, stroke, false);
}

void ui_canvas_arc_dashed(float cx, float cy, float r, float a0, float a1, float width,
                          ui_color color, bool round_cap, ui_dash dash) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || color.a == 0 || r <= 0.0f) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_ARC; c.color = color;
    c.u.arc.cx = cx; c.u.arc.cy = cy; c.u.arc.r = r;
    c.u.arc.a0 = a0; c.u.arc.a1 = a1; c.u.arc.width = width;
    c.u.arc.round_cap = round_cap; c.u.arc.dash = dash;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_arc(float cx, float cy, float r, float a0, float a1, float width, ui_color color, bool round_cap) {
    ui_canvas_arc_dashed(cx, cy, r, a0, a1, width, color, round_cap, UI_DASH_NONE);
}

void ui_canvas_path(const ui_path_op *ops, uint32_t count, float stroke_w, ui_color color, bool filled) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !ops || count == 0 || color.a == 0) return;
    ui_path_op *cp = (ui_path_op *)vl_arena_alloc(&ctx->arena, sizeof(ui_path_op) * count, 4);
    if (!cp) return;
    vl_memcpy(cp, ops, sizeof(ui_path_op) * count);
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_PATH; c.color = color;
    c.u.path.ops = cp; c.u.path.op_count = count;
    c.u.path.stroke_width = stroke_w; c.u.path.filled = filled; c.u.path.cap = UI_CAP_ROUND;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_path_dashed(const ui_path_op *ops, uint32_t count, float stroke_w,
                           ui_color color, ui_line_cap cap, ui_dash dash) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !ops || count == 0 || color.a == 0 || stroke_w <= 0.0f) return;
    ui_path_op *cp = (ui_path_op *)vl_arena_alloc(&ctx->arena, sizeof(ui_path_op) * count, 4);
    if (!cp) return;
    vl_memcpy(cp, ops, sizeof(ui_path_op) * count);
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_PATH; c.color = color;
    c.u.path.ops = cp; c.u.path.op_count = count;
    c.u.path.stroke_width = stroke_w; c.u.path.filled = false;
    c.u.path.cap = cap; c.u.path.dash = dash;
    vl_canvas_record(ctx, &c);
}

float ui_path_length(const ui_path_op *ops, uint32_t count) {
    if (!ops || count == 0) return 0.0f;
    float total = 0.0f;
    float cx = 0.0f, cy = 0.0f, sx = 0.0f, sy = 0.0f;
    bool has_pt = false;
    for (uint32_t i = 0; i < count; i++) {
        const ui_path_op *op = &ops[i];
        if (op->op == UI_PATH_MOVE) {
            cx = sx = op->x1; cy = sy = op->y1; has_pt = true;
        } else if (op->op == UI_PATH_LINE && has_pt) {
            float dx = op->x1 - cx, dy = op->y1 - cy;
            total += vl_sqrtf(dx * dx + dy * dy);
            cx = op->x1; cy = op->y1;
        } else if (op->op == UI_PATH_CUBIC && has_pt) {
            /* 16-segment chord quadrature along cubic Bezier (accurate within 0.05%) */
            float px = cx, py = cy;
            for (int s = 1; s <= 16; s++) {
                float t = (float)s * (1.0f / 16.0f), u = 1.0f - t;
                float u2 = u * u, t2 = t * t;
                float nx = u2*u*cx + 3.0f*u2*t*op->x1 + 3.0f*u*t2*op->x2 + t2*t*op->x;
                float ny = u2*u*cy + 3.0f*u2*t*op->y1 + 3.0f*u*t2*op->y2 + t2*t*op->y;
                float dx = nx - px, dy = ny - py;
                total += vl_sqrtf(dx * dx + dy * dy);
                px = nx; py = ny;
            }
            cx = op->x; cy = op->y;
        } else if (op->op == UI_PATH_CLOSE && has_pt) {
            float dx = sx - cx, dy = sy - cy;
            total += vl_sqrtf(dx * dx + dy * dy);
            cx = sx; cy = sy;
        }
    }
    return total;
}

void ui_canvas_inset_shadow(ui_rect rect, ui_corners radius, ui_inset_shadow sh) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || rect.w <= 0.0f || rect.h <= 0.0f || sh.color.a == 0) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_INSET_SHADOW; c.rect = rect; c.radius = radius; c.color = sh.color;
    c.u.shadow.offset_x = sh.offset_x; c.u.shadow.offset_y = sh.offset_y;
    c.u.shadow.blur = sh.blur; c.u.shadow.spread = sh.spread;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_backdrop_blur(ui_rect rect, ui_corners radius, float blur_px,
                             float saturate, ui_color tint) {
    ui_canvas_backdrop_blur_ex(rect, radius, blur_px, saturate, 0.0f, tint);
}

void ui_canvas_backdrop_blur_ex(ui_rect rect, ui_corners radius, float blur_px,
                                float saturate, float refraction_px, ui_color tint) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || rect.w <= 0.0f || rect.h <= 0.0f || blur_px <= 0.1f) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_BACKDROP_BLUR; c.rect = rect; c.radius = radius; c.color = tint;
    c.u.backdrop.blur = blur_px;
    c.u.backdrop.saturate = saturate > 0.01f ? saturate : 1.18f;
    c.u.backdrop.refraction = refraction_px > 0.0f ? refraction_px : 0.0f;
    if (c.u.backdrop.refraction > 32.0f) c.u.backdrop.refraction = 32.0f;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_blend_push(ui_blend_mode mode) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_BLEND_MODE;
    c.u.blend.mode = mode;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_blend_pop(void) {
    ui_canvas_blend_push(UI_BLEND_NORMAL);
}

void ui_canvas_image_uv(ui_image_id image, ui_rect rect, ui_uv_rect uv, ui_corners radius, ui_color tint) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || image == 0 || image > ctx->image_cap || rect.w <= 0.0f || rect.h <= 0.0f) return;
    const vl_image_slot *sl = &ctx->images[image - 1u];
    if (!sl->used || !sl->const_pixels) return;
    ui_color t = (tint.r || tint.g || tint.b || tint.a) ? tint : UI_COLOR_WHITE;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_IMAGE; c.rect = rect; c.radius = radius; c.color = t;
    c.u.image.image_id = image; c.u.image.pixels = sl->const_pixels;
    c.u.image.tex_w = sl->width; c.u.image.tex_h = sl->height;
    c.u.image.generation = sl->generation; c.u.image.flags = sl->flags;
    c.u.image.uv = (uv.u1 <= uv.u0 && uv.v1 <= uv.v0) ? UI_UV_FULL : uv;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_image(ui_image_id image, ui_rect rect, ui_corners radius, ui_color tint) {
    ui_canvas_image_uv(image, rect, UI_UV_FULL, radius, tint);
}

void ui_canvas_image_9slice(ui_image_id image, ui_rect rect, ui_9slice nine, ui_color tint) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || image == 0 || image > ctx->image_cap || rect.w <= 0.0f || rect.h <= 0.0f) return;
    const vl_image_slot *sl = &ctx->images[image - 1u];
    if (!sl->used || !sl->const_pixels) return;
    ui_color t = (tint.r || tint.g || tint.b || tint.a) ? tint : UI_COLOR_WHITE;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_IMAGE; c.rect = rect; c.color = t;
    c.u.image.image_id = image; c.u.image.pixels = sl->const_pixels;
    c.u.image.tex_w = sl->width; c.u.image.tex_h = sl->height;
    c.u.image.generation = sl->generation; c.u.image.flags = sl->flags;
    c.u.image.uv = UI_UV_FULL;
    c.u.image.nine = nine; c.u.image.is_9slice = true;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_path_grad(const ui_path_op *ops, uint32_t count, ui_gradient grad, ui_rect bounds) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !ops || count == 0) return;
    ui_path_op *cp = (ui_path_op *)vl_arena_alloc(&ctx->arena, sizeof(ui_path_op) * count, 4);
    if (!cp) return;
    vl_memcpy(cp, ops, sizeof(ui_path_op) * count);
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_PATH; c.color = grad.stops[0].color;
    c.u.path.ops = cp; c.u.path.op_count = count;
    c.u.path.filled = true; c.u.path.gradient = grad; c.u.path.grad_bounds = bounds;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_shadow(ui_rect rect, ui_corners radius, ui_shadow sh) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || rect.w <= 0.0f || rect.h <= 0.0f) return;
    if (sh.color2.a > 0 && (sh.blur2 > 0.0f || sh.offset_y2 != 0.0f)) {
        ui_cmd c; vl_memset(&c, 0, sizeof(c));
        c.type = UI_CMD_SHADOW; c.rect = rect; c.radius = radius; c.color = sh.color2;
        c.u.shadow.offset_y = sh.offset_y2; c.u.shadow.blur = sh.blur2;
        vl_canvas_record(ctx, &c);
    }
    if (sh.color.a > 0 && (sh.blur > 0.0f || sh.spread != 0.0f || sh.offset_x != 0.0f || sh.offset_y != 0.0f)) {
        ui_cmd c; vl_memset(&c, 0, sizeof(c));
        c.type = UI_CMD_SHADOW; c.rect = rect; c.radius = radius; c.color = sh.color;
        c.u.shadow.offset_x = sh.offset_x; c.u.shadow.offset_y = sh.offset_y;
        c.u.shadow.blur = sh.blur; c.u.shadow.spread = sh.spread;
        vl_canvas_record(ctx, &c);
    }
}

/* Smooth volumetric Gaussian-profile radial glow bloom (zero blur cost!) */
void ui_canvas_glow(float cx, float cy, float radius, ui_color color) {
    if (radius <= 0.5f || color.a == 0) return;
    ui_gradient g;
    vl_memset(&g, 0, sizeof(g));
    g.type = UI_GRAD_RADIAL;
    g.stop_count = 4;
    g.stops[0] = (ui_gradient_stop){ 0.00f, color };
    g.stops[1] = (ui_gradient_stop){ 0.28f, ui_alpha(color, 0.56f) };
    g.stops[2] = (ui_gradient_stop){ 0.58f, ui_alpha(color, 0.17f) };
    g.stops[3] = (ui_gradient_stop){ 0.88f, ui_alpha(color, 0.00f) };
    /* Backends map UI_GRAD_RADIAL radius to max(w,h)*0.55; 0.88 guarantees alpha==0 inside circle */
    ui_rect box = { cx - radius, cy - radius, radius * 2.0f, radius * 2.0f };
    ui_canvas_rect_grad(box, UI_RADIUS(radius), g);
}

void ui_canvas_clip_rect(ui_rect rect, ui_corners radius) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_CLIP_PUSH; c.rect = rect; c.radius = radius;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_clip_path(const ui_path_op *ops, uint32_t count) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !ops || count == 0) return;
    ui_path_op *cp = (ui_path_op *)vl_arena_alloc(&ctx->arena, sizeof(ui_path_op) * count, 4);
    if (!cp) return;
    vl_memcpy(cp, ops, sizeof(ui_path_op) * count);
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_CLIP_PATH;
    c.u.path.ops = cp;
    c.u.path.op_count = count;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_clip_pop(void) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_CLIP_POP;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_transform_push(float origin_x, float origin_y, float scale, float rotate_deg) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_TRANSFORM_PUSH;
    c.u.xform.origin_x   = origin_x;
    c.u.xform.origin_y   = origin_y;
    c.u.xform.scale      = scale > 0.001f ? scale : 1.0f;
    c.u.xform.rotate_rad = rotate_deg * (VL_PI / 180.0f);
    vl_canvas_record(ctx, &c);
}

void ui_canvas_transform_pop(void) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_TRANSFORM_POP;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_text_ex(float x, float y, const char *text, ui_font_family family,
                       float size, ui_font_weight weight, float letter_spacing, ui_color color) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !text || !text[0] || color.a == 0) return;
    size_t len = vl_strlen(text);
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_TEXT;
    c.rect = (ui_rect){ x, y, 0.0f, size };
    c.color = color;
    c.u.text.str = vl_arena_strdup(&ctx->arena, text, len);
    c.u.text.len = (uint32_t)len;
    c.u.text.family = family;
    c.u.text.size = size > 0.0f ? size : ctx->theme.font_size_sm;
    c.u.text.weight = weight ? weight : UI_WEIGHT_REGULAR;
    c.u.text.letter_spacing = letter_spacing;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_text(float x, float y, const char *text, float size, ui_font_weight weight, ui_color color) {
    ui_canvas_text_ex(x, y, text, UI_FONT_SANS, size, weight, 0.0f, color);
}

void ui_canvas_text_centered(float cx, float cy, const char *text, ui_font_family family,
                             float size, ui_font_weight weight, float letter_spacing, ui_color color) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !text || !text[0] || color.a == 0) return;
    ui_vec2 m = vl_measure_text_ls(ctx, text, vl_strlen(text), family, size, weight, letter_spacing);
    ui_canvas_text_ex(cx - m.x * 0.5f, cy - size * 0.52f, text, family, size, weight, letter_spacing, color);
}

uint32_t ui_build_ring_segment(ui_path_op *out, uint32_t max_ops,
                               float cx, float cy, float r_inner, float r_outer,
                               float a0, float a1, float corner_r) {
    if (!out || max_ops < 32 || r_outer <= r_inner + 0.5f || a1 <= a0 + 0.005f) return 0;
    float span = a1 - a0;
    float dr = r_outer - r_inner;
    float cr = corner_r;
    if (cr < 0.0f) cr = 0.0f;
    float max_cr = vl_minf(dr * 0.45f, vl_maxf(1.0f, r_inner) * span * 0.40f);
    if (cr > max_cr) cr = max_cr;

    float da_out = (r_outer > 1.0f) ? (cr / r_outer) : 0.0f;
    float da_in  = (r_inner > 1.0f) ? (cr / r_inner) : 0.0f;
    float k = 0.58f; /* Smooth corner fillet handle weight */

    float c0 = vl_cosf(a0), s0 = vl_sinf(a0);
    float c1 = vl_cosf(a1), s1 = vl_sinf(a1);
    float ao0 = a0 + da_out, ao1 = a1 - da_out;
    float ai0 = a0 + da_in,  ai1 = a1 - da_in;

    uint32_t n = 0;
    /* Start on left radial wall just below outer-left corner */
    float sx = cx + c0 * (r_outer - cr);
    float sy = cy + s0 * (r_outer - cr);
    out[n++] = (ui_path_op){ UI_PATH_MOVE, sx, sy, 0, 0, 0, 0 };

    /* Outer-left fillet */
    if (cr > 0.05f) {
        float ex = cx + vl_cosf(ao0) * r_outer;
        float ey = cy + vl_sinf(ao0) * r_outer;
        float vx = cx + c0 * r_outer, vy = cy + s0 * r_outer;
        out[n++] = (ui_path_op){ UI_PATH_CUBIC,
            sx + (vx - sx) * k, sy + (vy - sy) * k,
            ex + (vx - ex) * k, ey + (vy - ey) * k, ex, ey };
    }

    /* Outer arc */
    int osteps = 12;
    for (int i = 1; i <= osteps && n + 16 < max_ops; i++) {
        float a = ao0 + (ao1 - ao0) * ((float)i / (float)osteps);
        out[n++] = (ui_path_op){ UI_PATH_LINE, cx + vl_cosf(a) * r_outer, cy + vl_sinf(a) * r_outer, 0, 0, 0, 0 };
    }

    /* Outer-right fillet */
    float r1x = cx + c1 * (r_outer - cr);
    float r1y = cy + s1 * (r_outer - cr);
    if (cr > 0.05f) {
        float px = cx + vl_cosf(ao1) * r_outer, py = cy + vl_sinf(ao1) * r_outer;
        float vx = cx + c1 * r_outer, vy = cy + s1 * r_outer;
        out[n++] = (ui_path_op){ UI_PATH_CUBIC,
            px + (vx - px) * k, py + (vy - py) * k,
            r1x + (vx - r1x) * k, r1y + (vy - r1y) * k, r1x, r1y };
    }

    /* Right radial wall down to inner-right corner */
    float r2x = cx + c1 * (r_inner + cr);
    float r2y = cy + s1 * (r_inner + cr);
    out[n++] = (ui_path_op){ UI_PATH_LINE, r2x, r2y, 0, 0, 0, 0 };

    /* Inner-right fillet */
    if (cr > 0.05f) {
        float ex = cx + vl_cosf(ai1) * r_inner, ey = cy + vl_sinf(ai1) * r_inner;
        float vx = cx + c1 * r_inner, vy = cy + s1 * r_inner;
        out[n++] = (ui_path_op){ UI_PATH_CUBIC,
            r2x + (vx - r2x) * k, r2y + (vy - r2y) * k,
            ex + (vx - ex) * k, ey + (vy - ey) * k, ex, ey };
    }

    /* Inner arc (reverse: ai1 -> ai0) */
    int isteps = 10;
    for (int i = 1; i <= isteps && n + 4 < max_ops; i++) {
        float a = ai1 + (ai0 - ai1) * ((float)i / (float)isteps);
        out[n++] = (ui_path_op){ UI_PATH_LINE, cx + vl_cosf(a) * r_inner, cy + vl_sinf(a) * r_inner, 0, 0, 0, 0 };
    }

    /* Inner-left fillet */
    float l2x = cx + c0 * (r_inner + cr);
    float l2y = cy + s0 * (r_inner + cr);
    if (cr > 0.05f) {
        float px = cx + vl_cosf(ai0) * r_inner, py = cy + vl_sinf(ai0) * r_inner;
        float vx = cx + c0 * r_inner, vy = cy + s0 * r_inner;
        out[n++] = (ui_path_op){ UI_PATH_CUBIC,
            px + (vx - px) * k, py + (vy - py) * k,
            l2x + (vx - l2x) * k, l2y + (vy - l2y) * k, l2x, l2y };
    }

    out[n++] = (ui_path_op){ UI_PATH_CLOSE, 0, 0, 0, 0, 0, 0 };
    return n;
}

void ui_canvas_ring_segment(float cx, float cy, float r_inner, float r_outer,
                            float a0, float a1, float corner_r,
                            ui_color fill, float stroke_w, ui_color stroke) {
    ui_path_op ops[40];
    uint32_t n = ui_build_ring_segment(ops, 40, cx, cy, r_inner, r_outer, a0, a1, corner_r);
    if (n == 0) return;
    if (fill.a > 0) ui_canvas_path(ops, n, 0.0f, fill, true);
    if (stroke_w > 0.0f && stroke.a > 0) ui_canvas_path(ops, n, stroke_w, stroke, false);
}

/* ============================================================================
 * SPLINE HELPER: Smooth Catmull-Rom cubic Bezier with Y-clamping (no overshoot)
 * ========================================================================= */

static uint32_t vl_build_spline(const ui_vec2 *pts, int count, float min_y, float max_y,
                                ui_path_op *out, uint32_t max_ops) {
    if (count < 2 || max_ops < (uint32_t)count) return 0;
    uint32_t n = 0;
    out[n++] = (ui_path_op){ UI_PATH_MOVE, pts[0].x, pts[0].y, 0, 0, 0, 0 };
    const float tension = 0.30f;

    for (int i = 0; i < count - 1 && n < max_ops; i++) {
        ui_vec2 p0 = (i > 0) ? pts[i - 1] : pts[i];
        ui_vec2 p1 = pts[i];
        ui_vec2 p2 = pts[i + 1];
        ui_vec2 p3 = (i + 2 < count) ? pts[i + 2] : pts[i + 1];

        float c1x = p1.x + (p2.x - p0.x) * (tension * 0.5f);
        float c1y = vl_clampf(p1.y + (p2.y - p0.y) * (tension * 0.5f), min_y, max_y);
        float c2x = p2.x - (p3.x - p1.x) * (tension * 0.5f);
        float c2y = vl_clampf(p2.y - (p3.y - p1.y) * (tension * 0.5f), min_y, max_y);

        out[n++] = (ui_path_op){ UI_PATH_CUBIC, c1x, c1y, c2x, c2y, p2.x, p2.y };
    }
    return n;
}

static float vl_nice_ceil(float max_v) {
    if (max_v <= 0.0f) return 10.0f;
    float mag = 1.0f;
    while (max_v / mag > 10.0f) mag *= 10.0f;
    while (max_v / mag < 1.0f)  mag *= 0.1f;
    float norm = max_v / mag;
    float nice = 10.0f;
    if (norm <= 1.2f) nice = 1.2f;
    else if (norm <= 1.5f) nice = 1.5f;
    else if (norm <= 2.0f) nice = 2.0f;
    else if (norm <= 2.5f) nice = 2.5f;
    else if (norm <= 3.0f) nice = 3.0f;
    else if (norm <= 4.0f) nice = 4.0f;
    else if (norm <= 5.0f) nice = 5.0f;
    else if (norm <= 6.0f) nice = 6.0f;
    else if (norm <= 8.0f) nice = 8.0f;
    return nice * mag;
}

static const char *vl_fmt_axis_val(ui_ctx *ctx, float v, const char *pre, const char *suf) {
    const char *p = pre ? pre : "";
    const char *s = suf ? suf : "";
    if (vl_fabsf(v) >= 1000.0f) {
        return vl_arena_fmt(&ctx->arena, "%s%.1fk%s", p, (double)(v * 0.001f), s);
    }
    if (vl_fabsf(v - vl_roundf(v)) < 0.05f) {
        return vl_arena_fmt(&ctx->arena, "%s%.0f%s", p, (double)v, s);
    }
    return vl_arena_fmt(&ctx->arena, "%s%.1f%s", p, (double)v, s);
}

/* ============================================================================
 * 2. INTERACTIVE MULTI-SERIES SPLINE LINE / AREA CHART
 * ========================================================================= */

typedef struct vl_line_chart_data {
    ui_chart_series    series[6];
    int                scount;
    const char *const *labels;
    int                pcount;
    const char        *prefix;
    const char        *suffix;
    bool               hovered;
} vl_line_chart_data;

static void vl_paint_line_chart(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_line_chart_data *d = (const vl_line_chart_data *)data;
    const ui_theme *t = &ctx->theme;
    ui_rect r = node->rect;
    if (r.w < 60.0f || r.h < 50.0f || d->pcount < 2 || d->scount < 1) return;

    float max_v = 0.0f;
    for (int s = 0; s < d->scount; s++) {
        for (int i = 0; i < d->pcount; i++) {
            if (d->series[s].values[i] > max_v) max_v = d->series[s].values[i];
        }
    }
    float y_max = vl_nice_ceil(max_v * 1.06f);

    float pad_l = 48.0f, pad_r = 12.0f, pad_t = 10.0f, pad_b = 24.0f;
    ui_rect plot = {
        r.x + pad_l, r.y + pad_t,
        vl_maxf(10.0f, r.w - pad_l - pad_r),
        vl_maxf(10.0f, r.h - pad_t - pad_b)
    };

    /* Horizontal hairline grid & Y-axis labels */
    const int ticks = 4;
    for (int k = 0; k <= ticks; k++) {
        float frac = (float)k / (float)ticks;
        float gy = vl_roundf(plot.y + plot.h - frac * plot.h);
        ui_color gcol = (k == 0) ? t->border : t->border_subtle;
        vl_emit_line(ctx, plot.x, gy, plot.x + plot.w, gy, 1.0f, gcol, UI_CAP_BUTT);

        const char *ylbl = vl_fmt_axis_val(ctx, frac * y_max, d->prefix, d->suffix);
        size_t ylen = vl_strlen(ylbl);
        ui_vec2 ym = vl_measure_text(ctx, ylbl, ylen, UI_FONT_MONO, 10.5f, UI_WEIGHT_REGULAR);
        vl_emit_text(ctx, plot.x - ym.x - 8.0f, gy - 5.5f, ylbl, (uint32_t)ylen,
                     UI_FONT_MONO, 10.5f, UI_WEIGHT_REGULAR, false, t->text_muted);
    }

    /* X-axis labels */
    int npts = vl_mini(d->pcount, 64);
    if (d->labels) {
        int stride = vl_maxi(1, npts / vl_maxi(2, (int)(plot.w / 52.0f)));
        for (int i = 0; i < npts; i += stride) {
            if (!d->labels[i]) continue;
            float px = plot.x + ((float)i / (float)(npts - 1)) * plot.w;
            size_t ll = vl_strlen(d->labels[i]);
            ui_vec2 lm = vl_measure_text(ctx, d->labels[i], ll, UI_FONT_SANS, 11.0f, UI_WEIGHT_REGULAR);
            float lx = vl_clampf(px - lm.x * 0.5f, plot.x, plot.x + plot.w - lm.x);
            vl_emit_text(ctx, lx, plot.y + plot.h + 8.0f, d->labels[i], (uint32_t)ll,
                         UI_FONT_SANS, 11.0f, UI_WEIGHT_REGULAR, false, t->text_muted);
        }
    }

    /* Plot area fills first, then strokes on top */
    ui_vec2 pts[64];
    ui_path_op ops[72];

    for (int pass = 0; pass < 2; pass++) {
        for (int s = 0; s < d->scount; s++) {
            ui_color scol = d->series[s].color.a > 0 ? d->series[s].color : t->chart[s % 6];
            for (int i = 0; i < npts; i++) {
                float u = (float)i / (float)(npts - 1);
                float v = vl_clampf(d->series[s].values[i] / y_max, 0.0f, 1.0f);
                pts[i] = (ui_vec2){ plot.x + u * plot.w, plot.y + plot.h - v * plot.h };
            }
            uint32_t cnt = vl_build_spline(pts, npts, plot.y, plot.y + plot.h, ops, 68);
            if (pass == 0 && d->series[s].area_fill && cnt > 0) {
                ops[cnt++] = (ui_path_op){ UI_PATH_LINE, pts[npts - 1].x, plot.y + plot.h, 0, 0, 0, 0 };
                ops[cnt++] = (ui_path_op){ UI_PATH_LINE, pts[0].x, plot.y + plot.h, 0, 0, 0, 0 };
                ops[cnt++] = (ui_path_op){ UI_PATH_CLOSE, 0, 0, 0, 0, 0, 0 };
                ui_gradient g = ui_linear_gradient(
                    180.0f,
                    ui_alpha(scol, t->is_dark ? 0.28f : 0.20f),
                    ui_alpha(scol, 0.0f)
                );
                vl_emit_path_grad(ctx, ops, cnt, g, plot);
            } else if (pass == 1 && cnt > 0) {
                vl_emit_path(ctx, ops, cnt, 2.25f, scol, false, UI_CAP_ROUND);
            }
        }
    }

    /* Interactive hover crosshair + point markers + floating tooltip card */
    if (d->hovered && ctx->hovered_z <= node->eff_z &&
        ctx->mouse.x >= plot.x - 6.0f && ctx->mouse.x <= plot.x + plot.w + 6.0f &&
        ctx->mouse.y >= plot.y && ctx->mouse.y <= plot.y + plot.h) {
        float u = vl_clampf((ctx->mouse.x - plot.x) / plot.w, 0.0f, 1.0f);
        int idx = vl_clampi((int)vl_roundf(u * (float)(npts - 1)), 0, npts - 1);
        float hx = plot.x + ((float)idx / (float)(npts - 1)) * plot.w;

        vl_emit_line(ctx, hx, plot.y, hx, plot.y + plot.h, 1.0f, t->border_strong, UI_CAP_BUTT);

        for (int s = 0; s < d->scount; s++) {
            ui_color scol = d->series[s].color.a > 0 ? d->series[s].color : t->chart[s % 6];
            float v = vl_clampf(d->series[s].values[idx] / y_max, 0.0f, 1.0f);
            float hy = plot.y + plot.h - v * plot.h;
            vl_emit_arc(ctx, hx, hy, 7.5f, 0.0f, VL_TAU, 0.0f, ui_alpha(scol, 0.22f), false);
            vl_emit_arc(ctx, hx, hy, 4.5f, 0.0f, VL_TAU, 0.0f, scol, false);
            vl_emit_arc(ctx, hx, hy, 2.2f, 0.0f, VL_TAU, 0.0f, t->bg_surface, false);
        }

        /* Floating data tooltip card */
        float card_w = 158.0f;
        float row_h = 19.0f;
        bool has_hdr = (d->labels && d->labels[idx] && d->labels[idx][0]);
        float card_h = 14.0f + (has_hdr ? 19.0f : 0.0f) + (float)d->scount * row_h;
        float cx = (hx + 14.0f + card_w <= r.x + r.w) ? (hx + 14.0f) : (hx - card_w - 14.0f);
        float cy = vl_clampf(ctx->mouse.y - card_h * 0.5f, plot.y + 4.0f, plot.y + plot.h - card_h - 4.0f);
        ui_rect card = { cx, cy, card_w, card_h };

        vl_emit_shadow(ctx, card, UI_RADIUS(t->radius_md), t->shadow_md, 1.0f);
        vl_emit_rect(ctx, card, UI_RADIUS(t->radius_md), t->bg_elevated, NULL);
        vl_emit_border(ctx, card, UI_RADIUS(t->radius_md), UI_BORDER(1.0f, t->border));

        float ty = cy + 7.0f;
        if (has_hdr) {
            vl_emit_text(ctx, cx + 10.0f, ty, d->labels[idx], (uint32_t)vl_strlen(d->labels[idx]),
                         UI_FONT_SANS, 11.5f, UI_WEIGHT_SEMIBOLD, false, t->text_primary);
            ty += 19.0f;
        }
        for (int s = 0; s < d->scount; s++) {
            ui_color scol = d->series[s].color.a > 0 ? d->series[s].color : t->chart[s % 6];
            const char *sname = d->series[s].name ? d->series[s].name : "Series";
            const char *vstr = vl_fmt_axis_val(ctx, d->series[s].values[idx], d->prefix, d->suffix);
            size_t vlen = vl_strlen(vstr);
            ui_vec2 vm = vl_measure_text(ctx, vstr, vlen, UI_FONT_MONO, 11.0f, UI_WEIGHT_SEMIBOLD);

            vl_emit_arc(ctx, cx + 14.0f, ty + 6.0f, 3.8f, 0.0f, VL_TAU, 0.0f, scol, false);
            vl_emit_text(ctx, cx + 23.0f, ty, sname, (uint32_t)vl_strlen(sname),
                         UI_FONT_SANS, 11.0f, UI_WEIGHT_REGULAR, false, t->text_muted);
            vl_emit_text(ctx, cx + card_w - 10.0f - vm.x, ty, vstr, (uint32_t)vlen,
                         UI_FONT_MONO, 11.0f, UI_WEIGHT_SEMIBOLD, false, t->text_primary);
            ty += row_h;
        }
    }
}

void ui_line_chart(const char *id, const ui_chart_series *series, int series_count,
                   const char *const *labels, int point_count, float height,
                   const char *value_prefix, const char *value_suffix) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !series || series_count <= 0 || point_count < 2) return;
    const ui_theme *t = &ctx->theme;

    UI_ID_SCOPE(id ? id : "lchart") {
        UI_COL(.width = UI_FILL, .gap = 8.0f) {
            /* Legend row when multiple series are shown */
            if (series_count > 1) {
                UI_ROW(.width = UI_FILL, .gap = 16.0f, .justify = UI_JUSTIFY_END, .align = UI_ALIGN_CENTER) {
                    for (int s = 0; s < vl_mini(series_count, 6); s++) {
                        if (!series[s].name) continue;
                        ui_color sc = series[s].color.a > 0 ? series[s].color : t->chart[s % 6];
                        UI_ROW(.gap = 6.0f, .align = UI_ALIGN_CENTER) {
                            UI_BOX(.width = UI_PX(8.5f), .height = UI_PX(8.5f),
                                   .radius = UI_RADIUS_FULL, .bg = sc) {}
                            ui_text_small(series[s].name, t->text_secondary);
                        }
                    }
                }
            }

            ui_id cid = vl_id("_plot");
            ui_response r = vl_interact(ctx, cid, false, false, 0.1f);
            int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
            if (idx >= 0) {
                vl_node *n = &ctx->nodes[idx];
                n->id = cid;
                n->debug_id = id ? id : "line_chart";
                n->state = vl_state_get(ctx, cid, true);
                n->interactive = true;
                n->style.width = UI_FILL;
                n->style.height = UI_PX(height > 60.0f ? height : 210.0f);

                vl_line_chart_data *pd = (vl_line_chart_data *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 8);
                if (pd) {
                    int npts = vl_mini(point_count, 64);
                    pd->scount = vl_mini(series_count, 6);
                    for (int s = 0; s < pd->scount; s++) {
                        pd->series[s] = series[s];
                        if (series[s].name) {
                            pd->series[s].name = vl_arena_strdup(&ctx->arena, series[s].name, vl_strlen(series[s].name));
                        }
                        float *vcopy = (float *)vl_arena_alloc(&ctx->arena, sizeof(float) * (size_t)npts, 4);
                        if (vcopy && series[s].values) {
                            vl_memcpy(vcopy, series[s].values, sizeof(float) * (size_t)npts);
                        }
                        pd->series[s].values = vcopy;
                    }
                    if (labels) {
                        const char **lcopy = (const char **)vl_arena_alloc(&ctx->arena, sizeof(char *) * (size_t)npts, 8);
                        if (lcopy) {
                            for (int i = 0; i < npts; i++) {
                                lcopy[i] = labels[i] ? vl_arena_strdup(&ctx->arena, labels[i], vl_strlen(labels[i])) : NULL;
                            }
                        }
                        pd->labels = lcopy;
                    }
                    pd->pcount = npts;
                    pd->prefix = value_prefix ? vl_arena_strdup(&ctx->arena, value_prefix, vl_strlen(value_prefix)) : NULL;
                    pd->suffix = value_suffix ? vl_arena_strdup(&ctx->arena, value_suffix, vl_strlen(value_suffix)) : NULL;
                    pd->hovered = r.hovered;
                    n->paint_fn = vl_paint_line_chart;
                    n->paint_data = pd;
                }
            }
        }
    }
}

/* ============================================================================
 * 3. INTERACTIVE ROUNDED BAR CHART
 * ========================================================================= */

typedef struct vl_bar_chart_data {
    const float       *values;
    const char *const *labels;
    int                count;
    ui_color           color;
    const char        *suffix;
    bool               hovered;
} vl_bar_chart_data;

static void vl_paint_bar_chart(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_bar_chart_data *d = (const vl_bar_chart_data *)data;
    const ui_theme *t = &ctx->theme;
    ui_rect r = node->rect;
    if (r.w < 40.0f || r.h < 40.0f || d->count <= 0) return;

    float max_v = 0.0f;
    for (int i = 0; i < d->count; i++) if (d->values[i] > max_v) max_v = d->values[i];
    float y_max = vl_nice_ceil(max_v * 1.1f);

    float pad_l = 38.0f, pad_r = 8.0f, pad_t = 14.0f, pad_b = 24.0f;
    ui_rect plot = {
        r.x + pad_l, r.y + pad_t,
        vl_maxf(10.0f, r.w - pad_l - pad_r),
        vl_maxf(10.0f, r.h - pad_t - pad_b)
    };

    for (int k = 0; k <= 4; k++) {
        float frac = (float)k / 4.0f;
        float gy = vl_roundf(plot.y + plot.h - frac * plot.h);
        vl_emit_line(ctx, plot.x, gy, plot.x + plot.w, gy, 1.0f,
                     k == 0 ? t->border : t->border_subtle, UI_CAP_BUTT);
        const char *yl = vl_fmt_axis_val(ctx, frac * y_max, "", d->suffix);
        size_t ylen = vl_strlen(yl);
        ui_vec2 ym = vl_measure_text(ctx, yl, ylen, UI_FONT_MONO, 10.0f, UI_WEIGHT_REGULAR);
        vl_emit_text(ctx, plot.x - ym.x - 6.0f, gy - 5.0f, yl, (uint32_t)ylen,
                     UI_FONT_MONO, 10.0f, UI_WEIGHT_REGULAR, false, t->text_muted);
    }

    float slot_w = plot.w / (float)d->count;
    float bar_w = vl_clampf(slot_w * 0.58f, 6.0f, 38.0f);
    ui_color base = d->color.a > 0 ? d->color : t->accent;
    int hov_idx = -1;

    for (int i = 0; i < d->count; i++) {
        float cx = plot.x + ((float)i + 0.5f) * slot_w;
        float frac = vl_clampf(d->values[i] / y_max, 0.0f, 1.0f);
        float bh = vl_maxf(2.0f, frac * plot.h);
        ui_rect br = { cx - bar_w * 0.5f, plot.y + plot.h - bh, bar_w, bh };

        bool is_h = d->hovered && ctx->hovered_z <= node->eff_z &&
                    ctx->mouse.x >= plot.x + (float)i * slot_w &&
                    ctx->mouse.x < plot.x + (float)(i + 1) * slot_w &&
                    ctx->mouse.y >= plot.y && ctx->mouse.y <= plot.y + plot.h;
        if (is_h) hov_idx = i;

        ui_color bc = is_h ? ui_lighten(base, 0.12f) : base;
        ui_gradient g = ui_linear_gradient(180.0f, ui_lighten(bc, 0.08f), ui_alpha(bc, 0.85f));
        vl_emit_rect(ctx, br, UI_RADIUS_TOP(vl_minf(6.0f, t->radius_sm)), bc, &g);

        if (d->labels && d->labels[i]) {
            size_t ll = vl_strlen(d->labels[i]);
            ui_vec2 lm = vl_measure_text(ctx, d->labels[i], ll, UI_FONT_SANS, 10.5f, UI_WEIGHT_REGULAR);
            vl_emit_text(ctx, cx - lm.x * 0.5f, plot.y + plot.h + 7.0f, d->labels[i], (uint32_t)ll,
                         UI_FONT_SANS, 10.5f, is_h ? UI_WEIGHT_SEMIBOLD : UI_WEIGHT_REGULAR,
                         false, is_h ? t->text_primary : t->text_muted);
        }
    }

    if (hov_idx >= 0) {
        float cx = plot.x + ((float)hov_idx + 0.5f) * slot_w;
        float bh = vl_clampf(d->values[hov_idx] / y_max, 0.0f, 1.0f) * plot.h;
        const char *vs = vl_fmt_axis_val(ctx, d->values[hov_idx], "", d->suffix);
        size_t vl = vl_strlen(vs);
        ui_vec2 vm = vl_measure_text(ctx, vs, vl, UI_FONT_MONO, 11.0f, UI_WEIGHT_SEMIBOLD);
        float pw = vm.x + 14.0f, ph = 22.0f;
        ui_rect pill = {
            vl_clampf(cx - pw * 0.5f, r.x + 2.0f, r.x + r.w - pw - 2.0f),
            vl_maxf(r.y, plot.y + plot.h - bh - ph - 6.0f),
            pw, ph
        };
        vl_emit_shadow(ctx, pill, UI_RADIUS(5.0f), t->shadow_sm, 1.0f);
        vl_emit_rect(ctx, pill, UI_RADIUS(5.0f), t->tooltip_bg, NULL);
        vl_emit_text(ctx, pill.x + 7.0f, pill.y + 5.5f, vs, (uint32_t)vl,
                     UI_FONT_MONO, 11.0f, UI_WEIGHT_SEMIBOLD, false, t->tooltip_text);
    }
}

void ui_bar_chart(const char *id, const float *values, const char *const *labels,
                  int count, float height, ui_color bar_color, const char *value_suffix) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !values || count <= 0) return;

    ui_id cid = vl_id(id ? id : "bchart");
    ui_response r = vl_interact(ctx, cid, false, false, 0.1f);
    int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    n->id = cid;
    n->debug_id = id ? id : "bar_chart";
    n->state = vl_state_get(ctx, cid, true);
    n->interactive = true;
    n->style.width = UI_FILL;
    n->style.height = UI_PX(height > 60.0f ? height : 180.0f);

    vl_bar_chart_data *pd = (vl_bar_chart_data *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 8);
    if (pd) {
        float *vcopy = (float *)vl_arena_alloc(&ctx->arena, sizeof(float) * (size_t)count, 4);
        if (vcopy) vl_memcpy(vcopy, values, sizeof(float) * (size_t)count);
        pd->values = vcopy;
        if (labels) {
            const char **lcopy = (const char **)vl_arena_alloc(&ctx->arena, sizeof(char *) * (size_t)count, 8);
            if (lcopy) {
                for (int i = 0; i < count; i++) {
                    lcopy[i] = labels[i] ? vl_arena_strdup(&ctx->arena, labels[i], vl_strlen(labels[i])) : NULL;
                }
            }
            pd->labels = lcopy;
        }
        pd->count = count;
        pd->color = bar_color;
        pd->suffix = value_suffix ? vl_arena_strdup(&ctx->arena, value_suffix, vl_strlen(value_suffix)) : NULL;
        pd->hovered = r.hovered;
        n->paint_fn = vl_paint_bar_chart;
        n->paint_data = pd;
    }
}

/* ============================================================================
 * 4. INTERACTIVE DONUT / RING CHART
 * ========================================================================= */

typedef struct vl_donut_data {
    const ui_donut_slice *slices;
    int                   count;
    float                 thickness;
    const char           *title;
    const char           *sub;
    bool                  hovered;
} vl_donut_data;

static void vl_paint_donut(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_donut_data *d = (const vl_donut_data *)data;
    const ui_theme *t = &ctx->theme;
    float cx = node->rect.x + node->rect.w * 0.5f;
    float cy = node->rect.y + node->rect.h * 0.5f;
    float th = d->thickness;
    float r  = vl_minf(node->rect.w, node->rect.h) * 0.5f - th * 0.5f - 4.0f;
    if (r <= 6.0f) return;

    float total = 0.0f;
    for (int i = 0; i < d->count; i++) if (d->slices[i].value > 0.0f) total += d->slices[i].value;
    if (total <= 0.0001f) return;

    /* Detect hovered slice by polar angle & radius */
    int hov = -1;
    float m_ang = 0.0f;
    if (d->hovered && ctx->hovered_z <= node->eff_z) {
        float dx = ctx->mouse.x - cx, dy = ctx->mouse.y - cy;
        float dist = vl_sqrtf(dx * dx + dy * dy);
        if (dist >= r - th * 0.7f && dist <= r + th * 0.7f) {
            m_ang = vl_atan2f(dy, dx) + VL_HALF_PI;
            if (m_ang < 0.0f) m_ang += VL_TAU;
            hov = -2;
        }
    }

    float a = -VL_HALF_PI;
    float gap = (d->count > 1) ? 0.032f : 0.0f;
    for (int i = 0; i < d->count; i++) {
        if (d->slices[i].value <= 0.0f) continue;
        float sweep = (d->slices[i].value / total) * VL_TAU;
        float rel_s = a + VL_HALF_PI;
        if (hov == -2 && m_ang >= rel_s && m_ang < rel_s + sweep) hov = i;

        bool is_h = (hov == i);
        ui_color col = d->slices[i].color.a > 0 ? d->slices[i].color : t->chart[i % 6];
        float a0 = a + gap * 0.5f;
        float a1 = a + vl_maxf(0.01f, sweep - gap * 0.5f);
        vl_emit_arc(ctx, cx, cy, is_h ? r + 2.0f : r, a0, a1,
                    is_h ? th + 3.5f : th, is_h ? ui_lighten(col, 0.08f) : col, false);
        a += sweep;
    }

    /* Center label (updates dynamically to hovered slice!) */
    const char *ct = d->title;
    const char *cs = d->sub;
    if (hov >= 0) {
        float pct = (d->slices[hov].value / total) * 100.0f;
        ct = vl_arena_fmt(&ctx->arena, "%.0f%%", (double)pct);
        cs = d->slices[hov].label;
    }
    if (ct && ct[0]) {
        size_t cl = vl_strlen(ct);
        ui_vec2 cm = vl_measure_text(ctx, ct, cl, UI_FONT_SANS, t->font_size_lg, UI_WEIGHT_BOLD);
        float y_off = (cs && cs[0]) ? -12.0f : -8.0f;
        vl_emit_text(ctx, cx - cm.x * 0.5f, cy + y_off, ct, (uint32_t)cl,
                     UI_FONT_SANS, t->font_size_lg, UI_WEIGHT_BOLD, false, t->text_primary);
    }
    if (cs && cs[0]) {
        size_t sl = vl_strlen(cs);
        ui_vec2 sm = vl_measure_text(ctx, cs, sl, UI_FONT_SANS, t->font_size_xs, UI_WEIGHT_MEDIUM);
        vl_emit_text(ctx, cx - sm.x * 0.5f, cy + 9.0f, cs, (uint32_t)sl,
                     UI_FONT_SANS, t->font_size_xs, UI_WEIGHT_MEDIUM, false, t->text_muted);
    }
}

void ui_donut_chart(const char *id, const ui_donut_slice *slices, int count,
                    float diameter, float thickness,
                    const char *center_title, const char *center_subtitle) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !slices || count <= 0) return;

    float dia = diameter > 60.0f ? diameter : 156.0f;
    ui_id cid = vl_id(id ? id : "donut");
    ui_response r = vl_interact(ctx, cid, false, false, 0.1f);

    int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    n->id = cid;
    n->debug_id = id ? id : "donut_chart";
    n->state = vl_state_get(ctx, cid, true);
    n->interactive = true;
    n->style.width = UI_PX(dia);
    n->style.height = UI_PX(dia);
    n->style.no_shrink = true;

    vl_donut_data *pd = (vl_donut_data *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 8);
    if (pd) {
        ui_donut_slice *scopy = (ui_donut_slice *)vl_arena_alloc(
            &ctx->arena, sizeof(ui_donut_slice) * (size_t)count, 8);
        if (scopy) {
            for (int i = 0; i < count; i++) {
                scopy[i] = slices[i];
                if (slices[i].label) {
                    scopy[i].label = vl_arena_strdup(&ctx->arena, slices[i].label, vl_strlen(slices[i].label));
                }
            }
        }
        pd->slices = scopy;
        pd->count = count;
        pd->thickness = thickness > 4.0f ? thickness : 20.0f;
        pd->title = center_title ? vl_arena_strdup(&ctx->arena, center_title, vl_strlen(center_title)) : NULL;
        pd->sub = center_subtitle ? vl_arena_strdup(&ctx->arena, center_subtitle, vl_strlen(center_subtitle)) : NULL;
        pd->hovered = r.hovered;
        n->paint_fn = vl_paint_donut;
        n->paint_data = pd;
    }
}

/* ============================================================================
 * 5. INLINE SPARKLINE
 * ========================================================================= */

typedef struct vl_spark_data {
    const float *values;
    int          count;
    ui_color     color;
} vl_spark_data;

static void vl_paint_sparkline(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_spark_data *d = (const vl_spark_data *)data;
    ui_rect r = vl_rect_inset(node->rect, UI_PAD(3.0f, 3.0f));
    int n = vl_mini(d->count, 48);
    if (n < 2 || r.w < 8.0f || r.h < 6.0f) return;

    float mn = d->values[0], mx = d->values[0];
    for (int i = 1; i < n; i++) {
        if (d->values[i] < mn) mn = d->values[i];
        if (d->values[i] > mx) mx = d->values[i];
    }
    float span = (mx - mn) > 0.0001f ? (mx - mn) : 1.0f;

    ui_vec2 pts[48];
    for (int i = 0; i < n; i++) {
        float u = (float)i / (float)(n - 1);
        float v = (d->values[i] - mn) / span;
        pts[i] = (ui_vec2){ r.x + u * r.w, r.y + r.h - v * r.h };
    }

    ui_path_op ops[54];
    uint32_t cnt = vl_build_spline(pts, n, r.y, r.y + r.h, ops, 50);
    if (cnt > 0) {
        uint32_t line_cnt = cnt;
        ops[cnt++] = (ui_path_op){ UI_PATH_LINE, pts[n - 1].x, node->rect.y + node->rect.h, 0, 0, 0, 0 };
        ops[cnt++] = (ui_path_op){ UI_PATH_LINE, pts[0].x, node->rect.y + node->rect.h, 0, 0, 0, 0 };
        ops[cnt++] = (ui_path_op){ UI_PATH_CLOSE, 0, 0, 0, 0, 0, 0 };
        ui_gradient g = ui_linear_gradient(180.0f, ui_alpha(d->color, 0.24f), ui_alpha(d->color, 0.0f));
        vl_emit_path_grad(ctx, ops, cnt, g, node->rect);
        vl_emit_path(ctx, ops, line_cnt, 1.85f, d->color, false, UI_CAP_ROUND);
        vl_emit_arc(ctx, pts[n - 1].x, pts[n - 1].y, 2.6f, 0.0f, VL_TAU, 0.0f, d->color, false);
    }
}

void ui_sparkline(const char *id, const float *values, int count, float width, float height, ui_color color) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !values || count < 2) return;
    (void)id;

    int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    n->style.width = width > 0.0f ? UI_PX(width) : UI_FILL;
    n->style.height = UI_PX(height > 0.0f ? height : 30.0f);
    n->style.no_shrink = (width > 0.0f);

    vl_spark_data *pd = (vl_spark_data *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 8);
    if (pd) {
        int npts = vl_mini(count, 48);
        float *vcopy = (float *)vl_arena_alloc(&ctx->arena, sizeof(float) * (size_t)npts, 4);
        if (vcopy) vl_memcpy(vcopy, values, sizeof(float) * (size_t)npts);
        pd->values = vcopy;
        pd->count = npts;
        pd->color = color.a > 0 ? color : ctx->theme.accent;
        n->paint_fn = vl_paint_sparkline;
        n->paint_data = pd;
    }
}
