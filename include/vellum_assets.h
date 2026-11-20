/*
 * vellum_assets.h — Zero-Dependency Raster Image, WebP, SVG, Sprite Atlas & LRU Cache API
 *
 * Natively decodes PNG, JPEG, WebP (lossy VP8 + lossless VP8L + alpha), SVG (full vector
 * DOM, gradients, clipPaths, masks, CSS styles & dynamic currentColor), GIF, BMP, TGA,
 * and HDR — 100% pure ISO C99 with zero external OS dynamic libraries.
 */

#ifndef VELLUM_ASSETS_H
#define VELLUM_ASSETS_H

#include "vellum.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 1. RAW RGBA8 DECODERS & DIRECT IMAGE LOADERS (PNG, JPEG, WebP, GIF, BMP, SVG)
 * ========================================================================= */

uint8_t    *vl_decode_rgba_mem(const void *data, size_t size, int *out_w, int *out_h);
uint8_t    *vl_decode_rgba_file(const char *filepath, int *out_w, int *out_h);
void        vl_free_rgba(uint8_t *pixels);

ui_image_id vl_image_load_mem(ui_ctx *ctx, const void *data, size_t size, uint32_t flags);
ui_image_id vl_image_load_file(ui_ctx *ctx, const char *filepath, uint32_t flags);
bool        vl_image_save_png(const ui_ctx *ctx, ui_image_id id, const char *filepath);

/* Procedural nine-slice rounded panel texture generator (handy for sci-fi/game frames) */
ui_image_id vl_image_make_9slice_frame(ui_ctx *ctx, int size, float radius, float border_w,
                                       ui_color fill_top, ui_color fill_bot,
                                       ui_color border_col, ui_color inner_glow);

/* ============================================================================
 * 2. STANDALONE W3C SVG PARSER & HI-DPI VECTOR RASTERIZER
 * ========================================================================= */

typedef struct vl_svg vl_svg;

vl_svg     *vl_svg_load_mem(const char *svg_data, size_t len);
vl_svg     *vl_svg_load_file(const char *filepath);
void        vl_svg_destroy(vl_svg *svg);

ui_vec2     vl_svg_size(const vl_svg *svg);

/* Rasterize full document (element_id == NULL) or a specific `#id` symbol to straight RGBA8 */
uint8_t    *vl_svg_rasterize_rgba(const vl_svg *svg, const char *element_id,
                                  int px_w, int px_h, ui_color current_color,
                                  int *out_w, int *out_h);

ui_image_id vl_svg_render_image(ui_ctx *ctx, const vl_svg *svg,
                                int px_w, int px_h, ui_color current_color);

/* ============================================================================
 * 3. SPRITE ATLAS ASSET PACKERS (Pack PNG/JPEG/WebP/SVG into 1 GPU Texture)
 * ========================================================================= */

ui_sprite_id vl_atlas_add_mem(ui_atlas *atlas, const void *data, size_t size);
ui_sprite_id vl_atlas_add_file(ui_atlas *atlas, const char *filepath);
ui_sprite_id vl_atlas_add_svg(ui_atlas *atlas, const char *svg_utf8,
                              int px_w, int px_h, ui_color current_color);

/* ============================================================================
 * 4. LRU IMAGE & DPI-AWARE SVG ASSET CACHE + DECLARATIVE WIDGETS
 * ========================================================================= */

typedef struct vl_asset_cache vl_asset_cache;

typedef struct vl_cache_stats {
    uint32_t entry_count;
    size_t   bytes_used;
    size_t   bytes_budget;
    uint64_t hits;
    uint64_t misses;
    uint64_t evictions;
} vl_cache_stats;

vl_asset_cache *vl_asset_cache_create(ui_ctx *ctx, size_t max_bytes /* 0 = 64 MB default */);
void            vl_asset_cache_destroy(vl_asset_cache *cache);
void            vl_asset_cache_clear(vl_asset_cache *cache);
void            vl_asset_cache_invalidate(vl_asset_cache *cache, const char *key_or_path);
vl_cache_stats  vl_asset_cache_get_stats(const vl_asset_cache *cache);

ui_image_id     vl_cache_image(vl_asset_cache *cache, const char *filepath, uint32_t flags);
ui_image_id     vl_cache_svg_file(vl_asset_cache *cache, const char *filepath,
                                  int px_w, int px_h, ui_color current_color);
ui_image_id     vl_cache_svg_inline(vl_asset_cache *cache, const char *key, const char *svg_utf8,
                                    int px_w, int px_h, ui_color current_color);

/* One-line cached declarative image & resolution-independent SVG widgets */
ui_response     ui_image_file(vl_asset_cache *cache, const char *filepath,
                              ui_size width, ui_size height, ui_object_fit fit, ui_corners radius);
ui_response     ui_svg_file(vl_asset_cache *cache, const char *filepath,
                            float width, float height, ui_color current_color, float dpi_scale);
ui_response     ui_svg_inline(vl_asset_cache *cache, const char *key, const char *svg_utf8,
                              float width, float height, ui_color current_color, float dpi_scale);

#ifdef __cplusplus
}
#endif

#endif /* VELLUM_ASSETS_H */
