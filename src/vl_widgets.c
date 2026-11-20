/*
 * vl_widgets.c — Full modern declarative & retained widget suite
 */

#include "vl_internal.h"

/* Strip optional "##id_suffix" from displayed text while keeping full string for hashing */
static size_t vl_visible_len(const char *s) {
    if (!s) return 0;
    for (size_t i = 0; s[i]; i++) {
        if (s[i] == '#' && s[i + 1] == '#') return i;
    }
    return vl_strlen(s);
}

static const char *vl_visible_str(ui_ctx *ctx, const char *s) {
    if (!s) return "";
    size_t vlen = vl_visible_len(s);
    if (s[vlen] == '\0') return s;
    return vl_arena_strdup(&ctx->arena, s, vlen);
}

static void vl_variant_colors(const ui_theme *t, ui_variant v,
                              ui_color *fg, ui_color *bg, ui_color *bd, ui_icon_id *icon) {
    switch (v) {
        case UI_VAR_PRIMARY:
            *fg = t->accent; *bg = t->accent_soft; *bd = t->accent_border;
            *icon = UI_ICON_SPARKLES; break;
        case UI_VAR_SUCCESS:
            *fg = t->success; *bg = t->success_soft; *bd = ui_alpha(t->success, 0.30f);
            *icon = UI_ICON_CHECK_CIRCLE; break;
        case UI_VAR_WARNING:
            *fg = t->warning; *bg = t->warning_soft; *bd = ui_alpha(t->warning, 0.32f);
            *icon = UI_ICON_ALERT; break;
        case UI_VAR_DANGER:
            *fg = t->danger; *bg = t->danger_soft; *bd = ui_alpha(t->danger, 0.30f);
            *icon = UI_ICON_X_CIRCLE; break;
        case UI_VAR_INFO:
            *fg = t->info; *bg = t->info_soft; *bd = ui_alpha(t->info, 0.30f);
            *icon = UI_ICON_INFO; break;
        case UI_VAR_OUTLINE:
            *fg = t->text_secondary; *bg = UI_COLOR_NONE; *bd = t->border_strong;
            *icon = UI_ICON_INFO; break;
        case UI_VAR_NEUTRAL:
        default:
            *fg = t->text_secondary; *bg = t->bg_subtle; *bd = t->border;
            *icon = UI_ICON_INFO; break;
    }
}

/* ============================================================================
 * 1. DECLARATIVE CONTAINERS (BOX, ROW, COL, CARD, SCROLL, DIVIDERS)
 * ========================================================================= */

static void vl_merge_box_style(ui_style *out, const ui_box_desc *d, ui_dir default_dir) {
    if (d->cls) {
        *out = *d->cls;
    } else {
        vl_memset(out, 0, sizeof(*out));
        out->dir = default_dir;
    }

    if (d->has_dir) out->dir = d->dir;
    else if (!d->cls) out->dir = default_dir;

    if (d->wrap) out->wrap = true;
    if (d->justify != UI_JUSTIFY_START) out->justify = d->justify;
    if (d->align != UI_ALIGN_AUTO) out->align = d->align;
    if (d->align_self != UI_ALIGN_AUTO) out->align_self = d->align_self;

    if (d->width.kind != UI_SIZE_FIT || d->width.value != 0.0f) out->width = d->width;
    if (d->height.kind != UI_SIZE_FIT || d->height.value != 0.0f) out->height = d->height;
    if (d->min_w > 0.0f) out->min_w = d->min_w;
    if (d->max_w > 0.0f) out->max_w = d->max_w;
    if (d->min_h > 0.0f) out->min_h = d->min_h;
    if (d->max_h > 0.0f) out->max_h = d->max_h;
    if (d->aspect_ratio > 0.0f) out->aspect_ratio = d->aspect_ratio;
    if (d->has_flex_shrink) { out->flex_shrink = d->flex_shrink; out->has_flex_shrink = true; }
    if (d->no_shrink) out->no_shrink = true;

    if (d->grid_col_count > 0) {
        out->grid_col_count = d->grid_col_count > UI_MAX_GRID_COLS ? UI_MAX_GRID_COLS : d->grid_col_count;
        for (uint8_t k = 0; k < out->grid_col_count; k++) out->grid_cols[k] = d->grid_cols[k];
    }
    if (d->grid_row_height > 0.0f) out->grid_row_height = d->grid_row_height;
    if (d->grid_col > 0) out->grid_col = d->grid_col;
    if (d->grid_row > 0) out->grid_row = d->grid_row;
    if (d->col_span > 0) out->col_span = d->col_span;
    if (d->row_span > 0) out->row_span = d->row_span;

    if (d->padding.top != 0 || d->padding.right != 0 || d->padding.bottom != 0 || d->padding.left != 0)
        out->padding = d->padding;
    if (d->margin.top != 0 || d->margin.right != 0 || d->margin.bottom != 0 || d->margin.left != 0)
        out->margin = d->margin;
    if (d->gap != 0.0f) out->gap = d->gap;
    if (d->row_gap != 0.0f) out->row_gap = d->row_gap;

    if (d->position != UI_POS_RELATIVE) out->position = d->position;
    if (d->left != 0.0f) out->left = d->left;
    if (d->top != 0.0f) out->top = d->top;
    if (d->right != 0.0f || d->has_right) { out->right = d->right; out->has_right = true; }
    if (d->bottom != 0.0f || d->has_bottom) { out->bottom = d->bottom; out->has_bottom = true; }
    if (d->z_index != 0) out->z_index = d->z_index;

    if (d->overflow_x != UI_OVERFLOW_VISIBLE) out->overflow_x = d->overflow_x;
    if (d->overflow_y != UI_OVERFLOW_VISIBLE) out->overflow_y = d->overflow_y;
    if (d->clip) out->clip = true;

    if (d->bg.a > 0) out->bg = d->bg;
    if (d->gradient.type != UI_GRAD_NONE) out->gradient = d->gradient;
    if (d->border.color.a > 0) out->border = d->border;
    if (d->border_dash.count > 0) out->border_dash = d->border_dash;
    if (d->radius.tl > 0 || d->radius.tr > 0 || d->radius.br > 0 || d->radius.bl > 0)
        out->radius = d->radius;
    if (d->shadow.color.a > 0 || d->shadow.color2.a > 0) out->shadow = d->shadow;
    if (d->inset_shadow.color.a > 0) out->inset_shadow = d->inset_shadow;
    if (d->backdrop_blur > 0.0f) out->backdrop_blur = d->backdrop_blur;
    if (d->backdrop_saturate > 0.0f) out->backdrop_saturate = d->backdrop_saturate;
    if (d->backdrop_refraction > 0.0f) out->backdrop_refraction = d->backdrop_refraction;
    if (d->backdrop_tint.a > 0) out->backdrop_tint = d->backdrop_tint;
    if (d->blend_mode != UI_BLEND_NORMAL) out->blend_mode = d->blend_mode;
    if (d->translate_x != 0.0f) out->translate_x = d->translate_x;
    if (d->translate_y != 0.0f) out->translate_y = d->translate_y;
    if (d->scale > 0.0f) out->scale = d->scale;
    if (d->rotate_deg != 0.0f) out->rotate_deg = d->rotate_deg;
    if (d->has_opacity) { out->opacity = d->opacity; out->has_opacity = true; }
}

static void vl_apply_state_style(ui_style *st, const ui_state_style *ss, float t) {
    if (t <= 0.001f) return;
    if (ss->bg.a > 0) st->bg = ui_mix(st->bg, ss->bg, t);
    if (ss->border_color.a > 0) {
        st->border.color = ui_mix(st->border.color, ss->border_color, t);
        if (st->border.top <= 0 && st->border.right <= 0 && st->border.bottom <= 0 && st->border.left <= 0) {
            st->border.top = st->border.right = st->border.bottom = st->border.left = 1.0f;
        }
    }
    if (ss->has_translate_y || ss->translate_y != 0.0f) {
        st->translate_y = vl_lerpf(st->translate_y, ss->translate_y, t);
    }
    if ((ss->has_shadow || ss->shadow.color.a > 0) && t > 0.35f) {
        st->shadow = ss->shadow;
    }
}

static ui_response vl_box_begin_impl(const ui_box_desc *desc, ui_dir default_dir) {
    ui_response res;
    vl_memset(&res, 0, sizeof(res));
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return res;

    ui_box_desc empty;
    if (!desc) { vl_memset(&empty, 0, sizeof(empty)); desc = &empty; }

    int32_t idx = vl_node_push(ctx, VL_NODE_BOX);
    if (idx < 0) return res;
    vl_node *n = &ctx->nodes[idx];

    vl_merge_box_style(&n->style, desc, default_dir);
    n->debug_id = (ctx->inspector && desc->id) ? vl_arena_strdup(&ctx->arena, desc->id, vl_strlen(desc->id)) : NULL;
    n->interactive = desc->interactive || desc->focusable;
    n->focusable = desc->focusable;
    n->disabled = desc->disabled;
    n->cursor = desc->cursor;

    ui_accessible_role a11y_role = desc->accessible_role;
    if (a11y_role == UI_A11Y_ROLE_NONE) {
        if (n->focusable) a11y_role = UI_A11Y_ROLE_BUTTON;
        else if (desc->accessible_name || desc->accessible_description || desc->accessible_value ||
                 desc->accessible_state != 0) a11y_role = UI_A11Y_ROLE_GROUP;
    }
    if (a11y_role != UI_A11Y_ROLE_NONE) {
        const char *a11y_name = desc->accessible_name;
        if ((!a11y_name || !a11y_name[0]) && desc->id && desc->id[0]) a11y_name = desc->id;
        vl_node_set_accessibility(ctx, n, &(ui_accessible_semantics){
            .role = a11y_role,
            .name = a11y_name,
            .description = desc->accessible_description,
            .value = desc->accessible_value,
            .state = desc->accessible_state,
            .value_min = desc->accessible_value_min,
            .value_max = desc->accessible_value_max,
            .value_now = desc->accessible_value_now
        });
    }

    bool needs_state = (desc->id && desc->id[0]) ||
                       n->interactive ||
                       n->style.overflow_x == UI_OVERFLOW_SCROLL ||
                       n->style.overflow_x == UI_OVERFLOW_AUTO ||
                       n->style.overflow_y == UI_OVERFLOW_SCROLL ||
                       n->style.overflow_y == UI_OVERFLOW_AUTO;

    if (needs_state && desc->id && desc->id[0]) {
        n->id = vl_id(desc->id);
        if (n->interactive) {
            res = vl_interact(ctx, n->id, n->focusable, n->disabled,
                              desc->transition > 0.0f ? desc->transition : 0.15f);
            vl_apply_state_style(&n->style, &desc->hover, res.hover_t);
            vl_apply_state_style(&n->style, &desc->active, res.active_t);
            vl_apply_state_style(&n->style, &desc->focus, res.focus_t);
        }
        n->state = vl_state_get(ctx, n->id, true);
        if (n->state && !n->interactive) {
            res.id = n->id;
            res.rect = n->state->rect;
        }
    }

    vl_parent_push(ctx, idx);
    return res;
}

ui_response ui_box_begin(const ui_box_desc *desc) {
    return vl_box_begin_impl(desc, desc && desc->has_dir ? desc->dir : UI_DIR_COL);
}

ui_response ui_row_begin(const ui_box_desc *desc) {
    return vl_box_begin_impl(desc, UI_DIR_ROW);
}

ui_response ui_col_begin(const ui_box_desc *desc) {
    return vl_box_begin_impl(desc, UI_DIR_COL);
}

ui_response ui_grid_begin(const ui_box_desc *desc) {
    ui_box_desc d;
    vl_memset(&d, 0, sizeof(d));
    if (desc) d = *desc;
    d.dir = UI_DIR_GRID;
    d.has_dir = true;
    if (d.grid_col_count == 0) {
        d.grid_col_count = 2;
        d.grid_cols[0] = UI_FR(1.0f);
        d.grid_cols[1] = UI_FR(1.0f);
    }
    return vl_box_begin_impl(&d, UI_DIR_GRID);
}

ui_response ui_grid_cols_begin(uint8_t equal_cols, const ui_box_desc *desc) {
    ui_box_desc d;
    vl_memset(&d, 0, sizeof(d));
    if (desc) d = *desc;
    d.dir = UI_DIR_GRID;
    d.has_dir = true;
    uint8_t nc = (uint8_t)vl_clampi(equal_cols > 0 ? (int)equal_cols : 1, 1, UI_MAX_GRID_COLS);
    d.grid_col_count = nc;
    for (uint8_t i = 0; i < nc; i++) d.grid_cols[i] = UI_FR(1.0f);
    return vl_box_begin_impl(&d, UI_DIR_GRID);
}

void ui_box_end(void) {
    ui_ctx *ctx = vl_ctx();
    if (ctx) vl_parent_pop(ctx);
}

ui_response ui_card_begin(const ui_box_desc *overrides) {
    const ui_theme *t = ui_get_theme();
    ui_box_desc d;
    vl_memset(&d, 0, sizeof(d));
    if (overrides) d = *overrides;
    if (d.padding.top == 0 && d.padding.right == 0 && d.padding.bottom == 0 && d.padding.left == 0)
        d.padding = UI_PAD_ALL(20.0f);
    if (d.gap == 0.0f) d.gap = 12.0f;
    if (d.bg.a == 0 && d.gradient.type == UI_GRAD_NONE) d.bg = t->bg_surface;
    if (d.border.color.a == 0) d.border = UI_BORDER(1.0f, t->border);
    if (d.radius.tl == 0 && d.radius.tr == 0 && d.radius.br == 0 && d.radius.bl == 0)
        d.radius = UI_RADIUS(t->radius_lg);
    if (d.shadow.color.a == 0 && d.shadow.color2.a == 0) d.shadow = t->shadow_sm;
    return vl_box_begin_impl(&d, d.has_dir ? d.dir : UI_DIR_COL);
}

ui_response ui_scroll_begin(const char *id, const ui_box_desc *desc) {
    ui_box_desc d;
    vl_memset(&d, 0, sizeof(d));
    if (desc) d = *desc;
    d.id = id ? id : "scroll";
    if (d.overflow_y == UI_OVERFLOW_VISIBLE) d.overflow_y = UI_OVERFLOW_AUTO;
    if (d.width.kind == UI_SIZE_FIT && d.width.value == 0.0f) d.width = UI_FILL;
    if (d.height.kind == UI_SIZE_FIT && d.height.value == 0.0f) d.height = UI_FILL;
    return vl_box_begin_impl(&d, d.has_dir ? d.dir : UI_DIR_COL);
}

void ui_scroll_end(void) {
    ui_box_end();
}

void ui_scroll_set(const char *id, float scroll_y) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    vl_widget_state *s = vl_state_get(ctx, vl_id(id), true);
    if (s) {
        s->scroll_y = vl_maxf(0.0f, scroll_y);
        s->scroll_target_y = s->scroll_y;
    }
}

float ui_scroll_get(const char *id) {
    vl_widget_state *s = vl_state_find(vl_ctx(), vl_id(id));
    return s ? s->scroll_y : 0.0f;
}

static void vl_virtual_spacer(float height) {
    if (height <= 0.0f) return;
    (void)ui_box_begin(&(ui_box_desc){
        .width = UI_FILL, .height = UI_PX(height), .no_shrink = true
    });
    ui_box_end();
}

ui_virtual_range ui_virtual_list_begin(const char *id, int item_count,
                                        float item_height, float viewport_height) {
    ui_virtual_range range = { 0, 0, item_count, item_height, false };
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return range;
    if (item_count < 0) item_count = 0;
    if (item_height < 1.0f) item_height = 1.0f;
    if (viewport_height < 1.0f) viewport_height = 1.0f;

    float scroll = ui_scroll_get(id ? id : "virtual_list");
    if (scroll < 0.0f) scroll = 0.0f;
    const int overscan = 2;
    int first = (int)(scroll / item_height) - overscan;
    if (first < 0) first = 0;
    int visible_end = (int)((scroll + viewport_height) / item_height);
    if ((float)visible_end * item_height < scroll + viewport_height) visible_end++;
    int end = visible_end + overscan;
    if (end > item_count) end = item_count;
    if (end < first) end = first;

    (void)ui_scroll_begin(id ? id : "virtual_list", &(ui_box_desc){
        .width = UI_FILL, .height = UI_PX(viewport_height),
        .overflow_y = UI_OVERFLOW_AUTO, .clip = true
    });
    range.first = first;
    range.end = end;
    range.item_count = item_count;
    range.item_height = item_height;
    range.active = true;
    vl_virtual_spacer((float)first * item_height);
    return range;
}

void ui_virtual_list_end(ui_virtual_range range) {
    if (!range.active) return;
    int remaining = range.item_count - range.end;
    if (remaining < 0) remaining = 0;
    vl_virtual_spacer((float)remaining * range.item_height);
    ui_scroll_end();
}

