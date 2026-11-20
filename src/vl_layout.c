/*
 * vl_layout.c — 6-Pass CSS Flexbox Layout Engine, Z-Layer Sorter & DevTools Inspector
 */

#include "vl_internal.h"

static inline float vl_clamp_dim(float v, float mn, float mx) {
    if (mx > 0.0f && v > mx) v = mx;
    if (mn > 0.0f && v < mn) v = mn;
    return v < 0.0f ? 0.0f : v;
}

static inline bool vl_is_flow(const vl_node *n) {
    return n->style.position == UI_POS_RELATIVE;
}

static inline bool vl_is_scroll_y(const vl_node *n) {
    return n->style.overflow_y == UI_OVERFLOW_SCROLL || n->style.overflow_y == UI_OVERFLOW_AUTO;
}

static inline bool vl_is_scroll_x(const vl_node *n) {
    return n->style.overflow_x == UI_OVERFLOW_SCROLL || n->style.overflow_x == UI_OVERFLOW_AUTO;
}

static inline bool vl_clips_children(const vl_node *n) {
    return n->style.clip ||
           n->style.overflow_x != UI_OVERFLOW_VISIBLE ||
           n->style.overflow_y != UI_OVERFLOW_VISIBLE;
}

static inline ui_align vl_child_align(const vl_node *parent, const vl_node *child) {
    if (child->style.align_self != UI_ALIGN_AUTO) return child->style.align_self;
    if (parent->style.align != UI_ALIGN_AUTO) return parent->style.align;
    return UI_ALIGN_START;
}

/* ============================================================================
 * PASS 1: BOTTOM-UP INTRINSIC WIDTHS
 * ========================================================================= */

/* ============================================================================
 * CSS 2D GRID LAYOUT SOLVER (Explicit placement, auto-flow & row/col spans)
 * ========================================================================= */

static int vl_grid_ncols(const ui_style *st) {
    return vl_clampi((int)st->grid_col_count, 1, UI_MAX_GRID_COLS);
}

static bool vl_grid_can_place(const uint16_t occ[VL_MAX_GRID_ROWS], int ncols,
                              int r, int c, int rs, int cs) {
    if (c < 0 || c + cs > ncols || r < 0 || r + rs > VL_MAX_GRID_ROWS) return false;
    uint16_t mask = (uint16_t)(((1u << cs) - 1u) << c);
    for (int rr = r; rr < r + rs; rr++) {
        if ((occ[rr] & mask) != 0) return false;
    }
    return true;
}

static void vl_grid_mark(uint16_t occ[VL_MAX_GRID_ROWS], int r, int c, int rs, int cs) {
    uint16_t mask = (uint16_t)(((1u << cs) - 1u) << c);
    for (int rr = r; rr < r + rs && rr < VL_MAX_GRID_ROWS; rr++) {
        occ[rr] |= mask;
    }
}

static int vl_grid_assign_cells(ui_ctx *ctx, vl_node *n) {
    const ui_style *st = &n->style;
    int ncols = vl_grid_ncols(st);
    uint16_t occ[VL_MAX_GRID_ROWS];
    vl_memset(occ, 0, sizeof(occ));
    int max_row = 0;

    /* Pass A: lock items with both explicit grid_col and grid_row (1-based) */
    for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
        vl_node *ch = &ctx->nodes[c];
        if (!vl_is_flow(ch)) continue;
        int cs = vl_clampi(ch->style.col_span > 0 ? (int)ch->style.col_span : 1, 1, ncols);
        int rs = vl_clampi(ch->style.row_span > 0 ? (int)ch->style.row_span : 1, 1, 16);
        ch->res_cspan = (uint8_t)cs;
        ch->res_rspan = (uint8_t)rs;
        if (ch->style.grid_col > 0 && ch->style.grid_row > 0) {
            int gc = vl_clampi((int)ch->style.grid_col - 1, 0, ncols - cs);
            int gr = vl_clampi((int)ch->style.grid_row - 1, 0, VL_MAX_GRID_ROWS - rs);
            ch->res_gcol = (uint8_t)gc;
            ch->res_grow = (uint8_t)gr;
            vl_grid_mark(occ, gr, gc, rs, cs);
            if (gr + rs > max_row) max_row = gr + rs;
        }
    }

    /* Pass B: CSS auto-placement cursor for remaining flow children */
    int cur_r = 0, cur_c = 0;
    for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
        vl_node *ch = &ctx->nodes[c];
        if (!vl_is_flow(ch)) continue;
        if (ch->style.grid_col > 0 && ch->style.grid_row > 0) continue;
        int cs = (int)ch->res_cspan;
        int rs = (int)ch->res_rspan;
        int placed_r = 0, placed_c = 0;
        bool placed = false;

        if (ch->style.grid_row > 0) {
            int gr = vl_clampi((int)ch->style.grid_row - 1, 0, VL_MAX_GRID_ROWS - rs);
            for (int gc = 0; gc <= ncols - cs; gc++) {
                if (vl_grid_can_place(occ, ncols, gr, gc, rs, cs)) {
                    placed_r = gr; placed_c = gc; placed = true; break;
                }
            }
            if (!placed) { placed_r = gr; placed_c = 0; placed = true; }
        } else if (ch->style.grid_col > 0) {
            int gc = vl_clampi((int)ch->style.grid_col - 1, 0, ncols - cs);
            for (int gr = cur_r; gr <= VL_MAX_GRID_ROWS - rs; gr++) {
                if (vl_grid_can_place(occ, ncols, gr, gc, rs, cs)) {
                    placed_r = gr; placed_c = gc; cur_r = gr; cur_c = gc + cs;
                    placed = true; break;
                }
            }
        } else {
            for (int gr = cur_r; gr <= VL_MAX_GRID_ROWS - rs && !placed; gr++) {
                int start_c = (gr == cur_r) ? cur_c : 0;
                for (int gc = start_c; gc <= ncols - cs; gc++) {
                    if (vl_grid_can_place(occ, ncols, gr, gc, rs, cs)) {
                        placed_r = gr; placed_c = gc;
                        cur_r = gr; cur_c = gc + cs;
                        if (cur_c >= ncols) { cur_r++; cur_c = 0; }
                        placed = true;
                        break;
                    }
                }
            }
        }
        if (!placed) { placed_r = vl_mini(max_row, VL_MAX_GRID_ROWS - rs); placed_c = 0; }
        ch->res_gcol = (uint8_t)placed_c;
        ch->res_grow = (uint8_t)placed_r;
        vl_grid_mark(occ, placed_r, placed_c, rs, cs);
        if (placed_r + rs > max_row) max_row = placed_r + rs;
    }
    return max_row;
}

static void vl_grid_solve_cols(const ui_ctx *ctx, const vl_node *n, float inner_w,
                               float col_w[UI_MAX_GRID_COLS], int *out_ncols) {
    const ui_style *st = &n->style;
    int ncols = vl_grid_ncols(st);
    *out_ncols = ncols;
    float fixed_sum = 0.0f;
    float fr_sum = 0.0f;

    for (int c = 0; c < ncols; c++) {
        ui_grid_track tr = st->grid_cols[c];
        col_w[c] = 0.0f;
        switch (tr.kind) {
            case UI_TRACK_PX:
                col_w[c] = vl_maxf(0.0f, tr.value);
                fixed_sum += col_w[c];
                break;
            case UI_TRACK_AUTO: {
                float mw = 0.0f;
                for (int32_t k = n->first_child; k >= 0; k = ctx->nodes[k].next_sibling) {
                    const vl_node *ch = &ctx->nodes[k];
                    if (!vl_is_flow(ch) || ch->res_gcol != (uint8_t)c || ch->res_cspan != 1) continue;
                    float cw = ch->fit_w + ch->style.margin.left + ch->style.margin.right;
                    if (cw > mw) mw = cw;
                }
                col_w[c] = mw;
                fixed_sum += mw;
                break;
            }
            case UI_TRACK_MINMAX:
                col_w[c] = vl_maxf(0.0f, tr.value);
                fixed_sum += col_w[c];
                fr_sum += (tr.max_fr > 0.0f) ? tr.max_fr : 1.0f;
                break;
            case UI_TRACK_FR:
            default:
                fr_sum += (tr.value > 0.0f) ? tr.value : 1.0f;
                break;
        }
    }

    float gaps = ncols > 1 ? st->gap * (float)(ncols - 1) : 0.0f;
    float rem = vl_maxf(0.0f, inner_w - fixed_sum - gaps);
    if (fr_sum > 0.0001f && rem > 0.0f) {
        for (int c = 0; c < ncols; c++) {
            ui_grid_track tr = st->grid_cols[c];
            if (tr.kind == UI_TRACK_FR) {
                float w = (tr.value > 0.0f) ? tr.value : 1.0f;
                col_w[c] += rem * (w / fr_sum);
            } else if (tr.kind == UI_TRACK_MINMAX) {
                float w = (tr.max_fr > 0.0f) ? tr.max_fr : 1.0f;
                col_w[c] += rem * (w / fr_sum);
            }
        }
    }
}

