/*
 * vellum_assets.c — Zero-Dependency PNG, JPEG, WebP, GIF, BMP, TGA, SVG & LRU Asset Cache
 *
 * Uses vendored PlutoVG (stb_image + stb_image_write), PlutoSVG (full C99 SVG engine),
 * and BSD-3 libwebp decoder (VP8 + VP8L + ALPH). Zero external shared libraries.
 */

#include "vellum_assets.h"
#include <plutovg.h>
#include <plutosvg.h>

#ifndef VL_NO_WEBP
#include <webp/decode.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ============================================================================
 * INTERNAL PIXEL FORMAT CONVERSION (PlutoVG premul ARGB32 -> Straight RGBA8)
 * ========================================================================= */

static uint8_t *vl_surface_to_rgba8(plutovg_surface_t *surf, int *out_w, int *out_h) {
    if (!surf) return NULL;
    int w = plutovg_surface_get_width(surf);
    int h = plutovg_surface_get_height(surf);
    int stride = plutovg_surface_get_stride(surf);
    if (w <= 0 || h <= 0) return NULL;

    uint8_t *dst = (uint8_t *)malloc((size_t)w * (size_t)h * 4u);
    if (!dst) return NULL;

    const unsigned char *base = plutovg_surface_get_data(surf);
    for (int y = 0; y < h; y++) {
        const uint32_t *srow = (const uint32_t *)(const void *)(base + (size_t)y * (size_t)stride);
        uint8_t *drow = dst + (size_t)y * (size_t)w * 4u;
        for (int x = 0; x < w; x++) {
            uint32_t px = srow[x];
            uint32_t a = (px >> 24) & 0xFFu;
            uint32_t r = (px >> 16) & 0xFFu;
            uint32_t g = (px >> 8)  & 0xFFu;
            uint32_t b =  px        & 0xFFu;
            if (a == 0) {
                drow[0] = drow[1] = drow[2] = drow[3] = 0;
            } else if (a == 255u) {
                drow[0] = (uint8_t)r;
                drow[1] = (uint8_t)g;
                drow[2] = (uint8_t)b;
                drow[3] = 255u;
            } else {
                uint32_t ur = (r * 255u + (a >> 1)) / a;
                uint32_t ug = (g * 255u + (a >> 1)) / a;
                uint32_t ub = (b * 255u + (a >> 1)) / a;
                drow[0] = (uint8_t)(ur > 255u ? 255u : ur);
                drow[1] = (uint8_t)(ug > 255u ? 255u : ug);
                drow[2] = (uint8_t)(ub > 255u ? 255u : ub);
                drow[3] = (uint8_t)a;
            }
            drow += 4;
        }
    }
    if (out_w) *out_w = w;
    if (out_h) *out_h = h;
    return dst;
}

static uint8_t *vl_read_entire_file(const char *path, size_t *out_size) {
    if (out_size) *out_size = 0;
    if (!path || !path[0]) return NULL;
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return NULL; }
    long sz = ftell(fp);
    if (sz <= 0 || sz > 128L * 1024L * 1024L) { fclose(fp); return NULL; }
    rewind(fp);
    uint8_t *buf = (uint8_t *)malloc((size_t)sz + 1u);
    if (!buf) { fclose(fp); return NULL; }
    size_t got = fread(buf, 1u, (size_t)sz, fp);
    fclose(fp);
    if (got != (size_t)sz) { free(buf); return NULL; }
    buf[sz] = '\0';
    if (out_size) *out_size = (size_t)sz;
    return buf;
}

static bool vl_is_webp_magic(const uint8_t *b, size_t n) {
    return n >= 12u &&
           b[0] == 'R' && b[1] == 'I' && b[2] == 'F' && b[3] == 'F' &&
           b[8] == 'W' && b[9] == 'E' && b[10] == 'B' && b[11] == 'P';
}