void ui_spacer(void) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    int32_t idx = vl_node_push(ctx, VL_NODE_BOX);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    if (n->parent >= 0 && ctx->nodes[n->parent].style.dir == UI_DIR_ROW) {
        n->style.width = UI_GROW(1.0f);
        n->style.height = UI_PX(1.0f);
    } else {
        n->style.width = UI_PX(1.0f);
        n->style.height = UI_GROW(1.0f);
    }
}

void ui_gap_box(float px) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    int32_t idx = vl_node_push(ctx, VL_NODE_BOX);
    if (idx < 0) return;
    ctx->nodes[idx].style.width = UI_PX(px);
    ctx->nodes[idx].style.height = UI_PX(px);
    ctx->nodes[idx].style.no_shrink = true;
}

void ui_divider(void) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    int32_t idx = vl_node_push(ctx, VL_NODE_BOX);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    n->style.width = UI_FILL;
    n->style.height = UI_PX(1.0f);
    n->style.no_shrink = true;
    n->style.bg = ctx->theme.border;
}

void ui_vdivider(float height) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    int32_t idx = vl_node_push(ctx, VL_NODE_BOX);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    n->style.width = UI_PX(1.0f);
    n->style.height = height > 0.0f ? UI_PX(height) : UI_FILL;
    n->style.no_shrink = true;
    n->style.bg = ctx->theme.border;
}

void ui_divider_label(const char *label) {
    const ui_theme *t = ui_get_theme();
    UI_ROW(.width = UI_FILL, .align = UI_ALIGN_CENTER, .gap = 10.0f) {
        ui_divider();
        ui_text_ex(label, .size = t->font_size_xs, .weight = UI_WEIGHT_MEDIUM,
                   .color = t->text_muted, .wrap = UI_WRAP_NONE);
        ui_divider();
    }
}

/* ============================================================================
 * 2. TYPOGRAPHY & ICONS
 * ========================================================================= */

void ui_text_opt(const ui_text_desc *desc) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !desc || !desc->text) return;
    const ui_theme *t = &ctx->theme;

    int32_t idx = vl_node_push(ctx, VL_NODE_TEXT);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];

    size_t len = vl_strlen(desc->text);
    n->text = vl_arena_strdup(&ctx->arena, desc->text, len);
    n->text_len = (uint32_t)len;
    vl_node_set_accessibility(ctx, n, &(ui_accessible_semantics){
        .role = UI_A11Y_ROLE_TEXT, .name = n->text
    });
    n->font_family = desc->family;
    float requested_size = desc->size > 0.0f ? desc->size : t->font_size_base;
    float text_scale = ctx->accessibility.text_scale > 0.0f ? ctx->accessibility.text_scale : 1.0f;
    n->font_size = requested_size * text_scale;
    n->font_weight = desc->weight != UI_WEIGHT_DEFAULT ? desc->weight : UI_WEIGHT_REGULAR;
    n->line_height = desc->line_height > 0.1f ? desc->line_height : 1.42f;
    n->letter_spacing = desc->letter_spacing;
    n->text_color = desc->color.a > 0 ? desc->color : t->text_primary;
    n->text_align = desc->align;
    n->text_wrap = desc->wrap;
    n->italic = desc->italic;
    n->style.width = desc->width;
    if (desc->wrap == UI_WRAP_NONE) n->style.no_shrink = true;
}

static size_t vl_selectable_text_hit(ui_ctx *ctx, const char *text, size_t len,
                                     ui_rect rect, float x, float y,
                                     ui_font_family family, float size,
                                     ui_font_weight weight, float line_height) {
    float lh = vl_ceilf(size * (line_height > 0.1f ? line_height : 1.42f));
    int wanted_line = (int)vl_floorf((y - rect.y) / vl_maxf(1.0f, lh));
    if (wanted_line < 0) wanted_line = 0;
    size_t start = 0, end = len;
    int line = 0;
    while (line < wanted_line && start < len) {
        while (start < len && text[start] != '\n') start++;
        if (start < len) start++;
        line++;
    }
    end = start;
    while (end < len && text[end] != '\n') end++;

    float target_x = vl_maxf(0.0f, x - rect.x);
    float prev_width = 0.0f;
    size_t pos = start;
    while (pos < end) {
        size_t next = vl_utf8_grapheme_next(text, end, pos);
        if (next > end) next = end;
        float width = vl_measure_text_ls(ctx, text + start, next - start,
                                         family, size, weight, 0.0f).x;
        if (target_x < (prev_width + width) * 0.5f) return pos;
        prev_width = width;
        pos = next;
    }
    return end;
}

static void vl_paint_selectable_text(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_text_select_state *selection = (const vl_text_select_state *)data;
    if (!ctx || !node || !selection || selection->id != node->id || !node->text || !node->lines)
        return;
    size_t lo = selection->cursor < selection->anchor ? selection->cursor : selection->anchor;
    size_t hi = selection->cursor > selection->anchor ? selection->cursor : selection->anchor;
    if (lo >= hi || hi > node->text_len) return;

    const ui_theme *theme = &ctx->theme;
    float line_h = vl_ceilf(node->font_size *
                             (node->line_height > 0.1f ? node->line_height : 1.42f));
    float baseline_pad = (line_h - node->font_size) * 0.5f;
    for (uint16_t i = 0; i < node->line_count; i++) {
        const vl_text_line *line = &node->lines[i];
        size_t line_offset = (size_t)(line->str - node->text);
        size_t line_end = line_offset + line->len;
        size_t a = lo > line_offset ? lo : line_offset;
        size_t b = hi < line_end ? hi : line_end;
        if (a >= b) continue;

        float tx = node->rect.x;
        if (node->text_align == UI_TEXT_CENTER) tx += (node->rect.w - line->width) * 0.5f;
        else if (node->text_align == UI_TEXT_RIGHT) tx += node->rect.w - line->width;
        float x0 = tx + vl_measure_text_ls(ctx, line->str, (uint32_t)(a - line_offset),
                                           node->font_family, node->font_size,
                                           node->font_weight, node->letter_spacing).x;
        float x1 = tx + vl_measure_text_ls(ctx, line->str, (uint32_t)(b - line_offset),
                                           node->font_family, node->font_size,
                                           node->font_weight, node->letter_spacing).x;
        float y = node->rect.y + (float)i * line_h;
        vl_emit_rect(ctx, (ui_rect){ x0, y, vl_maxf(1.0f, x1 - x0), line_h },
                     (ui_corners){ 0, 0, 0, 0 }, theme->selection, NULL);
        vl_emit_text_ls(ctx, x0, y + baseline_pad, line->str + (a - line_offset),
                        (uint32_t)(b - a), node->font_family, node->font_size,
                        node->font_weight, node->letter_spacing, node->italic,
                        node->text_color);
    }
}

void ui_text_selectable(const char *id, const char *text) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !text) return;
    ui_id widget_id = vl_id((id && id[0]) ? id : "selectable_text");
    ui_response response = vl_interact(ctx, widget_id, true, false, 0.12f);
    vl_text_select_state *selection = &ctx->text_select;

    ui_text_opt(&(ui_text_desc){ .text = text, .wrap = UI_WRAP_NONE });
    if (ctx->last_node < 0 || (uint32_t)ctx->last_node >= ctx->node_count) return;
    vl_node *node = &ctx->nodes[ctx->last_node];
    node->id = widget_id;
    node->debug_id = id;
    node->state = vl_state_get(ctx, widget_id, true);
    node->interactive = true;
    node->focusable = true;
    node->cursor = UI_CURSOR_TEXT;
    node->paint_fn = vl_paint_selectable_text;
    node->paint_data = selection;

    size_t len = node->text_len;
    if (selection->id != widget_id && (ctx->focused_id == widget_id || response.pressed)) {
        selection->id = widget_id;
        selection->cursor = selection->anchor = 0;
        selection->dragging = false;
    }
    if (selection->id == widget_id) {
        if (selection->cursor > len) selection->cursor = len;
        if (selection->anchor > len) selection->anchor = len;

        if (response.pressed) {
            size_t hit = vl_selectable_text_hit(ctx, node->text, len, response.rect,
                                                 ctx->mouse.x, ctx->mouse.y,
                                                 node->font_family, node->font_size,
                                                 node->font_weight, node->line_height);
            if (response.double_clicked && len > 0) {
                size_t a = hit, b = hit;
                while (a > 0 && vl_is_word_char(node->text[a - 1])) a = vl_utf8_grapheme_prev(node->text, a);
                while (b < len && vl_is_word_char(node->text[b])) b = vl_utf8_grapheme_next(node->text, len, b);
                selection->anchor = a;
                selection->cursor = b;
            } else {
                selection->anchor = selection->cursor = hit;
            }
            selection->dragging = true;
        } else if (selection->dragging && response.held) {
            selection->cursor = vl_selectable_text_hit(ctx, node->text, len, response.rect,
                                                        ctx->mouse.x, ctx->mouse.y,
                                                        node->font_family, node->font_size,
                                                        node->font_weight, node->line_height);
        }
        if (!ctx->mouse_down[UI_MOUSE_LEFT]) selection->dragging = false;

        if (ctx->focused_id == widget_id && ctx->textedit.active_id == 0) {
            bool shift = (ctx->mods & UI_MOD_SHIFT) != 0;
            bool command = (ctx->mods & (UI_MOD_CTRL | UI_MOD_SUPER)) != 0;
            if (command && ctx->key_pressed[UI_KEY_A]) {
                selection->anchor = 0;
                selection->cursor = len;
            }
            if (ctx->key_pressed[UI_KEY_LEFT] || ctx->key_pressed[UI_KEY_RIGHT] ||
                ctx->key_pressed[UI_KEY_HOME] || ctx->key_pressed[UI_KEY_END]) {
                ctx->arrow_key_consumed = true;
                if (ctx->key_pressed[UI_KEY_HOME]) selection->cursor = 0;
                else if (ctx->key_pressed[UI_KEY_END]) selection->cursor = len;
                else if (ctx->key_pressed[UI_KEY_LEFT])
                    selection->cursor = vl_utf8_grapheme_prev(node->text, selection->cursor);
                else selection->cursor = vl_utf8_grapheme_next(node->text, len, selection->cursor);
                if (!shift) selection->anchor = selection->cursor;
            }
            if (command && ctx->key_pressed[UI_KEY_C] && selection->cursor != selection->anchor) {
                size_t lo = selection->cursor < selection->anchor ? selection->cursor : selection->anchor;
                size_t hi = selection->cursor > selection->anchor ? selection->cursor : selection->anchor;
                char *copy = (char *)vl_arena_alloc(&ctx->arena, hi - lo + 1u, 1);
                if (copy) {
                    vl_memcpy(copy, node->text + lo, hi - lo);
                    copy[hi - lo] = '\0';
                    ui_set_clipboard(copy);
                }
            }
        }
    }

    size_t lo = selection->cursor < selection->anchor ? selection->cursor : selection->anchor;
    size_t hi = selection->cursor > selection->anchor ? selection->cursor : selection->anchor;
    const char *selected_text = NULL;
    if (selection->id == widget_id && hi > lo) {
        char *copy = (char *)vl_arena_alloc(&ctx->arena, hi - lo + 1u, 1);
        if (copy) {
            vl_memcpy(copy, node->text + lo, hi - lo);
            copy[hi - lo] = '\0';
            selected_text = copy;
        }
    }
    ui_accessibility_set_last((ui_accessible_semantics){
        .role = UI_A11Y_ROLE_TEXT,
        .name = node->text,
        .value = selected_text,
        .state = selected_text ? UI_A11Y_STATE_SELECTED : 0u
    });
    ctx->last_widget_id = widget_id;
}

void ui_text(const char *text) {
    ui_text_opt(&(ui_text_desc){ .text = text });
}

void ui_text_muted(const char *text) {
    const ui_theme *t = ui_get_theme();
    ui_text_opt(&(ui_text_desc){ .text = text, .size = t->font_size_sm + 0.5f, .color = t->text_muted });
}

void ui_text_small(const char *text, ui_color color) {
    const ui_theme *t = ui_get_theme();
    ui_text_opt(&(ui_text_desc){ .text = text, .size = t->font_size_sm, .color = color });
}

void ui_h1(const char *text) {
    const ui_theme *t = ui_get_theme();
    ui_text_opt(&(ui_text_desc){
        .text = text, .size = t->font_size_2xl, .weight = UI_WEIGHT_BOLD, .line_height = 1.22f
    });
    ui_accessibility_set_last((ui_accessible_semantics){ .role = UI_A11Y_ROLE_HEADING, .name = text });
}

void ui_h2(const char *text) {
    const ui_theme *t = ui_get_theme();
    ui_text_opt(&(ui_text_desc){
        .text = text, .size = t->font_size_xl, .weight = UI_WEIGHT_BOLD, .line_height = 1.26f
    });
    ui_accessibility_set_last((ui_accessible_semantics){ .role = UI_A11Y_ROLE_HEADING, .name = text });
}

void ui_h3(const char *text) {
    const ui_theme *t = ui_get_theme();
    ui_text_opt(&(ui_text_desc){
        .text = text, .size = t->font_size_md + 0.5f, .weight = UI_WEIGHT_SEMIBOLD, .line_height = 1.32f
    });
    ui_accessibility_set_last((ui_accessible_semantics){ .role = UI_A11Y_ROLE_HEADING, .name = text });
}

void ui_h4(const char *text) {
    const ui_theme *t = ui_get_theme();
    ui_text_opt(&(ui_text_desc){
        .text = text, .size = t->font_size_base, .weight = UI_WEIGHT_SEMIBOLD, .line_height = 1.35f
    });
    ui_accessibility_set_last((ui_accessible_semantics){ .role = UI_A11Y_ROLE_HEADING, .name = text });
}

void ui_label(const char *text) {
    const ui_theme *t = ui_get_theme();
    ui_text_opt(&(ui_text_desc){
        .text = text, .size = t->font_size_sm + 0.5f, .weight = UI_WEIGHT_MEDIUM,
        .color = t->text_secondary, .line_height = 1.3f, .wrap = UI_WRAP_NONE
    });
}

void ui_code(const char *text) {
    const ui_theme *t = ui_get_theme();
    UI_ROW(.padding = UI_PAD(2.0f, 6.5f), .bg = t->bg_subtle,
           .border = UI_BORDER(1.0f, t->border), .radius = UI_RADIUS(t->radius_xs),
           .align = UI_ALIGN_CENTER, .no_shrink = true) {
        ui_text_opt(&(ui_text_desc){
            .text = text, .family = UI_FONT_MONO, .size = t->font_size_sm,
            .weight = UI_WEIGHT_MEDIUM, .color = t->accent, .line_height = 1.3f, .wrap = UI_WRAP_NONE
        });
    }
}

void ui_kbd(const char *shortcut) {
    const ui_theme *t = ui_get_theme();
    UI_ROW(.padding = UI_PAD(2.0f, 5.5f), .bg = t->bg_subtle,
           .border = UI_BORDER(1.0f, t->border_strong), .radius = UI_RADIUS(4.0f),
           .shadow = t->shadow_xs, .align = UI_ALIGN_CENTER, .no_shrink = true) {
        ui_text_opt(&(ui_text_desc){
            .text = shortcut, .family = UI_FONT_MONO, .size = 10.5f,
            .weight = UI_WEIGHT_MEDIUM, .color = t->text_muted, .line_height = 1.2f, .wrap = UI_WRAP_NONE
        });
    }
}

typedef struct vl_icon_paint_data {
    ui_icon_id icon;
    ui_color   color;
} vl_icon_paint_data;

static void vl_paint_icon_node(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_icon_paint_data *p = (const vl_icon_paint_data *)data;
    vl_draw_icon(ctx, p->icon, node->rect, p->color, 0.0f);
}

void ui_icon(ui_icon_id icon, float size, ui_color color) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || icon == UI_ICON_NONE) return;
    if (size <= 0.0f) size = 16.0f;
    if (color.a == 0) color = ctx->theme.text_secondary;

    int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    n->style.width = UI_PX(size);
    n->style.height = UI_PX(size);
    n->style.no_shrink = true;

    vl_icon_paint_data *pd = (vl_icon_paint_data *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 4);
    if (pd) {
        pd->icon = icon;
        pd->color = color;
        n->paint_fn = vl_paint_icon_node;
        n->paint_data = pd;
    }
}

/* ============================================================================
 * 3. BUTTONS
 * ========================================================================= */