static int vl_grid_solve_rows(const ui_ctx *ctx, const vl_node *n,
                              float row_h[VL_MAX_GRID_ROWS]) {
    const ui_style *st = &n->style;
    float rgap = st->row_gap > 0.0f ? st->row_gap : st->gap;
    int nrows = 0;
    for (int r = 0; r < VL_MAX_GRID_ROWS; r++) {
        row_h[r] = st->grid_row_height > 0.0f ? st->grid_row_height : 0.0f;
    }

    /* Pass A: single-row items determine baseline row heights */
    for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
        const vl_node *ch = &ctx->nodes[c];
        if (!vl_is_flow(ch)) continue;
        int end_r = (int)ch->res_grow + (int)ch->res_rspan;
        if (end_r > nrows) nrows = end_r;
        if (st->grid_row_height <= 0.0f && ch->res_rspan == 1) {
            float h = ch->fit_h + ch->style.margin.top + ch->style.margin.bottom;
            if (h > row_h[ch->res_grow]) row_h[ch->res_grow] = h;
        }
    }
    /* Pass B: multi-row spanning items expand rows evenly if needed */
    if (st->grid_row_height <= 0.0f) {
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            const vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch) || ch->res_rspan <= 1) continue;
            int r0 = (int)ch->res_grow, rs = (int)ch->res_rspan;
            float need = ch->fit_h + ch->style.margin.top + ch->style.margin.bottom;
            float have = rgap * (float)(rs - 1);
            for (int r = r0; r < r0 + rs && r < VL_MAX_GRID_ROWS; r++) have += row_h[r];
            if (need > have) {
                float add = (need - have) / (float)rs;
                for (int r = r0; r < r0 + rs && r < VL_MAX_GRID_ROWS; r++) row_h[r] += add;
            }
        }
    }
    if (nrows > VL_MAX_GRID_ROWS) nrows = VL_MAX_GRID_ROWS;
    return nrows;
}

static void vl_pass_fit_width(ui_ctx *ctx) {
    for (int32_t i = (int32_t)ctx->node_count - 1; i >= 0; i--) {
        vl_node *n = &ctx->nodes[i];
        const ui_style *st = &n->style;

        if (st->width.kind == UI_SIZE_PX) {
            n->fit_w = vl_clamp_dim(st->width.value, st->min_w, st->max_w);
            continue;
        }
        /* CSS aspect-ratio: derive intrinsic width when height is explicit px */
        if (st->aspect_ratio > 0.001f && st->width.kind == UI_SIZE_FIT &&
            st->height.kind == UI_SIZE_PX && st->height.value > 0.0f) {
            n->fit_w = vl_clamp_dim(st->height.value * st->aspect_ratio, st->min_w, st->max_w);
            continue;
        }

        if (n->kind == VL_NODE_TEXT) {
            float max_lw = 0.0f;
            const char *s = n->text ? n->text : "";
            size_t len = n->text_len;
            size_t start = 0;
            for (size_t k = 0; k <= len; k++) {
                if (k == len || s[k] == '\n') {
                    ui_vec2 m = vl_measure_text_ls(ctx, s + start, k - start,
                                                   n->font_family, n->font_size, n->font_weight,
                                                   n->letter_spacing);
                    /* Tiny safety slack (0.5px) avoids false subpixel wrap on exact fit */
                    if (m.x + 0.5f > max_lw) max_lw = m.x + 0.5f;
                    start = k + 1;
                }
            }
            n->fit_w = vl_clamp_dim(vl_ceilf(max_lw), st->min_w, st->max_w);
            continue;
        }

        float content = 0.0f;
        if (st->dir == UI_DIR_GRID) {
            vl_grid_assign_cells(ctx, n);
            int ncols = vl_grid_ncols(st);
            for (int gc = 0; gc < ncols; gc++) {
                ui_grid_track tr = st->grid_cols[gc];
                if (tr.kind == UI_TRACK_PX || tr.kind == UI_TRACK_MINMAX) {
                    content += vl_maxf(0.0f, tr.value);
                } else {
                    float cw_max = 0.0f;
                    for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                        vl_node *ch = &ctx->nodes[c];
                        if (!vl_is_flow(ch) || ch->res_gcol != (uint8_t)gc || ch->res_cspan != 1) continue;
                        float cw = ch->fit_w + ch->style.margin.left + ch->style.margin.right;
                        if (cw > cw_max) cw_max = cw;
                    }
                    content += cw_max;
                }
            }
            if (ncols > 1) content += st->gap * (float)(ncols - 1);
        } else {
            int flow_cnt = 0;
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                float cw = ch->fit_w + ch->style.margin.left + ch->style.margin.right;
                if (st->dir == UI_DIR_ROW) {
                    content += cw;
                } else {
                    if (cw > content) content = cw;
                }
                flow_cnt++;
            }
            if (st->dir == UI_DIR_ROW && flow_cnt > 1) {
                content += st->gap * (float)(flow_cnt - 1);
            }
        }

        float total = content + st->padding.left + st->padding.right;
        n->fit_w = vl_clamp_dim(total, st->min_w, st->max_w);
    }
}

/* ============================================================================
 * PASS 2: TOP-DOWN WIDTH RESOLUTION & FLEX-WRAP LINE BREAKING
 * ========================================================================= */

static void vl_resolve_row_grow(ui_ctx *ctx, int32_t first, int32_t stop_excl,
                                float avail_w, float gap, bool allow_shrink) {
    float used = 0.0f;
    float total_grow = 0.0f;
    int cnt = 0;

    for (int32_t c = first; c >= 0 && c != stop_excl; c = ctx->nodes[c].next_sibling) {
        vl_node *ch = &ctx->nodes[c];
        if (!vl_is_flow(ch)) continue;
        float mx = ch->style.margin.left + ch->style.margin.right;
        used += ch->rect.w + mx;
        if (ch->style.width.kind == UI_SIZE_GROW && ch->style.width.value > 0.0f) {
            total_grow += ch->style.width.value;
        }
        cnt++;
    }
    if (cnt > 1) used += gap * (float)(cnt - 1);
    float rem = avail_w - used;

    if (rem > 0.01f && total_grow > 0.0f) {
        /* Up to 4 freeze passes to honor min_w / max_w accurately */
        bool frozen[64];
        vl_memset(frozen, 0, sizeof(frozen));
        for (int pass = 0; pass < 4 && rem > 0.05f && total_grow > 0.0f; pass++) {
            float step_rem = rem;
            float step_grow = total_grow;
            bool any_clamped = false;
            int idx = 0;
            for (int32_t c = first; c >= 0 && c != stop_excl; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                bool is_f = (idx < 64) ? frozen[idx] : false;
                if (!is_f && ch->style.width.kind == UI_SIZE_GROW && ch->style.width.value > 0.0f) {
                    float add = step_rem * (ch->style.width.value / step_grow);
                    float target = ch->rect.w + add;
                    float clamped = vl_clamp_dim(target, ch->style.min_w, ch->style.max_w);
                    float delta = clamped - ch->rect.w;
                    ch->rect.w = clamped;
                    rem -= delta;
                    if (vl_fabsf(clamped - target) > 0.05f && idx < 64) {
                        frozen[idx] = true;
                        total_grow -= ch->style.width.value;
                        any_clamped = true;
                    }
                }
                idx++;
            }
            if (!any_clamped) break;
        }
    } else if (rem < -0.01f && allow_shrink) {
        /* CSS Flexbox spec weighted flex-shrink (factor * flex-basis) with min_w freeze passes */
        float overflow = -rem;
        bool frozen[64];
        vl_memset(frozen, 0, sizeof(frozen));
        for (int pass = 0; pass < 4 && overflow > 0.05f; pass++) {
            float weighted_sum = 0.0f;
            int idx = 0;
            for (int32_t c = first; c >= 0 && c != stop_excl; c = ctx->nodes[c].next_sibling, idx++) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch) || ch->style.no_shrink) continue;
                if (idx < 64 && frozen[idx]) continue;
                float sf = ch->style.has_flex_shrink
                    ? vl_maxf(0.0f, ch->style.flex_shrink)
                    : (ch->style.width.kind == UI_SIZE_PX ? 0.0f : 1.0f);
                float room = vl_maxf(0.0f, ch->rect.w - ch->style.min_w);
                if (sf > 0.0f && room > 0.01f) {
                    weighted_sum += sf * vl_maxf(1.0f, ch->rect.w);
                }
            }
            if (weighted_sum <= 0.01f) break;

            float step_ov = overflow;
            bool any_clamped = false;
            idx = 0;
            for (int32_t c = first; c >= 0 && c != stop_excl; c = ctx->nodes[c].next_sibling, idx++) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch) || ch->style.no_shrink) continue;
                if (idx < 64 && frozen[idx]) continue;
                float sf = ch->style.has_flex_shrink
                    ? vl_maxf(0.0f, ch->style.flex_shrink)
                    : (ch->style.width.kind == UI_SIZE_PX ? 0.0f : 1.0f);
                float room = vl_maxf(0.0f, ch->rect.w - ch->style.min_w);
                if (sf <= 0.0f || room <= 0.01f) continue;
                float want = step_ov * ((sf * vl_maxf(1.0f, ch->rect.w)) / weighted_sum);
                if (want >= room - 0.01f) {
                    ch->rect.w -= room;
                    overflow -= room;
                    if (idx < 64) frozen[idx] = true;
                    any_clamped = true;
                } else {
                    ch->rect.w -= want;
                    overflow -= want;
                }
            }
            if (!any_clamped) break;
        }
    }
}