static bool vl_is_svg_magic(const uint8_t *b, size_t n) {
    size_t i = 0;
    /* Skip UTF-8 BOM + leading whitespace */
    if (n >= 3 && b[0] == 0xEF && b[1] == 0xBB && b[2] == 0xBF) i = 3;
    while (i < n && (b[i] == ' ' || b[i] == '\t' || b[i] == '\r' || b[i] == '\n')) i++;
    if (i + 4 <= n && memcmp(b + i, "<svg", 4) == 0) return true;
    if (i + 5 <= n && (memcmp(b + i, "<?xml", 5) == 0 || memcmp(b + i, "<!DOC", 5) == 0 || memcmp(b + i, "<!--", 4) == 0)) {
        size_t scan = n < 1024u ? n : 1024u;
        for (size_t k = i; k + 4 <= scan; k++) {
            if (b[k] == '<' && b[k+1] == 's' && b[k+2] == 'v' && b[k+3] == 'g') return true;
        }
    }
    return false;
}

/* ============================================================================
 * 1. UNIFIED RASTER & VECTOR DECODER (PNG, JPEG, WebP, GIF, BMP, TGA, HDR, SVG)
 * ========================================================================= */

uint8_t *vl_decode_rgba_mem(const void *data, size_t size, int *out_w, int *out_h) {
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (!data || size == 0) return NULL;
    const uint8_t *bytes = (const uint8_t *)data;

#ifndef VL_NO_WEBP
    /* 1. WebP (VP8 lossy, VP8L lossless, ALPH transparency) */
    if (vl_is_webp_magic(bytes, size)) {
        int w = 0, h = 0;
        if (!WebPGetInfo(bytes, size, &w, &h) || w <= 0 || h <= 0 || w > 16384 || h > 16384)
            return NULL;
        size_t stride = (size_t)w * 4u;
        size_t total  = stride * (size_t)h;
        uint8_t *out  = (uint8_t *)malloc(total);
        if (!out) return NULL;
        if (!WebPDecodeRGBAInto(bytes, size, out, total, (int)stride)) {
            free(out);
            return NULL;
        }
        if (out_w) *out_w = w;
        if (out_h) *out_h = h;
        return out;
    }
#endif

    /* 2. SVG vector document */
    if (vl_is_svg_magic(bytes, size)) {
        plutosvg_document_t *doc = plutosvg_document_load_from_data(
            (const char *)bytes, (int)size, -1.0f, -1.0f, NULL, NULL);
        if (!doc) return NULL;
        plutovg_surface_t *surf = plutosvg_document_render_to_surface(
            doc, NULL, -1, -1, NULL, NULL, NULL);
        plutosvg_document_destroy(doc);
        if (!surf) return NULL;
        uint8_t *rgba = vl_surface_to_rgba8(surf, out_w, out_h);
        plutovg_surface_destroy(surf);
        return rgba;
    }

    /* 3. PNG, JPEG, BMP, GIF, TGA, HDR, PSD, PNM via PlutoVG's stb_image */
    plutovg_surface_t *surf = plutovg_surface_load_from_image_data(bytes, (int)size);
    if (!surf) return NULL;
    uint8_t *rgba = vl_surface_to_rgba8(surf, out_w, out_h);
    plutovg_surface_destroy(surf);
    return rgba;
}

uint8_t *vl_decode_rgba_file(const char *filepath, int *out_w, int *out_h) {
    size_t sz = 0;
    uint8_t *buf = vl_read_entire_file(filepath, &sz);
    if (!buf) return NULL;
    uint8_t *rgba = vl_decode_rgba_mem(buf, sz, out_w, out_h);
    free(buf);
    return rgba;
}

void vl_free_rgba(uint8_t *pixels) {
    free(pixels);
}

ui_image_id vl_image_load_mem(ui_ctx *ctx, const void *data, size_t size, uint32_t flags) {
    if (!ctx) return 0;
    int w = 0, h = 0;
    uint8_t *rgba = vl_decode_rgba_mem(data, size, &w, &h);
    if (!rgba) return 0;
    if (w > 16384 || h > 16384) { free(rgba); return 0; }
    ui_image_id id = ui_image_register(ctx, rgba, (uint16_t)w, (uint16_t)h, flags, false);
    free(rgba);
    return id;
}

ui_image_id vl_image_load_file(ui_ctx *ctx, const char *filepath, uint32_t flags) {
    if (!ctx) return 0;
    int w = 0, h = 0;
    uint8_t *rgba = vl_decode_rgba_file(filepath, &w, &h);
    if (!rgba) return 0;
    if (w > 16384 || h > 16384) { free(rgba); return 0; }
    ui_image_id id = ui_image_register(ctx, rgba, (uint16_t)w, (uint16_t)h, flags, false);
    free(rgba);
    return id;
}