bool ui_button_opt(const ui_button_desc *desc) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !desc) return false;
    const ui_theme *t = &ctx->theme;

    const char *raw_id = desc->id ? desc->id : (desc->label ? desc->label : "btn");
    const char *vis_label = desc->label ? vl_visible_str(ctx, desc->label) : "";
    bool has_label = vis_label[0] != '\0';
    bool disabled = desc->disabled || desc->loading;

    ui_id id = vl_id(raw_id);
    ui_response r = vl_interact(ctx, id, true, disabled, 0.14f);

    float h = 36.0f, px = 14.0f, fsz = t->font_size_base, isz = 15.5f, gap = 7.5f;
    if (desc->size == UI_SZ_SM) { h = 30.0f; px = 11.0f; fsz = t->font_size_sm; isz = 14.0f; gap = 6.0f; }
    else if (desc->size == UI_SZ_LG) { h = 42.0f; px = 18.0f; fsz = t->font_size_md - 0.5f; isz = 17.0f; gap = 8.5f; }
    if (!has_label) px = 0.0f;

    ui_color bg = UI_COLOR_NONE, fg = t->text_primary, bd = UI_COLOR_NONE;
    ui_gradient grad;
    vl_memset(&grad, 0, sizeof(grad));
    ui_shadow sh;
    vl_memset(&sh, 0, sizeof(sh));

    switch (desc->variant) {
        case UI_BTN_PRIMARY: {
            ui_color base = ui_mix(t->accent, t->accent_hover, r.hover_t);
            base = ui_mix(base, t->accent_active, r.active_t);
            bg = base;
            grad = ui_linear_gradient(180.0f, ui_lighten(base, 0.07f), ui_darken(base, 0.03f));
            fg = t->text_on_accent;
            bd = ui_darken(base, 0.12f);
            sh = (r.hover_t > 0.3f && r.active_t < 0.2f) ? t->shadow_sm : t->shadow_xs;
            break;
        }
        case UI_BTN_SECONDARY:
            bg = ui_mix(t->bg_subtle, t->bg_hover, r.hover_t);
            bg = ui_mix(bg, t->bg_active, r.active_t);
            fg = t->text_primary;
            bd = ui_mix(t->border_subtle, t->border, r.hover_t);
            break;
        case UI_BTN_OUTLINE:
            bg = ui_mix(t->bg_surface, t->bg_hover, r.hover_t);
            bg = ui_mix(bg, t->bg_active, r.active_t);
            fg = t->text_primary;
            bd = ui_mix(t->border, t->border_strong, r.hover_t);
            sh = t->shadow_xs;
            break;
        case UI_BTN_GHOST:
            bg = ui_alpha(t->bg_hover, r.hover_t);
            if (r.active_t > 0.01f) bg = ui_mix(bg, t->bg_active, r.active_t);
            fg = ui_mix(t->text_secondary, t->text_primary, r.hover_t);
            break;
        case UI_BTN_SOFT:
            bg = ui_mix(t->accent_soft, ui_alpha(t->accent, t->is_dark ? 0.26f : 0.18f), r.hover_t);
            fg = t->accent;
            bd = ui_alpha(t->accent_border, 0.5f + 0.5f * r.hover_t);
            break;
        case UI_BTN_DANGER: {
            ui_color base = ui_mix(t->danger, ui_darken(t->danger, 0.10f), r.hover_t);
            bg = base;
            grad = ui_linear_gradient(180.0f, ui_lighten(base, 0.06f), ui_darken(base, 0.04f));
            fg = UI_COLOR_WHITE;
            bd = ui_darken(base, 0.14f);
            sh = t->shadow_xs;
            break;
        }
    }

    if (r.focus_t > 0.05f) {
        sh = ui_shadow_glow(ui_alpha(t->focus_ring, r.focus_t), 0.0f, 3.0f * r.focus_t);
    }

    float ty = r.active_t * 0.8f;

    int32_t idx = vl_node_push(ctx, VL_NODE_BOX);
    if (idx >= 0) {
        vl_node *n = &ctx->nodes[idx];
        n->id = id;
        n->debug_id = raw_id;
        n->state = vl_state_get(ctx, id, true);
        n->interactive = true;
        n->focusable = true;
        n->disabled = disabled;
        n->cursor = UI_CURSOR_POINTER;
        vl_node_set_accessibility(ctx, n, &(ui_accessible_semantics){
            .role = UI_A11Y_ROLE_BUTTON,
            .name = has_label ? vis_label : (desc->tooltip ? desc->tooltip : raw_id),
            .description = has_label ? desc->tooltip : NULL,
            .state = desc->loading ? UI_A11Y_STATE_BUSY : 0u
        });
        n->style.dir = UI_DIR_ROW;
        n->style.align = UI_ALIGN_CENTER;
        n->style.justify = UI_JUSTIFY_CENTER;
        n->style.width = desc->full_width ? UI_FILL : (!has_label ? UI_PX(h) : UI_FIT);
        n->style.height = UI_PX(h);
        n->style.no_shrink = !desc->full_width;
        n->style.padding = UI_PAD(0.0f, px);
        n->style.gap = gap;
        n->style.bg = bg;
        n->style.gradient = grad;
        if (bd.a > 0) n->style.border = UI_BORDER(1.0f, bd);
        n->style.radius = UI_RADIUS(desc->size == UI_SZ_SM ? t->radius_sm : t->radius_md);
        n->style.shadow = sh;
        n->style.translate_y = ty;

        vl_parent_push(ctx, idx);
        if (desc->loading) {
            ui_spinner(isz, fg);
        } else if (desc->icon != UI_ICON_NONE) {
            ui_icon(desc->icon, isz, fg);
        }
        if (has_label) {
            ui_text_opt(&(ui_text_desc){
                .text = vis_label, .size = fsz, .weight = UI_WEIGHT_MEDIUM,
                .color = fg, .line_height = 1.2f, .wrap = UI_WRAP_NONE
            });
        }
        if (desc->trailing_icon != UI_ICON_NONE && !desc->loading) {
            ui_icon(desc->trailing_icon, isz - 1.0f, fg);
        }
        vl_parent_pop(ctx);
    }

    ctx->last_widget_id = id;
    if (desc->tooltip && desc->tooltip[0]) ui_tooltip(desc->tooltip);
    return r.clicked;
}

bool ui_button(const char *label) {
    return ui_button_opt(&(ui_button_desc){ .label = label, .variant = UI_BTN_PRIMARY });
}

bool ui_icon_button(const char *id, ui_icon_id icon, ui_btn_variant variant, const char *tooltip) {
    return ui_button_opt(&(ui_button_desc){
        .id = id, .icon = icon, .variant = variant, .size = UI_SZ_SM, .tooltip = tooltip
    });
}

/* ============================================================================
 * 4. BADGES, STATUS PILLS, TAGS, AVATARS & COLOR SWATCHES
 * ========================================================================= */

void ui_badge(const char *text, ui_variant variant) {
    const ui_theme *t = ui_get_theme();
    ui_color fg, bg, bd;
    ui_icon_id unused;
    vl_variant_colors(t, variant, &fg, &bg, &bd, &unused);

    UI_ROW(.padding = UI_PAD(3.0f, 8.5f), .bg = bg,
           .border = UI_BORDER(1.0f, bd), .radius = UI_RADIUS_FULL,
           .align = UI_ALIGN_CENTER, .no_shrink = true) {
        ui_text_opt(&(ui_text_desc){
            .text = text, .size = t->font_size_xs, .weight = UI_WEIGHT_SEMIBOLD,
            .color = fg, .line_height = 1.2f, .wrap = UI_WRAP_NONE
        });
    }
}

void ui_status_badge(const char *text, ui_variant variant) {
    const ui_theme *t = ui_get_theme();
    ui_color fg, bg, bd;
    ui_icon_id unused;
    vl_variant_colors(t, variant, &fg, &bg, &bd, &unused);

    UI_ROW(.padding = UI_PAD(3.5f, 9.0f), .gap = 6.0f, .bg = bg,
           .border = UI_BORDER(1.0f, bd), .radius = UI_RADIUS_FULL,
           .align = UI_ALIGN_CENTER, .no_shrink = true) {
        UI_BOX(.width = UI_PX(6.5f), .height = UI_PX(6.5f), .radius = UI_RADIUS_FULL,
               .bg = fg, .no_shrink = true) {}
        ui_text_opt(&(ui_text_desc){
            .text = text, .size = t->font_size_xs, .weight = UI_WEIGHT_MEDIUM,
            .color = fg, .line_height = 1.2f, .wrap = UI_WRAP_NONE
        });
    }
}

bool ui_tag(const char *id, const char *label, ui_variant variant, bool dismissible) {
    const ui_theme *t = ui_get_theme();
    ui_color fg, bg, bd;
    ui_icon_id unused;
    vl_variant_colors(t, variant, &fg, &bg, &bd, &unused);
    bool dismissed = false;

    UI_ID_SCOPE(id ? id : label) {
        UI_ROW(.padding = UI_PAD4(3.5f, dismissible ? 5.0f : 9.0f, 3.5f, 9.5f),
               .gap = 5.0f, .bg = bg, .border = UI_BORDER(1.0f, bd),
               .radius = UI_RADIUS(t->radius_sm), .align = UI_ALIGN_CENTER, .no_shrink = true) {
            ui_text_opt(&(ui_text_desc){
                .text = label, .size = t->font_size_sm, .weight = UI_WEIGHT_MEDIUM,
                .color = fg, .line_height = 1.2f, .wrap = UI_WRAP_NONE
            });
            if (dismissible) {
                ui_response xb = ui_box_begin(&(ui_box_desc){
                    .id = "_x", .width = UI_PX(16), .height = UI_PX(16),
                    .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
                    .radius = UI_RADIUS_FULL, .interactive = true, .cursor = UI_CURSOR_POINTER,
                    .hover = { .bg = ui_alpha(fg, 0.18f) }
                });
                ui_icon(UI_ICON_X, 11.0f, fg);
                ui_box_end();
                if (xb.clicked) dismissed = true;
            }
        }
    }
    return dismissed;
}

void ui_avatar(const char *initials, float size, ui_color bg, int status) {
    const ui_theme *t = ui_get_theme();
    if (size <= 0.0f) size = 32.0f;
    if (bg.a == 0) bg = t->accent;
    ui_color fg = ui_contrast_text(bg);

    UI_BOX(.width = UI_PX(size), .height = UI_PX(size), .radius = UI_RADIUS_FULL,
           .bg = bg, .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER, .no_shrink = true) {
        ui_text_opt(&(ui_text_desc){
            .text = initials ? initials : "?", .size = vl_roundf(size * 0.37f),
            .weight = UI_WEIGHT_SEMIBOLD, .color = fg, .line_height = 1.0f, .wrap = UI_WRAP_NONE
        });
        if (status > 0) {
            ui_color scol = (status == 1) ? t->success : (status == 2 ? t->danger : t->warning);
            float ds = vl_maxf(8.0f, vl_roundf(size * 0.28f));
            UI_BOX(.position = UI_POS_ABSOLUTE, .right = -1.0f, .bottom = -1.0f,
                   .has_right = true, .has_bottom = true,
                   .width = UI_PX(ds), .height = UI_PX(ds), .radius = UI_RADIUS_FULL,
                   .bg = scol, .border = UI_BORDER(2.0f, t->bg_surface)) {}
        }
    }
}

bool ui_color_swatch(const char *id, ui_color color, float size, bool selected) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return false;
    const ui_theme *t = &ctx->theme;
    if (size <= 0.0f) size = 28.0f;

    ui_response r = ui_box_begin(&(ui_box_desc){
        .id = id, .width = UI_PX(size), .height = UI_PX(size),
        .radius = UI_RADIUS_FULL, .bg = color,
        .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
        .border = UI_BORDER(selected ? 2.5f : 1.0f,
                            selected ? t->bg_surface : UI_RGBA(0, 0, 0, 28)),
        .shadow = selected ? ui_shadow_glow(color, 0.0f, 2.5f) : t->shadow_xs,
        .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER, .no_shrink = true,
        .hover = { .translate_y = -1.5f, .has_translate_y = true },
        .accessible_role = UI_A11Y_ROLE_COLOR_WELL,
        .accessible_name = id ? id : "Color",
        .accessible_value = ui_fmt("RGB %u %u %u", (unsigned)color.r, (unsigned)color.g, (unsigned)color.b),
        .accessible_state = selected ? UI_A11Y_STATE_SELECTED : 0u
    });
    if (selected) {
        ui_icon(UI_ICON_CHECK, size * 0.52f, ui_contrast_text(color));
    }
    ui_box_end();
    return r.clicked;
}

/* ============================================================================
 * 5. CHECKBOX, SPRING SWITCH & RADIO
 * ========================================================================= */

typedef struct vl_check_paint {
    float    t;
    ui_color fg;
} vl_check_paint;

static void vl_paint_checkmark(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_check_paint *p = (const vl_check_paint *)data;
    if (p->t <= 0.02f) return;
    ui_rect r = node->rect;
    float x0 = r.x + r.w * 0.23f, y0 = r.y + r.h * 0.52f;
    float x1 = r.x + r.w * 0.43f, y1 = r.y + r.h * 0.72f;
    float x2 = r.x + r.w * 0.78f, y2 = r.y + r.h * 0.30f;

    ui_path_op ops[3];
    uint32_t cnt = 0;
    ops[cnt++] = (ui_path_op){ UI_PATH_MOVE, x0, y0, 0, 0, 0, 0 };
    if (p->t < 0.4f) {
        float k = p->t / 0.4f;
        ops[cnt++] = (ui_path_op){ UI_PATH_LINE, vl_lerpf(x0, x1, k), vl_lerpf(y0, y1, k), 0, 0, 0, 0 };
    } else {
        ops[cnt++] = (ui_path_op){ UI_PATH_LINE, x1, y1, 0, 0, 0, 0 };
        float k = (p->t - 0.4f) / 0.6f;
        ops[cnt++] = (ui_path_op){ UI_PATH_LINE, vl_lerpf(x1, x2, k), vl_lerpf(y1, y2, k), 0, 0, 0, 0 };
    }
    vl_emit_path(ctx, ops, cnt, 2.0f, p->fg, false, UI_CAP_ROUND);
}

bool ui_checkbox(const char *id, const char *label, bool *checked) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !checked) return false;
    const ui_theme *t = &ctx->theme;

    bool changed = false;
    UI_ID_SCOPE(id ? id : (label ? label : "chk")) {
        ui_response r = ui_row_begin(&(ui_box_desc){
            .id = "_hit", .gap = 9.0f, .align = UI_ALIGN_CENTER,
            .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
            .accessible_role = UI_A11Y_ROLE_CHECKBOX,
            .accessible_name = label ? vl_visible_str(ctx, label) : id,
            .accessible_value = *checked ? "true" : "false",
            .accessible_state = *checked ? UI_A11Y_STATE_CHECKED : 0u
        });
        if (r.clicked) { *checked = !(*checked); changed = true; }

        float anim = ui_animate("_chk_t", *checked ? 1.0f : 0.0f, 0.16f);
        ui_color box_bg = ui_mix(t->bg_input, t->accent, anim);
        ui_color box_bd = ui_mix(ui_mix(t->border_strong, t->accent, r.hover_t * 0.5f), t->accent, anim);
        ui_shadow sh = (r.focus_t > 0.05f)
            ? ui_shadow_glow(ui_alpha(t->focus_ring, r.focus_t), 0.0f, 3.0f * r.focus_t)
            : t->shadow_xs;

        int32_t bi = vl_node_push(ctx, VL_NODE_CUSTOM);
        if (bi >= 0) {
            vl_node *bn = &ctx->nodes[bi];
            bn->style.width = UI_PX(18.0f);
            bn->style.height = UI_PX(18.0f);
            bn->style.no_shrink = true;
            bn->style.bg = box_bg;
            bn->style.border = UI_BORDER(1.5f, box_bd);
            bn->style.radius = UI_RADIUS(vl_minf(5.0f, t->radius_xs + 1.0f));
            bn->style.shadow = sh;

            vl_check_paint *cp = (vl_check_paint *)vl_arena_alloc(&ctx->arena, sizeof(*cp), 4);
            if (cp) {
                cp->t = anim;
                cp->fg = t->text_on_accent;
                bn->paint_fn = vl_paint_checkmark;
                bn->paint_data = cp;
            }
        }
        if (label && label[0]) {
            ui_text_ex(vl_visible_str(ctx, label), .size = t->font_size_base,
                       .color = t->text_primary, .wrap = UI_WRAP_NONE);
        }
        ui_box_end();
        ui_accessibility_set_last((ui_accessible_semantics){
            .role = UI_A11Y_ROLE_CHECKBOX,
            .name = label ? vl_visible_str(ctx, label) : id,
            .value = *checked ? "true" : "false",
            .state = *checked ? UI_A11Y_STATE_CHECKED : 0u
        });
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.5f);
    return changed;
}

typedef struct vl_switch_paint {
    float    pos;      /* Spring 0..1 */
    float    press_t;
    ui_color track;
    ui_color thumb;
} vl_switch_paint;

static void vl_paint_switch(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_switch_paint *p = (const vl_switch_paint *)data;
    ui_rect r = node->rect;
    vl_emit_rect(ctx, r, UI_RADIUS_FULL, p->track, NULL);

    float pad = 2.0f;
    float base_d = r.h - pad * 2.0f;
    float stretch = p->press_t * 3.0f;
    float tw = base_d + stretch;
    float travel = vl_maxf(0.0f, r.w - pad * 2.0f - tw);
    float tx = r.x + pad + vl_clampf(p->pos, -0.06f, 1.06f) * travel;
    ui_rect thumb = { tx, r.y + pad, tw, base_d };

    vl_emit_shadow(ctx, thumb, UI_RADIUS_FULL, ctx->theme.shadow_sm, 1.0f);
    vl_emit_rect(ctx, thumb, UI_RADIUS_FULL, p->thumb, NULL);
}

