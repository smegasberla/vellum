/*
 * vl_textedit.c — Full UTF-8 single-line & multi-line text input widgets
 *
 * Features: click-to-caret, mouse drag selection, double-click word select,
 * Left/Right, Ctrl+Left/Right word jump, Up/Down (textarea), Home/End,
 * Shift-selection, Backspace/Delete, Ctrl+Backspace, Ctrl+A/C/X/V clipboard,
 * Ctrl+Z/Y undo/redo, password masking + reveal toggle, clear button,
 * smooth animated focus ring, horizontal & vertical auto-scrolling.
 */

#include "vl_internal.h"

static void te_sel_range(const vl_textedit_state *te, size_t *lo, size_t *hi) {
    if (te->cursor < te->sel_anchor) { *lo = te->cursor; *hi = te->sel_anchor; }
    else { *lo = te->sel_anchor; *hi = te->cursor; }
}

static bool te_has_sel(const vl_textedit_state *te) {
    return te->cursor != te->sel_anchor;
}

static void te_push_undo(vl_textedit_state *te, const char *buf) {
    int slot = te->undo_head;
    vl_strncpy(te->undo[slot].text, buf, VL_UNDO_BUF_CAP);
    te->undo[slot].cursor = te->cursor;
    te->undo[slot].sel_start = te->sel_anchor;
    te->undo[slot].valid = true;
    te->undo_head = (te->undo_head + 1) % VL_MAX_UNDO;
    if (te->undo_count < VL_MAX_UNDO) te->undo_count++;
    te->redo_count = 0;
}

static bool te_delete_sel(vl_textedit_state *te, char *buf, size_t *len) {
    size_t lo, hi;
    te_sel_range(te, &lo, &hi);
    if (lo >= hi || lo > *len) return false;
    if (hi > *len) hi = *len;
    vl_memmove(buf + lo, buf + hi, *len - hi + 1u);
    *len -= (hi - lo);
    te->cursor = te->sel_anchor = lo;
    return true;
}

static bool te_insert(vl_textedit_state *te, char *buf, size_t cap, size_t *len,
                      const char *ins, size_t ins_len, bool multiline) {
    if (cap <= 1 || !ins) return false;
    bool changed = te_delete_sel(te, buf, len);
    for (size_t i = 0; i < ins_len;) {
        unsigned char c = (unsigned char)ins[i];
        size_t next = vl_utf8_next(ins, ins_len, i);
        if (next <= i || next > ins_len) next = i + 1u;
        size_t n = next - i;
        if (n == 1u) {
            if (c == '\r' || (c == '\n' && !multiline)) { i = next; continue; }
            if (c < 0x20u && c != '\n' && c != '\t') { i = next; continue; }
            if (c == '\t') {
                char space = ' ';
                if (*len + 1u >= cap) break;
                vl_memmove(buf + te->cursor + 1u, buf + te->cursor, *len - te->cursor + 1u);
                buf[te->cursor++] = space;
                (*len)++;
                changed = true;
                i = next;
                continue;
            }
        }
        if (n >= cap - *len) break;
        vl_memmove(buf + te->cursor + n, buf + te->cursor, *len - te->cursor + 1u);
        vl_memcpy(buf + te->cursor, ins + i, n);
        te->cursor += n;
        *len += n;
        changed = true;
        i = next;
    }
    te->sel_anchor = te->cursor;
    return changed;
}

static void te_restore_before_composition(vl_textedit_state *te) {
    te->cursor = te->composition_cursor_before;
    te->sel_anchor = te->composition_anchor_before;
    te->composing = false;
}

static bool te_handle_ime(ui_ctx *ctx, vl_textedit_state *te, char *buf, size_t cap,
                          size_t *len, bool multiline) {
    bool changed = false;
    if (ctx->ime_preedit_event && ctx->ime_preedit_len > 0 && !te->composing) {
        te->composition_cursor_before = te->cursor;
        te->composition_anchor_before = te->sel_anchor;
        te->composition_start = te->cursor < te->sel_anchor ? te->cursor : te->sel_anchor;
        te->composition_end = te->cursor < te->sel_anchor ? te->sel_anchor : te->cursor;
        te->composing = true;
    }

    if ((ctx->ime_cancel_event ||
         (ctx->ime_preedit_event && ctx->ime_preedit_len == 0 && !ctx->ime_commit_event)) &&
        te->composing) {
        te_restore_before_composition(te);
    }

    if (ctx->ime_commit_event) {
        if (te->composing && ctx->ime_commit_len > 0) {
            te->cursor = te->composition_start;
            te->sel_anchor = te->composition_end;
            te_push_undo(te, buf);
            changed = te_insert(te, buf, cap, len, ctx->ime_commit,
                                ctx->ime_commit_len, multiline);
            te->composing = false;
        } else if (te->composing) {
            te_restore_before_composition(te);
        } else if (ctx->ime_commit_len > 0) {
            te_push_undo(te, buf);
            changed = te_insert(te, buf, cap, len, ctx->ime_commit,
                                ctx->ime_commit_len, multiline);
        }
        ctx->ime_active = false;
        ctx->ime_preedit_len = 0;
        ctx->ime_preedit[0] = '\0';
        te->blink_t = 0.0f;
    }
    return changed;
}

static size_t te_word_left(const char *s, size_t pos) {
    while (pos > 0 && !vl_is_word_char(s[pos - 1])) pos = vl_utf8_grapheme_prev(s, pos);
    while (pos > 0 && vl_is_word_char(s[pos - 1]))  pos = vl_utf8_grapheme_prev(s, pos);
    return pos;
}

static size_t te_word_right(const char *s, size_t len, size_t pos) {
    while (pos < len && !vl_is_word_char(s[pos])) pos = vl_utf8_grapheme_next(s, len, pos);
    while (pos < len && vl_is_word_char(s[pos]))  pos = vl_utf8_grapheme_next(s, len, pos);
    return pos;
}

static const char *te_mask_str(ui_ctx *ctx, const char *buf, size_t len, bool mask, size_t *out_len) {
    if (!mask) { *out_len = len; return buf; }
    /* Use clean bullet '•' (UTF-8 E2 80 A2) per codepoint */
    size_t cps = 0;
    for (size_t i = 0; i < len; i = vl_utf8_grapheme_next(buf, len, i)) cps++;
    char *m = (char *)vl_arena_alloc(&ctx->arena, cps * 3u + 1u, 1);
    if (!m) { *out_len = 0; return ""; }
    for (size_t k = 0; k < cps; k++) {
        m[k * 3u + 0u] = (char)0xE2;
        m[k * 3u + 1u] = (char)0x80;
        m[k * 3u + 2u] = (char)0xA2;
    }
    m[cps * 3u] = '\0';
    *out_len = cps * 3u;
    return m;
}