bool vl_image_save_png(const ui_ctx *ctx, ui_image_id id, const char *filepath) {
    if (!ctx || !filepath) return false;
    ui_image_info_t info;
    if (!ui_image_info(ctx, id, &info) || !info.pixels) return false;
    plutovg_surface_t *surf = plutovg_surface_create((int)info.width, (int)info.height);
    if (!surf) return false;
    uint32_t *dst = (uint32_t *)(void *)plutovg_surface_get_data(surf);
    size_t npix = (size_t)info.width * (size_t)info.height;
    for (size_t i = 0; i < npix; i++) {
        uint32_t r = info.pixels[i * 4 + 0];
        uint32_t g = info.pixels[i * 4 + 1];
        uint32_t b = info.pixels[i * 4 + 2];
        uint32_t a = info.pixels[i * 4 + 3];
        uint32_t pr = (r * a + 127u) / 255u;
        uint32_t pg = (g * a + 127u) / 255u;
        uint32_t pb = (b * a + 127u) / 255u;
        dst[i] = (a << 24) | (pr << 16) | (pg << 8) | pb;
    }
    bool ok = plutovg_surface_write_to_png(surf, filepath);
    plutovg_surface_destroy(surf);
    return ok;
}

ui_image_id vl_image_make_9slice_frame(ui_ctx *ctx, int size, float radius, float border_w,
                                       ui_color fill_top, ui_color fill_bot,
                                       ui_color border_col, ui_color inner_glow) {
    if (!ctx || size < 16) return 0;
    plutovg_surface_t *surf = plutovg_surface_create(size, size);
    if (!surf) return 0;
    plutovg_canvas_t *cv = plutovg_canvas_create(surf);
    float s = (float)size;
    float inset = border_w * 0.5f + 1.0f;

    /* Fill body with smooth vertical gradient */
    plutovg_gradient_stop_t stops[2] = {
        { 0.0f, { fill_top.r/255.0f, fill_top.g/255.0f, fill_top.b/255.0f, fill_top.a/255.0f } },
        { 1.0f, { fill_bot.r/255.0f, fill_bot.g/255.0f, fill_bot.b/255.0f, fill_bot.a/255.0f } },
    };
    plutovg_canvas_round_rect(cv, inset, inset, s - inset * 2.0f, s - inset * 2.0f, radius, radius);
    plutovg_canvas_set_linear_gradient(cv, 0, inset, 0, s - inset,
                                       PLUTOVG_SPREAD_METHOD_PAD, stops, 2, NULL);
    plutovg_canvas_fill_preserve(cv);

    /* Outer border + ornate corner bracket ticks */
    plutovg_canvas_set_rgba(cv, border_col.r/255.0f, border_col.g/255.0f,
                            border_col.b/255.0f, border_col.a/255.0f);
    plutovg_canvas_set_line_width(cv, border_w);
    plutovg_canvas_stroke(cv);

    if (inner_glow.a > 0) {
        float g_in = inset + border_w + 1.2f;
        float g_r  = radius > border_w ? radius - border_w : 2.0f;
        plutovg_canvas_round_rect(cv, g_in, g_in, s - g_in * 2.0f, s - g_in * 2.0f, g_r, g_r);
        plutovg_canvas_set_rgba(cv, inner_glow.r/255.0f, inner_glow.g/255.0f,
                                inner_glow.b/255.0f, inner_glow.a/255.0f);
        plutovg_canvas_set_line_width(cv, 1.5f);
        plutovg_canvas_stroke(cv);

        /* Corner decorative rivets (never distort under 9-slice stretch!) */
        float c_off = g_in + 4.5f;
        plutovg_canvas_set_rgba(cv, border_col.r/255.0f, border_col.g/255.0f,
                                border_col.b/255.0f, 0.9f);
        plutovg_canvas_circle(cv, c_off, c_off, 2.0f);
        plutovg_canvas_circle(cv, s - c_off, c_off, 2.0f);
        plutovg_canvas_circle(cv, c_off, s - c_off, 2.0f);
        plutovg_canvas_circle(cv, s - c_off, s - c_off, 2.0f);
        plutovg_canvas_fill(cv);
    }

    plutovg_canvas_destroy(cv);
    int ow = 0, oh = 0;
    uint8_t *rgba = vl_surface_to_rgba8(surf, &ow, &oh);
    plutovg_surface_destroy(surf);
    if (!rgba) return 0;
    ui_image_id id = ui_image_register(ctx, rgba, (uint16_t)ow, (uint16_t)oh, UI_IMG_DEFAULT, false);
    free(rgba);
    return id;
}