bool ui_switch(const char *id, const char *label, bool *on) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !on) return false;
    const ui_theme *t = &ctx->theme;
    bool changed = false;

    UI_ID_SCOPE(id ? id : (label ? label : "sw")) {
        ui_response r = ui_row_begin(&(ui_box_desc){
            .id = "_hit", .gap = 10.0f, .align = UI_ALIGN_CENTER,
            .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
            .accessible_role = UI_A11Y_ROLE_SWITCH,
            .accessible_name = label ? vl_visible_str(ctx, label) : id,
            .accessible_value = *on ? "true" : "false",
            .accessible_state = *on ? UI_A11Y_STATE_CHECKED : 0u
        });
        if (r.clicked) { *on = !(*on); changed = true; }

        float sp = ui_spring("_sp", *on ? 1.0f : 0.0f, 440.0f, 27.0f);
        float ct = vl_clampf(sp, 0.0f, 1.0f);
        ui_color off_col = ui_mix(t->border_strong, t->text_muted, r.hover_t * 0.25f);
        ui_color track = ui_mix(off_col, t->accent, ct);

        int32_t si = vl_node_push(ctx, VL_NODE_CUSTOM);
        if (si >= 0) {
            vl_node *sn = &ctx->nodes[si];
            sn->style.width = UI_PX(40.0f);
            sn->style.height = UI_PX(22.0f);
            sn->style.no_shrink = true;
            sn->style.radius = UI_RADIUS_FULL;
            if (r.focus_t > 0.05f) {
                sn->style.shadow = ui_shadow_glow(ui_alpha(t->focus_ring, r.focus_t), 0.0f, 3.0f * r.focus_t);
            }
            vl_switch_paint *pd = (vl_switch_paint *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 4);
            if (pd) {
                pd->pos = sp;
                pd->press_t = r.active_t;
                pd->track = track;
                pd->thumb = UI_COLOR_WHITE;
                sn->paint_fn = vl_paint_switch;
                sn->paint_data = pd;
            }
        }
        if (label && label[0]) {
            ui_text_ex(vl_visible_str(ctx, label), .size = t->font_size_base,
                       .color = t->text_primary, .wrap = UI_WRAP_NONE);
        }
        ui_box_end();
        ui_accessibility_set_last((ui_accessible_semantics){
            .role = UI_A11Y_ROLE_SWITCH,
            .name = label ? vl_visible_str(ctx, label) : id,
            .value = *on ? "true" : "false",
            .state = *on ? UI_A11Y_STATE_CHECKED : 0u
        });
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.5f);
    return changed;
}

bool ui_switch_card(const char *id, const char *title, const char *subtitle, bool *on) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !on) return false;
    const ui_theme *t = &ctx->theme;
    bool changed = false;

    UI_ID_SCOPE(id) {
        ui_response r = ui_row_begin(&(ui_box_desc){
            .id = "_card", .width = UI_FILL, .padding = UI_PAD(12.0f, 14.0f),
            .gap = 14.0f, .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_BETWEEN,
            .bg = t->bg_surface, .border = UI_BORDER(1.0f, *on ? t->accent_border : t->border),
            .radius = UI_RADIUS(t->radius_md),
            .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
            .hover = { .bg = t->bg_hover },
            .accessible_role = UI_A11Y_ROLE_SWITCH,
            .accessible_name = title,
            .accessible_description = subtitle,
            .accessible_value = *on ? "true" : "false",
            .accessible_state = *on ? UI_A11Y_STATE_CHECKED : 0u
        });
        if (r.clicked) { *on = !(*on); changed = true; }

        UI_COL(.width = UI_FILL, .gap = 2.0f) {
            ui_text_ex(title, .size = t->font_size_base, .weight = UI_WEIGHT_MEDIUM);
            if (subtitle && subtitle[0]) ui_text_muted(subtitle);
        }

        float sp = ui_spring("_sp", *on ? 1.0f : 0.0f, 440.0f, 27.0f);
        ui_color track = ui_mix(t->border_strong, t->accent, vl_clampf(sp, 0.0f, 1.0f));
        int32_t si = vl_node_push(ctx, VL_NODE_CUSTOM);
        if (si >= 0) {
            vl_node *sn = &ctx->nodes[si];
            sn->style.width = UI_PX(40.0f);
            sn->style.height = UI_PX(22.0f);
            sn->style.no_shrink = true;
            vl_switch_paint *pd = (vl_switch_paint *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 4);
            if (pd) {
                pd->pos = sp;
                pd->press_t = r.active_t;
                pd->track = track;
                pd->thumb = UI_COLOR_WHITE;
                sn->paint_fn = vl_paint_switch;
                sn->paint_data = pd;
            }
        }
        ui_box_end();
        ui_accessibility_set_last((ui_accessible_semantics){
            .role = UI_A11Y_ROLE_SWITCH,
            .name = title,
            .description = subtitle,
            .value = *on ? "true" : "false",
            .state = *on ? UI_A11Y_STATE_CHECKED : 0u
        });
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.5f);
    return changed;
}

typedef struct vl_radio_paint {
    float    t;
    ui_color ring;
    ui_color fill;
    ui_color dot;
} vl_radio_paint;

static void vl_paint_radio(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_radio_paint *p = (const vl_radio_paint *)data;
    float cx = node->rect.x + node->rect.w * 0.5f;
    float cy = node->rect.y + node->rect.h * 0.5f;
    float r  = vl_minf(node->rect.w, node->rect.h) * 0.5f - 1.0f;
    vl_emit_arc(ctx, cx, cy, r, 0.0f, VL_TAU, 0.0f, p->fill, false);
    vl_emit_arc(ctx, cx, cy, r, 0.0f, VL_TAU, 1.6f, p->ring, false);
    if (p->t > 0.02f) {
        vl_emit_arc(ctx, cx, cy, r * 0.48f * p->t, 0.0f, VL_TAU, 0.0f, p->dot, false);
    }
}

bool ui_radio(const char *id, const char *label, int *value, int option_value) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !value) return false;
    const ui_theme *t = &ctx->theme;
    bool sel = (*value == option_value);
    bool changed = false;

    UI_ID_SCOPE(id ? id : (label ? label : "rad")) {
        ui_response r = ui_row_begin(&(ui_box_desc){
            .id = "_hit", .gap = 9.0f, .align = UI_ALIGN_CENTER,
            .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
            .accessible_role = UI_A11Y_ROLE_RADIO,
            .accessible_name = label ? vl_visible_str(ctx, label) : id,
            .accessible_value = ui_fmt("%d", *value),
            .accessible_state = sel ? (UI_A11Y_STATE_CHECKED | UI_A11Y_STATE_SELECTED) : 0u
        });
        if (r.clicked && !sel) { *value = option_value; sel = true; changed = true; }

        float anim = ui_spring("_rt", sel ? 1.0f : 0.0f, 450.0f, 26.0f);
        int32_t ri = vl_node_push(ctx, VL_NODE_CUSTOM);
        if (ri >= 0) {
            vl_node *rn = &ctx->nodes[ri];
            rn->style.width = UI_PX(18.0f);
            rn->style.height = UI_PX(18.0f);
            rn->style.no_shrink = true;
            vl_radio_paint *pd = (vl_radio_paint *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 4);
            if (pd) {
                pd->t = vl_clampf(anim, 0.0f, 1.15f);
                pd->ring = ui_mix(ui_mix(t->border_strong, t->accent, r.hover_t * 0.5f),
                                  t->accent, vl_clampf(anim, 0.0f, 1.0f));
                pd->fill = t->bg_input;
                pd->dot = t->accent;
                rn->paint_fn = vl_paint_radio;
                rn->paint_data = pd;
            }
        }
        if (label && label[0]) {
            ui_text_ex(vl_visible_str(ctx, label), .size = t->font_size_base, .wrap = UI_WRAP_NONE);
        }
        ui_box_end();
        ui_accessibility_set_last((ui_accessible_semantics){
            .role = UI_A11Y_ROLE_RADIO,
            .name = label ? vl_visible_str(ctx, label) : id,
            .value = ui_fmt("%d", *value),
            .state = (*value == option_value) ? (UI_A11Y_STATE_CHECKED | UI_A11Y_STATE_SELECTED) : 0u
        });
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.5f);
    return changed;
}

/* ============================================================================
 * 6. SLIDER, RANGE SLIDER & NUMERIC STEPPER
 * ========================================================================= */

static float vl_snap_step(float v, float mn, float mx, float step) {
    if (step > 0.00001f) {
        v = mn + vl_roundf((v - mn) / step) * step;
    }
    return vl_clampf(v, mn, mx);
}

typedef struct vl_slider_paint {
    float t0, t1;   /* Normalized 0..1 fill start/end */
    float hover_t;
    float active_t;
    bool  is_range;
} vl_slider_paint;

static void vl_paint_slider_thumb(ui_ctx *ctx, float cx, float cy, float hover_t, float active_t) {
    const ui_theme *t = &ctx->theme;
    float halo = vl_maxf(hover_t * 5.0f, active_t * 7.0f);
    if (halo > 0.3f) {
        vl_emit_arc(ctx, cx, cy, 8.5f + halo * 0.6f, 0.0f, VL_TAU, 0.0f,
                    ui_alpha(t->accent, 0.16f), false);
    }
    float tr = 8.5f + active_t * 1.0f;
    ui_rect trc = { cx - tr, cy - tr, tr * 2.0f, tr * 2.0f };
    vl_emit_shadow(ctx, trc, UI_RADIUS_FULL, t->shadow_sm, 1.0f);
    vl_emit_arc(ctx, cx, cy, tr, 0.0f, VL_TAU, 0.0f, UI_COLOR_WHITE, false);
    vl_emit_arc(ctx, cx, cy, tr - 1.0f, 0.0f, VL_TAU, 2.0f, t->accent, false);
}

static void vl_paint_slider(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_slider_paint *p = (const vl_slider_paint *)data;
    const ui_theme *t = &ctx->theme;
    ui_rect r = node->rect;
    float pad = 9.0f;
    float x0 = r.x + pad;
    float w  = vl_maxf(4.0f, r.w - pad * 2.0f);
    float cy = r.y + r.h * 0.5f;
    float th = 6.0f;

    /* Background rail */
    vl_emit_rect(ctx, (ui_rect){ x0, cy - th * 0.5f, w, th }, UI_RADIUS_FULL, t->bg_hover, NULL);
    vl_emit_border(ctx, (ui_rect){ x0, cy - th * 0.5f, w, th }, UI_RADIUS_FULL, UI_BORDER(1.0f, t->border));

    /* Active accent segment */
    float sx = x0 + w * vl_clampf(p->t0, 0.0f, 1.0f);
    float ex = x0 + w * vl_clampf(p->t1, 0.0f, 1.0f);
    if (ex > sx + 0.5f) {
        vl_emit_rect(ctx, (ui_rect){ sx, cy - th * 0.5f, ex - sx, th }, UI_RADIUS_FULL, t->accent, NULL);
    }

    if (p->is_range) {
        vl_paint_slider_thumb(ctx, sx, cy, p->hover_t, p->active_t);
    }
    vl_paint_slider_thumb(ctx, ex, cy, p->hover_t, p->active_t);
}

bool ui_slider_opt(const ui_slider_desc *desc) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !desc || !desc->value) return false;
    const ui_theme *t = &ctx->theme;
    float mn = desc->min, mx = desc->max > mn ? desc->max : mn + 1.0f;
    bool changed = false;

    ui_size w = (desc->width.kind == UI_SIZE_FIT && desc->width.value == 0.0f) ? UI_FILL : desc->width;

    UI_ID_SCOPE(desc->id ? desc->id : "slider") {
        UI_COL(.width = w, .gap = 5.0f) {
            if ((desc->label && desc->label[0]) || !desc->hide_value) {
                UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                    if (desc->label && desc->label[0]) ui_label(desc->label);
                    else ui_spacer();
                    if (!desc->hide_value) {
                        const char *fmt = desc->fmt ? desc->fmt : "%.1f";
                        ui_text_opt(&(ui_text_desc){
                            .text = ui_fmt(fmt, (double)*desc->value),
                            .family = UI_FONT_MONO, .size = t->font_size_sm,
                            .weight = UI_WEIGHT_MEDIUM, .color = t->text_secondary, .wrap = UI_WRAP_NONE
                        });
                    }
                }
            }

            ui_id tid = vl_id("_track");
            ui_response r = vl_interact(ctx, tid, true, desc->disabled, 0.12f);

            ui_accessible_action a11y_action;
            float a11y_value = 0.0f;
            if (vl_accessibility_take_action(ctx, tid, &a11y_action, &a11y_value) &&
                (a11y_action == UI_A11Y_ACTION_INCREMENT ||
                 a11y_action == UI_A11Y_ACTION_DECREMENT ||
                 a11y_action == UI_A11Y_ACTION_SET_VALUE)) {
                float before = *desc->value;
                float delta = desc->step > 0.0f ? desc->step : (mx - mn) * 0.02f;
                float target = a11y_action == UI_A11Y_ACTION_SET_VALUE ? a11y_value :
                               before + (a11y_action == UI_A11Y_ACTION_INCREMENT ? delta : -delta);
                *desc->value = vl_snap_step(target, mn, mx, desc->step);
                if (vl_fabsf(*desc->value - before) > 0.00001f) changed = true;
            }

            if ((r.pressed || r.held) && r.rect.w > 18.0f) {
                float u = vl_clampf((ctx->mouse.x - (r.rect.x + 9.0f)) / (r.rect.w - 18.0f), 0.0f, 1.0f);
                float nv = vl_snap_step(mn + u * (mx - mn), mn, mx, desc->step);
                if (vl_fabsf(nv - *desc->value) > 0.00001f) {
                    *desc->value = nv;
                    changed = true;
                }
            }
            if (r.focused && !desc->disabled) {
                float delta = desc->step > 0.0f ? desc->step : (mx - mn) * 0.02f;
                if (ctx->key_pressed[UI_KEY_LEFT] || ctx->key_pressed[UI_KEY_RIGHT]) {
                    ctx->arrow_key_consumed = true;
                }
                if (ctx->key_pressed[UI_KEY_LEFT]) {
                    *desc->value = vl_snap_step(*desc->value - delta, mn, mx, desc->step);
                    changed = true;
                } else if (ctx->key_pressed[UI_KEY_RIGHT]) {
                    *desc->value = vl_snap_step(*desc->value + delta, mn, mx, desc->step);
                    changed = true;
                }
            }

            int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
            if (idx >= 0) {
                vl_node *n = &ctx->nodes[idx];
                n->id = tid;
                n->debug_id = desc->id ? desc->id : "slider";
                n->state = vl_state_get(ctx, tid, true);
                n->interactive = true;
                n->focusable = true;
                n->disabled = desc->disabled;
                n->cursor = UI_CURSOR_POINTER;
                n->style.width = UI_FILL;
                n->style.height = UI_PX(24.0f);
                const char *a11y_fmt = desc->fmt ? desc->fmt : "%.3f";
                vl_node_set_accessibility(ctx, n, &(ui_accessible_semantics){
                    .role = UI_A11Y_ROLE_SLIDER,
                    .name = (desc->label && desc->label[0]) ? desc->label : desc->id,
                    .value = ui_fmt(a11y_fmt, (double)*desc->value),
                    .value_min = mn, .value_max = mx, .value_now = *desc->value
                });

                vl_slider_paint *pd = (vl_slider_paint *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 4);
                if (pd) {
                    pd->t0 = 0.0f;
                    pd->t1 = (*desc->value - mn) / (mx - mn);
                    pd->hover_t = r.hover_t;
                    pd->active_t = r.active_t;
                    pd->is_range = false;
                    n->paint_fn = vl_paint_slider;
                    n->paint_data = pd;
                }
            }
        }
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.6f);
    return changed;
}

bool ui_slider(const char *id, float *value, float min, float max) {
    return ui_slider_opt(&(ui_slider_desc){
        .id = id, .value = value, .min = min, .max = max, .hide_value = true
    });
}