/* Measure byte offset [0..byte_pos] handling password masking */
static float te_measure_prefix(ui_ctx *ctx, const char *buf, size_t byte_pos,
                               bool mask, ui_font_family fam, float fsize) {
    if (byte_pos == 0) return 0.0f;
    if (!mask) {
        return vl_measure_text(ctx, buf, byte_pos, fam, fsize, UI_WEIGHT_REGULAR).x;
    }
    size_t mlen = 0;
    const char *ms = te_mask_str(ctx, buf, byte_pos, true, &mlen);
    return vl_measure_text(ctx, ms, mlen, fam, fsize, UI_WEIGHT_REGULAR).x;
}

static size_t te_hit_index_line(ui_ctx *ctx, const char *line, size_t line_len,
                                float rel_x, bool mask, ui_font_family fam, float fsize) {
    if (rel_x <= 0.0f || line_len == 0) return 0;
    size_t pos = 0;
    float prev_x = 0.0f;
    while (pos < line_len) {
        size_t next = vl_utf8_grapheme_next(line, line_len, pos);
        float cur_x = te_measure_prefix(ctx, line, next, mask, fam, fsize);
        float mid = (prev_x + cur_x) * 0.5f;
        if (rel_x < mid) return pos;
        prev_x = cur_x;
        pos = next;
    }
    return line_len;
}

static bool te_handle_keys(ui_ctx *ctx, ui_id id, vl_textedit_state *te, char *buf, size_t cap,
                           bool multiline, bool mask) {
    bool changed = false;
    size_t len = vl_strlen(buf);
    te->cursor = vl_clampf((float)te->cursor, 0.0f, (float)len) >= 0 ? (te->cursor > len ? len : te->cursor) : 0;
    if (te->sel_anchor > len) te->sel_anchor = len;

    changed = te_handle_ime(ctx, te, buf, cap, &len, multiline);

    const char *accessibility_text = vl_accessibility_take_text(ctx, id);
    if (accessibility_text) {
        te->composing = false;
        ctx->ime_active = false;
        ctx->ime_preedit_len = 0;
        ctx->ime_preedit[0] = '\0';
        te_push_undo(te, buf);
        te->cursor = len;
        te->sel_anchor = 0;
        if (te_insert(te, buf, cap, &len, accessibility_text,
                      vl_strlen(accessibility_text), multiline)) changed = true;
    }

    bool ctrl  = (ctx->mods & (UI_MOD_CTRL | UI_MOD_SUPER)) != 0;
    bool shift = (ctx->mods & UI_MOD_SHIFT) != 0;

    /* The IME owns navigation/editing keys while a marked preedit is active. */
    if (te->composing && !ctx->ime_commit_event && ctx->text_input_len == 0) {
        if (ctx->key_pressed[UI_KEY_ESCAPE]) {
            te_restore_before_composition(te);
            ctx->ime_active = false;
            ctx->ime_preedit_len = 0;
            ctx->ime_preedit[0] = '\0';
        }
        return changed;
    }

    /* Ctrl+A: Select all */
    if (ctrl && ctx->key_pressed[UI_KEY_A]) {
        te->sel_anchor = 0;
        te->cursor = len;
        te->blink_t = 0.0f;
        return false;
    }
    /* Ctrl+C / Ctrl+X: Copy / Cut */
    if (ctrl && (ctx->key_pressed[UI_KEY_C] || ctx->key_pressed[UI_KEY_X])) {
        if (te_has_sel(te) && !mask) {
            size_t lo, hi;
            te_sel_range(te, &lo, &hi);
            char *clip = vl_arena_strdup(&ctx->arena, buf + lo, hi - lo);
            ui_set_clipboard(clip);
            if (ctx->key_pressed[UI_KEY_X]) {
                te_push_undo(te, buf);
                changed = te_delete_sel(te, buf, &len);
            }
        }
        te->blink_t = 0.0f;
        return changed;
    }
    /* Ctrl+V: Paste */
    if (ctrl && ctx->key_pressed[UI_KEY_V]) {
        const char *clip = ui_get_clipboard();
        if (clip && clip[0]) {
            te_push_undo(te, buf);
            changed = te_insert(te, buf, cap, &len, clip, vl_strlen(clip), multiline);
        }
        te->blink_t = 0.0f;
        return changed;
    }
    /* Ctrl+Z: Undo */
    if (ctrl && ctx->key_pressed[UI_KEY_Z] && !shift) {
        if (te->undo_count > 0) {
            int prev = (te->undo_head - 1 + VL_MAX_UNDO) % VL_MAX_UNDO;
            if (te->undo[prev].valid) {
                /* Save current state for Ctrl+Y redo in current head */
                vl_strncpy(te->undo[te->undo_head].text, buf, VL_UNDO_BUF_CAP);
                te->undo[te->undo_head].cursor = te->cursor;
                te->undo[te->undo_head].sel_start = te->sel_anchor;
                te->undo[te->undo_head].valid = true;

                te->undo_head = prev;
                te->undo_count--;
                te->redo_count++;
                vl_strncpy(buf, te->undo[prev].text, cap);
                size_t nl = vl_strlen(buf);
                te->cursor = te->undo[prev].cursor <= nl ? te->undo[prev].cursor : nl;
                te->sel_anchor = te->cursor;
                changed = true;
            }
        }
        te->blink_t = 0.0f;
        return changed;
    }
    /* Ctrl+Y or Ctrl+Shift+Z: Redo */
    if ((ctrl && ctx->key_pressed[UI_KEY_Y]) || (ctrl && shift && ctx->key_pressed[UI_KEY_Z])) {
        if (te->redo_count > 0) {
            int next = (te->undo_head + 1) % VL_MAX_UNDO;
            if (te->undo[next].valid) {
                te->undo_head = next;
                te->undo_count++;
                te->redo_count--;
                vl_strncpy(buf, te->undo[next].text, cap);
                size_t nl = vl_strlen(buf);
                te->cursor = te->undo[next].cursor <= nl ? te->undo[next].cursor : nl;
                te->sel_anchor = te->cursor;
                changed = true;
            }
        }
        te->blink_t = 0.0f;
        return changed;
    }

    /* Navigation keys */
    if (ctx->key_pressed[UI_KEY_LEFT]) {
        if (!shift && te_has_sel(te)) {
            size_t lo, hi; te_sel_range(te, &lo, &hi);
            te->cursor = te->sel_anchor = lo;
        } else {
            te->cursor = ctrl ? te_word_left(buf, te->cursor) : vl_utf8_grapheme_prev(buf, te->cursor);
            if (!shift) te->sel_anchor = te->cursor;
        }
        te->blink_t = 0.0f;
    }
    if (ctx->key_pressed[UI_KEY_RIGHT]) {
        if (!shift && te_has_sel(te)) {
            size_t lo, hi; te_sel_range(te, &lo, &hi);
            te->cursor = te->sel_anchor = hi;
        } else {
            te->cursor = ctrl ? te_word_right(buf, len, te->cursor) : vl_utf8_grapheme_next(buf, len, te->cursor);
            if (!shift) te->sel_anchor = te->cursor;
        }
        te->blink_t = 0.0f;
    }
    if (ctx->key_pressed[UI_KEY_HOME]) {
        if (multiline && !ctrl) {
            while (te->cursor > 0 && buf[te->cursor - 1] != '\n') te->cursor--;
        } else {
            te->cursor = 0;
        }
        if (!shift) te->sel_anchor = te->cursor;
        te->blink_t = 0.0f;
    }
    if (ctx->key_pressed[UI_KEY_END]) {
        if (multiline && !ctrl) {
            while (te->cursor < len && buf[te->cursor] != '\n') te->cursor++;
        } else {
            te->cursor = len;
        }
        if (!shift) te->sel_anchor = te->cursor;
        te->blink_t = 0.0f;
    }

    /* Multiline Up / Down line navigation */
    if (multiline && (ctx->key_pressed[UI_KEY_UP] || ctx->key_pressed[UI_KEY_DOWN])) {
        size_t line_start = te->cursor;
        while (line_start > 0 && buf[line_start - 1] != '\n') line_start--;
        size_t col = te->cursor - line_start;
        if (ctx->key_pressed[UI_KEY_UP]) {
            if (line_start > 0) {
                size_t prev_end = line_start - 1;
                size_t prev_start = prev_end;
                while (prev_start > 0 && buf[prev_start - 1] != '\n') prev_start--;
                size_t prev_len = prev_end - prev_start;
                size_t target = prev_start + (col < prev_len ? col : prev_len);
                te->cursor = vl_utf8_grapheme_floor(buf, len, target);
                if (te->cursor < prev_start) te->cursor = prev_start;
            } else {
                te->cursor = 0;
            }
        } else {
            size_t line_end = te->cursor;
            while (line_end < len && buf[line_end] != '\n') line_end++;
            if (line_end < len) {
                size_t next_start = line_end + 1;
                size_t next_end = next_start;
                while (next_end < len && buf[next_end] != '\n') next_end++;
                size_t next_len = next_end - next_start;
                size_t target = next_start + (col < next_len ? col : next_len);
                te->cursor = vl_utf8_grapheme_floor(buf, len, target);
                if (te->cursor < next_start) te->cursor = next_start;
            } else {
                te->cursor = len;
            }
        }
        if (!shift) te->sel_anchor = te->cursor;
        te->blink_t = 0.0f;
    }

    /* Backspace & Delete */
    if (ctx->key_pressed[UI_KEY_BACKSPACE]) {
        te_push_undo(te, buf);
        if (te_has_sel(te)) {
            changed = te_delete_sel(te, buf, &len);
        } else if (te->cursor > 0) {
            size_t target = ctrl ? te_word_left(buf, te->cursor) : vl_utf8_grapheme_prev(buf, te->cursor);
            te->sel_anchor = target;
            changed = te_delete_sel(te, buf, &len);
        }
        te->blink_t = 0.0f;
    }
    if (ctx->key_pressed[UI_KEY_DELETE]) {
        te_push_undo(te, buf);
        if (te_has_sel(te)) {
            changed = te_delete_sel(te, buf, &len);
        } else if (te->cursor < len) {
            size_t target = ctrl ? te_word_right(buf, len, te->cursor) : vl_utf8_grapheme_next(buf, len, te->cursor);
            te->sel_anchor = target;
            changed = te_delete_sel(te, buf, &len);
        }
        te->blink_t = 0.0f;
    }

    /* Enter (newline in textarea; unfocus/submit in single-line) */
    if (ctx->key_pressed[UI_KEY_ENTER]) {
        if (multiline) {
            te_push_undo(te, buf);
            if (te_insert(te, buf, cap, &len, "\n", 1, true)) changed = true;
            te->blink_t = 0.0f;
        }
    }

    /* Escape blurs input */
    if (ctx->key_pressed[UI_KEY_ESCAPE]) {
        ctx->focused_id = 0;
        te->active_id = 0;
    }

    /* Committed text replaces an active IME range; ordinary text inserts at the caret. */
    if (!ctrl && ctx->text_input_len > 0) {
        if (te->composing) {
            te->cursor = te->composition_start;
            te->sel_anchor = te->composition_end;
        }
        te_push_undo(te, buf);
        if (te_insert(te, buf, cap, &len, ctx->text_input, ctx->text_input_len, multiline)) {
            changed = true;
        }
        if (te->composing) {
            te->composing = false;
            ctx->ime_active = false;
            ctx->ime_preedit_len = 0;
            ctx->ime_preedit[0] = '\0';
        }
        te->blink_t = 0.0f;
    }

    return changed;
}