/* ============================================================================
 * 2. STANDALONE SVG DOCUMENT PARSER & HI-DPI RASTERIZER
 * ========================================================================= */

struct vl_svg {
    plutosvg_document_t *doc;
    char                *raw_copy; /* Owned copy of UTF-8 SVG source (PlutoSVG parses in-place) */
    size_t               raw_len;
};

vl_svg *vl_svg_load_mem(const char *svg_data, size_t len) {
    if (!svg_data) return NULL;
    if (len == 0) len = strlen(svg_data);
    if (len == 0) return NULL;

    vl_svg *s = (vl_svg *)calloc(1, sizeof(vl_svg));
    if (!s) return NULL;
    s->raw_copy = (char *)malloc(len + 1u);
    if (!s->raw_copy) { free(s); return NULL; }
    memcpy(s->raw_copy, svg_data, len);
    s->raw_copy[len] = '\0';
    s->raw_len = len;

    s->doc = plutosvg_document_load_from_data(s->raw_copy, (int)len, -1.0f, -1.0f, NULL, NULL);
    if (!s->doc) {
        free(s->raw_copy);
        free(s);
        return NULL;
    }
    return s;
}

vl_svg *vl_svg_load_file(const char *filepath) {
    size_t sz = 0;
    uint8_t *buf = vl_read_entire_file(filepath, &sz);
    if (!buf) return NULL;
    vl_svg *s = vl_svg_load_mem((const char *)buf, sz);
    free(buf);
    return s;
}

void vl_svg_destroy(vl_svg *svg) {
    if (!svg) return;
    if (svg->doc) plutosvg_document_destroy(svg->doc);
    free(svg->raw_copy);
    free(svg);
}

ui_vec2 vl_svg_size(const vl_svg *svg) {
    if (!svg || !svg->doc) return (ui_vec2){ 0.0f, 0.0f };
    return (ui_vec2){
        plutosvg_document_get_width(svg->doc),
        plutosvg_document_get_height(svg->doc)
    };
}

uint8_t *vl_svg_rasterize_rgba(const vl_svg *svg, const char *element_id,
                               int px_w, int px_h, ui_color current_color,
                               int *out_w, int *out_h) {
    if (!svg || !svg->doc) return NULL;
    plutovg_color_t cc;
    const plutovg_color_t *cc_ptr = NULL;
    if (current_color.a > 0) {
        plutovg_color_init_rgba8(&cc, current_color.r, current_color.g, current_color.b, current_color.a);
        cc_ptr = &cc;
    }
    int rw = px_w > 0 ? px_w : -1;
    int rh = px_h > 0 ? px_h : -1;
    plutovg_surface_t *surf = plutosvg_document_render_to_surface(
        svg->doc, element_id, rw, rh, cc_ptr, NULL, NULL);
    if (!surf) return NULL;
    uint8_t *rgba = vl_surface_to_rgba8(surf, out_w, out_h);
    plutovg_surface_destroy(surf);
    return rgba;
}

ui_image_id vl_svg_render_image(ui_ctx *ctx, const vl_svg *svg,
                                int px_w, int px_h, ui_color current_color) {
    if (!ctx || !svg) return 0;
    int w = 0, h = 0;
    uint8_t *rgba = vl_svg_rasterize_rgba(svg, NULL, px_w, px_h, current_color, &w, &h);
    if (!rgba) return 0;
    ui_image_id id = ui_image_register(ctx, rgba, (uint16_t)w, (uint16_t)h, UI_IMG_DEFAULT, false);
    free(rgba);
    return id;
}

/* ============================================================================
 * 3. SPRITE ATLAS ASSET PACKERS
 * ========================================================================= */