bool ui_range_slider(const char *id, float *low, float *high, float min, float max, const char *fmt) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !low || !high) return false;
    const ui_theme *t = &ctx->theme;
    if (max <= min) max = min + 1.0f;
    if (*low > *high) *low = *high;
    bool changed = false;

    UI_ID_SCOPE(id ? id : "range") {
        ui_id tid = vl_id("_rtrack");
        vl_widget_state *ws = vl_state_get(ctx, tid, true);
        ui_response r = vl_interact(ctx, tid, true, false, 0.12f);

        ui_accessible_action a11y_action;
        float a11y_value = 0.0f;
        if (ws && vl_accessibility_take_action(ctx, tid, &a11y_action, &a11y_value) &&
            (a11y_action == UI_A11Y_ACTION_INCREMENT ||
             a11y_action == UI_A11Y_ACTION_DECREMENT ||
             a11y_action == UI_A11Y_ACTION_SET_VALUE)) {
            float *thumb = ws->active_thumb == 0 ? low : high;
            float lower = ws->active_thumb == 0 ? min : *low;
            float upper = ws->active_thumb == 0 ? *high : max;
            float delta = (max - min) * 0.02f;
            float target = a11y_action == UI_A11Y_ACTION_SET_VALUE ? a11y_value :
                           *thumb + (a11y_action == UI_A11Y_ACTION_INCREMENT ? delta : -delta);
            float next = vl_clampf(target, lower, upper);
            if (vl_fabsf(next - *thumb) > 0.00001f) {
                *thumb = next;
                changed = true;
            }
        }

        if ((r.pressed || r.held) && r.rect.w > 18.0f && ws) {
            float u = vl_clampf((ctx->mouse.x - (r.rect.x + 9.0f)) / (r.rect.w - 18.0f), 0.0f, 1.0f);
            float v = min + u * (max - min);
            if (r.pressed) {
                ws->active_thumb = (vl_fabsf(v - *low) <= vl_fabsf(v - *high)) ? 0 : 1;
            }
            if (ws->active_thumb == 0) {
                float nv = vl_clampf(v, min, *high);
                if (vl_fabsf(nv - *low) > 0.001f) { *low = nv; changed = true; }
            } else {
                float nv = vl_clampf(v, *low, max);
                if (vl_fabsf(nv - *high) > 0.001f) { *high = nv; changed = true; }
            }
        }

        UI_COL(.width = UI_FILL, .gap = 4.0f) {
            if (fmt && fmt[0]) {
                UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN) {
                    const char *s0 = ui_fmt(fmt, (double)*low);
                    const char *s1 = ui_fmt(fmt, (double)*high);
                    ui_text_ex(s0, .family = UI_FONT_MONO, .size = t->font_size_xs, .color = t->text_muted);
                    ui_text_ex(s1, .family = UI_FONT_MONO, .size = t->font_size_xs, .color = t->text_muted);
                }
            }
            int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
            if (idx >= 0) {
                vl_node *n = &ctx->nodes[idx];
                n->id = tid;
                n->state = ws;
                n->interactive = true;
                n->focusable = true;
                n->cursor = UI_CURSOR_POINTER;
                n->style.width = UI_FILL;
                n->style.height = UI_PX(24.0f);
                const char *a11y_fmt = fmt && fmt[0] ? fmt : "%.3f";
                const char *a11y_low = ui_fmt(a11y_fmt, (double)*low);
                const char *a11y_high = ui_fmt(a11y_fmt, (double)*high);
                vl_node_set_accessibility(ctx, n, &(ui_accessible_semantics){
                    .role = UI_A11Y_ROLE_SLIDER,
                    .name = id ? id : "Range",
                    .value = ui_fmt("%s to %s", a11y_low, a11y_high),
                    .value_min = min, .value_max = max, .value_now = *low
                });
                vl_slider_paint *pd = (vl_slider_paint *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 4);
                if (pd) {
                    pd->t0 = (*low - min) / (max - min);
                    pd->t1 = (*high - min) / (max - min);
                    pd->hover_t = r.hover_t;
                    pd->active_t = r.active_t;
                    pd->is_range = true;
                    n->paint_fn = vl_paint_slider;
                    n->paint_data = pd;
                }
            }
        }
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.6f);
    return changed;
}

bool ui_stepper(const char *id, int *value, int min, int max, int step) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !value) return false;
    const ui_theme *t = &ctx->theme;
    if (step <= 0) step = 1;
    bool changed = false;

    UI_ID_SCOPE(id ? id : "step") {
        ui_id spin_id = vl_id("_spin");
        UI_ROW(.id = "_spin", .height = UI_PX(34.0f), .align = UI_ALIGN_CENTER, .bg = t->bg_surface,
               .border = UI_BORDER(1.0f, t->border), .radius = UI_RADIUS(t->radius_md),
               .shadow = t->shadow_xs, .clip = true, .no_shrink = true, .focusable = true,
               .accessible_role = UI_A11Y_ROLE_SPIN_BUTTON,
               .accessible_name = id ? id : "Value",
               .accessible_value = ui_fmt("%d", *value),
               .accessible_value_min = (float)min, .accessible_value_max = (float)max,
               .accessible_value_now = (float)*value) {
            ui_accessible_action spin_action;
            float spin_value = 0.0f;
            if (vl_accessibility_take_action(ctx, spin_id, &spin_action, &spin_value)) {
                int before = *value;
                if (spin_action == UI_A11Y_ACTION_INCREMENT) *value = vl_mini(max, *value + step);
                else if (spin_action == UI_A11Y_ACTION_DECREMENT) *value = vl_maxi(min, *value - step);
                else if (spin_action == UI_A11Y_ACTION_SET_VALUE)
                    *value = vl_clampi((int)vl_roundf(spin_value), min, max);
                if (*value != before) changed = true;
            }
            if (ctx->focused_id == spin_id) {
                if (ctx->key_pressed[UI_KEY_LEFT] || ctx->key_pressed[UI_KEY_RIGHT]) {
                    ctx->arrow_key_consumed = true;
                    int before = *value;
                    if (ctx->key_pressed[UI_KEY_LEFT]) *value = vl_maxi(min, *value - step);
                    else *value = vl_mini(max, *value + step);
                    if (*value != before) changed = true;
                }
            }
            ui_response dec = ui_box_begin(&(ui_box_desc){
                .id = "_dec", .width = UI_PX(32), .height = UI_FILL,
                .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
                .interactive = true, .disabled = (*value <= min), .cursor = UI_CURSOR_POINTER,
                .accessible_name = "Decrease value",
                .hover = { .bg = t->bg_hover }, .active = { .bg = t->bg_active }
            });
            ui_icon(UI_ICON_MINUS, 13.5f, t->text_secondary);
            ui_box_end();
            if (dec.clicked && *value > min) { *value = vl_maxi(min, *value - step); changed = true; }

            ui_vdivider(0.0f);
            UI_ROW(.min_w = 46.0f, .padding = UI_PAD(0, 10), .height = UI_FILL,
                   .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER) {
                ui_text_ex(ui_fmt("%d", *value), .family = UI_FONT_MONO,
                           .size = t->font_size_base, .weight = UI_WEIGHT_MEDIUM, .wrap = UI_WRAP_NONE);
            }
            ui_vdivider(0.0f);

            ui_response inc = ui_box_begin(&(ui_box_desc){
                .id = "_inc", .width = UI_PX(32), .height = UI_FILL,
                .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
                .interactive = true, .disabled = (*value >= max), .cursor = UI_CURSOR_POINTER,
                .accessible_name = "Increase value",
                .hover = { .bg = t->bg_hover }, .active = { .bg = t->bg_active }
            });
            ui_icon(UI_ICON_PLUS, 13.5f, t->text_secondary);
            ui_box_end();
            if (inc.clicked && *value < max) { *value = vl_mini(max, *value + step); changed = true; }
        }
        ui_accessibility_set_last((ui_accessible_semantics){
            .role = UI_A11Y_ROLE_SPIN_BUTTON,
            .name = id ? id : "Value",
            .value = ui_fmt("%d", *value),
            .value_min = (float)min, .value_max = (float)max, .value_now = (float)*value
        });
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.6f);
    return changed;
}

/* ============================================================================
 * 7. FLOATING SELECT DROPDOWN (Z-Indexed Popover + Auto-Flip + Keyboard Nav)
 * ========================================================================= */

bool ui_select_opt(const ui_select_desc *desc) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !desc || !desc->selected || !desc->items || desc->count <= 0) return false;
    const ui_theme *t = &ctx->theme;
    bool changed = false;

    ui_id id = vl_id(desc->id ? desc->id : "select");
    vl_widget_state *ws = vl_state_get(ctx, id, true);
    bool is_open = (ctx->open_popup_id == id);

    ui_size w = (desc->width.kind == UI_SIZE_FIT && desc->width.value == 0.0f) ? UI_FILL : desc->width;
    int cur = *desc->selected;
    const char *cur_text = (cur >= 0 && cur < desc->count) ? desc->items[cur]
                           : (desc->placeholder ? desc->placeholder : "Select...");

    ui_response trig = ui_row_begin(&(ui_box_desc){
        .id = desc->id ? desc->id : "select",
        .width = w, .height = UI_PX(36.0f),
        .padding = UI_PAD(0.0f, 11.0f), .gap = 8.0f,
        .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_BETWEEN,
        .bg = desc->disabled ? t->bg_subtle : t->bg_input,
        .border = UI_BORDER(1.0f, is_open ? t->accent : t->border),
        .radius = UI_RADIUS(t->radius_md),
        .shadow = is_open ? ui_shadow_glow(t->focus_ring, 0.0f, 3.0f) : t->shadow_xs,
        .interactive = true, .focusable = true, .disabled = desc->disabled,
        .cursor = UI_CURSOR_POINTER,
        .hover = { .border_color = is_open ? t->accent : t->border_strong },
        .accessible_role = UI_A11Y_ROLE_COMBOBOX,
        .accessible_name = desc->accessible_name ? desc->accessible_name :
                           (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Selection")),
        .accessible_value = cur_text,
        .accessible_state = is_open ? UI_A11Y_STATE_EXPANDED : 0u
    });
    if (desc->icon != UI_ICON_NONE) {
        ui_icon(desc->icon, 15.0f, t->text_muted);
    }
    ui_text_opt(&(ui_text_desc){
        .text = cur_text, .size = t->font_size_base,
        .color = (cur >= 0 && cur < desc->count) ? t->text_primary : t->text_muted,
        .wrap = UI_WRAP_ELLIPSIS, .width = UI_FILL
    });
    ui_icon(is_open ? UI_ICON_CHEVRON_UP : UI_ICON_CHEVRON_DOWN, 14.5f, t->text_muted);
    ui_box_end();

    bool just_opened = false;
    if ((trig.pressed || trig.clicked) && !desc->disabled) {
        if (is_open) {
            ctx->open_popup_id = 0;
            is_open = false;
        } else {
            ctx->open_popup_id = id;
            is_open = true;
            just_opened = true;
            ui_feedback_emit(ctx, UI_FEEDBACK_MENU_OPEN, 0.35f);
            if (ws) ws->highlight_idx = vl_clampi(cur, 0, desc->count - 1);
        }
    }

    ui_accessibility_set(ctx, id, (ui_accessible_semantics){
        .role = UI_A11Y_ROLE_COMBOBOX,
        .name = desc->accessible_name ? desc->accessible_name :
                (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Selection")),
        .value = cur_text,
        .state = is_open ? UI_A11Y_STATE_EXPANDED : 0u
    });

    if (is_open && ws && ws->has_rect) {
        /* Keyboard navigation inside open dropdown */
        if (ctx->key_pressed[UI_KEY_ESCAPE]) {
            ctx->open_popup_id = 0;
            ui_accessibility_set(ctx, id, (ui_accessible_semantics){
                .role = UI_A11Y_ROLE_COMBOBOX,
                .name = desc->accessible_name ? desc->accessible_name :
                        (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Selection")),
                .value = cur_text
            });
            return false;
        }
        if (ctx->key_pressed[UI_KEY_DOWN]) {
            ctx->arrow_key_consumed = true;
            ws->highlight_idx = (ws->highlight_idx + 1) % desc->count;
        } else if (ctx->key_pressed[UI_KEY_UP]) {
            ctx->arrow_key_consumed = true;
            ws->highlight_idx = (ws->highlight_idx - 1 + desc->count) % desc->count;
        } else if (ctx->key_pressed[UI_KEY_ENTER] && !just_opened) {
            int selected = vl_clampi(ws->highlight_idx, 0, desc->count - 1);
            changed = (*desc->selected != selected);
            *desc->selected = selected;
            ctx->open_popup_id = 0;
            ui_accessibility_set(ctx, id, (ui_accessible_semantics){
                .role = UI_A11Y_ROLE_COMBOBOX,
                .name = desc->accessible_name ? desc->accessible_name :
                        (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Selection")),
                .value = desc->items[*desc->selected]
            });
            if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.6f);
            return changed;
        }

        float item_h = 33.0f;
        float menu_h = vl_minf(240.0f, (float)desc->count * item_h + 10.0f);
        float menu_w = vl_maxf(150.0f, ws->rect.w);
        float mx = vl_clampf(ws->rect.x, 8.0f, vl_maxf(8.0f, ctx->viewport_w - menu_w - 8.0f));
        float my = ws->rect.y + ws->rect.h + 5.0f;
        if (my + menu_h > ctx->viewport_h - 8.0f && ws->rect.y - menu_h - 5.0f >= 8.0f) {
            my = ws->rect.y - menu_h - 5.0f; /* Auto-flip above trigger! */
        }

        UI_ID_SCOPE(desc->id ? desc->id : "sel_pop") {
            float open_t = ui_animate("_open", 1.0f, 0.14f);
            UI_COL(.id = "_menu", .position = UI_POS_FIXED, .left = mx, .top = my,
                   .z_index = VL_Z_DROPDOWN,
                   .width = UI_PX(menu_w), .max_h = 240.0f,
                   .overflow_y = UI_OVERFLOW_AUTO,
                   .padding = UI_PAD_ALL(5.0f), .gap = 1.0f,
                   .bg = t->bg_elevated, .border = UI_BORDER(1.0f, t->border),
                   .radius = UI_RADIUS(t->radius_md + 2.0f), .shadow = t->shadow_lg,
                   .translate_y = (1.0f - open_t) * -4.0f,
                   .interactive = true,
                   .accessible_role = UI_A11Y_ROLE_MENU,
                   .accessible_name = desc->id ? desc->id : "Options") {
                for (int i = 0; i < desc->count; i++) {
                    bool is_sel = (i == *desc->selected);
                    UI_ID_INDEX(i) {
                        ui_response opt = ui_row_begin(&(ui_box_desc){
                            .id = "_opt", .width = UI_FILL, .height = UI_PX(item_h),
                            .padding = UI_PAD(0.0f, 9.0f), .gap = 8.0f,
                            .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_BETWEEN,
                            .bg = is_sel ? t->accent_soft : UI_COLOR_NONE,
                            .radius = UI_RADIUS(t->radius_sm),
                            .interactive = true, .cursor = UI_CURSOR_POINTER,
                            .hover = { .bg = is_sel ? t->accent_soft : t->bg_hover },
                            .accessible_role = UI_A11Y_ROLE_OPTION,
                            .accessible_name = desc->items[i],
                            .accessible_state = is_sel ? UI_A11Y_STATE_SELECTED : 0u
                        });
                        ui_text_opt(&(ui_text_desc){
                            .text = desc->items[i], .size = t->font_size_base,
                            .weight = is_sel ? UI_WEIGHT_MEDIUM : UI_WEIGHT_REGULAR,
                            .color = is_sel ? t->accent : t->text_primary,
                            .wrap = UI_WRAP_ELLIPSIS, .width = UI_FILL
                        });
                        if (is_sel) {
                            ui_icon(UI_ICON_CHECK, 14.0f, t->accent);
                        }
                        ui_box_end();

                        if (opt.hovered) ws->highlight_idx = i;
                        if (opt.clicked) {
                            if (*desc->selected != i) { *desc->selected = i; changed = true; }
                            ctx->open_popup_id = 0;
                        }
                    }
                }
            }

            /* Close when user clicks anywhere outside trigger & menu */
            if (!just_opened && ctx->mouse_pressed[UI_MOUSE_LEFT]) {
                ui_rect mrect = { mx, my, menu_w, menu_h };
                if (!vl_rect_contains(mrect, ctx->mouse.x, ctx->mouse.y) &&
                    !vl_rect_contains(ws->rect, ctx->mouse.x, ctx->mouse.y)) {
                    ctx->open_popup_id = 0;
                }
            }
        }
    }
    cur = *desc->selected;
    cur_text = (cur >= 0 && cur < desc->count) ? desc->items[cur]
               : (desc->placeholder ? desc->placeholder : "Select...");
    ui_accessibility_set(ctx, id, (ui_accessible_semantics){
        .role = UI_A11Y_ROLE_COMBOBOX,
        .name = desc->accessible_name ? desc->accessible_name :
                (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Selection")),
        .value = cur_text,
        .state = ctx->open_popup_id == id ? UI_A11Y_STATE_EXPANDED : 0u
    });
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.6f);
    return changed;
}

bool ui_select(const char *id, int *selected, const char *const *items, int count) {
    return ui_select_opt(&(ui_select_desc){
        .id = id, .selected = selected, .items = items, .count = count
    });
}

/* ============================================================================
 * 8. NAVIGATION: TABS, SIDEBAR ITEM, BREADCRUMB, ACCORDION, TREE VIEW
 * ========================================================================= */

bool ui_tabs(const char *id, int *active, const char *const *labels, int count, ui_tab_style style) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !active || !labels || count <= 0) return false;
    const ui_theme *t = &ctx->theme;
    bool changed = false;

    UI_ID_SCOPE(id ? id : "tabs") {
        if (style == UI_TABS_SEGMENTED) {
            UI_ROW(.padding = UI_PAD_ALL(3.5f), .gap = 3.0f,
                   .bg = t->bg_subtle, .border = UI_BORDER(1.0f, t->border),
                   .radius = UI_RADIUS(t->radius_md + 1.0f), .align = UI_ALIGN_CENTER,
                   .accessible_role = UI_A11Y_ROLE_TAB_LIST,
                   .accessible_name = id ? id : "Tabs") {
                for (int i = 0; i < count; i++) {
                    bool sel = (*active == i);
                    UI_ID_INDEX(i) {
                        ui_response tr = ui_row_begin(&(ui_box_desc){
                            .id = "_seg", .height = UI_PX(29.0f), .padding = UI_PAD(0.0f, 13.0f),
                            .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
                            .bg = sel ? t->bg_surface : UI_COLOR_NONE,
                            .border = sel ? UI_BORDER(1.0f, t->border_subtle) : (ui_border){ 0,0,0,0,UI_COLOR_NONE },
                            .radius = UI_RADIUS(vl_maxf(0.0f, t->radius_sm)),
                            .shadow = sel ? t->shadow_xs : (ui_shadow){ 0,0,0,0,UI_COLOR_NONE,0,0,UI_COLOR_NONE },
                            .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
                            .hover = { .bg = sel ? t->bg_surface : t->bg_hover },
                            .accessible_role = UI_A11Y_ROLE_TAB,
                            .accessible_name = labels[i],
                            .accessible_state = sel ? UI_A11Y_STATE_SELECTED : 0u
                        });
                        ui_text_opt(&(ui_text_desc){
                            .text = labels[i], .size = t->font_size_sm + 0.5f,
                            .weight = sel ? UI_WEIGHT_SEMIBOLD : UI_WEIGHT_MEDIUM,
                            .color = sel ? t->text_primary : t->text_muted,
                            .line_height = 1.2f, .wrap = UI_WRAP_NONE
                        });
                        ui_box_end();
                        if (tr.clicked && !sel) {
                            *active = i; changed = true;
                            ui_accessibility_set(ctx, tr.id, (ui_accessible_semantics){
                                .role = UI_A11Y_ROLE_TAB, .name = labels[i],
                                .state = UI_A11Y_STATE_SELECTED
                            });
                        }
                    }
                }
            }
        } else {
            /* Clean underline tabs with crisp bottom accent rule */
            UI_ROW(.width = UI_FILL, .gap = 4.0f, .align = UI_ALIGN_CENTER,
                   .border = UI_BORDER_BOTTOM(1.0f, t->border),
                   .accessible_role = UI_A11Y_ROLE_TAB_LIST,
                   .accessible_name = id ? id : "Tabs") {
                for (int i = 0; i < count; i++) {
                    bool sel = (*active == i);
                    UI_ID_INDEX(i) {
                        ui_response tr = ui_row_begin(&(ui_box_desc){
                            .id = "_utab", .height = UI_PX(38.0f), .padding = UI_PAD(0.0f, 14.0f),
                            .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
                            .border = sel ? UI_BORDER_BOTTOM(2.0f, t->accent)
                                          : (ui_border){ 0,0,0,0,UI_COLOR_NONE },
                            .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
                            .hover = { .bg = ui_alpha(t->bg_hover, 0.6f) },
                            .accessible_role = UI_A11Y_ROLE_TAB,
                            .accessible_name = labels[i],
                            .accessible_state = sel ? UI_A11Y_STATE_SELECTED : 0u
                        });
                        ui_text_opt(&(ui_text_desc){
                            .text = labels[i], .size = t->font_size_base,
                            .weight = sel ? UI_WEIGHT_SEMIBOLD : UI_WEIGHT_MEDIUM,
                            .color = sel ? t->accent : t->text_muted,
                            .line_height = 1.2f, .wrap = UI_WRAP_NONE
                        });
                        ui_box_end();
                        if (tr.clicked && !sel) {
                            *active = i; changed = true;
                            ui_accessibility_set(ctx, tr.id, (ui_accessible_semantics){
                                .role = UI_A11Y_ROLE_TAB, .name = labels[i],
                                .state = UI_A11Y_STATE_SELECTED
                            });
                        }
                    }
                }
            }
        }
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.5f);
    return changed;
}

