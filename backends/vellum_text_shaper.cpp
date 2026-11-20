/*
 * Vellum's optional backend-only shaping bridge.  This translation unit is the
 * sole C++ edge: the public UI and all editing state stay freestanding C99.
 * HarfBuzz and FriBidi are built as vendored static libraries with system
 * integrations disabled, and this bridge intentionally uses no C++ runtime API.
 */
#include "vellum_text_shaper.h"

#include <hb.h>
#include <hb-ot.h>
#include <fribidi.h>

#include <limits.h>
#include <stdlib.h>
#include <string.h>

extern "C" size_t vl_utf8_grapheme_next(const char *s, size_t len, size_t pos);

struct vl_shaper_font {
    hb_blob_t *blob;
    hb_face_t *face;
    hb_font_t *coverage_font;
    unsigned upem;
};

struct vl_text_shaper {
    size_t font_count;
    vl_shaper_font fonts[1];
};

typedef struct vl_shape_codepoint {
    uint32_t value;
    size_t byte_start;
} vl_shape_codepoint;

typedef struct vl_shape_run {
    size_t byte_start;
    size_t byte_end;
    size_t cp_start;
    size_t cp_end;
    size_t font_index;
    size_t visual_order;
    hb_script_t script;
    uint8_t level;
} vl_shape_run;

static uint32_t vl_shape_decode_utf8(const unsigned char *s, size_t len, size_t pos, size_t *next) {
    unsigned char b0 = s[pos];
    if (b0 < 0x80u) { *next = pos + 1u; return b0; }
    if (b0 >= 0xC2u && b0 <= 0xDFu && pos + 1u < len && (s[pos + 1u] & 0xC0u) == 0x80u) {
        *next = pos + 2u;
        return ((uint32_t)(b0 & 0x1Fu) << 6) | (uint32_t)(s[pos + 1u] & 0x3Fu);
    }
    if (b0 >= 0xE0u && b0 <= 0xEFu && pos + 2u < len &&
        (s[pos + 1u] & 0xC0u) == 0x80u && (s[pos + 2u] & 0xC0u) == 0x80u) {
        uint32_t cp = ((uint32_t)(b0 & 0x0Fu) << 12) |
                      ((uint32_t)(s[pos + 1u] & 0x3Fu) << 6) |
                      (uint32_t)(s[pos + 2u] & 0x3Fu);
        if (cp >= 0x800u && !(cp >= 0xD800u && cp <= 0xDFFFu)) {
            *next = pos + 3u;
            return cp;
        }
    }
    if (b0 >= 0xF0u && b0 <= 0xF4u && pos + 3u < len &&
        (s[pos + 1u] & 0xC0u) == 0x80u && (s[pos + 2u] & 0xC0u) == 0x80u &&
        (s[pos + 3u] & 0xC0u) == 0x80u) {
        uint32_t cp = ((uint32_t)(b0 & 0x07u) << 18) |
                      ((uint32_t)(s[pos + 1u] & 0x3Fu) << 12) |
                      ((uint32_t)(s[pos + 2u] & 0x3Fu) << 6) |
                      (uint32_t)(s[pos + 3u] & 0x3Fu);
        if (cp >= 0x10000u && cp <= 0x10FFFFu) {
            *next = pos + 4u;
            return cp;
        }
    }
    *next = pos + 1u;
    return 0xFFFDu;
}

static int vl_shape_is_ignorable_for_coverage(uint32_t cp) {
    return cp == 0x200Cu || cp == 0x200Du ||
           (cp >= 0xFE00u && cp <= 0xFE0Fu) ||
           (cp >= 0xE0100u && cp <= 0xE01EFu) ||
           (cp >= 0xE0020u && cp <= 0xE007Fu);
}

static int vl_shape_is_emoji(uint32_t cp) {
    return (cp >= 0x1F000u && cp <= 0x1FAFFu) ||
           (cp >= 0x1FC00u && cp <= 0x1FFFDu) ||
           (cp >= 0x1F1E6u && cp <= 0x1F1FFu) ||
           (cp >= 0x2600u && cp <= 0x27BFu) ||
           (cp >= 0x2300u && cp <= 0x23FFu) ||
           (cp >= 0x2190u && cp <= 0x21FFu) ||
           cp == 0x00A9u || cp == 0x00AEu || cp == 0x203Cu || cp == 0x2049u ||
           cp == 0x2122u || cp == 0x2139u || cp == 0x3030u || cp == 0x303Du ||
           cp == 0x3297u || cp == 0x3299u;
}