ui_sprite_id vl_atlas_add_mem(ui_atlas *atlas, const void *data, size_t size) {
    if (!atlas) return -1;
    int w = 0, h = 0;
    uint8_t *rgba = vl_decode_rgba_mem(data, size, &w, &h);
    if (!rgba) return -1;
    ui_sprite_id sid = ui_atlas_add_rgba(atlas, rgba, (uint16_t)w, (uint16_t)h);
    free(rgba);
    return sid;
}

ui_sprite_id vl_atlas_add_file(ui_atlas *atlas, const char *filepath) {
    if (!atlas) return -1;
    int w = 0, h = 0;
    uint8_t *rgba = vl_decode_rgba_file(filepath, &w, &h);
    if (!rgba) return -1;
    ui_sprite_id sid = ui_atlas_add_rgba(atlas, rgba, (uint16_t)w, (uint16_t)h);
    free(rgba);
    return sid;
}

ui_sprite_id vl_atlas_add_svg(ui_atlas *atlas, const char *svg_utf8,
                              int px_w, int px_h, ui_color current_color) {
    if (!atlas || !svg_utf8) return -1;
    vl_svg *doc = vl_svg_load_mem(svg_utf8, 0);
    if (!doc) return -1;
    int w = 0, h = 0;
    uint8_t *rgba = vl_svg_rasterize_rgba(doc, NULL, px_w, px_h, current_color, &w, &h);
    vl_svg_destroy(doc);
    if (!rgba) return -1;
    ui_sprite_id sid = ui_atlas_add_rgba(atlas, rgba, (uint16_t)w, (uint16_t)h);
    free(rgba);
    return sid;
}

/* ============================================================================
 * 4. DOUBLY-LINKED HASHED LRU IMAGE & HI-DPI SVG CACHE
 * ========================================================================= */

typedef struct vl_cache_entry {
    uint64_t               hash;
    char                  *key;
    ui_image_id            img_id;
    size_t                 bytes;
    int                    px_w, px_h;
    uint32_t               color_pack;
    uint32_t               flags;
    struct vl_cache_entry *prev;  /* MRU -> LRU doubly-linked list */
    struct vl_cache_entry *next;
    struct vl_cache_entry *hnext; /* Hash bucket chain */
} vl_cache_entry;

#define VL_CACHE_BUCKETS 128

struct vl_asset_cache {
    ui_ctx         *ctx;
    size_t          budget;
    size_t          used;
    uint32_t        count;
    uint64_t        hits;
    uint64_t        misses;
    uint64_t        evictions;
    vl_cache_entry *mru_head;
    vl_cache_entry *lru_tail;
    vl_cache_entry *buckets[VL_CACHE_BUCKETS];
};

static uint64_t vl_cache_hash(const char *key, int w, int h, uint32_t col, uint32_t flags) {
    uint64_t hv = 14695981039346656037ull;
    for (const unsigned char *p = (const unsigned char *)key; *p; p++) {
        hv = (hv ^ *p) * 1099511628211ull;
    }
    hv = (hv ^ (uint64_t)(uint32_t)w) * 1099511628211ull;
    hv = (hv ^ (uint64_t)(uint32_t)h) * 1099511628211ull;
    hv = (hv ^ (uint64_t)col) * 1099511628211ull;
    hv = (hv ^ (uint64_t)flags) * 1099511628211ull;
    return hv;
}