bool ui_sidebar_item(const char *id, ui_icon_id icon, const char *label, bool active, const char *badge) {
    const ui_theme *t = ui_get_theme();
    ui_response r = ui_row_begin(&(ui_box_desc){
        .id = id ? id : label,
        .width = UI_FILL, .height = UI_PX(36.0f),
        .padding = UI_PAD(0.0f, 11.0f), .gap = 10.0f,
        .align = UI_ALIGN_CENTER,
        .bg = active ? t->accent_soft : UI_COLOR_NONE,
        .border = active ? UI_BORDER(1.0f, ui_alpha(t->accent_border, 0.55f))
                         : (ui_border){ 0,0,0,0,UI_COLOR_NONE },
        .radius = UI_RADIUS(t->radius_md),
        .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
        .hover = { .bg = active ? t->accent_soft : t->bg_hover },
        .accessible_role = UI_A11Y_ROLE_LINK,
        .accessible_name = label,
        .accessible_state = active ? UI_A11Y_STATE_SELECTED : 0u
    });
    if (icon != UI_ICON_NONE) {
        ui_icon(icon, 16.5f, active ? t->accent : t->text_muted);
    }
    ui_text_opt(&(ui_text_desc){
        .text = label, .size = t->font_size_base,
        .weight = active ? UI_WEIGHT_SEMIBOLD : UI_WEIGHT_MEDIUM,
        .color = active ? (t->is_dark ? t->text_primary : t->accent) : t->text_secondary,
        .wrap = UI_WRAP_ELLIPSIS, .width = UI_FILL
    });
    if (badge && badge[0]) {
        UI_ROW(.padding = UI_PAD(1.5f, 6.5f), .radius = UI_RADIUS_FULL,
               .bg = active ? t->accent : t->bg_subtle,
               .align = UI_ALIGN_CENTER, .no_shrink = true) {
            ui_text_opt(&(ui_text_desc){
                .text = badge, .size = 10.5f, .weight = UI_WEIGHT_SEMIBOLD,
                .color = active ? t->text_on_accent : t->text_muted,
                .line_height = 1.2f, .wrap = UI_WRAP_NONE
            });
        }
    }
    ui_box_end();
    return r.clicked;
}

int ui_breadcrumb(const char *const *items, int count) {
    const ui_theme *t = ui_get_theme();
    int clicked = -1;
    UI_ID_SCOPE("_bcrumb") {
        UI_ROW(.gap = 6.0f, .align = UI_ALIGN_CENTER) {
            for (int i = 0; i < count; i++) {
                bool last = (i == count - 1);
                if (i > 0) ui_icon(UI_ICON_CHEVRON_RIGHT, 13.0f, t->text_muted);
                UI_ID_INDEX(i) {
                    ui_response r = ui_row_begin(&(ui_box_desc){
                        .id = "_bc", .padding = UI_PAD(3.0f, 5.0f),
                        .radius = UI_RADIUS(t->radius_xs),
                        .interactive = !last, .cursor = last ? UI_CURSOR_DEFAULT : UI_CURSOR_POINTER,
                        .hover = { .bg = t->bg_hover },
                        .accessible_role = last ? UI_A11Y_ROLE_TEXT : UI_A11Y_ROLE_LINK,
                        .accessible_name = items[i],
                        .accessible_state = last ? UI_A11Y_STATE_SELECTED : 0u
                    });
                    ui_text_opt(&(ui_text_desc){
                        .text = items[i], .size = t->font_size_base,
                        .weight = last ? UI_WEIGHT_SEMIBOLD : UI_WEIGHT_MEDIUM,
                        .color = last ? t->text_primary : t->text_muted,
                        .line_height = 1.2f, .wrap = UI_WRAP_NONE
                    });
                    ui_box_end();
                    if (r.clicked) clicked = i;
                }
            }
        }
    }
    return clicked;
}

bool ui_accordion_begin(const char *id, const char *title, bool *open) {
    ui_ctx *ctx = vl_ctx();
    const ui_theme *t = ui_get_theme();
    if (!ctx || !open) return false;

    ui_col_begin(&(ui_box_desc){
        .width = UI_FILL, .bg = t->bg_surface,
        .border = UI_BORDER(1.0f, t->border), .radius = UI_RADIUS(t->radius_md),
        .clip = true
    });

    ui_response hdr = ui_row_begin(&(ui_box_desc){
        .id = id ? id : title,
        .width = UI_FILL, .height = UI_PX(42.0f),
        .padding = UI_PAD(0.0f, 14.0f), .align = UI_ALIGN_CENTER,
        .justify = UI_JUSTIFY_BETWEEN,
        .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
        .hover = { .bg = t->bg_hover },
        .accessible_role = UI_A11Y_ROLE_BUTTON,
        .accessible_name = title,
        .accessible_state = *open ? UI_A11Y_STATE_EXPANDED : 0u
    });
    ui_text_opt(&(ui_text_desc){
        .text = title, .size = t->font_size_base, .weight = UI_WEIGHT_MEDIUM, .wrap = UI_WRAP_NONE
    });
    ui_icon(*open ? UI_ICON_CHEVRON_UP : UI_ICON_CHEVRON_DOWN, 15.0f, t->text_muted);
    ui_box_end();

    if (hdr.clicked) *open = !(*open);
    ui_accessibility_set(ctx, hdr.id, (ui_accessible_semantics){
        .role = UI_A11Y_ROLE_BUTTON, .name = title,
        .state = *open ? UI_A11Y_STATE_EXPANDED : 0u
    });

    if (*open) {
        ui_divider();
        ui_col_begin(&(ui_box_desc){
            .width = UI_FILL, .padding = UI_PAD(12.0f, 14.0f), .gap = 8.0f, .bg = t->bg_surface
        });
        return true;
    }

    ui_box_end();
    return false;
}

void ui_accordion_end(void) {
    ui_box_end(); /* body */
    ui_box_end(); /* accordion container */
}

bool ui_tree_node(const char *id, const char *label, ui_icon_id icon,
                  int depth, bool is_leaf, bool *open, bool selected) {
    ui_ctx *ctx = vl_ctx();
    const ui_theme *t = ui_get_theme();
    if (!ctx) return false;
    float indent = 8.0f + (float)vl_maxi(0, depth) * 16.0f;

    ui_response r = ui_row_begin(&(ui_box_desc){
        .id = id ? id : label,
        .width = UI_FILL, .height = UI_PX(30.0f),
        .padding = UI_PAD4(0.0f, 8.0f, 0.0f, indent),
        .gap = 6.0f, .align = UI_ALIGN_CENTER,
        .bg = selected ? t->accent_soft : UI_COLOR_NONE,
        .radius = UI_RADIUS(t->radius_sm),
        .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
        .hover = { .bg = selected ? t->accent_soft : t->bg_hover },
        .accessible_role = UI_A11Y_ROLE_TREE_ITEM,
        .accessible_name = label,
        .accessible_state = (selected ? UI_A11Y_STATE_SELECTED : 0u) |
                            ((!is_leaf && open && *open) ? UI_A11Y_STATE_EXPANDED : 0u)
    });

    if (!is_leaf && open) {
        ui_icon(*open ? UI_ICON_CHEVRON_DOWN : UI_ICON_CHEVRON_RIGHT, 13.0f, t->text_muted);
    } else {
        ui_gap_box(13.0f);
    }
    if (icon != UI_ICON_NONE) {
        ui_icon(icon, 14.5f, selected ? t->accent : (is_leaf ? t->text_muted : t->warning));
    }
    ui_text_opt(&(ui_text_desc){
        .text = label, .size = t->font_size_sm + 0.5f,
        .weight = selected ? UI_WEIGHT_MEDIUM : UI_WEIGHT_REGULAR,
        .color = selected ? t->accent : t->text_primary,
        .wrap = UI_WRAP_ELLIPSIS, .width = UI_FILL
    });
    ui_box_end();

    if (r.clicked && !is_leaf && open) {
        *open = !(*open);
    }
    ui_accessibility_set(ctx, r.id, (ui_accessible_semantics){
        .role = UI_A11Y_ROLE_TREE_ITEM,
        .name = label,
        .state = (selected ? UI_A11Y_STATE_SELECTED : 0u) |
                 ((!is_leaf && open && *open) ? UI_A11Y_STATE_EXPANDED : 0u)
    });
    return r.clicked;
}

/* ============================================================================
 * 9. PROGRESS BAR, RADIAL GAUGE, SPINNER & ALERT BANNER
 * ========================================================================= */

void ui_progress(const char *id, float value_01, float height, ui_color color) {
    const ui_theme *t = ui_get_theme();
    float v = vl_clampf(value_01, 0.0f, 1.0f);
    float anim = id ? ui_animate(id, v, 0.28f) : v;
    float h = height > 0.0f ? height : 8.0f;
    ui_color c = color.a > 0 ? color : t->accent;

    UI_ROW(.id = id, .width = UI_FILL, .height = UI_PX(h), .bg = t->bg_subtle,
           .border = UI_BORDER(1.0f, t->border_subtle),
           .radius = UI_RADIUS_FULL, .clip = true,
           .accessible_role = UI_A11Y_ROLE_PROGRESS,
           .accessible_name = id ? id : "Progress",
           .accessible_value = ui_fmt("%.0f%%", (double)(v * 100.0f)),
           .accessible_value_min = 0.0f, .accessible_value_max = 1.0f,
           .accessible_value_now = v) {
        if (anim > 0.005f) {
            UI_BOX(.width = UI_PCT(anim * 100.0f), .height = UI_FILL,
                   .bg = c, .radius = UI_RADIUS_FULL) {}
        }
    }
}

typedef struct vl_ring_paint {
    float       val;
    float       thick;
    ui_color    col;
    const char *text;
} vl_ring_paint;

static void vl_paint_ring(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_ring_paint *p = (const vl_ring_paint *)data;
    const ui_theme *t = &ctx->theme;
    float cx = node->rect.x + node->rect.w * 0.5f;
    float cy = node->rect.y + node->rect.h * 0.5f;
    float r  = vl_minf(node->rect.w, node->rect.h) * 0.5f - p->thick * 0.5f - 1.0f;
    if (r <= 2.0f) return;

    vl_emit_arc(ctx, cx, cy, r, 0.0f, VL_TAU, p->thick, t->bg_hover, false);
    if (p->val > 0.005f) {
        float a0 = -VL_HALF_PI;
        float a1 = a0 + VL_TAU * vl_clampf(p->val, 0.0f, 1.0f);
        vl_emit_arc(ctx, cx, cy, r, a0, a1, p->thick, p->col, true);
    }
    if (p->text && p->text[0]) {
        float fsz = vl_clampf(node->rect.w * 0.21f, 10.5f, 18.0f);
        size_t len = vl_strlen(p->text);
        ui_vec2 m = vl_measure_text(ctx, p->text, len, UI_FONT_SANS, fsz, UI_WEIGHT_SEMIBOLD);
        vl_emit_text(ctx, cx - m.x * 0.5f, cy - fsz * 0.52f, p->text, (uint32_t)len,
                     UI_FONT_SANS, fsz, UI_WEIGHT_SEMIBOLD, false, t->text_primary);
    }
}

void ui_progress_ring(const char *id, float value_01, float diameter, float thickness,
                      ui_color color, const char *center_text) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    float d = diameter > 16.0f ? diameter : 64.0f;
    float th = thickness > 1.0f ? thickness : 6.0f;
    float v = id ? ui_animate(id, vl_clampf(value_01, 0.0f, 1.0f), 0.32f) : vl_clampf(value_01, 0.0f, 1.0f);

    int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    n->id = id ? vl_id(id) : 0;
    n->debug_id = id;
    n->style.width = UI_PX(d);
    n->style.height = UI_PX(d);
    n->style.no_shrink = true;
    vl_node_set_accessibility(ctx, n, &(ui_accessible_semantics){
        .role = UI_A11Y_ROLE_PROGRESS,
        .name = id ? id : "Progress",
        .value = center_text ? center_text : ui_fmt("%.0f%%", (double)(v * 100.0f)),
        .value_min = 0.0f, .value_max = 1.0f, .value_now = v
    });

    vl_ring_paint *pd = (vl_ring_paint *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 8);
    if (pd) {
        pd->val = v;
        pd->thick = th;
        pd->col = color.a > 0 ? color : ctx->theme.accent;
        pd->text = center_text ? vl_arena_strdup(&ctx->arena, center_text, vl_strlen(center_text)) : NULL;
        n->paint_fn = vl_paint_ring;
        n->paint_data = pd;
    }
}

static void vl_paint_spinner(ui_ctx *ctx, const vl_node *node, void *data) {
    const ui_color *col = (const ui_color *)data;
    float cx = node->rect.x + node->rect.w * 0.5f;
    float cy = node->rect.y + node->rect.h * 0.5f;
    float sw = vl_clampf(node->rect.w * 0.12f, 1.6f, 3.0f);
    float r  = vl_minf(node->rect.w, node->rect.h) * 0.5f - sw;
    float a0 = ctx->accessibility.reduced_motion ? 0.0f : vl_fmodf(ctx->time * 5.8f, VL_TAU);
    vl_emit_arc(ctx, cx, cy, r, 0.0f, VL_TAU, sw, ui_alpha(*col, 0.22f), false);
    vl_emit_arc(ctx, cx, cy, r, a0, a0 + VL_PI * 1.15f, sw, *col, true);
}