static void vl_pass_resolve_width(ui_ctx *ctx) {
    if (ctx->node_count == 0) return;
    ctx->nodes[0].rect.w = ctx->viewport_w;

    for (uint32_t i = 0; i < ctx->node_count; i++) {
        vl_node *n = &ctx->nodes[i];
        const ui_style *st = &n->style;
        float inner_w = vl_maxf(0.0f, n->rect.w - st->padding.left - st->padding.right);

        /* Resolve out-of-flow (ABSOLUTE / FIXED) children first */
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (vl_is_flow(ch)) continue;
            float ref_w = (ch->style.position == UI_POS_FIXED) ? ctx->viewport_w : n->rect.w;
            float mx = ch->style.margin.left + ch->style.margin.right;
            float w = ch->fit_w;
            if (ch->style.width.kind == UI_SIZE_PX) {
                w = ch->style.width.value;
            } else if (ch->style.width.kind == UI_SIZE_PERCENT) {
                w = ref_w * (ch->style.width.value * 0.01f) - mx;
            } else if (ch->style.width.kind == UI_SIZE_GROW) {
                w = ref_w - ch->style.left - (ch->style.has_right ? ch->style.right : 0.0f) - mx;
            } else if (ch->style.has_right) {
                w = ref_w - ch->style.left - ch->style.right - mx;
            } else {
                w = vl_minf(ch->fit_w, vl_maxf(0.0f, ref_w - mx));
            }
            ch->rect.w = vl_clamp_dim(w, ch->style.min_w, ch->style.max_w);
        }

        if (st->dir == UI_DIR_GRID) {
            vl_grid_assign_cells(ctx, n);
            float col_w[UI_MAX_GRID_COLS];
            int ncols = 1;
            vl_grid_solve_cols(ctx, n, inner_w, col_w, &ncols);
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                int gc = (int)ch->res_gcol, cs = (int)ch->res_cspan;
                float cell_w = 0.0f;
                for (int k = gc; k < gc + cs && k < ncols; k++) cell_w += col_w[k];
                if (cs > 1) cell_w += st->gap * (float)(cs - 1);
                float mx = ch->style.margin.left + ch->style.margin.right;
                float avail = vl_maxf(0.0f, cell_w - mx);
                ui_align al = ch->style.align_self != UI_ALIGN_AUTO ? ch->style.align_self : UI_ALIGN_STRETCH;
                float w = avail;
                if (ch->style.width.kind == UI_SIZE_PX) w = ch->style.width.value;
                else if (ch->style.width.kind == UI_SIZE_PERCENT) w = cell_w * (ch->style.width.value * 0.01f) - mx;
                else if (ch->style.width.kind == UI_SIZE_FIT && al != UI_ALIGN_STRETCH) w = vl_minf(ch->fit_w, avail);
                ch->rect.w = vl_clamp_dim(w, ch->style.min_w, ch->style.max_w);
            }
        } else if (st->dir == UI_DIR_COL) {
            bool scroll_x = vl_is_scroll_x(n);
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                float mx = ch->style.margin.left + ch->style.margin.right;
                float avail = vl_maxf(0.0f, inner_w - mx);
                ui_align al = vl_child_align(n, ch);
                float w = ch->fit_w;

                switch (ch->style.width.kind) {
                    case UI_SIZE_PX:
                        w = ch->style.width.value;
                        break;
                    case UI_SIZE_PERCENT:
                        w = inner_w * (ch->style.width.value * 0.01f) - mx;
                        break;
                    case UI_SIZE_GROW:
                        w = avail;
                        break;
                    case UI_SIZE_FIT:
                    default:
                        if (ch->style.aspect_ratio > 0.001f && ch->style.height.kind == UI_SIZE_PX) {
                            w = ch->fit_w;
                        } else if (al == UI_ALIGN_STRETCH) {
                            w = avail;
                        } else if (!scroll_x) {
                            w = vl_minf(ch->fit_w, avail);
                        }
                        break;
                }
                ch->rect.w = vl_clamp_dim(w, ch->style.min_w, ch->style.max_w);
            }
        } else {
            /* UI_DIR_ROW: seed base widths */
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                float mx = ch->style.margin.left + ch->style.margin.right;
                float w = 0.0f;
                switch (ch->style.width.kind) {
                    case UI_SIZE_PX:
                        w = ch->style.width.value;
                        break;
                    case UI_SIZE_PERCENT:
                        w = inner_w * (ch->style.width.value * 0.01f) - mx;
                        break;
                    case UI_SIZE_GROW:
                        w = st->wrap ? vl_maxf(ch->style.min_w, ch->fit_w) : ch->style.min_w;
                        break;
                    case UI_SIZE_FIT:
                    default:
                        w = st->wrap ? vl_minf(ch->fit_w, vl_maxf(0.0f, inner_w - mx)) : ch->fit_w;
                        break;
                }
                ch->rect.w = vl_clamp_dim(w, ch->style.min_w, ch->style.max_w);
                ch->wrap_line = 0;
            }

            if (!st->wrap) {
                vl_resolve_row_grow(ctx, n->first_child, -1, inner_w, st->gap, !vl_is_scroll_x(n));
            } else {
                /* Flex-wrap: partition into lines and distribute grow within each line */
                uint16_t line = 0;
                float line_w = 0.0f;
                int line_cnt = 0;
                int32_t line_start = -1;

                for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                    vl_node *ch = &ctx->nodes[c];
                    if (!vl_is_flow(ch)) continue;
                    if (line_start < 0) line_start = c;
                    float cw = ch->rect.w + ch->style.margin.left + ch->style.margin.right;
                    float add = (line_cnt > 0 ? st->gap : 0.0f) + cw;
                    if (line_cnt > 0 && line_w + add > inner_w + 0.5f) {
                        vl_resolve_row_grow(ctx, line_start, c, inner_w, st->gap, true);
                        line++;
                        line_start = c;
                        line_w = cw;
                        line_cnt = 1;
                    } else {
                        line_w += add;
                        line_cnt++;
                    }
                    ch->wrap_line = line;
                }
                if (line_start >= 0) {
                    vl_resolve_row_grow(ctx, line_start, -1, inner_w, st->gap, true);
                }
            }
        }
    }
}

/* ============================================================================
 * PASS 3: UTF-8 TEXT WRAPPING & ELLIPSIS TRUNCATION
 * ========================================================================= */

static void vl_wrap_text_node(ui_ctx *ctx, vl_node *n) {
    const char *s = n->text ? n->text : "";
    size_t len = n->text_len;
    float max_w = vl_maxf(1.0f, n->rect.w);
    float lh = vl_ceilf(n->font_size * (n->line_height > 0.1f ? n->line_height : 1.42f));

    if (len == 0) {
        n->lines = NULL;
        n->line_count = 0;
        n->fit_h = lh;
        return;
    }

    if (n->text_wrap == UI_WRAP_NONE) {
        vl_text_line tmp_nl[128];
        uint16_t nl_cnt = 0;
        size_t start = 0;
        for (size_t k = 0; k <= len && nl_cnt < 128; k++) {
            if (k == len || s[k] == '\n') {
                size_t seg = k - start;
                if (seg > 0 && s[start + seg - 1] == '\r') seg--;
                ui_vec2 m = (seg > 0)
                    ? vl_measure_text_ls(ctx, s + start, seg, n->font_family, n->font_size,
                                         n->font_weight, n->letter_spacing)
                    : (ui_vec2){0, 0};
                tmp_nl[nl_cnt].str = s + start;
                tmp_nl[nl_cnt].len = (uint32_t)seg;
                tmp_nl[nl_cnt].width = m.x;
                nl_cnt++;
                start = k + 1;
            }
        }
        if (nl_cnt == 0) nl_cnt = 1;
        vl_text_line *arr = (vl_text_line *)vl_arena_alloc(
            &ctx->arena, sizeof(vl_text_line) * (size_t)nl_cnt, 8);
        if (arr) {
            vl_memcpy(arr, tmp_nl, sizeof(vl_text_line) * (size_t)nl_cnt);
            n->lines = arr;
            n->line_count = nl_cnt;
        }
        n->fit_h = (float)nl_cnt * lh;
        return;
    }

    if (n->text_wrap == UI_WRAP_ELLIPSIS) {
        vl_text_line *ln = (vl_text_line *)vl_arena_alloc(&ctx->arena, sizeof(vl_text_line), 8);
        if (ln) {
            ui_vec2 full = vl_measure_text(ctx, s, len, n->font_family, n->font_size, n->font_weight);
            if (full.x <= max_w + 1.0f) {
                ln->str = s;
                ln->len = (uint32_t)len;
                ln->width = full.x;
            } else {
                const char *dots = "...";
                ui_vec2 dm = vl_measure_text(ctx, dots, 3, n->font_family, n->font_size, n->font_weight);
                float budget = vl_maxf(0.0f, max_w - dm.x);
                size_t keep = 0;
                size_t pos = 0;
                while (pos < len && s[pos] != '\n') {
                    size_t next = vl_utf8_grapheme_next(s, len, pos);
                    ui_vec2 pm = vl_measure_text(ctx, s, next, n->font_family, n->font_size, n->font_weight);
                    if (pm.x > budget) break;
                    keep = next;
                    pos = next;
                }
                char *buf = (char *)vl_arena_alloc(&ctx->arena, keep + 4u, 1);
                if (buf) {
                    if (keep > 0) vl_memcpy(buf, s, keep);
                    vl_memcpy(buf + keep, dots, 4);
                    ui_vec2 fm = vl_measure_text(ctx, buf, keep + 3u, n->font_family, n->font_size, n->font_weight);
                    ln->str = buf;
                    ln->len = (uint32_t)(keep + 3u);
                    ln->width = fm.x;
                }
            }
            n->lines = ln;
            n->line_count = 1;
        }
        n->fit_h = lh;
        return;
    }

    /* Word wrapping into temporary stack array (up to 128 lines per text node) */
    vl_text_line tmp[128];
    uint16_t count = 0;
    size_t i = 0;

    while (i < len && count < 128) {
        if (s[i] == '\n') {
            tmp[count++] = (vl_text_line){ s + i, 0, 0.0f };
            i++;
            continue;
        }
        size_t line_start = i;
        size_t last_good = i;
        float last_w = 0.0f;
        size_t cursor = i;

        while (cursor < len && s[cursor] != '\n') {
            /* Advance one word (including leading spaces on continuation) */
            size_t word_end = cursor;
            while (word_end < len && s[word_end] == ' ') word_end++;
            while (word_end < len && s[word_end] != ' ' && s[word_end] != '\n') {
                word_end = vl_utf8_grapheme_next(s, len, word_end);
            }
            ui_vec2 m = vl_measure_text_ls(ctx, s + line_start, word_end - line_start,
                                           n->font_family, n->font_size, n->font_weight,
                                           n->letter_spacing);
            if (m.x <= max_w + 1.0f) {
                last_good = word_end;
                last_w = m.x;
                cursor = word_end;
            } else {
                if (last_good == line_start) {
                    /* Single very long token: break by UTF-8 codepoint */
                    size_t cp = vl_utf8_grapheme_next(s, len, line_start);
                    last_good = cp;
                    while (cp < word_end) {
                        size_t next_cp = vl_utf8_grapheme_next(s, len, cp);
                        ui_vec2 cm = vl_measure_text_ls(ctx, s + line_start, next_cp - line_start,
                                                        n->font_family, n->font_size, n->font_weight,
                                                        n->letter_spacing);
                        if (cm.x > max_w + 0.5f) break;
                        last_good = next_cp;
                        last_w = cm.x;
                        cp = next_cp;
                    }
                    if (last_w <= 0.0f) {
                        last_w = vl_measure_text_ls(ctx, s + line_start, last_good - line_start,
                                                    n->font_family, n->font_size, n->font_weight,
                                                    n->letter_spacing).x;
                    }
                }
                break;
            }
        }

        tmp[count++] = (vl_text_line){ s + line_start, (uint32_t)(last_good - line_start), last_w };
        i = last_good;
        /* Consume spaces at wrap boundary, or a single newline */
        if (i < len && s[i] == '\n') {
            i++;
        } else {
            while (i < len && s[i] == ' ') i++;
        }
    }

    if (count > 0) {
        vl_text_line *arr = (vl_text_line *)vl_arena_alloc(&ctx->arena, sizeof(vl_text_line) * count, 8);
        if (arr) {
            vl_memcpy(arr, tmp, sizeof(vl_text_line) * count);
            n->lines = arr;
            n->line_count = count;
        }
    }
    n->fit_h = vl_maxf(lh, (float)count * lh);
}