static int vl_shape_is_cjk(uint32_t cp) {
    return (cp >= 0x2E80u && cp <= 0x2FFFu) ||
           (cp >= 0x3000u && cp <= 0x30FFu) ||
           (cp >= 0x31F0u && cp <= 0x31FFu) ||
           (cp >= 0x3400u && cp <= 0x4DBFu) ||
           (cp >= 0x4E00u && cp <= 0x9FFFu) ||
           (cp >= 0xF900u && cp <= 0xFAFFu) ||
           (cp >= 0xAC00u && cp <= 0xD7AFu) ||
           (cp >= 0x20000u && cp <= 0x2FA1Fu) ||
           (cp >= 0xFF00u && cp <= 0xFFEFu);
}

static int vl_shape_font_covers_cluster(const vl_text_shaper *shaper, size_t font_index,
                                        const vl_shape_codepoint *cps, size_t start, size_t end,
                                        size_t *coverage_count) {
    if (coverage_count) *coverage_count = 0;
    if (!shaper || font_index >= shaper->font_count || !shaper->fonts[font_index].coverage_font)
        return 0;
    size_t covered = 0;
    for (size_t i = start; i < end; i++) {
        uint32_t cp = cps[i].value;
        if (vl_shape_is_ignorable_for_coverage(cp)) continue;
        hb_codepoint_t glyph = 0;
        if (!hb_font_get_nominal_glyph(shaper->fonts[font_index].coverage_font, cp, &glyph) || glyph == 0)
            return 0;
        covered++;
    }
    if (coverage_count) *coverage_count = covered;
    return 1;
}

static size_t vl_shape_pick_font(const vl_text_shaper *shaper, size_t primary,
                                 const vl_shape_codepoint *cps, size_t start, size_t end) {
    size_t order[4];
    size_t order_count = 0;
    int emoji = 0, cjk = 0, devanagari = 0;
    hb_unicode_funcs_t *unicode = hb_unicode_funcs_get_default();
    for (size_t i = start; i < end; i++) {
        emoji |= vl_shape_is_emoji(cps[i].value);
        cjk |= vl_shape_is_cjk(cps[i].value);
        devanagari |= hb_unicode_script(unicode, cps[i].value) == HB_SCRIPT_DEVANAGARI;
    }
    order[order_count++] = primary;
    if (emoji) {
        order[order_count++] = VL_SHAPE_FONT_NOTO_EMOJI;
        order[order_count++] = VL_SHAPE_FONT_DEJAVU;
        order[order_count++] = VL_SHAPE_FONT_NOTO_JP;
    } else if (cjk) {
        order[order_count++] = VL_SHAPE_FONT_NOTO_JP;
        order[order_count++] = VL_SHAPE_FONT_DEJAVU;
        order[order_count++] = VL_SHAPE_FONT_NOTO_EMOJI;
    } else if (devanagari) {
        order[order_count++] = VL_SHAPE_FONT_NOTO_DEVANAGARI;
        order[order_count++] = VL_SHAPE_FONT_DEJAVU;
        order[order_count++] = VL_SHAPE_FONT_NOTO_JP;
    } else {
        order[order_count++] = VL_SHAPE_FONT_DEJAVU;
        order[order_count++] = VL_SHAPE_FONT_NOTO_JP;
        order[order_count++] = VL_SHAPE_FONT_NOTO_EMOJI;
    }
    for (size_t i = 0; i < order_count; i++) {
        size_t candidate = order[i];
        if (candidate < shaper->font_count &&
            vl_shape_font_covers_cluster(shaper, candidate, cps, start, end, NULL))
            return candidate;
    }

    size_t best = primary, best_count = 0;
    for (size_t i = 0; i < order_count; i++) {
        size_t candidate = order[i], covered = 0;
        if (candidate >= shaper->font_count) continue;
        for (size_t j = start; j < end; j++) {
            if (vl_shape_is_ignorable_for_coverage(cps[j].value)) continue;
            hb_codepoint_t glyph = 0;
            if (hb_font_get_nominal_glyph(shaper->fonts[candidate].coverage_font,
                                           cps[j].value, &glyph) && glyph != 0)
                covered++;
        }
        if (covered > best_count) { best = candidate; best_count = covered; }
    }
    return best;
}