void ui_spinner(float size, ui_color color) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    if (size <= 0.0f) size = 18.0f;
    int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    n->style.width = UI_PX(size);
    n->style.height = UI_PX(size);
    n->style.no_shrink = true;
    vl_node_set_accessibility(ctx, n, &(ui_accessible_semantics){
        .role = UI_A11Y_ROLE_STATUS, .name = "Loading", .state = UI_A11Y_STATE_BUSY
    });
    ui_color *c = (ui_color *)vl_arena_alloc(&ctx->arena, sizeof(ui_color), 4);
    if (c) {
        *c = color.a > 0 ? color : ctx->theme.accent;
        n->paint_fn = vl_paint_spinner;
        n->paint_data = c;
    }
}

void ui_alert(ui_variant variant, const char *title, const char *message) {
    const ui_theme *t = ui_get_theme();
    ui_color fg, bg, bd;
    ui_icon_id ic;
    vl_variant_colors(t, variant, &fg, &bg, &bd, &ic);

    UI_ROW(.width = UI_FILL, .padding = UI_PAD(12.0f, 14.0f), .gap = 11.0f,
           .align = UI_ALIGN_START, .bg = bg,
           .border = UI_BORDER(1.0f, bd), .radius = UI_RADIUS(t->radius_md),
           .accessible_role = UI_A11Y_ROLE_STATUS,
           .accessible_name = title,
           .accessible_description = message) {
        UI_BOX(.padding = UI_PAD_TOP(1.5f), .no_shrink = true) {
            ui_icon(ic, 17.0f, fg);
        }
        UI_COL(.width = UI_FILL, .gap = 3.0f) {
            if (title && title[0]) {
                ui_text_opt(&(ui_text_desc){
                    .text = title, .size = t->font_size_base, .weight = UI_WEIGHT_SEMIBOLD,
                    .color = t->text_primary, .line_height = 1.3f
                });
            }
            if (message && message[0]) {
                ui_text_opt(&(ui_text_desc){
                    .text = message, .size = t->font_size_sm + 0.5f,
                    .color = t->text_secondary, .line_height = 1.42f
                });
            }
        }
    }
}

/* ============================================================================
 * 10. TOOLTIP, MODAL DIALOG, TOASTS & COMMAND PALETTE
 * ========================================================================= */

void ui_tooltip(const char *text) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !text || !text[0] || ctx->last_widget_id == 0) return;
    if (ctx->hovered_id != ctx->last_widget_id) return;
    vl_widget_state *ws = vl_state_find(ctx, ctx->last_widget_id);
    if (!ws || !ws->has_rect || ws->hover_timer < 0.24f) return;

    ctx->tooltip_text = vl_arena_strdup(&ctx->arena, text, vl_strlen(text));
    ctx->tooltip_anchor = ws->rect;
    ctx->tooltip_alpha = vl_clampf((ws->hover_timer - 0.24f) / 0.12f, 0.0f, 1.0f);
    ctx->tooltip_owner = ctx->last_widget_id;
}

bool ui_modal_begin(const ui_modal_desc *desc) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !desc || !desc->open || !(*desc->open)) return false;
    const ui_theme *t = &ctx->theme;

    ctx->modal_open_this_frame = true;
    /* Close any floating select that wasn't inside modal? Keep select above if z > modal! */

    if (ctx->key_pressed[UI_KEY_ESCAPE] && ctx->open_popup_id == 0) {
        *desc->open = false;
        return false;
    }

    ui_push_id(desc->id ? desc->id : "modal");
    float anim = ui_animate("_m_anim", 1.0f, 0.18f);

    /* Full-screen backdrop scrim */
    ui_response scrim = ui_row_begin(&(ui_box_desc){
        .id = "_scrim",
        .position = UI_POS_FIXED, .left = 0, .top = 0,
        .width = UI_PX(ctx->viewport_w), .height = UI_PX(ctx->viewport_h),
        .z_index = VL_Z_MODAL_BACKDROP,
        .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
        .padding = UI_PAD_ALL(20.0f),
        .bg = ui_alpha(t->overlay, anim),
        .interactive = true
    });

    /* Dialog surface card */
    float mw = desc->width > 180.0f ? desc->width : 460.0f;
    ui_col_begin(&(ui_box_desc){
        .id = "_dialog",
        .z_index = VL_Z_MODAL,
        .width = UI_PX(vl_minf(mw, ctx->viewport_w - 40.0f)),
        .max_h = ctx->viewport_h - 48.0f,
        .padding = UI_PAD_ALL(24.0f),
        .gap = 16.0f,
        .bg = t->bg_elevated,
        .border = UI_BORDER(1.0f, t->border),
        .radius = UI_RADIUS(t->radius_xl),
        .shadow = t->shadow_xl,
        .translate_y = (1.0f - anim) * 10.0f,
        .interactive = true,
        .accessible_role = UI_A11Y_ROLE_DIALOG,
        .accessible_name = desc->title ? desc->title : "Dialog",
        .accessible_description = desc->subtitle
    });

    if (desc->title && desc->title[0]) {
        UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_START, .gap = 12.0f) {
            UI_COL(.width = UI_FILL, .gap = 4.0f) {
                ui_h3(desc->title);
                if (desc->subtitle && desc->subtitle[0]) ui_text_muted(desc->subtitle);
            }
            if (ui_icon_button("_close", UI_ICON_X, UI_BTN_GHOST, NULL)) {
                *desc->open = false;
            }
        }
    }

    /* Clicking directly on the backdrop (not the dialog) dismisses modal */
    if (scrim.clicked) {
        *desc->open = false;
    }

    return true;
}

void ui_modal_end(void) {
    ui_box_end(); /* dialog */
    ui_box_end(); /* scrim */
    ui_pop_id();
}

void ui_toast(ui_variant variant, const char *title, const char *message) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;

    /* Shift older toasts down so slot 0 is newest */
    for (int i = VL_MAX_TOASTS - 1; i > 0; i--) {
        ctx->toasts[i] = ctx->toasts[i - 1];
    }
    vl_toast_item *ti = &ctx->toasts[0];
    vl_memset(ti, 0, sizeof(*ti));
    ti->active = true;
    ti->variant = variant;
    vl_strncpy(ti->title, title ? title : "", sizeof(ti->title));
    vl_strncpy(ti->message, message ? message : "", sizeof(ti->message));
    ti->age = 0.0f;
    ti->duration = 4.2f;
    ti->slide_t = 0.0f;
}

int ui_command_palette(const char *id, bool *open, const ui_cmd_action *actions, int count) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !open) return -1;

    /* Global Ctrl+K / Cmd+K shortcut */
    if ((ctx->mods & (UI_MOD_CTRL | UI_MOD_SUPER)) && ctx->key_pressed[UI_KEY_K]) {
        *open = !(*open);
        if (*open) {
            ctx->focused_id = 0; /* Let palette input grab auto_focus */
        }
    }
    if (!(*open)) return -1;

    /* Persistent search query kept inside context per palette session */
    static char query[128];
    static bool was_open = false;
    if (!was_open) {
        query[0] = '\0';
        ctx->focused_id = 0;
        was_open = true;
    }

    if (ctx->key_pressed[UI_KEY_ESCAPE]) {
        *open = false;
        was_open = false;
        ctx->focused_id = 0;
        ctx->textedit.active_id = 0;
        return -1;
    }

    /* Filter matching actions */
    int matches[64];
    int mcount = 0;
    for (int i = 0; i < count && mcount < 64; i++) {
        if (vl_str_icontains(actions[i].label, query) ||
            vl_str_icontains(actions[i].category, query)) {
            matches[mcount++] = i;
        }
    }

    const ui_theme *t = &ctx->theme;
    int triggered = -1;

    UI_ID_SCOPE(id ? id : "cmd_palette") {
        vl_widget_state *ps = vl_state_get(ctx, vl_id("_pstate"), true);
        int hi = ps ? ps->highlight_idx : 0;
        if (mcount > 0) {
            if (ctx->key_pressed[UI_KEY_DOWN]) {
                ctx->arrow_key_consumed = true;
                hi = (hi + 1) % mcount;
            }
            if (ctx->key_pressed[UI_KEY_UP]) {
                ctx->arrow_key_consumed = true;
                hi = (hi - 1 + mcount) % mcount;
            }
            hi = vl_clampi(hi, 0, mcount - 1);
            if (ctx->key_pressed[UI_KEY_ENTER]) {
                triggered = matches[hi];
            }
        } else {
            hi = 0;
        }
        if (ps) ps->highlight_idx = hi;

        float pw = vl_minf(540.0f, ctx->viewport_w - 32.0f);
        float px = (ctx->viewport_w - pw) * 0.5f;
        float py = vl_maxf(40.0f, ctx->viewport_h * 0.14f);

        ui_response scrim = ui_box_begin(&(ui_box_desc){
            .id = "_cmd_scrim",
            .position = UI_POS_FIXED, .left = 0, .top = 0,
            .width = UI_PX(ctx->viewport_w), .height = UI_PX(ctx->viewport_h),
            .z_index = VL_Z_CMD_BACKDROP,
            .bg = t->overlay, .interactive = true
        });
        ui_box_end();

        UI_COL(.id = "_cmd_card",
               .position = UI_POS_FIXED, .left = px, .top = py,
               .z_index = VL_Z_CMD_PALETTE,
               .width = UI_PX(pw), .bg = t->bg_elevated,
               .border = UI_BORDER(1.0f, t->border),
               .radius = UI_RADIUS(t->radius_xl),
               .shadow = t->shadow_xl, .clip = true, .interactive = true) {

            UI_ROW(.width = UI_FILL, .padding = UI_PAD(10.0f, 14.0f), .gap = 10.0f,
                   .align = UI_ALIGN_CENTER, .border = UI_BORDER_BOTTOM(1.0f, t->border)) {
                ui_input_opt(&(ui_input_desc){
                    .id = "_cmd_q", .buf = query, .cap = sizeof(query),
                    .placeholder = "Type a command or jump to page...",
                    .icon = UI_ICON_SEARCH, .clearable = true, .auto_focus = true
                });
                ui_kbd("ESC");
            }

            UI_SCROLL("_cmd_list", .width = UI_FILL, .height = UI_PX(vl_minf(280.0f, vl_maxf(64.0f, (float)mcount * 40.0f + 14.0f))),
                      .padding = UI_PAD_ALL(7.0f), .gap = 2.0f) {
                if (mcount == 0) {
                    UI_ROW(.width = UI_FILL, .height = UI_PX(50.0f),
                           .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER) {
                        ui_text_muted("No matching commands found.");
                    }
                }
                for (int m = 0; m < mcount; m++) {
                    int ai = matches[m];
                    bool is_hi = (m == hi);
                    UI_ID_INDEX(ai) {
                        ui_response row = ui_row_begin(&(ui_box_desc){
                            .id = "_act", .width = UI_FILL, .height = UI_PX(38.0f),
                            .padding = UI_PAD(0.0f, 11.0f), .gap = 10.0f,
                            .align = UI_ALIGN_CENTER,
                            .bg = is_hi ? t->accent_soft : UI_COLOR_NONE,
                            .radius = UI_RADIUS(t->radius_md),
                            .interactive = true, .cursor = UI_CURSOR_POINTER
                        });
                        if (actions[ai].icon != UI_ICON_NONE) {
                            ui_icon(actions[ai].icon, 16.0f, is_hi ? t->accent : t->text_muted);
                        }
                        ui_text_opt(&(ui_text_desc){
                            .text = actions[ai].label, .size = t->font_size_base,
                            .weight = is_hi ? UI_WEIGHT_MEDIUM : UI_WEIGHT_REGULAR,
                            .color = t->text_primary, .wrap = UI_WRAP_ELLIPSIS, .width = UI_FILL
                        });
                        if (actions[ai].category && actions[ai].category[0]) {
                            ui_text_small(actions[ai].category, t->text_muted);
                        }
                        if (actions[ai].shortcut && actions[ai].shortcut[0]) {
                            ui_kbd(actions[ai].shortcut);
                        }
                        ui_box_end();

                        if (row.hovered && ps) ps->highlight_idx = m;
                        if (row.clicked) triggered = ai;
                    }
                }
            }
        }

        if (scrim.clicked || triggered >= 0) {
            *open = false;
            was_open = false;
            ctx->focused_id = 0;
            ctx->textedit.active_id = 0;
        }
    }
    return triggered;
}

/* Emit stacked toast notifications & floating tooltips at end of frame */
void vl_overlays_emit(ui_ctx *ctx) {
    const ui_theme *t = &ctx->theme;

    /* 1. Stacked bottom-right Toast notifications */
    int active_toasts = 0;
    for (int i = 0; i < VL_MAX_TOASTS; i++) {
        vl_toast_item *ti = &ctx->toasts[i];
        if (!ti->active) continue;
        ti->age += ctx->dt;
        if (ti->age >= ti->duration) {
            ti->active = false;
            continue;
        }
        active_toasts++;
    }

    if (active_toasts > 0) {
        UI_ID_SCOPE("_vl_toasts") {
            UI_COL(.position = UI_POS_FIXED, .right = 20.0f, .bottom = 20.0f,
                   .has_right = true, .has_bottom = true,
                   .z_index = VL_Z_TOAST,
                   .width = UI_PX(vl_minf(340.0f, ctx->viewport_w - 40.0f)),
                   .gap = 10.0f) {
                for (int i = VL_MAX_TOASTS - 1; i >= 0; i--) {
                    vl_toast_item *ti = &ctx->toasts[i];
                    if (!ti->active) continue;
                    ti->slide_t = vl_smooth_damp(ti->slide_t, 1.0f, ctx->dt, 14.0f);
                    float rem_t = vl_clampf((ti->duration - ti->age) / 0.30f, 0.0f, 1.0f);
                    float alpha = vl_minf(ti->slide_t, rem_t);
                    float life = 1.0f - vl_clampf(ti->age / ti->duration, 0.0f, 1.0f);

                    ui_color fg, bg, bd;
                    ui_icon_id ic;
                    vl_variant_colors(t, ti->variant, &fg, &bg, &bd, &ic);

                    UI_ID_INDEX(i) {
                        UI_COL(.width = UI_FILL, .bg = t->bg_elevated,
                               .border = UI_BORDER(1.0f, t->border),
                               .radius = UI_RADIUS(t->radius_lg), .shadow = t->shadow_lg,
                               .translate_x = (1.0f - ti->slide_t) * 32.0f,
                               .opacity = alpha, .has_opacity = true,
                               .clip = true, .interactive = true) {
                            UI_ROW(.width = UI_FILL, .padding = UI_PAD(12.0f, 14.0f),
                                   .gap = 10.0f, .align = UI_ALIGN_START) {
                                UI_BOX(.padding = UI_PAD_TOP(1.5f), .no_shrink = true) {
                                    ui_icon(ic, 17.0f, fg);
                                }
                                UI_COL(.width = UI_FILL, .gap = 2.5f) {
                                    ui_text_opt(&(ui_text_desc){
                                        .text = ti->title, .size = t->font_size_base,
                                        .weight = UI_WEIGHT_SEMIBOLD, .color = t->text_primary
                                    });
                                    if (ti->message[0]) {
                                        ui_text_opt(&(ui_text_desc){
                                            .text = ti->message, .size = t->font_size_sm,
                                            .color = t->text_muted
                                        });
                                    }
                                }
                                if (ui_icon_button("_tx", UI_ICON_X, UI_BTN_GHOST, NULL)) {
                                    ti->active = false;
                                }
                            }
                            UI_BOX(.width = UI_PCT(life * 100.0f), .height = UI_PX(2.5f), .bg = fg) {}
                        }
                    }
                }
            }
        }
    }

    /* 2. Floating Tooltip */
    if (ctx->tooltip_text && ctx->tooltip_text[0] && !ctx->inspector) {
        size_t len = vl_strlen(ctx->tooltip_text);
        ui_vec2 tm = vl_measure_text(ctx, ctx->tooltip_text, len,
                                     UI_FONT_SANS, t->font_size_xs + 0.5f, UI_WEIGHT_MEDIUM);
        float tw = tm.x + 18.0f;
        float th = 27.0f;
        float tx = ctx->tooltip_anchor.x + (ctx->tooltip_anchor.w - tw) * 0.5f;
        tx = vl_clampf(tx, 8.0f, vl_maxf(8.0f, ctx->viewport_w - tw - 8.0f));
        float ty = ctx->tooltip_anchor.y - th - 6.0f;
        if (ty < 8.0f) ty = ctx->tooltip_anchor.y + ctx->tooltip_anchor.h + 6.0f;

        UI_ROW(.position = UI_POS_FIXED, .left = tx, .top = ty,
               .z_index = VL_Z_TOOLTIP,
               .padding = UI_PAD(5.5f, 9.0f),
               .bg = t->tooltip_bg, .radius = UI_RADIUS(t->radius_sm),
               .shadow = t->shadow_md,
               .opacity = ctx->tooltip_alpha, .has_opacity = true) {
            ui_text_opt(&(ui_text_desc){
                .text = ctx->tooltip_text, .size = t->font_size_xs + 0.5f,
                .weight = UI_WEIGHT_MEDIUM, .color = t->tooltip_text,
                .line_height = 1.2f, .wrap = UI_WRAP_NONE
            });
        }
    }
}