static void vl_pass_wrap_text(ui_ctx *ctx) {
    for (uint32_t i = 0; i < ctx->node_count; i++) {
        if (ctx->nodes[i].kind == VL_NODE_TEXT) {
            vl_wrap_text_node(ctx, &ctx->nodes[i]);
        }
    }
}

/* ============================================================================
 * PASS 4: BOTTOM-UP INTRINSIC HEIGHTS
 * ========================================================================= */

static void vl_pass_fit_height(ui_ctx *ctx) {
    for (int32_t i = (int32_t)ctx->node_count - 1; i >= 0; i--) {
        vl_node *n = &ctx->nodes[i];
        const ui_style *st = &n->style;

        if (n->kind == VL_NODE_TEXT) {
            if (st->height.kind == UI_SIZE_PX) n->fit_h = st->height.value;
            n->fit_h = vl_clamp_dim(n->fit_h, st->min_h, st->max_h);
            continue;
        }

        float content = 0.0f;
        if (st->dir == UI_DIR_GRID) {
            float row_h[VL_MAX_GRID_ROWS];
            int nrows = vl_grid_solve_rows(ctx, n, row_h);
            float rgap = st->row_gap > 0.0f ? st->row_gap : st->gap;
            for (int r = 0; r < nrows; r++) content += row_h[r];
            if (nrows > 1) content += rgap * (float)(nrows - 1);
        } else if (st->dir == UI_DIR_COL) {
            int cnt = 0;
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                content += ch->fit_h + ch->style.margin.top + ch->style.margin.bottom;
                cnt++;
            }
            if (cnt > 1) content += st->gap * (float)(cnt - 1);
        } else if (!st->wrap) {
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                float ch_h = ch->fit_h + ch->style.margin.top + ch->style.margin.bottom;
                if (ch_h > content) content = ch_h;
            }
        } else {
            /* Wrapped row: sum max height of each wrap line */
            float rgap = st->row_gap > 0.0f ? st->row_gap : st->gap;
            uint16_t cur_line = 0;
            float line_max = 0.0f;
            bool any = false;
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                if (any && ch->wrap_line != cur_line) {
                    content += line_max + rgap;
                    cur_line = ch->wrap_line;
                    line_max = 0.0f;
                }
                float ch_h = ch->fit_h + ch->style.margin.top + ch->style.margin.bottom;
                if (ch_h > line_max) line_max = ch_h;
                any = true;
            }
            if (any) content += line_max;
        }

        n->content_h = content + st->padding.top + st->padding.bottom;
        if (st->height.kind == UI_SIZE_PX) {
            n->fit_h = vl_clamp_dim(st->height.value, st->min_h, st->max_h);
        } else if (st->aspect_ratio > 0.001f && st->height.kind == UI_SIZE_FIT && n->rect.w > 0.0f) {
            n->fit_h = vl_clamp_dim(n->rect.w / st->aspect_ratio, st->min_h, st->max_h);
        } else {
            n->fit_h = vl_clamp_dim(n->content_h, st->min_h, st->max_h);
        }
    }
}

/* ============================================================================
 * PASS 5: TOP-DOWN HEIGHT RESOLUTION
 * ========================================================================= */

static void vl_pass_resolve_height(ui_ctx *ctx) {
    if (ctx->node_count == 0) return;
    ctx->nodes[0].rect.h = ctx->viewport_h;

    for (uint32_t i = 0; i < ctx->node_count; i++) {
        vl_node *n = &ctx->nodes[i];
        const ui_style *st = &n->style;
        float inner_h = vl_maxf(0.0f, n->rect.h - st->padding.top - st->padding.bottom);

        /* Out-of-flow children */
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (vl_is_flow(ch)) continue;
            float ref_h = (ch->style.position == UI_POS_FIXED) ? ctx->viewport_h : n->rect.h;
            float my = ch->style.margin.top + ch->style.margin.bottom;
            float h = ch->fit_h;
            if (ch->style.height.kind == UI_SIZE_PX) {
                h = ch->style.height.value;
            } else if (ch->style.height.kind == UI_SIZE_PERCENT) {
                h = ref_h * (ch->style.height.value * 0.01f) - my;
            } else if (ch->style.height.kind == UI_SIZE_GROW) {
                h = ref_h - ch->style.top - (ch->style.has_bottom ? ch->style.bottom : 0.0f) - my;
            } else if (ch->style.has_bottom) {
                h = ref_h - ch->style.top - ch->style.bottom - my;
            }
            ch->rect.h = vl_clamp_dim(h, ch->style.min_h, ch->style.max_h);
        }

        if (st->dir == UI_DIR_GRID) {
            float row_h[VL_MAX_GRID_ROWS];
            int nrows = vl_grid_solve_rows(ctx, n, row_h);
            float rgap = st->row_gap > 0.0f ? st->row_gap : st->gap;
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                int gr = (int)ch->res_grow, rs = (int)ch->res_rspan;
                float cell_h = 0.0f;
                for (int r = gr; r < gr + rs && r < nrows; r++) cell_h += row_h[r];
                if (rs > 1) cell_h += rgap * (float)(rs - 1);
                float my = ch->style.margin.top + ch->style.margin.bottom;
                ui_align al = st->align != UI_ALIGN_AUTO ? st->align : UI_ALIGN_STRETCH;
                float h = ch->fit_h;
                if (ch->style.height.kind == UI_SIZE_PX) h = ch->style.height.value;
                else if (ch->style.height.kind == UI_SIZE_PERCENT) h = cell_h * (ch->style.height.value * 0.01f) - my;
                else if (ch->style.aspect_ratio > 0.001f && ch->style.height.kind == UI_SIZE_FIT) {
                    h = ch->rect.w / ch->style.aspect_ratio;
                } else if (ch->style.height.kind == UI_SIZE_GROW || al == UI_ALIGN_STRETCH) {
                    h = vl_maxf(0.0f, cell_h - my);
                }
                ch->rect.h = vl_clamp_dim(h, ch->style.min_h, ch->style.max_h);
            }
        } else if (st->dir == UI_DIR_COL) {
            bool scroll_y = vl_is_scroll_y(n);
            float used = 0.0f;
            float total_grow = 0.0f;
            int cnt = 0;

            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                float my = ch->style.margin.top + ch->style.margin.bottom;
                float h = ch->fit_h;
                switch (ch->style.height.kind) {
                    case UI_SIZE_PX:
                        h = ch->style.height.value;
                        break;
                    case UI_SIZE_PERCENT:
                        h = inner_h * (ch->style.height.value * 0.01f) - my;
                        break;
                    case UI_SIZE_GROW:
                        if (scroll_y) {
                            h = ch->fit_h;
                        } else {
                            h = ch->style.min_h;
                            total_grow += ch->style.height.value;
                        }
                        break;
                    case UI_SIZE_FIT:
                    default:
                        h = ch->fit_h;
                        break;
                }
                ch->rect.h = vl_clamp_dim(h, ch->style.min_h, ch->style.max_h);
                used += ch->rect.h + my;
                cnt++;
            }
            if (cnt > 1) used += st->gap * (float)(cnt - 1);
            float rem = inner_h - used;

            if (!scroll_y && rem > 0.01f && total_grow > 0.0f) {
                for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                    vl_node *ch = &ctx->nodes[c];
                    if (!vl_is_flow(ch)) continue;
                    if (ch->style.height.kind == UI_SIZE_GROW && ch->style.height.value > 0.0f) {
                        float add = rem * (ch->style.height.value / total_grow);
                        ch->rect.h = vl_clamp_dim(ch->rect.h + add, ch->style.min_h, ch->style.max_h);
                    }
                }
            } else if (!scroll_y && rem < -0.01f) {
                /* CSS flex-shrink on column overflow (explicit flex_shrink + scroll/clip containers) */
                float overflow = -rem;
                float wsum = 0.0f;
                for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                    vl_node *ch = &ctx->nodes[c];
                    if (!vl_is_flow(ch) || ch->style.no_shrink) continue;
                    float sf = 0.0f;
                    if (ch->style.has_flex_shrink) sf = vl_maxf(0.0f, ch->style.flex_shrink);
                    else if (vl_is_scroll_y(ch) || ch->style.overflow_y == UI_OVERFLOW_HIDDEN) sf = 1.0f;
                    float room = vl_maxf(0.0f, ch->rect.h - ch->style.min_h);
                    if (sf > 0.0f && room > 0.01f) wsum += sf * vl_maxf(1.0f, ch->rect.h);
                }
                if (wsum > 0.01f) {
                    for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                        vl_node *ch = &ctx->nodes[c];
                        if (!vl_is_flow(ch) || ch->style.no_shrink) continue;
                        float sf = 0.0f;
                        if (ch->style.has_flex_shrink) sf = vl_maxf(0.0f, ch->style.flex_shrink);
                        else if (vl_is_scroll_y(ch) || ch->style.overflow_y == UI_OVERFLOW_HIDDEN) sf = 1.0f;
                        if (sf <= 0.0f) continue;
                        float want = overflow * ((sf * vl_maxf(1.0f, ch->rect.h)) / wsum);
                        ch->rect.h = vl_maxf(ch->style.min_h, ch->rect.h - want);
                    }
                }
            }
        } else if (!st->wrap) {
            /* Single-line UI_DIR_ROW */
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                float my = ch->style.margin.top + ch->style.margin.bottom;
                ui_align al = vl_child_align(n, ch);
                float h = ch->fit_h;
                switch (ch->style.height.kind) {
                    case UI_SIZE_PX:
                        h = ch->style.height.value;
                        break;
                    case UI_SIZE_PERCENT:
                        h = inner_h * (ch->style.height.value * 0.01f) - my;
                        break;
                    case UI_SIZE_GROW:
                        h = vl_maxf(0.0f, inner_h - my);
                        break;
                    case UI_SIZE_FIT:
                    default:
                        if (ch->style.aspect_ratio > 0.001f) h = ch->rect.w / ch->style.aspect_ratio;
                        else if (al == UI_ALIGN_STRETCH) h = vl_maxf(0.0f, inner_h - my);
                        break;
                }
                ch->rect.h = vl_clamp_dim(h, ch->style.min_h, ch->style.max_h);
            }
        } else {
            /* Wrapped UI_DIR_ROW: resolve height per flex line */
            int32_t c = n->first_child;
            while (c >= 0) {
                while (c >= 0 && !vl_is_flow(&ctx->nodes[c])) c = ctx->nodes[c].next_sibling;
                if (c < 0) break;
                uint16_t ln = ctx->nodes[c].wrap_line;
                float line_h = 0.0f;
                int32_t end = c;
                while (end >= 0) {
                    vl_node *ch = &ctx->nodes[end];
                    if (vl_is_flow(ch)) {
                        if (ch->wrap_line != ln) break;
                        float h = (ch->style.height.kind == UI_SIZE_PX) ? ch->style.height.value : ch->fit_h;
                        h = vl_clamp_dim(h, ch->style.min_h, ch->style.max_h);
                        float total = h + ch->style.margin.top + ch->style.margin.bottom;
                        if (total > line_h) line_h = total;
                    }
                    end = ch->next_sibling;
                }
                for (int32_t k = c; k != end && k >= 0; k = ctx->nodes[k].next_sibling) {
                    vl_node *ch = &ctx->nodes[k];
                    if (!vl_is_flow(ch)) continue;
                    float my = ch->style.margin.top + ch->style.margin.bottom;
                    ui_align al = vl_child_align(n, ch);
                    float h = ch->fit_h;
                    if (ch->style.height.kind == UI_SIZE_PX) h = ch->style.height.value;
                    else if (ch->style.height.kind == UI_SIZE_GROW || al == UI_ALIGN_STRETCH) {
                        h = vl_maxf(0.0f, line_h - my);
                    }
                    ch->rect.h = vl_clamp_dim(h, ch->style.min_h, ch->style.max_h);
                }
                c = end;
            }
        }
    }
}

