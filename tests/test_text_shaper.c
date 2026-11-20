#include "vellum_text_shaper.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

extern const unsigned char vl_font_inter_regular_data[];
extern const unsigned int vl_font_inter_regular_len;
extern const unsigned char vl_font_inter_italic_data[];
extern const unsigned int vl_font_inter_italic_len;
extern const unsigned char vl_font_inter_medium_data[];
extern const unsigned int vl_font_inter_medium_len;
extern const unsigned char vl_font_inter_semibold_data[];
extern const unsigned int vl_font_inter_semibold_len;
extern const unsigned char vl_font_inter_bold_data[];
extern const unsigned int vl_font_inter_bold_len;
extern const unsigned char vl_font_jbmono_regular_data[];
extern const unsigned int vl_font_jbmono_regular_len;
extern const unsigned char vl_font_jbmono_medium_data[];
extern const unsigned int vl_font_jbmono_medium_len;
extern const unsigned char vl_font_dejavu_regular_data[];
extern const unsigned int vl_font_dejavu_regular_len;
extern const unsigned char vl_font_noto_jp_regular_data[];
extern const unsigned int vl_font_noto_jp_regular_len;
extern const unsigned char vl_font_noto_emoji_regular_data[];
extern const unsigned int vl_font_noto_emoji_regular_len;
extern const unsigned char vl_font_noto_devanagari_regular_data[];
extern const unsigned int vl_font_noto_devanagari_regular_len;

static int fail(const char *message) {
    fprintf(stderr, "[FAIL] text shaping: %s\n", message);
    return 1;
}

static int check_shaped_text(vl_text_shaper *shaper, const char *text, size_t length,
                             size_t primary_font, size_t expected_font,
                             int require_rtl_order) {
    vl_shaped_text shaped;
    if (!vl_text_shaper_shape(shaper, text, length, primary_font, 18.0f, &shaped))
        return fail("shape call returned failure");
    if (shaped.glyph_count == 0) {
        vl_shaped_text_release(&shaped);
        return fail("nonempty input produced no glyphs");
    }

    int saw_expected_font = 0;
    int saw_descending_cluster = 0;
    uint32_t previous_cluster = 0;
    float sum_advance = 0.0f;
    for (size_t i = 0; i < shaped.glyph_count; i++) {
        const vl_shaped_glyph *glyph = &shaped.glyphs[i];
        if (glyph->font_index >= VL_SHAPE_FONT_COUNT || glyph->glyph_id == 0 ||
            glyph->cluster >= length) {
            vl_shaped_text_release(&shaped);
            return fail("invalid glyph id, font index, or UTF-8 cluster offset");
        }
        if (glyph->font_index == expected_font) saw_expected_font = 1;
        if (i > 0 && glyph->cluster < previous_cluster) saw_descending_cluster = 1;
        previous_cluster = glyph->cluster;
        sum_advance += glyph->x_advance;
    }
    float measured = vl_text_shaper_measure(shaper, text, length, primary_font, 18.0f);
    if (!saw_expected_font || !isfinite(measured) || measured <= 0.0f ||
        fabsf(fabsf(sum_advance) - measured) > 0.05f) {
        vl_shaped_text_release(&shaped);
        return fail("fallback selection or shaped measurement is inconsistent");
    }
    if (require_rtl_order && !saw_descending_cluster) {
        vl_shaped_text_release(&shaped);
        return fail("RTL glyph clusters were not emitted in visual order");
    }
    vl_shaped_text_release(&shaped);
    return 0;
}

static int check_devanagari_conjunct(vl_text_shaper *shaper) {
    static const char conjunct[] =
        "\xE0\xA4\x95\xE0\xA5\x8D\xE0\xA4\xB7\xE0\xA4\xBF"; /* क्षि */
    vl_shaped_text shaped;
    if (!vl_text_shaper_shape(shaper, conjunct, sizeof(conjunct) - 1u,
                              VL_SHAPE_FONT_INTER_REGULAR, 18.0f, &shaped))
        return fail("Devanagari conjunct shaping failed");
    if (shaped.glyph_count == 0 || shaped.glyph_count >= 4u) {
        vl_shaped_text_release(&shaped);
        return fail("Devanagari conjunct did not form a shaped cluster/ligature");
    }
    for (size_t i = 0; i < shaped.glyph_count; i++) {
        if (shaped.glyphs[i].font_index != VL_SHAPE_FONT_NOTO_DEVANAGARI ||
            shaped.glyphs[i].glyph_id == 0) {
            vl_shaped_text_release(&shaped);
            return fail("Devanagari conjunct used a missing or unexpected fallback glyph");
        }
    }
    float measured = vl_text_shaper_measure(shaper, conjunct, sizeof(conjunct) - 1u,
                                            VL_SHAPE_FONT_INTER_REGULAR, 18.0f);
    if (!isfinite(measured) || measured <= 0.0f || fabsf(measured - shaped.advance_x) > 0.05f) {
        vl_shaped_text_release(&shaped);
        return fail("Devanagari conjunct measurement did not match shaped advance");
    }
    vl_shaped_text_release(&shaped);
    return 0;
}