static hb_script_t vl_shape_cluster_script(const vl_shape_codepoint *cps, size_t start, size_t end) {
    hb_unicode_funcs_t *unicode = hb_unicode_funcs_get_default();
    for (size_t i = start; i < end; i++) {
        hb_script_t script = hb_unicode_script(unicode, cps[i].value);
        if (script != HB_SCRIPT_COMMON && script != HB_SCRIPT_INHERITED &&
            script != HB_SCRIPT_UNKNOWN) return script;
    }
    return HB_SCRIPT_COMMON;
}

static size_t vl_shape_grow_glyphs(vl_shaped_text *out, size_t *capacity, size_t needed) {
    if (needed <= *capacity) return 1u;
    size_t next = *capacity ? *capacity : 16u;
    while (next < needed) {
        if (next > ((size_t)-1) / 2u) return 0u;
        next *= 2u;
    }
    if (next > ((size_t)-1) / sizeof(vl_shaped_glyph)) return 0u;
    vl_shaped_glyph *grown = (vl_shaped_glyph *)realloc(out->glyphs, next * sizeof(vl_shaped_glyph));
    if (!grown) return 0u;
    out->glyphs = grown;
    *capacity = next;
    return 1u;
}

static int vl_shape_run_into(vl_text_shaper *shaper, const char *utf8, size_t length,
                             const vl_shape_run *run, float size_px,
                             vl_shaped_text *out, size_t *capacity) {
    if (run->font_index >= shaper->font_count || run->byte_start > run->byte_end ||
        run->byte_end > length) return 0;
    hb_font_t *font = hb_font_create(shaper->fonts[run->font_index].face);
    if (!font) return 0;
    hb_ot_font_set_funcs(font);
    float scaled = size_px * 64.0f;
    if (scaled < 1.0f) scaled = 1.0f;
    if (scaled > (float)INT_MAX) scaled = (float)INT_MAX;
    hb_position_t scale = (hb_position_t)(scaled + 0.5f);
    hb_font_set_scale(font, scale, scale);
    unsigned ppem = (unsigned)(size_px + 0.5f);
    hb_font_set_ppem(font, ppem, ppem);

    hb_buffer_t *buffer = hb_buffer_create();
    if (!buffer) { hb_font_destroy(font); return 0; }
    hb_buffer_set_cluster_level(buffer, HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES);
    hb_buffer_add_utf8(buffer, utf8, (int)length, (unsigned)run->byte_start,
                       (int)(run->byte_end - run->byte_start));
    hb_buffer_set_direction(buffer, (run->level & 1u) ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
    hb_buffer_set_script(buffer, run->script);
    hb_buffer_set_language(buffer, hb_language_get_default());
    hb_buffer_guess_segment_properties(buffer);
    hb_shape(font, buffer, NULL, 0);

    unsigned glyph_count = 0;
    hb_glyph_info_t *infos = hb_buffer_get_glyph_infos(buffer, &glyph_count);
    hb_glyph_position_t *positions = hb_buffer_get_glyph_positions(buffer, &glyph_count);
    if (glyph_count > 0 && (!infos || !positions ||
        !vl_shape_grow_glyphs(out, capacity, out->glyph_count + (size_t)glyph_count))) {
        hb_buffer_destroy(buffer);
        hb_font_destroy(font);
        return 0;
    }
    for (unsigned i = 0; i < glyph_count; i++) {
        vl_shaped_glyph *g = &out->glyphs[out->glyph_count++];
        g->glyph_id = infos[i].codepoint;
        g->cluster = infos[i].cluster;
        g->font_index = (uint8_t)run->font_index;
        g->x_advance = (float)positions[i].x_advance / 64.0f;
        g->y_advance = (float)positions[i].y_advance / 64.0f;
        g->x_offset = (float)positions[i].x_offset / 64.0f;
        g->y_offset = (float)positions[i].y_offset / 64.0f;
        out->advance_x += g->x_advance;
        out->advance_y += g->y_advance;
    }
    hb_buffer_destroy(buffer);
    hb_font_destroy(font);
    return 1;
}

extern "C" vl_text_shaper *vl_text_shaper_create(const vl_shape_font_data *fonts, size_t font_count) {
    if (!fonts || font_count == 0 || font_count > 255u ||
        font_count > (((size_t)-1) - sizeof(vl_text_shaper)) / sizeof(vl_shaper_font) + 1u)
        return NULL;
    size_t bytes = sizeof(vl_text_shaper) + (font_count - 1u) * sizeof(vl_shaper_font);
    vl_text_shaper *shaper = (vl_text_shaper *)calloc(1, bytes);
    if (!shaper) return NULL;
    shaper->font_count = font_count;
    for (size_t i = 0; i < font_count; i++) {
        if (!fonts[i].data || fonts[i].length == 0 || fonts[i].length > UINT_MAX) {
            vl_text_shaper_destroy(shaper);
            return NULL;
        }
        vl_shaper_font *font = &shaper->fonts[i];
        font->blob = hb_blob_create((const char *)fonts[i].data, (unsigned)fonts[i].length,
                                    HB_MEMORY_MODE_READONLY, NULL, NULL);
        if (!font->blob || hb_blob_get_length(font->blob) == 0) {
            vl_text_shaper_destroy(shaper);
            return NULL;
        }
        font->face = hb_face_create(font->blob, 0);
        if (!font->face || hb_face_get_glyph_count(font->face) == 0) {
            vl_text_shaper_destroy(shaper);
            return NULL;
        }
        font->upem = hb_face_get_upem(font->face);
        if (font->upem == 0) font->upem = 1000u;
        font->coverage_font = hb_font_create(font->face);
        if (!font->coverage_font) {
            vl_text_shaper_destroy(shaper);
            return NULL;
        }
        hb_ot_font_set_funcs(font->coverage_font);
        hb_font_set_scale(font->coverage_font, (int)font->upem, (int)font->upem);
    }
    return shaper;
}

extern "C" void vl_text_shaper_destroy(vl_text_shaper *shaper) {
    if (!shaper) return;
    for (size_t i = 0; i < shaper->font_count; i++) {
        vl_shaper_font *font = &shaper->fonts[i];
        if (font->coverage_font) hb_font_destroy(font->coverage_font);
        if (font->face) hb_face_destroy(font->face);
        if (font->blob) hb_blob_destroy(font->blob);
    }
    free(shaper);
}

extern "C" int vl_text_shaper_has_glyph(const vl_text_shaper *shaper, size_t font_index,
                                         uint32_t codepoint) {
    if (!shaper || font_index >= shaper->font_count) return 0;
    hb_codepoint_t glyph = 0;
    return hb_font_get_nominal_glyph(shaper->fonts[font_index].coverage_font, codepoint, &glyph) && glyph != 0;
}

extern "C" int vl_text_shaper_shape(vl_text_shaper *shaper, const char *utf8, size_t length,
                                     size_t primary_font, float size_px, vl_shaped_text *out) {
    if (!out) return 0;
    memset(out, 0, sizeof(*out));
    if (!shaper || !utf8 || primary_font >= shaper->font_count || size_px <= 0.0f || length > INT_MAX)
        return 0;
    if (length == 0) return 1;

    size_t max_cps = length;
    if (max_cps > ((size_t)-1) / sizeof(vl_shape_codepoint) ||
        max_cps > ((size_t)-1) / sizeof(FriBidiChar)) return 0;
    vl_shape_codepoint *cps = (vl_shape_codepoint *)malloc(max_cps * sizeof(vl_shape_codepoint));
    FriBidiChar *bidi_chars = (FriBidiChar *)malloc(max_cps * sizeof(FriBidiChar));
    FriBidiChar *visual_chars = (FriBidiChar *)malloc(max_cps * sizeof(FriBidiChar));
    FriBidiStrIndex *logical_to_visual = (FriBidiStrIndex *)malloc(max_cps * sizeof(FriBidiStrIndex));
    FriBidiStrIndex *visual_to_logical = (FriBidiStrIndex *)malloc(max_cps * sizeof(FriBidiStrIndex));
    FriBidiLevel *levels = (FriBidiLevel *)malloc(max_cps * sizeof(FriBidiLevel));
    vl_shape_run *runs = (vl_shape_run *)malloc(max_cps * sizeof(vl_shape_run));
    if (!cps || !bidi_chars || !visual_chars || !logical_to_visual || !visual_to_logical || !levels || !runs) {
        free(cps); free(bidi_chars); free(visual_chars); free(logical_to_visual);
        free(visual_to_logical); free(levels); free(runs);
        return 0;
    }

    size_t cp_count = 0, pos = 0;
    const unsigned char *bytes = (const unsigned char *)utf8;
    while (pos < length) {
        size_t next = pos;
        uint32_t cp = vl_shape_decode_utf8(bytes, length, pos, &next);
        if (next <= pos || next > length) next = pos + 1u;
        cps[cp_count].value = cp;
        cps[cp_count].byte_start = pos;
        bidi_chars[cp_count] = (FriBidiChar)cp;
        cp_count++;
        pos = next;
    }
    if (cp_count == 0 || cp_count > INT_MAX) {
        free(cps); free(bidi_chars); free(visual_chars); free(logical_to_visual);
        free(visual_to_logical); free(levels); free(runs);
        return cp_count == 0;
    }

    FriBidiParType base_direction = FRIBIDI_PAR_ON;
    FriBidiLevel max_level = fribidi_log2vis(bidi_chars, (FriBidiStrIndex)cp_count,
        &base_direction, visual_chars, logical_to_visual, visual_to_logical, levels);
    if (max_level == 0) {
        for (size_t i = 0; i < cp_count; i++) {
            logical_to_visual[i] = (FriBidiStrIndex)i;
            levels[i] = 0;
        }
    }

    size_t run_count = 0, cp_start = 0, byte_start = 0;
    while (cp_start < cp_count) {
        size_t cluster_end_byte = vl_utf8_grapheme_next(utf8, length, byte_start);
        if (cluster_end_byte <= byte_start || cluster_end_byte > length) cluster_end_byte = cps[cp_start].byte_start + 1u;
        size_t cp_end = cp_start + 1u;
        while (cp_end < cp_count && cps[cp_end].byte_start < cluster_end_byte) cp_end++;
        if (cp_end <= cp_start) cp_end = cp_start + 1u;

        size_t font_index = vl_shape_pick_font(shaper, primary_font, cps, cp_start, cp_end);
        hb_script_t script = vl_shape_cluster_script(cps, cp_start, cp_end);
        uint8_t level = (uint8_t)levels[cp_start];
        size_t visual_order = (size_t)logical_to_visual[cp_start];
        for (size_t i = cp_start + 1u; i < cp_end; i++) {
            size_t v = (size_t)logical_to_visual[i];
            if (v < visual_order) visual_order = v;
        }

        vl_shape_run *run = run_count ? &runs[run_count - 1u] : NULL;
        if (run && run->cp_end == cp_start && run->font_index == font_index &&
            run->script == script && run->level == level) {
            run->cp_end = cp_end;
            run->byte_end = cluster_end_byte;
            if (visual_order < run->visual_order) run->visual_order = visual_order;
        } else {
            run = &runs[run_count++];
            run->byte_start = byte_start;
            run->byte_end = cluster_end_byte;
            run->cp_start = cp_start;
            run->cp_end = cp_end;
            run->font_index = font_index;
            run->visual_order = visual_order;
            run->script = script;
            run->level = level;
        }
        cp_start = cp_end;
        byte_start = cluster_end_byte;
    }

    /* Unicode UAX #9 gives a visual position per logical character.  Reorder
       script/font runs by their minimum visual position, leaving HarfBuzz to
       emit each directional run's glyphs in visual order. */
    for (size_t i = 1; i < run_count; i++) {
        vl_shape_run value = runs[i];
        size_t j = i;
        while (j > 0 && runs[j - 1u].visual_order > value.visual_order) {
            runs[j] = runs[j - 1u];
            j--;
        }
        runs[j] = value;
    }

    size_t glyph_capacity = 0;
    int ok = 1;
    for (size_t i = 0; i < run_count; i++) {
        if (!vl_shape_run_into(shaper, utf8, length, &runs[i], size_px, out, &glyph_capacity)) {
            ok = 0;
            break;
        }
    }
    free(cps); free(bidi_chars); free(visual_chars); free(logical_to_visual);
    free(visual_to_logical); free(levels); free(runs);
    if (!ok) {
        vl_shaped_text_release(out);
        return 0;
    }
    return 1;
}

extern "C" float vl_text_shaper_measure(vl_text_shaper *shaper, const char *utf8, size_t length,
                                         size_t primary_font, float size_px) {
    vl_shaped_text text;
    if (!vl_text_shaper_shape(shaper, utf8, length, primary_font, size_px, &text)) return 0.0f;
    float width = text.advance_x;
    if (width < 0.0f) width = -width;
    vl_shaped_text_release(&text);
    return width;
}

extern "C" void vl_shaped_text_release(vl_shaped_text *text) {
    if (!text) return;
    free(text->glyphs);
    memset(text, 0, sizeof(*text));
}