/* ============================================================================
 * PASS 6: FINAL POSITIONING, SCROLL PHYSICS & HIT-TEST CACHE
 * ========================================================================= */

static void vl_compute_justify(ui_justify j, float free_space, int count, float base_gap,
                               float *out_lead, float *out_gap) {
    *out_lead = 0.0f;
    *out_gap = base_gap;
    if (free_space <= 0.0f || count <= 0) return;

    switch (j) {
        case UI_JUSTIFY_CENTER:
            *out_lead = free_space * 0.5f;
            break;
        case UI_JUSTIFY_END:
            *out_lead = free_space;
            break;
        case UI_JUSTIFY_BETWEEN:
            if (count > 1) *out_gap = base_gap + free_space / (float)(count - 1);
            break;
        case UI_JUSTIFY_AROUND: {
            float s = free_space / (float)count;
            *out_lead = s * 0.5f;
            *out_gap = base_gap + s;
            break;
        }
        case UI_JUSTIFY_EVENLY: {
            float s = free_space / (float)(count + 1);
            *out_lead = s;
            *out_gap = base_gap + s;
            break;
        }
        case UI_JUSTIFY_START:
        default:
            break;
    }
}

static void vl_update_scroll_state(ui_ctx *ctx, vl_node *n, float content_w, float content_h) {
    n->content_w = content_w;
    n->content_h = content_h;
    vl_widget_state *s = n->state;
    if (!s) return;

    float max_sx = vl_is_scroll_x(n) ? vl_maxf(0.0f, content_w - n->rect.w) : 0.0f;
    float max_sy = vl_is_scroll_y(n) ? vl_maxf(0.0f, content_h - n->rect.h) : 0.0f;

    /* Interactive scrollbar thumb dragging */
    if (vl_is_scroll_y(n) && max_sy > 0.5f) {
        float track_x = n->rect.x + n->rect.w - 11.0f;
        float track_y = n->rect.y + 4.0f;
        float track_h = vl_maxf(16.0f, n->rect.h - 8.0f);
        float thumb_h = vl_clampf((n->rect.h / content_h) * track_h, 24.0f, track_h);
        float travel  = vl_maxf(1.0f, track_h - thumb_h);
        float thumb_y = track_y + (vl_clampf(s->scroll_y, 0.0f, max_sy) / max_sy) * travel;
        ui_rect bar_rect = { track_x, track_y, 11.0f, track_h };
        ui_rect thumb_rect = { track_x, thumb_y, 11.0f, thumb_h };

        bool over_bar = vl_rect_contains(n->clip_rect, ctx->mouse.x, ctx->mouse.y) &&
                        vl_rect_contains(bar_rect, ctx->mouse.x, ctx->mouse.y) &&
                        ctx->hovered_z <= n->eff_z;

        if (over_bar) {
            s->scrollbar_alpha = 1.0f;
            if (ctx->mouse_pressed[UI_MOUSE_LEFT]) {
                s->dragging_vbar = true;
                ctx->active_id = s->id;
                if (vl_rect_contains(thumb_rect, ctx->mouse.x, ctx->mouse.y)) {
                    s->drag_grab_offset = ctx->mouse.y - thumb_y;
                } else {
                    s->drag_grab_offset = thumb_h * 0.5f;
                }
            }
        }
        if (s->dragging_vbar) {
            if (ctx->mouse_down[UI_MOUSE_LEFT]) {
                float pos = vl_clampf((ctx->mouse.y - s->drag_grab_offset - track_y) / travel, 0.0f, 1.0f);
                s->scroll_target_y = pos * max_sy;
                s->scroll_y = s->scroll_target_y;
                s->scrollbar_alpha = 1.0f;
            } else {
                s->dragging_vbar = false;
                if (ctx->active_id == s->id) ctx->active_id = 0;
            }
        }
    } else {
        s->dragging_vbar = false;
    }

    s->scroll_target_x = vl_clampf(s->scroll_target_x, 0.0f, max_sx);
    s->scroll_target_y = vl_clampf(s->scroll_target_y, 0.0f, max_sy);
    s->scroll_x = vl_clampf(vl_smooth_damp(s->scroll_x, s->scroll_target_x, ctx->dt, 22.0f), 0.0f, max_sx);
    s->scroll_y = vl_clampf(vl_smooth_damp(s->scroll_y, s->scroll_target_y, ctx->dt, 22.0f), 0.0f, max_sy);

    /* Keep subtle scrollbar visibility when hovered over scroll pane */
    bool pane_hovered = vl_rect_contains(n->rect, ctx->mouse.x, ctx->mouse.y) &&
                        ctx->hovered_z <= n->eff_z;
    float target_alpha = (s->dragging_vbar || vl_fabsf(s->scroll_y - s->scroll_target_y) > 0.5f)
                         ? 1.0f : (pane_hovered ? 0.72f : 0.25f);
    s->scrollbar_alpha = vl_smooth_damp(s->scrollbar_alpha, target_alpha, ctx->dt, 8.0f);
}