/* ============================================================================
 * 11. STRUCTURED SORTABLE DATA TABLE
 * ========================================================================= */

void ui_table_begin(const char *id, const ui_table_col *cols, int col_count) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !cols || col_count <= 0) return;
    const ui_theme *t = &ctx->theme;

    ctx->table.active = true;
    ctx->table.id = vl_id(id ? id : "table");
    ctx->table.col_count = vl_mini(col_count, VL_MAX_TABLE_COLS);
    for (int i = 0; i < ctx->table.col_count; i++) ctx->table.cols[i] = cols[i];
    ctx->table.cur_row = 0;

    ui_push_id(id ? id : "table");
    ui_col_begin(&(ui_box_desc){
        .width = UI_FILL, .bg = t->bg_surface,
        .border = UI_BORDER(1.0f, t->border),
        .radius = UI_RADIUS(t->radius_lg),
        .shadow = t->shadow_xs,
        .clip = true,
        .accessible_role = UI_A11Y_ROLE_TABLE,
        .accessible_name = id ? id : "Table"
    });
}

bool ui_table_header(int *sort_col, bool *sort_asc) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !ctx->table.active) return false;
    const ui_theme *t = &ctx->theme;
    bool changed = false;

    UI_ROW(.width = UI_FILL, .height = UI_PX(40.0f), .bg = t->bg_subtle,
           .border = UI_BORDER_BOTTOM(1.0f, t->border), .align = UI_ALIGN_CENTER,
           .accessible_role = UI_A11Y_ROLE_ROW, .accessible_name = "Column headers") {
        for (int i = 0; i < ctx->table.col_count; i++) {
            const ui_table_col *c = &ctx->table.cols[i];
            bool can_sort = c->sortable && sort_col && sort_asc;
            bool is_sorted = can_sort && (*sort_col == i);
            ui_justify just = (c->align == UI_ALIGN_END) ? UI_JUSTIFY_END :
                              (c->align == UI_ALIGN_CENTER ? UI_JUSTIFY_CENTER : UI_JUSTIFY_START);

            UI_ID_INDEX(i) {
                ui_response hr = ui_row_begin(&(ui_box_desc){
                    .id = "_th", .width = c->width, .height = UI_FILL,
                    .padding = UI_PAD(0.0f, 14.0f), .gap = 5.0f,
                    .align = UI_ALIGN_CENTER, .justify = just,
                    .interactive = can_sort, .focusable = can_sort,
                    .cursor = can_sort ? UI_CURSOR_POINTER : UI_CURSOR_DEFAULT,
                    .hover = { .bg = can_sort ? t->bg_hover : UI_COLOR_NONE },
                    .accessible_role = UI_A11Y_ROLE_COLUMN_HEADER,
                    .accessible_name = c->title,
                    .accessible_value = is_sorted ? (*sort_asc ? "ascending" : "descending") : NULL,
                    .accessible_state = is_sorted ? UI_A11Y_STATE_SELECTED : 0u
                });
                if (c->title && c->title[0]) {
                    ui_text_opt(&(ui_text_desc){
                        .text = c->title, .size = t->font_size_xs + 0.5f,
                        .weight = UI_WEIGHT_SEMIBOLD,
                        .color = is_sorted ? t->text_primary : t->text_muted,
                        .line_height = 1.2f, .wrap = UI_WRAP_NONE
                    });
                }
                if (is_sorted) {
                    ui_icon(*sort_asc ? UI_ICON_CHEVRON_UP : UI_ICON_CHEVRON_DOWN, 13.0f, t->accent);
                }
                ui_box_end();

                if (hr.clicked && can_sort) {
                    if (*sort_col == i) *sort_asc = !(*sort_asc);
                    else { *sort_col = i; *sort_asc = true; }
                    changed = true;
                    ui_accessibility_set(ctx, hr.id, (ui_accessible_semantics){
                        .role = UI_A11Y_ROLE_COLUMN_HEADER, .name = c->title,
                        .value = *sort_asc ? "ascending" : "descending",
                        .state = UI_A11Y_STATE_SELECTED
                    });
                }
            }
        }
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.45f);
    return changed;
}

bool ui_table_row_begin(int row_index, bool selected) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !ctx->table.active) return false;
    const ui_theme *t = &ctx->theme;

    ctx->table.cur_row = row_index;
    ctx->table.row_selected = selected;
    ui_push_id_int(row_index);

    ui_response r = ui_row_begin(&(ui_box_desc){
        .id = "_tr", .width = UI_FILL, .min_h = 48.0f,
        .align = UI_ALIGN_CENTER,
        .bg = selected ? t->accent_soft : UI_COLOR_NONE,
        .border = UI_BORDER_BOTTOM(1.0f, t->border_subtle),
        .interactive = true,
        .hover = { .bg = selected ? t->accent_soft : ui_alpha(t->bg_hover, 0.65f) },
        .accessible_role = UI_A11Y_ROLE_ROW,
        .accessible_name = ui_fmt("Row %d", row_index),
        .accessible_state = selected ? UI_A11Y_STATE_SELECTED : 0u
    });
    ctx->table.row_hovered = r.hovered;
    return r.clicked;
}

void ui_table_cell_begin(int col_index) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !ctx->table.active) return;
    int ci = vl_clampi(col_index, 0, ctx->table.col_count - 1);
    const ui_table_col *c = &ctx->table.cols[ci];
    ui_justify just = (c->align == UI_ALIGN_END) ? UI_JUSTIFY_END :
                      (c->align == UI_ALIGN_CENTER ? UI_JUSTIFY_CENTER : UI_JUSTIFY_START);

    ui_row_begin(&(ui_box_desc){
        .width = c->width, .padding = UI_PAD(8.0f, 14.0f),
        .gap = 8.0f, .align = UI_ALIGN_CENTER, .justify = just,
        .clip = true,
        .accessible_role = UI_A11Y_ROLE_CELL,
        .accessible_name = c->title
    });
}

void ui_table_cell_end(void) {
    ui_box_end();
}

void ui_table_row_end(void) {
    ui_box_end();
    ui_pop_id();
}

void ui_table_end(void) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !ctx->table.active) return;
    ctx->table.active = false;
    ui_box_end();
    ui_pop_id();
}

/* ============================================================================
 * 12. IMAGES, SPRITE ATLAS WIDGETS, NINE-SLICE PANELS & OS DROP ZONES
 * ========================================================================= */

typedef struct vl_image_paint {
    ui_image_id   image;
    ui_object_fit fit;
    ui_uv_rect    uv;
    ui_corners    radius;
    ui_color      tint;
    ui_9slice     nine;
    bool          is_9slice;
} vl_image_paint;

static void vl_paint_image_node(ui_ctx *ctx, const vl_node *n, void *data) {
    const vl_image_paint *p = (const vl_image_paint *)data;
    if (!ctx || !n || !p || p->image == 0) return;
    ui_image_info_t info;
    if (!ui_image_info(ctx, p->image, &info)) return;

    ui_rect box = n->rect;
    if (box.w <= 0.5f || box.h <= 0.5f) return;

    if (p->is_9slice) {
        vl_emit_image(ctx, p->image, box, p->uv, p->radius, p->tint, &p->nine);
        return;
    }

    ui_uv_rect uv = p->uv;
    if (uv.u1 <= uv.u0 && uv.v1 <= uv.v0) uv = UI_UV_FULL;
    float src_w = vl_maxf(1.0f, (float)info.width  * (uv.u1 - uv.u0));
    float src_h = vl_maxf(1.0f, (float)info.height * (uv.v1 - uv.v0));

    ui_rect dst = box;
    ui_uv_rect out_uv = uv;
    bool need_clip = false;

    switch (p->fit) {
        case UI_FIT_FILL:
            break;
        case UI_FIT_CONTAIN:
        case UI_FIT_SCALE_DOWN: {
            float sc = vl_minf(box.w / src_w, box.h / src_h);
            if (p->fit == UI_FIT_SCALE_DOWN && sc > 1.0f) sc = 1.0f;
            float dw = src_w * sc, dh = src_h * sc;
            dst = (ui_rect){ box.x + (box.w - dw) * 0.5f, box.y + (box.h - dh) * 0.5f, dw, dh };
            break;
        }
        case UI_FIT_COVER: {
            /* Adjust UV sub-rect to crop symmetrically around center — zero overdraw! */
            float box_ar = box.w / box.h;
            float src_ar = src_w / src_h;
            if (box_ar > src_ar) {
                /* Box wider than image: crop top/bottom UVs */
                float keep = src_ar / box_ar;
                float dv = (uv.v1 - uv.v0) * (1.0f - keep) * 0.5f;
                out_uv.v0 += dv; out_uv.v1 -= dv;
            } else if (src_ar > box_ar) {
                /* Box taller than image: crop left/right UVs */
                float keep = box_ar / src_ar;
                float du = (uv.u1 - uv.u0) * (1.0f - keep) * 0.5f;
                out_uv.u0 += du; out_uv.u1 -= du;
            }
            break;
        }
        case UI_FIT_NONE: {
            dst = (ui_rect){ box.x + (box.w - src_w) * 0.5f, box.y + (box.h - src_h) * 0.5f, src_w, src_h };
            need_clip = (src_w > box.w || src_h > box.h);
            break;
        }
    }

    if (need_clip) vl_emit_clip_push(ctx, box, p->radius);
    vl_emit_image(ctx, p->image, dst, out_uv, p->radius, p->tint, NULL);
    if (need_clip) vl_emit_clip_pop(ctx);
}

ui_response ui_image_opt(const ui_image_desc *desc) {
    ui_response empty; vl_memset(&empty, 0, sizeof(empty));
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !desc || desc->image == 0) return empty;

    ui_image_info_t info;
    if (!ui_image_info(ctx, desc->image, &info)) return empty;

    ui_uv_rect uv = desc->uv;
    if (uv.u1 <= uv.u0 && uv.v1 <= uv.v0) uv = UI_UV_FULL;
    float nat_w = vl_maxf(1.0f, (float)info.width  * (uv.u1 - uv.u0));
    float nat_h = vl_maxf(1.0f, (float)info.height * (uv.v1 - uv.v0));

    ui_size w = desc->width;
    ui_size h = desc->height;
    float ar  = desc->aspect_ratio;
    if (w.kind == UI_SIZE_FIT && w.value == 0.0f && h.kind == UI_SIZE_FIT && h.value == 0.0f) {
        w = UI_PX(nat_w);
        h = UI_PX(nat_h);
    } else if (ar <= 0.0f && (w.kind == UI_SIZE_FIT || h.kind == UI_SIZE_FIT)) {
        ar = nat_w / nat_h;
    }

    vl_image_paint *pd = (vl_image_paint *)vl_arena_alloc(&ctx->arena, sizeof(vl_image_paint), 4);
    if (!pd) return empty;
    pd->image     = desc->image;
    pd->fit       = desc->fit;
    pd->uv        = uv;
    pd->radius    = desc->radius;
    pd->tint      = (desc->tint.r || desc->tint.g || desc->tint.b || desc->tint.a) ? desc->tint : UI_COLOR_WHITE;
    pd->is_9slice = false;

    ui_response res = ui_box_begin(&(ui_box_desc){
        .id           = desc->id,
        .width        = w,
        .height       = h,
        .aspect_ratio = ar,
        .radius       = desc->radius,
        .border       = desc->border,
        .shadow       = desc->shadow,
        .blend_mode   = desc->blend_mode,
        .rotate_deg   = desc->rotate_deg,
        .scale        = desc->scale,
        .interactive  = (desc->id != NULL || desc->tooltip != NULL),
        .accessible_role = UI_A11Y_ROLE_IMAGE,
        .accessible_name = desc->alt,
        .accessible_description = desc->tooltip
    });
    int32_t idx = ctx->parent_stack[ctx->parent_top - 1];
    ctx->nodes[idx].paint_fn   = vl_paint_image_node;
    ctx->nodes[idx].paint_data = pd;
    ui_box_end();
    ctx->last_node = idx;
    if (desc->tooltip) ui_tooltip(desc->tooltip);
    return res;
}

ui_response ui_image(ui_image_id image, ui_size width, ui_size height, ui_object_fit fit) {
    return ui_image_opt(&(ui_image_desc){
        .image = image, .width = width, .height = height, .fit = fit
    });
}

ui_response ui_image_9slice(ui_image_id image, ui_9slice nine, ui_size width, ui_size height, ui_color tint) {
    ui_response empty; vl_memset(&empty, 0, sizeof(empty));
    ui_ctx *ctx = vl_ctx();
    if (!ctx || image == 0) return empty;
    vl_image_paint *pd = (vl_image_paint *)vl_arena_alloc(&ctx->arena, sizeof(vl_image_paint), 4);
    if (!pd) return empty;
    pd->image     = image;
    pd->uv        = UI_UV_FULL;
    pd->tint      = (tint.r || tint.g || tint.b || tint.a) ? tint : UI_COLOR_WHITE;
    pd->nine      = nine;
    pd->is_9slice = true;

    ui_response res = ui_box_begin(&(ui_box_desc){ .width = width, .height = height });
    int32_t idx = ctx->parent_stack[ctx->parent_top - 1];
    ctx->nodes[idx].paint_fn   = vl_paint_image_node;
    ctx->nodes[idx].paint_data = pd;
    ui_box_end();
    return res;
}

#ifndef VELLUM_FREESTANDING
ui_response ui_sprite(const ui_atlas *atlas, ui_sprite_id sprite, ui_size width, ui_size height, ui_color tint) {
    ui_response empty; vl_memset(&empty, 0, sizeof(empty));
    if (!atlas || sprite < 0) return empty;
    ui_image_id img = ui_atlas_image(atlas);
    ui_uv_rect  uv  = ui_atlas_uv(atlas, sprite);
    ui_vec2     sz  = ui_atlas_sprite_size(atlas, sprite);
    if (width.kind == UI_SIZE_FIT && width.value == 0.0f)   width  = UI_PX(sz.x);
    if (height.kind == UI_SIZE_FIT && height.value == 0.0f) height = UI_PX(sz.y);
    return ui_image_opt(&(ui_image_desc){
        .image = img, .width = width, .height = height,
        .uv = uv, .fit = UI_FIT_FILL, .tint = tint
    });
}
#endif

int ui_drop_zone(const char *id, ui_size width, ui_size height,
                 const char *title, const char *subtitle, const char *const **out_files) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) { if (out_files) *out_files = NULL; return 0; }
    const ui_theme *t = &ctx->theme;

    ui_rect prev = ui_lookup_rect_str(id ? id : "drop_zone");
    bool drag_over = ctx->drag_hovering && vl_rect_contains(prev, ctx->drag_pos.x, ctx->drag_pos.y);
    float phase = (drag_over && !ctx->accessibility.reduced_motion) ? (-ctx->time * 36.0f) : 0.0f;

    ui_response r = ui_col_begin(&(ui_box_desc){
        .id          = id ? id : "drop_zone",
        .width       = width,
        .height      = height,
        .padding     = UI_PAD_ALL(16.0f),
        .gap         = 5.0f,
        .align       = UI_ALIGN_CENTER,
        .justify     = UI_JUSTIFY_CENTER,
        .bg          = drag_over ? t->accent_soft : ui_alpha(t->bg_subtle, 0.65f),
        .border      = UI_BORDER(1.5f, drag_over ? t->accent : t->border_strong),
        .border_dash = UI_DASH(7.0f, 5.0f, phase),
        .radius      = UI_RADIUS(t->radius_lg),
        .interactive = true,
        .cursor      = UI_CURSOR_POINTER,
        .transition  = 0.14f,
        .hover       = { .bg = ui_alpha(t->accent_soft, 0.55f), .border_color = t->accent },
        .accessible_role = UI_A11Y_ROLE_GROUP,
        .accessible_name = title ? title : "File drop target",
        .accessible_description = subtitle
    });
    ui_icon(UI_ICON_UPLOAD, 22.0f, drag_over ? t->accent : t->text_muted);
    if (title && title[0]) {
        ui_text_ex(title, .size = t->font_size_sm, .weight = UI_WEIGHT_SEMIBOLD,
                   .color = drag_over ? t->accent : t->text_primary);
    }
    if (subtitle && subtitle[0]) {
        ui_text_ex(subtitle, .size = t->font_size_xs, .color = t->text_muted);
    }
    ui_box_end();

    int n = 0;
    const char *const *files = ui_dropped_files_in_rect(r.rect, &n);
    if (out_files) *out_files = files;
    return n;
}