int main(void) {
    static const char mixed_hebrew[] =
        "abc (\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D), 123";
    static const char devanagari[] =
        "\xE0\xA4\xA8\xE0\xA4\xAE\xE0\xA4\xB8\xE0\xA5\x8D"
        "\xE0\xA4\xA4\xE0\xA5\x87 "
        "\xE0\xA4\x95\xE0\xA5\x8D\xE0\xA4\xB7\xE0\xA4\xBF"; /* नमस्ते क्षि */
    const vl_shape_font_data fonts[VL_SHAPE_FONT_COUNT] = {
        { vl_font_inter_regular_data, vl_font_inter_regular_len },
        { vl_font_inter_italic_data, vl_font_inter_italic_len },
        { vl_font_inter_medium_data, vl_font_inter_medium_len },
        { vl_font_inter_semibold_data, vl_font_inter_semibold_len },
        { vl_font_inter_bold_data, vl_font_inter_bold_len },
        { vl_font_jbmono_regular_data, vl_font_jbmono_regular_len },
        { vl_font_jbmono_medium_data, vl_font_jbmono_medium_len },
        { vl_font_dejavu_regular_data, vl_font_dejavu_regular_len },
        { vl_font_noto_jp_regular_data, vl_font_noto_jp_regular_len },
        { vl_font_noto_emoji_regular_data, vl_font_noto_emoji_regular_len },
        { vl_font_noto_devanagari_regular_data, vl_font_noto_devanagari_regular_len }
    };
    vl_text_shaper *shaper = vl_text_shaper_create(fonts, VL_SHAPE_FONT_COUNT);
    if (!shaper) return fail("could not create shaper from bundled font table");

    if (!vl_text_shaper_has_glyph(shaper, VL_SHAPE_FONT_NOTO_JP, 0x3042u) ||
        !vl_text_shaper_has_glyph(shaper, VL_SHAPE_FONT_NOTO_EMOJI, 0x1F600u) ||
        !vl_text_shaper_has_glyph(shaper, VL_SHAPE_FONT_DEJAVU, 0x0633u) ||
        !vl_text_shaper_has_glyph(shaper, VL_SHAPE_FONT_NOTO_DEVANAGARI, 0x0915u) ||
        !vl_text_shaper_has_glyph(shaper, VL_SHAPE_FONT_NOTO_DEVANAGARI, 0x094Du) ||
        !vl_text_shaper_has_glyph(shaper, VL_SHAPE_FONT_NOTO_DEVANAGARI, 0x093Fu)) {
        vl_text_shaper_destroy(shaper);
        return fail("expected fallback coverage missing from a bundled font");
    }

    if (check_shaped_text(shaper, "office", 6u, VL_SHAPE_FONT_INTER_REGULAR,
                          VL_SHAPE_FONT_INTER_REGULAR, 0) ||
        check_shaped_text(shaper, "\xE3\x81\x82", 3u, VL_SHAPE_FONT_INTER_REGULAR,
                          VL_SHAPE_FONT_NOTO_JP, 0) ||
        check_shaped_text(shaper, "\xF0\x9F\x98\x80", 4u, VL_SHAPE_FONT_INTER_REGULAR,
                          VL_SHAPE_FONT_NOTO_EMOJI, 0) ||
        check_shaped_text(shaper, "\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85", 8u,
                          VL_SHAPE_FONT_INTER_REGULAR, VL_SHAPE_FONT_DEJAVU, 1) ||
        check_shaped_text(shaper, mixed_hebrew, sizeof(mixed_hebrew) - 1u,
                          VL_SHAPE_FONT_INTER_REGULAR, VL_SHAPE_FONT_DEJAVU, 1) ||
        check_shaped_text(shaper, devanagari, sizeof(devanagari) - 1u,
                          VL_SHAPE_FONT_INTER_REGULAR, VL_SHAPE_FONT_NOTO_DEVANAGARI, 0) ||
        check_devanagari_conjunct(shaper)) {
        vl_text_shaper_destroy(shaper);
        return 1;
    }

    vl_text_shaper_destroy(shaper);
    puts("[PASS] HarfBuzz shaping, bidi order, Devanagari conjuncts, fallback fonts, and shaped measurement");
    return 0;
}