static void vl_position_node(ui_ctx *ctx, int32_t idx, ui_rect parent_clip, int16_t parent_z) {
    vl_node *n = &ctx->nodes[idx];
    const ui_style *st = &n->style;

    /* Apply CSS translate transform */
    n->rect.x += st->translate_x;
    n->rect.y += st->translate_y;

    /* Determine effective stacking layer */
    if (st->z_index != 0) {
        n->eff_z = st->z_index;
        n->is_z_root = (idx != 0);
        /* FIXED overlays break out of ancestor scroll clips */
        if (st->position == UI_POS_FIXED) {
            parent_clip = (ui_rect){ 0.0f, 0.0f, ctx->viewport_w, ctx->viewport_h };
        }
    } else {
        n->eff_z = parent_z;
        n->is_z_root = (idx == 0);
    }
    n->clip_rect = parent_clip;

    /* Compute actual content dimensions for scroll containers */
    float cw = st->padding.left + st->padding.right;
    float ch_total = st->padding.top + st->padding.bottom;
    if (st->dir == UI_DIR_COL) {
        float sum_h = 0.0f, max_w = 0.0f;
        int cnt = 0;
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch)) continue;
            sum_h += ch->rect.h + ch->style.margin.top + ch->style.margin.bottom;
            float w = ch->rect.w + ch->style.margin.left + ch->style.margin.right;
            if (w > max_w) max_w = w;
            cnt++;
        }
        if (cnt > 1) sum_h += st->gap * (float)(cnt - 1);
        cw += max_w;
        ch_total += sum_h;
    } else if (!st->wrap) {
        float sum_w = 0.0f, max_h = 0.0f;
        int cnt = 0;
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch)) continue;
            sum_w += ch->rect.w + ch->style.margin.left + ch->style.margin.right;
            float h = ch->rect.h + ch->style.margin.top + ch->style.margin.bottom;
            if (h > max_h) max_h = h;
            cnt++;
        }
        if (cnt > 1) sum_w += st->gap * (float)(cnt - 1);
        cw += sum_w;
        ch_total += max_h;
    } else {
        float rgap = st->row_gap > 0.0f ? st->row_gap : st->gap;
        uint16_t cur_ln = 0;
        float lh = 0.0f, sum_h = 0.0f;
        bool any = false;
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch)) continue;
            if (any && ch->wrap_line != cur_ln) {
                sum_h += lh + rgap;
                lh = 0.0f;
                cur_ln = ch->wrap_line;
            }
            float h = ch->rect.h + ch->style.margin.top + ch->style.margin.bottom;
            if (h > lh) lh = h;
            any = true;
        }
        if (any) sum_h += lh;
        cw = n->rect.w;
        ch_total += sum_h;
    }

    float scroll_x = 0.0f, scroll_y = 0.0f;
    if (vl_is_scroll_x(n) || vl_is_scroll_y(n)) {
        vl_update_scroll_state(ctx, n, cw, ch_total);
        if (n->state) {
            scroll_x = n->state->scroll_x;
            scroll_y = n->state->scroll_y;
        }
    } else {
        n->content_w = cw;
        n->content_h = ch_total;
    }

    ui_rect inner = vl_rect_inset(n->rect, st->padding);
    ui_rect child_clip = vl_clips_children(n) ? vl_rect_intersect(parent_clip, n->rect) : parent_clip;

    /* Position out-of-flow children */
    for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
        vl_node *ch = &ctx->nodes[c];
        if (vl_is_flow(ch)) continue;
        ui_rect ref = (ch->style.position == UI_POS_FIXED)
                      ? (ui_rect){ 0.0f, 0.0f, ctx->viewport_w, ctx->viewport_h }
                      : n->rect;
        if (ch->style.has_right && ch->style.left == 0.0f && ch->style.width.kind != UI_SIZE_GROW) {
            ch->rect.x = ref.x + ref.w - ch->style.right - ch->style.margin.right - ch->rect.w;
        } else {
            ch->rect.x = ref.x + ch->style.left + ch->style.margin.left;
        }
        if (ch->style.has_bottom && ch->style.top == 0.0f && ch->style.height.kind != UI_SIZE_GROW) {
            ch->rect.y = ref.y + ref.h - ch->style.bottom - ch->style.margin.bottom - ch->rect.h;
        } else {
            ch->rect.y = ref.y + ch->style.top + ch->style.margin.top;
        }
    }

    /* Position in-flow children */
    if (st->dir == UI_DIR_GRID) {
        float col_w[UI_MAX_GRID_COLS], col_x[UI_MAX_GRID_COLS];
        float row_h[VL_MAX_GRID_ROWS], row_y[VL_MAX_GRID_ROWS];
        int ncols = 1;
        vl_grid_solve_cols(ctx, n, inner.w, col_w, &ncols);
        int nrows = vl_grid_solve_rows(ctx, n, row_h);
        float rgap = st->row_gap > 0.0f ? st->row_gap : st->gap;

        float acc_x = inner.x - scroll_x;
        for (int gc = 0; gc < ncols; gc++) {
            col_x[gc] = acc_x;
            acc_x += col_w[gc] + st->gap;
        }
        float acc_y = inner.y - scroll_y;
        for (int gr = 0; gr < nrows; gr++) {
            row_y[gr] = acc_y;
            acc_y += row_h[gr] + rgap;
        }

        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch)) continue;
            int gc = (int)ch->res_gcol, cs = (int)ch->res_cspan;
            int gr = (int)ch->res_grow, rs = (int)ch->res_rspan;
            float cell_w = 0.0f, cell_h = 0.0f;
            for (int k = gc; k < gc + cs && k < ncols; k++) cell_w += col_w[k];
            if (cs > 1) cell_w += st->gap * (float)(cs - 1);
            for (int r = gr; r < gr + rs && r < nrows; r++) cell_h += row_h[r];
            if (rs > 1) cell_h += rgap * (float)(rs - 1);

            float cx = (gc < ncols ? col_x[gc] : inner.x) + ch->style.margin.left;
            float cy = (gr < nrows ? row_y[gr] : inner.y) + ch->style.margin.top;
            float tw = ch->rect.w + ch->style.margin.left + ch->style.margin.right;
            float th = ch->rect.h + ch->style.margin.top + ch->style.margin.bottom;
            if (ch->style.align_self == UI_ALIGN_CENTER) cx += (cell_w - tw) * 0.5f;
            else if (ch->style.align_self == UI_ALIGN_END) cx += (cell_w - tw);
            if (st->align == UI_ALIGN_CENTER) cy += (cell_h - th) * 0.5f;
            else if (st->align == UI_ALIGN_END) cy += (cell_h - th);

            ch->rect.x = cx;
            ch->rect.y = cy;
        }
    } else if (st->dir == UI_DIR_COL) {
        int cnt = 0;
        float used_h = 0.0f;
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch)) continue;
            used_h += ch->rect.h + ch->style.margin.top + ch->style.margin.bottom;
            cnt++;
        }
        if (cnt > 1) used_h += st->gap * (float)(cnt - 1);
        float lead = 0.0f, eff_gap = st->gap;
        vl_compute_justify(st->justify, inner.h - used_h, cnt, st->gap, &lead, &eff_gap);

        float cy = inner.y + lead - scroll_y;
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch)) continue;
            ui_align al = vl_child_align(n, ch);
            float total_cw = ch->rect.w + ch->style.margin.left + ch->style.margin.right;
            float cx = inner.x + ch->style.margin.left - scroll_x;
            if (al == UI_ALIGN_CENTER) cx += (inner.w - total_cw) * 0.5f;
            else if (al == UI_ALIGN_END) cx += (inner.w - total_cw);

            ch->rect.x = cx;
            ch->rect.y = cy + ch->style.margin.top;
            cy += ch->rect.h + ch->style.margin.top + ch->style.margin.bottom + eff_gap;
        }
    } else if (!st->wrap) {
        int cnt = 0;
        float used_w = 0.0f;
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch)) continue;
            used_w += ch->rect.w + ch->style.margin.left + ch->style.margin.right;
            cnt++;
        }
        if (cnt > 1) used_w += st->gap * (float)(cnt - 1);
        float lead = 0.0f, eff_gap = st->gap;
        vl_compute_justify(st->justify, inner.w - used_w, cnt, st->gap, &lead, &eff_gap);

        float cx = inner.x + lead - scroll_x;
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch)) continue;
            ui_align al = vl_child_align(n, ch);
            float total_ch = ch->rect.h + ch->style.margin.top + ch->style.margin.bottom;
            float cy = inner.y + ch->style.margin.top - scroll_y;
            if (al == UI_ALIGN_CENTER) cy += (inner.h - total_ch) * 0.5f;
            else if (al == UI_ALIGN_END) cy += (inner.h - total_ch);

            ch->rect.x = cx + ch->style.margin.left;
            ch->rect.y = cy;
            cx += ch->rect.w + ch->style.margin.left + ch->style.margin.right + eff_gap;
        }
    } else {
        /* Wrapped UI_DIR_ROW */
        float rgap = st->row_gap > 0.0f ? st->row_gap : st->gap;
        float cur_y = inner.y - scroll_y;
        int32_t c = n->first_child;
        while (c >= 0) {
            while (c >= 0 && !vl_is_flow(&ctx->nodes[c])) c = ctx->nodes[c].next_sibling;
            if (c < 0) break;
            uint16_t ln = ctx->nodes[c].wrap_line;
            float used_w = 0.0f, line_h = 0.0f;
            int cnt = 0;
            int32_t end = c;
            while (end >= 0) {
                vl_node *ch = &ctx->nodes[end];
                if (vl_is_flow(ch)) {
                    if (ch->wrap_line != ln) break;
                    used_w += ch->rect.w + ch->style.margin.left + ch->style.margin.right;
                    float th = ch->rect.h + ch->style.margin.top + ch->style.margin.bottom;
                    if (th > line_h) line_h = th;
                    cnt++;
                }
                end = ch->next_sibling;
            }
            if (cnt > 1) used_w += st->gap * (float)(cnt - 1);
            float lead = 0.0f, eff_gap = st->gap;
            vl_compute_justify(st->justify, inner.w - used_w, cnt, st->gap, &lead, &eff_gap);

            float cx = inner.x + lead - scroll_x;
            for (int32_t k = c; k != end && k >= 0; k = ctx->nodes[k].next_sibling) {
                vl_node *ch = &ctx->nodes[k];
                if (!vl_is_flow(ch)) continue;
                ui_align al = vl_child_align(n, ch);
                float th = ch->rect.h + ch->style.margin.top + ch->style.margin.bottom;
                float cy = cur_y + ch->style.margin.top;
                if (al == UI_ALIGN_CENTER) cy += (line_h - th) * 0.5f;
                else if (al == UI_ALIGN_END) cy += (line_h - th);
                ch->rect.x = cx + ch->style.margin.left;
                ch->rect.y = cy;
                cx += ch->rect.w + ch->style.margin.left + ch->style.margin.right + eff_gap;
            }
            cur_y += line_h + rgap;
            c = end;
        }
    }

    /* Recurse into all children */
    for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
        vl_position_node(ctx, c, child_clip, n->eff_z);
    }
}