/* ============================================================================
 * DEFERRED PAINTER FOR SINGLE-LINE INPUT
 * ========================================================================= */

typedef struct vl_input_paint {
    const char    *buf;
    size_t         len;
    const char    *placeholder;
    const char    *preedit;
    size_t         preedit_len;
    size_t         preedit_cursor;
    size_t         preedit_selection;
    size_t         composition_start, composition_end;
    ui_font_family fam;
    float          fsize;
    bool           focused;
    bool           mask;
    bool           composing;
    size_t         cursor;
    size_t         sel_lo, sel_hi;
    float          scroll_x;
    bool           caret_vis;
} vl_input_paint;

static void vl_paint_single_input(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_input_paint *p = (const vl_input_paint *)data;
    const ui_theme *t = &ctx->theme;
    ui_rect r = node->rect;
    float ty = r.y + (r.h - p->fsize) * 0.5f;
    float base_x = r.x - p->scroll_x;
    bool composing = p->focused && p->composing && p->preedit_len > 0 &&
                     p->composition_start <= p->composition_end && p->composition_end <= p->len;

    /* Selection highlight */
    if (!composing && p->focused && p->sel_hi > p->sel_lo) {
        float x0 = base_x + te_measure_prefix(ctx, p->buf, p->sel_lo, p->mask, p->fam, p->fsize);
        float x1 = base_x + te_measure_prefix(ctx, p->buf, p->sel_hi, p->mask, p->fam, p->fsize);
        vl_emit_rect(ctx, (ui_rect){ x0, ty - 2.0f, vl_maxf(2.0f, x1 - x0), p->fsize + 4.0f },
                     UI_RADIUS(2.5f), t->selection, NULL);
    }

    if (composing) {
        size_t prefix_len = p->composition_start;
        size_t suffix_start = p->composition_end;
        size_t suffix_len = p->len - suffix_start;
        size_t out_len = 0;
        float prefix_w = te_measure_prefix(ctx, p->buf, prefix_len, p->mask, p->fam, p->fsize);
        float preedit_w = te_measure_prefix(ctx, p->preedit, p->preedit_len,
                                            p->mask, p->fam, p->fsize);
        if (prefix_len > 0) {
            const char *piece = te_mask_str(ctx, p->buf, prefix_len, p->mask, &out_len);
            vl_emit_text(ctx, base_x, ty, piece, (uint32_t)out_len,
                         p->fam, p->fsize, UI_WEIGHT_REGULAR, false, t->text_primary);
        }
        size_t preedit_cursor = p->preedit_cursor <= p->preedit_len
                              ? p->preedit_cursor : p->preedit_len;
        size_t preedit_selection = p->preedit_selection <= p->preedit_len - preedit_cursor
                                 ? p->preedit_selection : p->preedit_len - preedit_cursor;
        if (preedit_selection > 0) {
            float sel_x0 = base_x + prefix_w + te_measure_prefix(ctx, p->preedit,
                preedit_cursor, p->mask, p->fam, p->fsize);
            float sel_x1 = base_x + prefix_w + te_measure_prefix(ctx, p->preedit,
                preedit_cursor + preedit_selection, p->mask, p->fam, p->fsize);
            vl_emit_rect(ctx, (ui_rect){ sel_x0, ty - 2.0f,
                                         vl_maxf(2.0f, sel_x1 - sel_x0), p->fsize + 4.0f },
                         UI_RADIUS(2.0f), t->selection, NULL);
        }
        const char *preedit = te_mask_str(ctx, p->preedit, p->preedit_len, p->mask, &out_len);
        vl_emit_text(ctx, base_x + prefix_w, ty, preedit, (uint32_t)out_len,
                     p->fam, p->fsize, UI_WEIGHT_REGULAR, false, t->text_primary);
        if (suffix_len > 0) {
            const char *piece = te_mask_str(ctx, p->buf + suffix_start, suffix_len, p->mask, &out_len);
            vl_emit_text(ctx, base_x + prefix_w + preedit_w, ty, piece, (uint32_t)out_len,
                         p->fam, p->fsize, UI_WEIGHT_REGULAR, false, t->text_primary);
        }
        /* Marked/preedit text is underlined; the platform owns its candidate-window UI. */
        float underline_y = ty + p->fsize + 1.0f;
        vl_emit_rect(ctx, (ui_rect){ base_x + prefix_w, underline_y,
                                     vl_maxf(1.0f, preedit_w), 1.0f },
                     UI_RADIUS(0), t->text_primary, NULL);
        if (p->caret_vis) {
            float before_caret = te_measure_prefix(ctx, p->preedit, p->preedit_cursor,
                                                   p->mask, p->fam, p->fsize);
            float cx = vl_roundf(base_x + prefix_w + before_caret);
            vl_emit_rect(ctx, (ui_rect){ cx, ty - 1.5f, 1.6f, p->fsize + 3.0f },
                         UI_RADIUS(1.0f), t->accent, NULL);
        }
    } else if (p->len > 0) {
        size_t dlen = 0;
        const char *ds = te_mask_str(ctx, p->buf, p->len, p->mask, &dlen);
        vl_emit_text(ctx, base_x, ty, ds, (uint32_t)dlen,
                     p->fam, p->fsize, UI_WEIGHT_REGULAR, false, t->text_primary);
    } else if (p->placeholder && p->placeholder[0]) {
        vl_emit_text(ctx, r.x, ty, p->placeholder, (uint32_t)vl_strlen(p->placeholder),
                     UI_FONT_SANS, p->fsize, UI_WEIGHT_REGULAR, false, t->text_muted);
    }

    /* Blinking caret */
    if (!composing && p->focused && p->caret_vis) {
        float cx = vl_roundf(base_x + te_measure_prefix(ctx, p->buf, p->cursor, p->mask, p->fam, p->fsize));
        vl_emit_rect(ctx, (ui_rect){ cx, ty - 1.5f, 1.6f, p->fsize + 3.0f },
                     UI_RADIUS(1.0f), t->accent, NULL);
    }
    if (p->focused) {
        float caret_x = composing
            ? base_x + te_measure_prefix(ctx, p->buf, p->composition_start, p->mask, p->fam, p->fsize) +
              te_measure_prefix(ctx, p->preedit, p->preedit_cursor, p->mask, p->fam, p->fsize)
            : base_x + te_measure_prefix(ctx, p->buf, p->cursor, p->mask, p->fam, p->fsize);
        ctx->text_caret_rect = (ui_rect){ caret_x, ty, 1.6f, p->fsize };
        ctx->text_caret_rect_valid = true;
    }
}

