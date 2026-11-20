/*
 * Private shaped-text bridge used by the PlutoVG and OpenGL text backends.
 * The public UI/core API remains freestanding C99; this header is a small C ABI
 * around the vendored HarfBuzz (MIT) and FriBidi (LGPL-2.1-or-later) engines.
 */
#ifndef VELLUM_TEXT_SHAPER_H
#define VELLUM_TEXT_SHAPER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct vl_text_shaper vl_text_shaper;

/* The backend font table is shared by HarfBuzz selection and PlutoVG glyph paths. */
enum {
    VL_SHAPE_FONT_INTER_REGULAR = 0,
    VL_SHAPE_FONT_INTER_ITALIC = 1,
    VL_SHAPE_FONT_INTER_MEDIUM = 2,
    VL_SHAPE_FONT_INTER_SEMIBOLD = 3,
    VL_SHAPE_FONT_INTER_BOLD = 4,
    VL_SHAPE_FONT_MONO_REGULAR = 5,
    VL_SHAPE_FONT_MONO_MEDIUM = 6,
    VL_SHAPE_FONT_DEJAVU = 7,
    VL_SHAPE_FONT_NOTO_JP = 8,
    VL_SHAPE_FONT_NOTO_EMOJI = 9,
    VL_SHAPE_FONT_NOTO_DEVANAGARI = 10,
    VL_SHAPE_FONT_COUNT = 11
};

typedef struct vl_shape_font_data {
    const uint8_t *data;
    size_t length;
} vl_shape_font_data;

typedef struct vl_shaped_glyph {
    uint32_t glyph_id;
    uint32_t cluster;      /* UTF-8 byte offset in the original string */
    uint8_t  font_index;   /* Index into the font data passed at creation */
    float    x_advance;
    float    y_advance;
    float    x_offset;
    float    y_offset;
} vl_shaped_glyph;

typedef struct vl_shaped_text {
    vl_shaped_glyph *glyphs;
    size_t glyph_count;
    float advance_x;
    float advance_y;
} vl_shaped_text;

vl_text_shaper *vl_text_shaper_create(const vl_shape_font_data *fonts, size_t font_count);
void vl_text_shaper_destroy(vl_text_shaper *shaper);
int vl_text_shaper_has_glyph(const vl_text_shaper *shaper, size_t font_index, uint32_t codepoint);
int vl_text_shaper_shape(vl_text_shaper *shaper, const char *utf8, size_t length,
                         size_t primary_font, float size_px, vl_shaped_text *out);
float vl_text_shaper_measure(vl_text_shaper *shaper, const char *utf8, size_t length,
                             size_t primary_font, float size_px);
void vl_shaped_text_release(vl_shaped_text *text);

#ifdef __cplusplus
}
#endif
#endif