/* ============================================================================
 * PASS 7: Z-LAYER SORTED RENDER COMMAND EMISSION + SCROLLBARS + INSPECTOR
 * ========================================================================= */

typedef struct vl_z_layer {
    int32_t node_idx;
    int16_t z;
} vl_z_layer;

static void vl_emit_canvas_ops(ui_ctx *ctx, const vl_node *n, float alpha) {
    float dx = n->rect.x - n->canvas_origin.x;
    float dy = n->rect.y - n->canvas_origin.y;
    for (const vl_canvas_op *op = n->canvas_head; op; op = op->next) {
        ui_cmd *c = vl_cmd_push(ctx, op->cmd.type);
        if (!c) break;
        *c = op->cmd;
        c->color = ui_alpha(c->color, alpha);
        switch (c->type) {
            case UI_CMD_RECT:
            case UI_CMD_BORDER:
            case UI_CMD_SHADOW:
            case UI_CMD_INSET_SHADOW:
            case UI_CMD_BACKDROP_BLUR:
            case UI_CMD_IMAGE:
            case UI_CMD_TEXT:
            case UI_CMD_CLIP_PUSH:
                c->rect.x += dx;
                c->rect.y += dy;
                break;
            case UI_CMD_LINE:
                c->u.line.x0 += dx; c->u.line.y0 += dy;
                c->u.line.x1 += dx; c->u.line.y1 += dy;
                break;
            case UI_CMD_ARC:
                c->u.arc.cx += dx; c->u.arc.cy += dy;
                break;
            case UI_CMD_PATH:
            case UI_CMD_CLIP_PATH:
                if ((vl_fabsf(dx) > 0.01f || vl_fabsf(dy) > 0.01f) && c->u.path.op_count > 0) {
                    ui_path_op *shifted = (ui_path_op *)vl_arena_alloc(
                        &ctx->arena, sizeof(ui_path_op) * c->u.path.op_count, 4);
                    if (shifted) {
                        for (uint32_t k = 0; k < c->u.path.op_count; k++) {
                            shifted[k] = c->u.path.ops[k];
                            shifted[k].x1 += dx; shifted[k].y1 += dy;
                            shifted[k].x2 += dx; shifted[k].y2 += dy;
                            shifted[k].x  += dx; shifted[k].y  += dy;
                        }
                        c->u.path.ops = shifted;
                    }
                    c->u.path.grad_bounds.x += dx;
                    c->u.path.grad_bounds.y += dy;
                }
                break;
            case UI_CMD_TRANSFORM_PUSH:
                c->u.xform.origin_x += dx;
                c->u.xform.origin_y += dy;
                break;
            default:
                break;
        }
    }
}

static void vl_emit_scrollbar(ui_ctx *ctx, const vl_node *n, float alpha) {
    if (!vl_is_scroll_y(n) || !n->state) return;
    if (n->content_h <= n->rect.h + 1.0f) return;

    float sa = n->state->scrollbar_alpha * alpha;
    if (sa <= 0.02f) return;

    float pad = 3.0f;
    float bar_w = n->state->dragging_vbar ? 6.5f : 5.0f;
    float track_h = vl_maxf(16.0f, n->rect.h - pad * 2.0f);
    float thumb_h = vl_clampf((n->rect.h / n->content_h) * track_h, 24.0f, track_h);
    float max_sy = vl_maxf(1.0f, n->content_h - n->rect.h);
    float ratio = vl_clampf(n->state->scroll_y / max_sy, 0.0f, 1.0f);
    float thumb_y = n->rect.y + pad + ratio * (track_h - thumb_h);
    float thumb_x = n->rect.x + n->rect.w - bar_w - pad;

    ui_color col = n->state->dragging_vbar ? ctx->theme.scrollbar_hover : ctx->theme.scrollbar;
    vl_emit_rect(ctx, (ui_rect){ thumb_x, thumb_y, bar_w, thumb_h },
                 UI_RADIUS_FULL, ui_alpha(col, sa), NULL);
}

static void vl_emit_subtree(ui_ctx *ctx, int32_t idx, bool is_layer_entry,
                            float parent_alpha, uint32_t *draw_counter,
                            vl_z_layer *layers, int *layer_count) {
    vl_node *n = &ctx->nodes[idx];

    /* Defer separate stacking-context roots to their own sorted pass */
    if (!is_layer_entry && n->is_z_root) {
        if (*layer_count < VL_MAX_Z_LAYERS) {
            layers[(*layer_count)++] = (vl_z_layer){ idx, n->eff_z };
        }
        return;
    }

    const ui_style *st = &n->style;
    float local_a = st->has_opacity ? vl_clampf(st->opacity, 0.0f, 1.0f) : 1.0f;
    if (n->disabled) local_a *= 0.52f;
    float alpha = parent_alpha * local_a;

    uint32_t order = ++(*draw_counter);

    /* Accumulate exact 2D affine matrix (scale + rotate around center) for render & inverse hit-test */
    float sc = (st->scale > 0.001f) ? st->scale : 1.0f;
    bool has_local_xform = (vl_fabsf(sc - 1.0f) > 0.0005f || vl_fabsf(st->rotate_deg) > 0.01f);
    bool pushed_xform_mat = false;
    if (has_local_xform && ctx->xform_top + 1 < VL_MAX_XFORM_STACK) {
        float ox = n->rect.x + n->rect.w * 0.5f;
        float oy = n->rect.y + n->rect.h * 0.5f;
        float rad = st->rotate_deg * (VL_PI / 180.0f);
        float cs = vl_cosf(rad) * sc;
        float sn = vl_sinf(rad) * sc;
        float lm[6] = {
            cs, sn, -sn, cs,
            ox - cs * ox + sn * oy,
            oy - sn * ox - cs * oy
        };
        vl_mat2d_mul(ctx->xform_stack[ctx->xform_top + 1], ctx->xform_stack[ctx->xform_top], lm);
        ctx->xform_top++;
        pushed_xform_mat = true;
    }

    bool any_xform = (ctx->xform_top > 0);
    float cur_inv[6];
    if (any_xform) {
        vl_mat2d_invert(cur_inv, ctx->xform_stack[ctx->xform_top]);
    }

    /* Record geometry + exact inverse transform in persistent state for next frame's hit-testing */
    if (n->state) {
        n->state->rect = n->rect;
        n->state->clip = n->clip_rect;
        n->state->radius = st->radius;
        n->state->has_xform = any_xform;
        if (any_xform) {
            for (int k = 0; k < 6; k++) n->state->inv_m[k] = cur_inv[k];
        }
        n->state->content_w = n->content_w;
        n->state->content_h = n->content_h;
        n->state->z_layer = n->eff_z;
        n->state->draw_order = order;
        n->state->interactive = n->interactive && !n->disabled;
        n->state->scrollable_x = vl_is_scroll_x(n);
        n->state->scrollable_y = vl_is_scroll_y(n);
        n->state->has_rect = true;

        /* Set active mouse cursor from hovered widget */
        if (ctx->hovered_id == n->id && n->cursor != UI_CURSOR_AUTO) {
            ctx->cursor = n->disabled ? UI_CURSOR_NOT_ALLOWED : n->cursor;
        }
    }

    /* Track deepest hovered node for DevTools Inspector (respecting rotated transforms!) */
    if (ctx->inspector && n->eff_z < VL_Z_TOOLTIP && idx > 0) {
        float lx = ctx->mouse.x, ly = ctx->mouse.y;
        if (any_xform) {
            lx = cur_inv[0] * ctx->mouse.x + cur_inv[2] * ctx->mouse.y + cur_inv[4];
            ly = cur_inv[1] * ctx->mouse.x + cur_inv[3] * ctx->mouse.y + cur_inv[5];
        }
        if (vl_rect_contains(n->clip_rect, ctx->mouse.x, ctx->mouse.y) &&
            vl_rounded_rect_contains(n->rect, st->radius, lx, ly)) {
            ctx->inspected_node = idx;
        }
    }

    /* Cull nodes completely outside their clip rect (generous bound when transformed) */
    float cull_pad = any_xform ? vl_maxf(n->rect.w, n->rect.h) * vl_maxf(1.2f, sc) + 48.0f : 48.0f;
    ui_rect vis = vl_rect_intersect(vl_rect_expand(n->rect, cull_pad), n->clip_rect);
    bool visible = (alpha > 0.002f) && (vis.w > 0.0f && vis.h > 0.0f);

    /* Optional CSS 2D transform command around box center */
    bool pushed_xform = false;
    if (visible && has_local_xform) {
        vl_emit_transform_push(ctx,
            n->rect.x + n->rect.w * 0.5f,
            n->rect.y + n->rect.h * 0.5f,
            sc, st->rotate_deg * (VL_PI / 180.0f));
        pushed_xform = true;
    }

    /* Optional CSS mix-blend-mode push */
    bool pushed_blend = false;
    if (visible && st->blend_mode != UI_BLEND_NORMAL) {
        vl_emit_blend_mode(ctx, st->blend_mode);
        pushed_blend = true;
    }

    if (visible) {
        /* 1. Outer box shadow */
        vl_emit_shadow(ctx, n->rect, st->radius, st->shadow, alpha);

        /* 1b. Frosted-glass backdrop blur (sampled before painting this node's own bg) */
        if (st->backdrop_blur > 0.1f) {
            vl_emit_backdrop_blur(ctx, n->rect, st->radius,
                                  st->backdrop_blur, st->backdrop_saturate,
                                  st->backdrop_refraction, st->backdrop_tint, alpha);
        }

        /* 2. Background solid or gradient fill */
        if (st->gradient.type != UI_GRAD_NONE && st->gradient.stop_count >= 2) {
            ui_gradient g = st->gradient;
            for (int k = 0; k < g.stop_count; k++) {
                g.stops[k].color = ui_alpha(g.stops[k].color, alpha);
            }
            vl_emit_rect(ctx, n->rect, st->radius, ui_alpha(st->bg, alpha), &g);
        } else if (st->bg.a > 0) {
            vl_emit_rect(ctx, n->rect, st->radius, ui_alpha(st->bg, alpha), NULL);
        }

        /* 2b. CSS inset box-shadow (carved directly inside box surface) */
        if (st->inset_shadow.color.a > 0) {
            vl_emit_inset_shadow(ctx, n->rect, st->radius, st->inset_shadow, alpha);
        }

        /* 3. Text lines */
        if (n->kind == VL_NODE_TEXT && n->lines && n->line_count > 0) {
            float lh = vl_ceilf(n->font_size * (n->line_height > 0.1f ? n->line_height : 1.42f));
            float baseline_pad = (lh - n->font_size) * 0.5f;
            ui_color tc = ui_alpha(n->text_color, alpha);
            for (uint16_t l = 0; l < n->line_count; l++) {
                const vl_text_line *ln = &n->lines[l];
                if (ln->len == 0) continue;
                float tx = n->rect.x;
                if (n->text_align == UI_TEXT_CENTER) tx += (n->rect.w - ln->width) * 0.5f;
                else if (n->text_align == UI_TEXT_RIGHT) tx += (n->rect.w - ln->width);
                float ty = n->rect.y + (float)l * lh + baseline_pad;
                vl_emit_text_ls(ctx, tx, ty, ln->str, ln->len,
                                n->font_family, n->font_size, n->font_weight,
                                n->letter_spacing, n->italic, tc);
            }
        }
    }

    /* 4. Optional scissor clip push */
    bool pushed_clip = false;
    if (visible && vl_clips_children(n) && n->rect.w > 0.0f && n->rect.h > 0.0f) {
        vl_emit_clip_push(ctx, n->rect, st->radius);
        pushed_clip = true;
    }

    /* 5. Deferred node custom painter (icons, checkmarks, charts, text caret/selection) */
    if (visible && n->paint_fn) {
        n->paint_fn(ctx, n, n->paint_data);
    }

    /* 6. Recorded user canvas commands */
    if (visible && n->canvas_head) {
        vl_emit_canvas_ops(ctx, n, alpha);
    }

    /* 7. Children */
    for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
        vl_emit_subtree(ctx, c, false, alpha, draw_counter, layers, layer_count);
    }

    if (pushed_clip) {
        vl_emit_clip_pop(ctx);
    }

    /* 8. Overlay scrollbar + crisp solid/dashed border drawn over children */
    if (visible) {
        vl_emit_scrollbar(ctx, n, alpha);
        if (st->border.color.a > 0) {
            ui_border b = st->border;
            b.color = ui_alpha(b.color, alpha);
            vl_emit_border_dashed(ctx, n->rect, st->radius, b, st->border_dash);
        }
    }

    if (pushed_blend) {
        vl_emit_blend_mode(ctx, UI_BLEND_NORMAL);
    }
    if (pushed_xform) {
        vl_emit_transform_pop(ctx);
    }
    if (pushed_xform_mat) {
        ctx->xform_top--;
    }
}