ui_response ui_input_opt(const ui_input_desc *desc) {
    ui_response empty;
    vl_memset(&empty, 0, sizeof(empty));
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !desc || !desc->buf || desc->cap == 0) return empty;

    const ui_theme *t = &ctx->theme;
    ui_id id = vl_id(desc->id ? desc->id : "input");
    vl_widget_state *ws = vl_state_get(ctx, id, true);
    bool show_pw = ws ? ws->alt_flag : false;
    bool mask = desc->password && !show_pw;
    ui_font_family fam = desc->monospace ? UI_FONT_MONO : UI_FONT_SANS;
    float fsize = t->font_size_base;

    if (desc->auto_focus && ctx->focused_id == 0) {
        ctx->focused_id = id;
    }

    ui_response res = vl_interact(ctx, id, true, desc->disabled, 0.14f);
    vl_textedit_state *te = &ctx->textedit;
    size_t len = vl_strlen(desc->buf);

    /* Activate text editor when focused */
    bool focused = (ctx->focused_id == id) && !desc->disabled;
    if (focused && te->active_id != id) {
        te->active_id = id;
        te->cursor = len;
        te->sel_anchor = 0; /* Select on Tab focus; mouse click overrides below */
        te->scroll_x = 0.0f;
        te->blink_t = 0.0f;
        te->undo_count = 0;
        te->redo_count = 0;
        te->undo_head = 0;
    } else if (!focused && te->active_id == id) {
        te->active_id = 0;
        te->composing = false;
        ctx->ime_active = false;
        ctx->ime_preedit_len = 0;
        ctx->ime_preedit[0] = '\0';
    }

    /* Compute inner text start X for mouse hit-testing */
    float lead_pad = 11.0f + (desc->icon != UI_ICON_NONE ? 22.0f : 0.0f);
    float trail_pad = 11.0f + ((desc->password || (desc->clearable && len > 0)) ? 24.0f : 0.0f);
    float field_x = res.rect.x + lead_pad;
    float field_w = vl_maxf(20.0f, res.rect.w - lead_pad - trail_pad);

    if (focused) {
        if (res.pressed) {
            if (te->composing) {
                te->composing = false;
                ctx->ime_active = false;
                ctx->ime_preedit_len = 0;
                ctx->ime_preedit[0] = '\0';
            }
            float rel_x = ctx->mouse.x - field_x + te->scroll_x;
            size_t hit = te_hit_index_line(ctx, desc->buf, len, rel_x, mask, fam, fsize);
            if (res.double_clicked) {
                /* Select whole word under cursor */
                size_t a = hit, b = hit;
                while (a > 0 && vl_is_word_char(desc->buf[a - 1])) a = vl_utf8_grapheme_prev(desc->buf, a);
                while (b < len && vl_is_word_char(desc->buf[b])) b = vl_utf8_grapheme_next(desc->buf, len, b);
                te->sel_anchor = a;
                te->cursor = b;
                te->dragging = false;
            } else {
                te->cursor = hit;
                if (!(ctx->mods & UI_MOD_SHIFT)) te->sel_anchor = hit;
                te->dragging = true;
            }
            te->blink_t = 0.0f;
        } else if (te->dragging && res.held) {
            float rel_x = ctx->mouse.x - field_x + te->scroll_x;
            te->cursor = te_hit_index_line(ctx, desc->buf, len, rel_x, mask, fam, fsize);
            te->blink_t = 0.0f;
        } else if (!ctx->mouse_down[UI_MOUSE_LEFT]) {
            te->dragging = false;
        }

        if (te_handle_keys(ctx, id, te, desc->buf, desc->cap, false, mask)) {
            res.changed = true;
            len = vl_strlen(desc->buf);
        }

        /* Keep caret/preedit cursor smoothly visible inside horizontal viewport */
        float cur_px = te->composing
            ? te_measure_prefix(ctx, desc->buf, te->composition_start, mask, fam, fsize) +
              te_measure_prefix(ctx, ctx->ime_preedit, ctx->ime_cursor, mask, fam, fsize)
            : te_measure_prefix(ctx, desc->buf, te->cursor, mask, fam, fsize);
        if (cur_px - te->scroll_x > field_w - 6.0f) {
            te->scroll_x = cur_px - (field_w - 6.0f);
        } else if (cur_px - te->scroll_x < 0.0f) {
            te->scroll_x = vl_maxf(0.0f, cur_px - 6.0f);
        }
        float total_px = te_measure_prefix(ctx, desc->buf, len, mask, fam, fsize);
        if (total_px <= field_w) te->scroll_x = 0.0f;

        te->blink_t += ctx->dt;
        ctx->wants_keyboard = true;
    }

    /* Visual styling with animated border & focus halo */
    ui_color bcol = ui_mix(t->border, t->border_strong, res.hover_t);
    ui_shadow sh = t->shadow_xs;
    if (desc->invalid) {
        bcol = t->danger;
        if (res.focus_t > 0.01f) {
            sh = ui_shadow_glow(ui_alpha(t->danger, 0.24f * res.focus_t), 0.0f, 3.0f * res.focus_t);
        }
    } else if (res.focus_t > 0.01f) {
        bcol = ui_mix(bcol, t->accent, res.focus_t);
        sh = ui_shadow_glow(ui_alpha(t->focus_ring, res.focus_t), 0.0f, 3.0f * res.focus_t);
    }

    ui_size w = (desc->width.kind == UI_SIZE_FIT && desc->width.value == 0.0f) ? UI_FILL : desc->width;

    /* Outer input shell */
    int32_t box_idx = vl_node_push(ctx, VL_NODE_BOX);
    if (box_idx >= 0) {
        vl_node *bn = &ctx->nodes[box_idx];
        bn->id = id;
        bn->debug_id = desc->id ? desc->id : "input";
        bn->state = ws;
        bn->interactive = true;
        bn->focusable = true;
        bn->disabled = desc->disabled;
        bn->cursor = UI_CURSOR_TEXT;
        vl_node_set_accessibility(ctx, bn, &(ui_accessible_semantics){
            .role = UI_A11Y_ROLE_TEXTBOX,
            .name = desc->accessible_name ? desc->accessible_name :
                    (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Text input")),
            .description = desc->accessible_description,
            .value = desc->password ? NULL : desc->buf,
            .state = (desc->invalid ? UI_A11Y_STATE_INVALID : 0u) |
                     (desc->password ? UI_A11Y_STATE_PROTECTED : 0u)
        });
        bn->style.dir = UI_DIR_ROW;
        bn->style.align = UI_ALIGN_CENTER;
        bn->style.width = w;
        bn->style.height = UI_PX(36.0f);
        bn->style.padding = UI_PAD(0.0f, 11.0f);
        bn->style.gap = 8.0f;
        bn->style.bg = desc->disabled ? t->bg_subtle : t->bg_input;
        bn->style.border = UI_BORDER(1.0f, bcol);
        bn->style.radius = UI_RADIUS(t->radius_md);
        bn->style.shadow = sh;

        vl_parent_push(ctx, box_idx);

        if (desc->icon != UI_ICON_NONE) {
            ui_icon(desc->icon, 15.0f, focused ? t->accent : t->text_muted);
        }

        /* Clipped inner text area node with deferred painter */
        int32_t txt_idx = vl_node_push(ctx, VL_NODE_CUSTOM);
        if (txt_idx >= 0) {
            vl_node *tn = &ctx->nodes[txt_idx];
            tn->style.width = UI_FILL;
            tn->style.height = UI_FILL;
            tn->style.clip = true;

            vl_input_paint *pd = (vl_input_paint *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 8);
            if (pd) {
                pd->buf = vl_arena_strdup(&ctx->arena, desc->buf, len);
                pd->len = len;
                pd->placeholder = desc->placeholder ? vl_arena_strdup(&ctx->arena, desc->placeholder, vl_strlen(desc->placeholder)) : NULL;
                pd->preedit = (focused && te->composing && ctx->ime_active) ? ctx->ime_preedit : NULL;
                pd->preedit_len = pd->preedit ? ctx->ime_preedit_len : 0;
                pd->preedit_cursor = ctx->ime_cursor;
                pd->preedit_selection = ctx->ime_selection;
                pd->composition_start = te->composition_start;
                pd->composition_end = te->composition_end;
                pd->fam = fam;
                pd->fsize = fsize;
                pd->focused = focused;
                pd->mask = mask;
                pd->composing = focused && te->composing && ctx->ime_active;
                if (focused) {
                    pd->cursor = te->cursor;
                    te_sel_range(te, &pd->sel_lo, &pd->sel_hi);
                    pd->scroll_x = te->scroll_x;
                    pd->caret_vis = vl_fmodf(te->blink_t, 1.06f) < 0.56f;
                }
                tn->paint_fn = vl_paint_single_input;
                tn->paint_data = pd;
            }
        }

        /* Trailing password eye toggle or clear button */
        if (desc->password && ws) {
            UI_ID_SCOPE(desc->id ? desc->id : "pw") {
                ui_response btn = ui_box_begin(&(ui_box_desc){
                    .id = "_eye", .width = UI_PX(22), .height = UI_PX(22),
                    .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
                    .radius = UI_RADIUS(4), .interactive = true, .cursor = UI_CURSOR_POINTER,
                    .hover = { .bg = t->bg_hover }
                });
                ui_icon(ws->alt_flag ? UI_ICON_EYE_OFF : UI_ICON_EYE, 14.5f, t->text_muted);
                ui_box_end();
                if (btn.clicked) {
                    ws->alt_flag = !ws->alt_flag;
                    ctx->focused_id = id;
                }
            }
        } else if (desc->clearable && len > 0 && !desc->disabled) {
            UI_ID_SCOPE(desc->id ? desc->id : "clr") {
                ui_response btn = ui_box_begin(&(ui_box_desc){
                    .id = "_clr", .width = UI_PX(20), .height = UI_PX(20),
                    .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
                    .radius = UI_RADIUS_FULL, .interactive = true, .cursor = UI_CURSOR_POINTER,
                    .hover = { .bg = t->bg_hover }
                });
                ui_icon(UI_ICON_X, 12.5f, t->text_muted);
                ui_box_end();
                if (btn.clicked) {
                    desc->buf[0] = '\0';
                    if (te->active_id == id) te->cursor = te->sel_anchor = 0;
                    res.changed = true;
                    ctx->focused_id = id;
                }
            }
        }

        vl_parent_pop(ctx);
    }

    res.focused = focused;
    ctx->last_widget_id = id;
    ui_accessibility_set(ctx, id, (ui_accessible_semantics){
        .role = UI_A11Y_ROLE_TEXTBOX,
        .name = desc->accessible_name ? desc->accessible_name :
                (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Text input")),
        .description = desc->accessible_description,
        .value = desc->password ? NULL : desc->buf,
        .state = (desc->invalid ? UI_A11Y_STATE_INVALID : 0u) |
                 (desc->password ? UI_A11Y_STATE_PROTECTED : 0u)
    });
    if (res.changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.45f);
    return res;
}

ui_response ui_input(const char *id, char *buf, size_t cap, const char *placeholder) {
    return ui_input_opt(&(ui_input_desc){
        .id = id, .buf = buf, .cap = cap, .placeholder = placeholder
    });
}

/* ============================================================================
 * MULTI-LINE TEXTAREA
 * ========================================================================= */

typedef struct vl_ta_paint {
    const char    *buf;
    size_t         len;
    const char    *placeholder;
    const char    *preedit;
    size_t         preedit_len;
    size_t         preedit_cursor;
    size_t         preedit_selection;
    size_t         composition_start, composition_end;
    ui_font_family fam;
    float          fsize;
    float          line_h;
    bool           focused;
    bool           composing;
    size_t         cursor;
    size_t         sel_lo, sel_hi;
    float          scroll_y;
    bool           caret_vis;
} vl_ta_paint;

static void vl_paint_textarea(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_ta_paint *p = (const vl_ta_paint *)data;
    const ui_theme *t = &ctx->theme;
    ui_rect inner = vl_rect_inset(node->rect, UI_PAD(9.0f, 11.0f));
    bool composing = p->focused && p->composing && p->preedit_len > 0 &&
                     p->composition_start <= p->composition_end &&
                     p->composition_end <= p->len;

    if (p->len == 0 && !composing && p->placeholder && p->placeholder[0]) {
        vl_emit_text(ctx, inner.x, inner.y + 1.0f, p->placeholder,
                     (uint32_t)vl_strlen(p->placeholder),
                     UI_FONT_SANS, p->fsize, UI_WEIGHT_REGULAR, false, t->text_muted);
    }

    size_t i = 0;
    int line_idx = 0;
    while (i <= p->len) {
        size_t ls = i;
        while (i < p->len && p->buf[i] != '\n') i++;
        size_t le = i;
        float ly = inner.y + (float)line_idx * p->line_h - p->scroll_y;
        bool composition_here = composing && p->composition_start >= ls &&
                                p->composition_start <= le && p->composition_end <= le;

        if (ly + p->line_h >= node->rect.y && ly <= node->rect.y + node->rect.h) {
            /* Line selection highlight */
            if (!composition_here && p->focused && p->sel_hi > p->sel_lo &&
                p->sel_hi > ls && p->sel_lo <= le) {
                size_t slo = p->sel_lo > ls ? p->sel_lo - ls : 0;
                size_t shi = p->sel_hi < le ? p->sel_hi - ls : (le - ls);
                float x0 = inner.x + vl_measure_text(ctx, p->buf + ls, slo, p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                float x1 = inner.x + vl_measure_text(ctx, p->buf + ls, shi, p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                if (p->sel_hi > le) x1 += 5.0f;
                vl_emit_rect(ctx, (ui_rect){ x0, ly, vl_maxf(2.0f, x1 - x0), p->line_h },
                             UI_RADIUS(2.0f), t->selection, NULL);
            }
            if (composition_here) {
                size_t before = p->composition_start - ls;
                size_t after = p->composition_end - ls;
                size_t tail = le - p->composition_end;
                float before_w = vl_measure_text(ctx, p->buf + ls, before,
                                                  p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                float preedit_w = vl_measure_text(ctx, p->preedit, p->preedit_len,
                                                   p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                size_t pre_cursor = p->preedit_cursor <= p->preedit_len
                                  ? p->preedit_cursor : p->preedit_len;
                size_t pre_selection = p->preedit_selection <= p->preedit_len - pre_cursor
                                     ? p->preedit_selection : p->preedit_len - pre_cursor;
                if (pre_selection > 0) {
                    float sel_x0 = inner.x + before_w + vl_measure_text(ctx, p->preedit,
                        pre_cursor, p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                    float sel_x1 = inner.x + before_w + vl_measure_text(ctx, p->preedit,
                        pre_cursor + pre_selection, p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                    vl_emit_rect(ctx, (ui_rect){ sel_x0, ly,
                        vl_maxf(2.0f, sel_x1 - sel_x0), p->line_h },
                        UI_RADIUS(2.0f), t->selection, NULL);
                }
                float text_y = ly + (p->line_h - p->fsize) * 0.5f;
                if (before > 0) {
                    vl_emit_text(ctx, inner.x, text_y, p->buf + ls, (uint32_t)before,
                                 p->fam, p->fsize, UI_WEIGHT_REGULAR, false, t->text_primary);
                }
                vl_emit_text(ctx, inner.x + before_w, text_y, p->preedit,
                             (uint32_t)p->preedit_len, p->fam, p->fsize,
                             UI_WEIGHT_REGULAR, false, t->text_primary);
                if (tail > 0) {
                    vl_emit_text(ctx, inner.x + before_w + preedit_w, text_y,
                                 p->buf + p->composition_end, (uint32_t)tail,
                                 p->fam, p->fsize, UI_WEIGHT_REGULAR, false, t->text_primary);
                }
                vl_emit_rect(ctx, (ui_rect){ inner.x + before_w, ly + p->line_h - 2.0f,
                                             vl_maxf(1.0f, preedit_w), 1.0f },
                             UI_RADIUS(0), t->text_primary, NULL);
                if (p->caret_vis) {
                    size_t pre_cursor = p->preedit_cursor <= p->preedit_len
                                      ? p->preedit_cursor : p->preedit_len;
                    float cx = inner.x + before_w + vl_measure_text(ctx, p->preedit, pre_cursor,
                        p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                    vl_emit_rect(ctx, (ui_rect){ vl_roundf(cx), ly + 1.0f,
                                                 1.6f, p->line_h - 2.0f },
                                 UI_RADIUS(1.0f), t->accent, NULL);
                }
                (void)after;
            } else if (le > ls) {
                vl_emit_text(ctx, inner.x, ly + (p->line_h - p->fsize) * 0.5f,
                             p->buf + ls, (uint32_t)(le - ls),
                             p->fam, p->fsize, UI_WEIGHT_REGULAR, false, t->text_primary);
            }
            if (!composing && p->focused && p->caret_vis && p->cursor >= ls && p->cursor <= le) {
                float cx = inner.x + vl_measure_text(ctx, p->buf + ls, p->cursor - ls,
                                                     p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                vl_emit_rect(ctx, (ui_rect){ vl_roundf(cx), ly + 1.0f, 1.6f, p->line_h - 2.0f },
                             UI_RADIUS(1.0f), t->accent, NULL);
            }
        }

        if (i == p->len) break;
        i++; /* consume '\n' */
        line_idx++;
        if (i == p->len) {
            /* Trailing empty line after final '\n' */
            float tly = inner.y + (float)line_idx * p->line_h - p->scroll_y;
            if (composing && p->composition_start == p->len && p->composition_end == p->len &&
                tly + p->line_h >= node->rect.y && tly <= node->rect.y + node->rect.h) {
                float preedit_w = vl_measure_text(ctx, p->preedit, p->preedit_len,
                                                   p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                size_t pre_cursor = p->preedit_cursor <= p->preedit_len
                                  ? p->preedit_cursor : p->preedit_len;
                size_t pre_selection = p->preedit_selection <= p->preedit_len - pre_cursor
                                     ? p->preedit_selection : p->preedit_len - pre_cursor;
                if (pre_selection > 0) {
                    float sel_x0 = inner.x + vl_measure_text(ctx, p->preedit, pre_cursor,
                        p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                    float sel_x1 = inner.x + vl_measure_text(ctx, p->preedit,
                        pre_cursor + pre_selection, p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                    vl_emit_rect(ctx, (ui_rect){ sel_x0, tly,
                        vl_maxf(2.0f, sel_x1 - sel_x0), p->line_h },
                        UI_RADIUS(2.0f), t->selection, NULL);
                }
                float text_y = tly + (p->line_h - p->fsize) * 0.5f;
                vl_emit_text(ctx, inner.x, text_y, p->preedit, (uint32_t)p->preedit_len,
                             p->fam, p->fsize, UI_WEIGHT_REGULAR, false, t->text_primary);
                vl_emit_rect(ctx, (ui_rect){ inner.x, tly + p->line_h - 2.0f,
                                             vl_maxf(1.0f, preedit_w), 1.0f },
                             UI_RADIUS(0), t->text_primary, NULL);
                if (p->caret_vis) {
                    size_t pre_cursor = p->preedit_cursor <= p->preedit_len
                                      ? p->preedit_cursor : p->preedit_len;
                    float cx = inner.x + vl_measure_text(ctx, p->preedit, pre_cursor,
                        p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                    vl_emit_rect(ctx, (ui_rect){ vl_roundf(cx), tly + 1.0f,
                                                 1.6f, p->line_h - 2.0f },
                                 UI_RADIUS(1.0f), t->accent, NULL);
                }
            } else if (!composing && p->focused && p->caret_vis && p->cursor == p->len) {
                vl_emit_rect(ctx, (ui_rect){ vl_roundf(inner.x), tly + 1.0f, 1.6f, p->line_h - 2.0f },
                             UI_RADIUS(1.0f), t->accent, NULL);
            }
            break;
        }
    }

    if (p->focused) {
        size_t caret = composing ? p->composition_start : p->cursor;
        if (caret > p->len) caret = p->len;
        size_t line_start = 0;
        int line = 0;
        for (size_t k = 0; k < caret; k++) {
            if (p->buf[k] == '\n') { line++; line_start = k + 1u; }
        }
        float x = inner.x + vl_measure_text(ctx, p->buf + line_start, caret - line_start,
                                            p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
        if (composing) {
            size_t pre_cursor = p->preedit_cursor <= p->preedit_len
                              ? p->preedit_cursor : p->preedit_len;
            x += vl_measure_text(ctx, p->preedit, pre_cursor,
                                 p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
        }
        float y = inner.y + (float)line * p->line_h - p->scroll_y +
                  (p->line_h - p->fsize) * 0.5f;
        ctx->text_caret_rect = (ui_rect){ x, y, 1.6f, p->fsize };
        ctx->text_caret_rect_valid = true;
    }
}

static size_t te_hit_textarea(ui_ctx *ctx, const char *buf, size_t len,
                              ui_rect rect, float scroll_y, float line_h,
                              ui_font_family fam, float fsize) {
    float rx = ctx->mouse.x - (rect.x + 11.0f);
    float ry = ctx->mouse.y - (rect.y + 9.0f) + scroll_y;
    int target_line = vl_maxi(0, (int)vl_floorf(ry / line_h));

    size_t i = 0;
    int ln = 0;
    while (i <= len) {
        size_t ls = i;
        while (i < len && buf[i] != '\n') i++;
        size_t le = i;
        if (ln == target_line || i == len) {
            return ls + te_hit_index_line(ctx, buf + ls, le - ls, rx, false, fam, fsize);
        }
        i++;
        ln++;
    }
    return len;
}

ui_response ui_textarea_opt(const ui_input_desc *desc) {
    ui_response empty;
    vl_memset(&empty, 0, sizeof(empty));
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !desc || !desc->buf || desc->cap == 0) return empty;

    const ui_theme *t = &ctx->theme;
    ui_id id = vl_id(desc->id ? desc->id : "textarea");
    vl_widget_state *ws = vl_state_get(ctx, id, true);
    ui_font_family fam = desc->monospace ? UI_FONT_MONO : UI_FONT_SANS;
    float fsize = t->font_size_base;
    float line_h = vl_ceilf(fsize * 1.48f);
    float box_h = desc->height > 32.0f ? desc->height : 96.0f;

    ui_response res = vl_interact(ctx, id, true, desc->disabled, 0.14f);
    vl_textedit_state *te = &ctx->textedit;
    size_t len = vl_strlen(desc->buf);

    bool focused = (ctx->focused_id == id) && !desc->disabled;
    if (focused && te->active_id != id) {
        te->active_id = id;
        te->cursor = len;
        te->sel_anchor = len;
        te->scroll_y = 0.0f;
        te->blink_t = 0.0f;
        te->undo_count = te->redo_count = te->undo_head = 0;
    } else if (!focused && te->active_id == id) {
        te->active_id = 0;
        te->composing = false;
        ctx->ime_active = false;
        ctx->ime_preedit_len = 0;
        ctx->ime_preedit[0] = '\0';
    }

    if (focused) {
        if (res.pressed) {
            if (te->composing) {
                te->composing = false;
                ctx->ime_active = false;
                ctx->ime_preedit_len = 0;
                ctx->ime_preedit[0] = '\0';
            }
            size_t hit = te_hit_textarea(ctx, desc->buf, len, res.rect, te->scroll_y, line_h, fam, fsize);
            te->cursor = hit;
            if (!(ctx->mods & UI_MOD_SHIFT)) te->sel_anchor = hit;
            te->dragging = true;
            te->blink_t = 0.0f;
        } else if (te->dragging && res.held) {
            te->cursor = te_hit_textarea(ctx, desc->buf, len, res.rect, te->scroll_y, line_h, fam, fsize);
            te->blink_t = 0.0f;
        } else if (!ctx->mouse_down[UI_MOUSE_LEFT]) {
            te->dragging = false;
        }

        if (te_handle_keys(ctx, id, te, desc->buf, desc->cap, true, false)) {
            res.changed = true;
            len = vl_strlen(desc->buf);
        }

        /* Keep cursor line in vertical view */
        int cur_line = 0, total_lines = 1;
        size_t scroll_cursor = te->composing ? te->composition_start : te->cursor;
        for (size_t k = 0; k < len; k++) {
            if (desc->buf[k] == '\n') {
                total_lines++;
                if (k < scroll_cursor) cur_line++;
            }
        }
        float vis_h = vl_maxf(line_h, box_h - 18.0f);
        float cy = (float)cur_line * line_h;
        if (cy - te->scroll_y + line_h > vis_h) te->scroll_y = cy + line_h - vis_h;
        else if (cy < te->scroll_y) te->scroll_y = cy;
        float max_sy = vl_maxf(0.0f, (float)total_lines * line_h - vis_h);
        if (res.hovered && vl_fabsf(ctx->scroll_dy) > 0.01f) {
            te->scroll_y = vl_clampf(te->scroll_y + ctx->scroll_dy, 0.0f, max_sy);
        }
        te->scroll_y = vl_clampf(te->scroll_y, 0.0f, max_sy);

        te->blink_t += ctx->dt;
        ctx->wants_keyboard = true;
    }

    ui_color bcol = ui_mix(t->border, t->border_strong, res.hover_t);
    ui_shadow sh = t->shadow_xs;
    if (res.focus_t > 0.01f) {
        bcol = ui_mix(bcol, t->accent, res.focus_t);
        sh = ui_shadow_glow(ui_alpha(t->focus_ring, res.focus_t), 0.0f, 3.0f * res.focus_t);
    }

    int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
    if (idx >= 0) {
        vl_node *n = &ctx->nodes[idx];
        n->id = id;
        n->debug_id = desc->id ? desc->id : "textarea";
        n->state = ws;
        n->interactive = true;
        n->focusable = true;
        n->disabled = desc->disabled;
        n->cursor = UI_CURSOR_TEXT;
        vl_node_set_accessibility(ctx, n, &(ui_accessible_semantics){
            .role = UI_A11Y_ROLE_TEXTBOX,
            .name = desc->accessible_name ? desc->accessible_name :
                    (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Text area")),
            .description = desc->accessible_description,
            .value = desc->buf,
            .state = UI_A11Y_STATE_MULTI_LINE | (desc->invalid ? UI_A11Y_STATE_INVALID : 0u)
        });
        n->style.width = (desc->width.kind == UI_SIZE_FIT && desc->width.value == 0.0f) ? UI_FILL : desc->width;
        n->style.height = UI_PX(box_h);
        n->style.bg = desc->disabled ? t->bg_subtle : t->bg_input;
        n->style.border = UI_BORDER(1.0f, bcol);
        n->style.radius = UI_RADIUS(t->radius_md);
        n->style.shadow = sh;
        n->style.clip = true;

        vl_ta_paint *pd = (vl_ta_paint *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 8);
        if (pd) {
            pd->buf = vl_arena_strdup(&ctx->arena, desc->buf, len);
            pd->len = len;
            pd->placeholder = desc->placeholder ? vl_arena_strdup(&ctx->arena, desc->placeholder, vl_strlen(desc->placeholder)) : NULL;
            pd->preedit = (focused && te->composing && ctx->ime_active) ? ctx->ime_preedit : NULL;
            pd->preedit_len = pd->preedit ? ctx->ime_preedit_len : 0;
            pd->preedit_cursor = ctx->ime_cursor;
            pd->preedit_selection = ctx->ime_selection;
            pd->composition_start = te->composition_start;
            pd->composition_end = te->composition_end;
            pd->fam = fam;
            pd->fsize = fsize;
            pd->line_h = line_h;
            pd->focused = focused;
            pd->composing = focused && te->composing && ctx->ime_active;
            if (focused) {
                pd->cursor = te->cursor;
                te_sel_range(te, &pd->sel_lo, &pd->sel_hi);
                pd->scroll_y = te->scroll_y;
                pd->caret_vis = vl_fmodf(te->blink_t, 1.06f) < 0.56f;
            }
            n->paint_fn = vl_paint_textarea;
            n->paint_data = pd;
        }
    }

    res.focused = focused;
    ui_accessibility_set(ctx, id, (ui_accessible_semantics){
        .role = UI_A11Y_ROLE_TEXTBOX,
        .name = desc->accessible_name ? desc->accessible_name :
                (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Text area")),
        .description = desc->accessible_description,
        .value = desc->buf,
        .state = UI_A11Y_STATE_MULTI_LINE | (desc->invalid ? UI_A11Y_STATE_INVALID : 0u)
    });
    if (res.changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.45f);
    return res;
}

ui_response ui_textarea(const char *id, char *buf, size_t cap, const char *placeholder, float height) {
    return ui_textarea_opt(&(ui_input_desc){
        .id = id, .buf = buf, .cap = cap, .placeholder = placeholder, .height = height
    });
}