static uint32_t vl_pack_col(ui_color c) {
    return ((uint32_t)c.a << 24) | ((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | (uint32_t)c.b;
}

static void vl_lru_detach(vl_asset_cache *c, vl_cache_entry *e) {
    if (e->prev) e->prev->next = e->next; else c->mru_head = e->next;
    if (e->next) e->next->prev = e->prev; else c->lru_tail = e->prev;
    e->prev = e->next = NULL;
}

static void vl_lru_push_front(vl_asset_cache *c, vl_cache_entry *e) {
    e->prev = NULL;
    e->next = c->mru_head;
    if (c->mru_head) c->mru_head->prev = e; else c->lru_tail = e;
    c->mru_head = e;
}

static void vl_cache_free_entry(vl_asset_cache *c, vl_cache_entry *e) {
    size_t b = (size_t)(e->hash & (VL_CACHE_BUCKETS - 1));
    vl_cache_entry **pp = &c->buckets[b];
    while (*pp) {
        if (*pp == e) { *pp = e->hnext; break; }
        pp = &(*pp)->hnext;
    }
    vl_lru_detach(c, e);
    if (c->ctx && e->img_id) ui_image_unregister(c->ctx, e->img_id);
    if (c->used >= e->bytes) c->used -= e->bytes; else c->used = 0;
    if (c->count > 0) c->count--;
    free(e->key);
    free(e);
}

vl_asset_cache *vl_asset_cache_create(ui_ctx *ctx, size_t max_bytes) {
    if (!ctx) return NULL;
    vl_asset_cache *c = (vl_asset_cache *)calloc(1, sizeof(vl_asset_cache));
    if (!c) return NULL;
    c->ctx    = ctx;
    c->budget = max_bytes > 0 ? max_bytes : (64u * 1024u * 1024u);
    return c;
}

void vl_asset_cache_clear(vl_asset_cache *c) {
    if (!c) return;
    while (c->mru_head) {
        vl_cache_free_entry(c, c->mru_head);
    }
}

void vl_asset_cache_destroy(vl_asset_cache *c) {
    if (!c) return;
    vl_asset_cache_clear(c);
    free(c);
}

void vl_asset_cache_invalidate(vl_asset_cache *c, const char *key_or_path) {
    if (!c || !key_or_path) return;
    vl_cache_entry *e = c->mru_head;
    while (e) {
        vl_cache_entry *next = e->next;
        if (strcmp(e->key, key_or_path) == 0) {
            vl_cache_free_entry(c, e);
        }
        e = next;
    }
}

vl_cache_stats vl_asset_cache_get_stats(const vl_asset_cache *c) {
    vl_cache_stats st;
    memset(&st, 0, sizeof(st));
    if (!c) return st;
    st.entry_count  = c->count;
    st.bytes_used   = c->used;
    st.bytes_budget = c->budget;
    st.hits         = c->hits;
    st.misses       = c->misses;
    st.evictions    = c->evictions;
    return st;
}

static vl_cache_entry *vl_cache_find(vl_asset_cache *c, const char *key,
                                     int w, int h, uint32_t col, uint32_t flags) {
    uint64_t hv = vl_cache_hash(key, w, h, col, flags);
    vl_cache_entry *e = c->buckets[hv & (VL_CACHE_BUCKETS - 1)];
    while (e) {
        if (e->hash == hv && e->px_w == w && e->px_h == h &&
            e->color_pack == col && e->flags == flags && strcmp(e->key, key) == 0) {
            vl_lru_detach(c, e);
            vl_lru_push_front(c, e);
            c->hits++;
            return e;
        }
        e = e->hnext;
    }
    return NULL;
}

static ui_image_id vl_cache_insert(vl_asset_cache *c, const char *key,
                                   int w, int h, uint32_t col, uint32_t flags,
                                   const uint8_t *rgba, int tex_w, int tex_h) {
    size_t nbytes = (size_t)tex_w * (size_t)tex_h * 4u;
    /* Evict LRU items while over budget (keep at least room for new entry) */
    while (c->lru_tail && c->used + nbytes > c->budget) {
        vl_cache_free_entry(c, c->lru_tail);
        c->evictions++;
    }

    ui_image_id id = ui_image_register(c->ctx, rgba, (uint16_t)tex_w, (uint16_t)tex_h, flags, false);
    if (!id && c->lru_tail) {
        /* Image slot table full: evict oldest slot and retry once */
        vl_cache_free_entry(c, c->lru_tail);
        c->evictions++;
        id = ui_image_register(c->ctx, rgba, (uint16_t)tex_w, (uint16_t)tex_h, flags, false);
    }
    if (!id) return 0;

    size_t klen = strlen(key);
    vl_cache_entry *e = (vl_cache_entry *)calloc(1, sizeof(vl_cache_entry));
    char *kcopy = (char *)malloc(klen + 1u);
    if (!e || !kcopy) {
        free(e); free(kcopy);
        ui_image_unregister(c->ctx, id);
        return 0;
    }
    memcpy(kcopy, key, klen + 1u);
    uint64_t hv = vl_cache_hash(key, w, h, col, flags);
    e->hash = hv; e->key = kcopy; e->img_id = id; e->bytes = nbytes;
    e->px_w = w; e->px_h = h; e->color_pack = col; e->flags = flags;

    size_t b = (size_t)(hv & (VL_CACHE_BUCKETS - 1));
    e->hnext = c->buckets[b];
    c->buckets[b] = e;
    vl_lru_push_front(c, e);
    c->used += nbytes;
    c->count++;
    return id;
}

ui_image_id vl_cache_image(vl_asset_cache *c, const char *filepath, uint32_t flags) {
    if (!c || !filepath || !filepath[0]) return 0;
    vl_cache_entry *hit = vl_cache_find(c, filepath, 0, 0, 0, flags);
    if (hit) return hit->img_id;
    c->misses++;

    int w = 0, h = 0;
    uint8_t *rgba = vl_decode_rgba_file(filepath, &w, &h);
    if (!rgba) return 0;
    ui_image_id id = vl_cache_insert(c, filepath, 0, 0, 0, flags, rgba, w, h);
    free(rgba);
    return id;
}

ui_image_id vl_cache_svg_file(vl_asset_cache *c, const char *filepath,
                              int px_w, int px_h, ui_color current_color) {
    if (!c || !filepath || !filepath[0]) return 0;
    uint32_t cp = vl_pack_col(current_color);
    vl_cache_entry *hit = vl_cache_find(c, filepath, px_w, px_h, cp, 0x535647u);
    if (hit) return hit->img_id;
    c->misses++;

    vl_svg *doc = vl_svg_load_file(filepath);
    if (!doc) return 0;
    int w = 0, h = 0;
    uint8_t *rgba = vl_svg_rasterize_rgba(doc, NULL, px_w, px_h, current_color, &w, &h);
    vl_svg_destroy(doc);
    if (!rgba) return 0;
    ui_image_id id = vl_cache_insert(c, filepath, px_w, px_h, cp, 0x535647u, rgba, w, h);
    free(rgba);
    return id;
}

ui_image_id vl_cache_svg_inline(vl_asset_cache *c, const char *key, const char *svg_utf8,
                                int px_w, int px_h, ui_color current_color) {
    if (!c || !key || !svg_utf8) return 0;
    uint32_t cp = vl_pack_col(current_color);
    vl_cache_entry *hit = vl_cache_find(c, key, px_w, px_h, cp, 0x535649u);
    if (hit) return hit->img_id;
    c->misses++;

    vl_svg *doc = vl_svg_load_mem(svg_utf8, 0);
    if (!doc) return 0;
    int w = 0, h = 0;
    uint8_t *rgba = vl_svg_rasterize_rgba(doc, NULL, px_w, px_h, current_color, &w, &h);
    vl_svg_destroy(doc);
    if (!rgba) return 0;
    ui_image_id id = vl_cache_insert(c, key, px_w, px_h, cp, 0x535649u, rgba, w, h);
    free(rgba);
    return id;
}

ui_response ui_image_file(vl_asset_cache *c, const char *filepath,
                          ui_size width, ui_size height, ui_object_fit fit, ui_corners radius) {
    ui_image_id id = vl_cache_image(c, filepath, UI_IMG_DEFAULT);
    return ui_image_opt(&(ui_image_desc){
        .image = id, .width = width, .height = height, .fit = fit, .radius = radius
    });
}

ui_response ui_svg_file(vl_asset_cache *c, const char *filepath,
                        float width, float height, ui_color current_color, float dpi_scale) {
    float s = dpi_scale > 0.5f ? dpi_scale : 2.0f;
    int pw = (int)ceilf(width * s);
    int ph = (int)ceilf(height * s);
    ui_image_id id = vl_cache_svg_file(c, filepath, pw, ph, current_color);
    return ui_image_opt(&(ui_image_desc){
        .image = id, .width = UI_PX(width), .height = UI_PX(height), .fit = UI_FIT_CONTAIN
    });
}

ui_response ui_svg_inline(vl_asset_cache *c, const char *key, const char *svg_utf8,
                          float width, float height, ui_color current_color, float dpi_scale) {
    float s = dpi_scale > 0.5f ? dpi_scale : 2.0f;
    int pw = (int)ceilf(width * s);
    int ph = (int)ceilf(height * s);
    ui_image_id id = vl_cache_svg_inline(c, key, svg_utf8, pw, ph, current_color);
    return ui_image_opt(&(ui_image_desc){
        .image = id, .width = UI_PX(width), .height = UI_PX(height), .fit = UI_FIT_CONTAIN
    });
}