/* Built-in CSS Flexbox DevTools Box-Model Inspector Overlay */
static void vl_emit_inspector_overlay(ui_ctx *ctx) {
    if (!ctx->inspector || ctx->inspected_node <= 0) return;
    const vl_node *n = &ctx->nodes[ctx->inspected_node];
    ui_rect r = n->rect;
    ui_edges p = n->style.padding;
    ui_edges m = n->style.margin;

    /* Margin bands (warm orange, like Chrome DevTools) */
    ui_color col_margin  = UI_RGBA(246, 178, 107, 92);
    /* Padding bands (fresh green) */
    ui_color col_padding = UI_RGBA(147, 196, 125, 105);
    /* Content box (sky blue) */
    ui_color col_content = UI_RGBA(111, 168, 220, 88);
    /* Crisp border outline */
    ui_color col_outline = ui_hex(0x3B82F6);

    if (m.top > 0)    vl_emit_rect(ctx, (ui_rect){ r.x - m.left, r.y - m.top, r.w + m.left + m.right, m.top }, UI_RADIUS(0), col_margin, NULL);
    if (m.bottom > 0) vl_emit_rect(ctx, (ui_rect){ r.x - m.left, r.y + r.h, r.w + m.left + m.right, m.bottom }, UI_RADIUS(0), col_margin, NULL);
    if (m.left > 0)   vl_emit_rect(ctx, (ui_rect){ r.x - m.left, r.y, m.left, r.h }, UI_RADIUS(0), col_margin, NULL);
    if (m.right > 0)  vl_emit_rect(ctx, (ui_rect){ r.x + r.w, r.y, m.right, r.h }, UI_RADIUS(0), col_margin, NULL);

    if (p.top > 0)    vl_emit_rect(ctx, (ui_rect){ r.x, r.y, r.w, p.top }, UI_RADIUS(0), col_padding, NULL);
    if (p.bottom > 0) vl_emit_rect(ctx, (ui_rect){ r.x, r.y + r.h - p.bottom, r.w, p.bottom }, UI_RADIUS(0), col_padding, NULL);
    if (p.left > 0)   vl_emit_rect(ctx, (ui_rect){ r.x, r.y + p.top, p.left, vl_maxf(0, r.h - p.top - p.bottom) }, UI_RADIUS(0), col_padding, NULL);
    if (p.right > 0)  vl_emit_rect(ctx, (ui_rect){ r.x + r.w - p.right, r.y + p.top, p.right, vl_maxf(0, r.h - p.top - p.bottom) }, UI_RADIUS(0), col_padding, NULL);

    ui_rect content = vl_rect_inset(r, p);
    vl_emit_rect(ctx, content, UI_RADIUS(0), col_content, NULL);
    vl_emit_border(ctx, r, UI_RADIUS(2), UI_BORDER(1.5f, col_outline));

    /* Floating inspector label pill */
    const char *tag = (n->kind == VL_NODE_TEXT) ? "text" :
                      (n->style.dir == UI_DIR_ROW ? "flex-row" : "flex-col");
    const char *name = n->debug_id ? n->debug_id : tag;
    const char *label = vl_arena_fmt(
        &ctx->arena, "%s  %.0fx%.0f  @ (%.0f,%.0f)  pad:%.0f gap:%.0f %s",
        name, r.w, r.h, r.x, r.y, p.top, n->style.gap, tag
    );
    size_t llen = vl_strlen(label);
    ui_vec2 tm = vl_measure_text(ctx, label, llen, UI_FONT_MONO, 11.0f, UI_WEIGHT_MEDIUM);
    float pw = tm.x + 16.0f;
    float ph = 24.0f;
    float px = vl_clampf(r.x, 8.0f, vl_maxf(8.0f, ctx->viewport_w - pw - 8.0f));
    float py = (r.y - ph - 6.0f >= 6.0f) ? (r.y - ph - 6.0f)
               : vl_minf(ctx->viewport_h - ph - 6.0f, r.y + r.h + 6.0f);

    ui_rect pill = { px, py, pw, ph };
    vl_emit_shadow(ctx, pill, UI_RADIUS(6), ctx->theme.shadow_md, 1.0f);
    vl_emit_rect(ctx, pill, UI_RADIUS(6), ui_hex(0x0F172A), NULL);
    vl_emit_border(ctx, pill, UI_RADIUS(6), UI_BORDER(1.0f, ui_hex(0x3B82F6)));
    vl_emit_text(ctx, px + 8.0f, py + 6.0f, label, (uint32_t)llen,
                 UI_FONT_MONO, 11.0f, UI_WEIGHT_MEDIUM, false, ui_hex(0xF8FAFC));
}

void vl_layout_and_render(ui_ctx *ctx) {
    if (!ctx || ctx->node_count == 0) return;

    /* Run 6-pass CSS Flexbox layout */
    vl_pass_fit_width(ctx);
    vl_pass_resolve_width(ctx);
    vl_pass_wrap_text(ctx);
    vl_pass_fit_height(ctx);
    vl_pass_resolve_height(ctx);

    ui_rect vp = { 0.0f, 0.0f, ctx->viewport_w, ctx->viewport_h };
    ctx->nodes[0].rect.x = 0.0f;
    ctx->nodes[0].rect.y = 0.0f;
    vl_position_node(ctx, 0, vp, VL_Z_BASE);

    /* Emit root stacking layer (z=0), discovering elevated z-index layers */
    vl_z_layer layers[VL_MAX_Z_LAYERS];
    int layer_count = 0;
    uint32_t draw_counter = 0;

    ctx->xform_top = 0;
    vl_mat2d_identity(ctx->xform_stack[0]);
    vl_emit_subtree(ctx, 0, true, 1.0f, &draw_counter, layers, &layer_count);

    /* Emit elevated stacking contexts in stable ascending z_index order */
    int processed = 0;
    while (processed < layer_count) {
        /* Insertion-sort any newly discovered layers */
        for (int i = processed + 1; i < layer_count; i++) {
            vl_z_layer key = layers[i];
            int j = i - 1;
            while (j >= processed && layers[j].z > key.z) {
                layers[j + 1] = layers[j];
                j--;
            }
            layers[j + 1] = key;
        }
        int32_t lnode = layers[processed++].node_idx;
        ctx->xform_top = 0;
        vl_mat2d_identity(ctx->xform_stack[0]);
        vl_emit_subtree(ctx, lnode, true, 1.0f, &draw_counter, layers, &layer_count);
    }

    /* Emit DevTools box-model inspector on the very top if toggled on */
    vl_emit_inspector_overlay(ctx);
}
