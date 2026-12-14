# Assets: Images, SVG, Atlases, and Caching

`vellum_assets.h` adds raster decoding, SVG parsing/rasterization, sprite
atlases, and a byte-budgeted LRU cache. It is optional and links the vendored
PlutoVG, PlutoSVG, and WebP decoder.

- [1. Supported formats](#1-supported-formats)
- [2. Decoding to RGBA8](#2-decoding-to-rgba8)
- [3. Registering images](#3-registering-images)
- [4. Image flags and object fit](#4-image-flags-and-object-fit)
- [5. SVG](#5-svg)
- [6. Sprite atlas](#6-sprite-atlas)
- [7. Asset cache](#7-asset-cache)
- [8. Cached widget helpers](#8-cached-widget-helpers)
- [9. Manual integration](#9-manual-integration)
- [10. Memory ownership](#10-memory-ownership)
- [11. Limitations](#11-limitations)

---

## 1. Supported formats

| Format | Decode | Notes |
| --- | --- | --- |
| PNG | yes | alpha, interlaced, 8/16-bit normalized to RGBA8 |
| JPEG | yes | baseline and progressive |
| WebP | yes | lossy VP8, lossless VP8L, alpha |
| GIF | yes | first frame (static) |
| BMP | yes | common variants |
| TGA | yes | true-color and RLE |
| HDR | yes | Radiance RGBE, tone-mapped to RGBA8 |
| SVG | yes | full vector DOM, gradients, clip paths, masks, CSS, `currentColor` |

Encoding is PNG only (`vl_image_save_png`). There is no JPEG/WebP encoder.

The decoders are vendored C99 code. No libpng, libjpeg, libwebp, or system SVG
library is required.

---

## 2. Decoding to RGBA8

```c
int w = 0, h = 0;
uint8_t *rgba = vl_decode_rgba_file("assets/photo.webp", &w, &h);
if (rgba) {
    /* w*h*4 bytes, straight RGBA8, top-down */
    vl_free_rgba(rgba);
}
```

```c
uint8_t *pixels = vl_decode_rgba_mem(data, size, &w, &h);
vl_free_rgba(pixels);
```

- The returned buffer is caller-owned and must be freed with `vl_free_rgba`.
- Pixels are straight RGBA8, top-down, tightly packed.
- On failure, the function returns `NULL` and may leave `w/h` at 0.
- `vl_decode_rgba_mem` does not keep a reference to the input buffer.

Supported input includes raster formats and SVG (rasterized to a default size).
For SVG with explicit dimensions, use `vl_svg_*` instead.

---

## 3. Registering images

The core keeps a registry of up to `max_images` textures:

```c
ui_image_id id = ui_image_register(ctx, rgba, (uint16_t)w, (uint16_t)h,
                                   UI_IMG_DEFAULT, false);
```

- `borrow_pixels = false` copies the pixels into the context's image storage.
- `borrow_pixels = true` keeps the pointer; the buffer must remain valid and
  unchanged until the image is unregistered or updated.
- Width and height are 16-bit, so the maximum dimension is 65535.
- Returns 0 on failure (invalid context, full table, bad dimensions).

Update and remove:

```c
ui_image_update(ctx, id, new_rgba, new_w, new_h); /* bumps generation */
ui_image_unregister(ctx, id);
```

Query:

```c
ui_image_info_t info;
if (ui_image_info(ctx, id, &info)) {
    printf("%ux%u flags=%u generation=%u\n",
           info.width, info.height, info.flags, info.generation);
}
```

`generation` increments on update. GPU backends use it to invalidate their
texture cache. `pixels` is the context-owned RGBA8 buffer.

`vl_gl_invalidate_image(gl, id)` explicitly evicts a GPU texture.

### Loading helpers

```c
ui_image_id a = vl_image_load_file(ctx, "icon.png", UI_IMG_DEFAULT);
ui_image_id b = vl_image_load_mem(ctx, png_bytes, png_len, UI_IMG_NEAREST);
```

These decode, register, and free the temporary buffer. They return 0 on failure.

### Saving

```c
vl_image_save_png(ctx, id, "out.png");
```

Exports the registered image as PNG. Useful for debugging or generated assets.

### Nine-slice frame generator

```c
ui_image_id frame = vl_image_make_9slice_frame(ctx, 64, 12.0f, 2.0f,
                                              fill_top, fill_bottom,
                                              border_color, inner_glow);
```

Creates a procedural rounded panel texture suitable for `ui_image_9slice`. This
is a hosted API; it allocates through the context.

---

## 4. Image flags and object fit

Flags:

| Flag | Meaning |
| --- | --- |
| `UI_IMG_DEFAULT` | bilinear filtering, straight RGBA8 |
| `UI_IMG_NEAREST` | nearest-neighbor, crisp pixel art |
| `UI_IMG_PREMULTIPLIED` | source pixels are already premultiplied |
| `UI_IMG_REPEAT` | tile UVs instead of clamping |

Object fit (`ui_object_fit`):

| Value | Behavior |
| --- | --- |
| `UI_FIT_FILL` | stretch to the destination box |
| `UI_FIT_CONTAIN` | scale uniformly to fit inside (letterbox) |
| `UI_FIT_COVER` | scale uniformly to cover (center crop) |
| `UI_FIT_NONE` | draw at 1:1 intrinsic texel size, centered |
| `UI_FIT_SCALE_DOWN` | like CONTAIN, never scale above 1.0x |

```c
ui_image_ex(photo,
            .width = UI_FILL,
            .aspect_ratio = 16.0f / 9.0f,
            .fit = UI_FIT_COVER,
            .radius = UI_RADIUS(12.0f));
```

The image widget is documented in [08-widgets.md](08-widgets.md).

---

## 5. SVG

### Parse and inspect

```c
vl_svg *svg = vl_svg_load_file("logo.svg");
if (svg) {
    ui_vec2 size = vl_svg_size(svg);
    /* ... */
    vl_svg_destroy(svg);
}
```

`vl_svg_load_mem(svg_data, len)` parses from memory. The parser is PlutoSVG and
supports:

- paths, shapes, groups, transforms
- linear and radial gradients
- clip paths and masks
- CSS presentation attributes and inline styles
- `currentColor`

It is not a browser SVG engine: scripts, external resources, filters, and
advanced CSS selectors are not supported.

### Rasterize

```c
int w = 0, h = 0;
uint8_t *rgba = vl_svg_rasterize_rgba(svg, NULL, 256, 256,
                                       theme->accent, &w, &h);
```

- `element_id == NULL` rasterizes the whole document.
- `element_id` selects a specific `#id` symbol.
- `px_w`, `px_h` is the target size.
- `current_color` resolves `currentColor`.
- `out_w`, `out_h` receive the actual size.
- The returned buffer is caller-owned; free with `vl_free_rgba`.

Register directly:

```c
ui_image_id id = vl_svg_render_image(ctx, svg, 128, 128, theme->text_primary);
```

This rasterizes and registers in one call. The SVG document can then be destroyed
if you do not need it again.

### Cached SVG widgets

```c
vl_asset_cache *cache = vl_asset_cache_create(ctx, 0);
ui_svg_file(cache, "logo.svg", 32.0f, 32.0f, theme->text_primary, dpi_scale);
ui_svg_inline(cache, "check", svg_source, 16.0f, 16.0f, theme->success, dpi_scale);
```

These rasterize at the DPI-adjusted size, cache by key, and draw through the
image widget. This is the recommended way to use SVG in a running application.

### Atlas

```c
ui_sprite_id sprite = vl_atlas_add_svg(atlas, svg_utf8, 64, 64, theme->accent);
```

Rasterizes into the shared atlas texture.

---

## 6. Sprite atlas

The atlas packs images with a skyline bin packer:

```c
ui_atlas *atlas = ui_atlas_create(ctx, 1024, 1024, UI_IMG_DEFAULT);
ui_sprite_id a = vl_atlas_add_file(atlas, "icons/home.png");
ui_sprite_id b = vl_atlas_add_mem(atlas, png, png_len);
ui_sprite_id c = vl_atlas_add_svg(atlas, svg, 32, 32, theme->accent);

ui_image_id texture = ui_atlas_image(atlas);
ui_uv_rect uv = ui_atlas_uv(atlas, a);
ui_vec2 size = ui_atlas_sprite_size(atlas, a);
int count = ui_atlas_sprite_count(atlas);
float occupancy = ui_atlas_occupancy(atlas);

ui_sprite(atlas, a, UI_PX(24), UI_PX(24), UI_COLOR_WHITE);

ui_atlas_destroy(atlas);
```

- `ui_atlas_create(ctx, width, height, flags)` allocates a shared texture.
- `vl_atlas_add_*` returns a `ui_sprite_id`, or -1 on failure.
- `ui_atlas_uv` returns the normalized UV of a sprite.
- `ui_atlas_sprite_size` returns its pixel size.
- `ui_atlas_sprite_count` and `ui_atlas_occupancy` report packing.
- `ui_sprite` draws the region through the image pipeline.
- `ui_atlas_destroy` unregisters the texture and frees the packer.

The atlas is hosted-only (`#ifndef VELLUM_FREESTANDING`). Use `ui_image` with UV
rectangles in freestanding builds.

### When to use an atlas

Use one when:

- you have many small icons/sprites
- you want fewer texture binds
- your backend benefits from a single upload

Do not use one for large photographs; the atlas wastes memory on unused skyline
space and caps at the texture size.

---

## 7. Asset cache

```c
vl_asset_cache *cache = vl_asset_cache_create(ctx, 0); /* 0 = 64 MB default */
```

The cache is a byte-budgeted LRU for decoded rasters and DPI-sized SVGs.

```c
ui_image_id photo = vl_cache_image(cache, "photo.jpg", UI_IMG_DEFAULT);
ui_image_id logo  = vl_cache_svg_file(cache, "logo.svg", 64, 64, theme->accent);

vl_cache_stats st = vl_asset_cache_get_stats(cache);
printf("entries=%u bytes=%zu/%zu hits=%llu misses=%llu evictions=%llu\n",
       st.entry_count, st.bytes_used, st.bytes_budget,
       (unsigned long long)st.hits, (unsigned long long)st.misses,
       (unsigned long long)st.evictions);
```

API:

| Function | Purpose |
| --- | --- |
| `vl_asset_cache_create(ctx, max_bytes)` | create; 0 means 64 MB |
| `vl_asset_cache_destroy(cache)` | release entries and registry images |
| `vl_asset_cache_clear(cache)` | drop all entries |
| `vl_asset_cache_invalidate(cache, key_or_path)` | drop one entry |
| `vl_asset_cache_get_stats(cache)` | counters |
| `vl_cache_image(cache, path, flags)` | decode or return cached |
| `vl_cache_svg_file(cache, path, w, h, color)` | rasterize or return cached |
| `vl_cache_svg_inline(cache, key, svg, w, h, color)` | same for inline source |

Keys for SVG include the path or key, width, height, and current color. Changing
the theme color rasterizes a new entry; the old one remains until evicted.

Eviction drops the least-recently-used entries until the budget is met. Evicted
images are unregistered; a widget holding the old `ui_image_id` must re-query.

### Lifetime

- The cache owns references to the images it registers.
- `vl_asset_cache_destroy` unregisters them.
- Do not unregister a cached image while the cache still holds it.
- A cache created with `ctx` is tied to that context; destroy it before the
  context.

---

## 8. Cached widget helpers

```c
ui_response ui_image_file(vl_asset_cache *cache, const char *filepath,
                          ui_size width, ui_size height,
                          ui_object_fit fit, ui_corners radius);

ui_response ui_svg_file(vl_asset_cache *cache, const char *filepath,
                        float width, float height,
                        ui_color current_color, float dpi_scale);

ui_response ui_svg_inline(vl_asset_cache *cache, const char *key,
                          const char *svg_utf8,
                          float width, float height,
                          ui_color current_color, float dpi_scale);
```

These combine lookup, decode/rasterize, registration, and the image widget. They
return the image widget's `ui_response`.

```c
ui_svg_file(cache, "icons/star.svg", 24.0f, 24.0f,
            theme->warning, dpi_scale);
```

`dpi_scale` should match the renderer's scale so the SVG is rasterized at the
physical pixel size and stays crisp.

For a file picker, `ui_image_file` and `ui_svg_file` are the simplest path.

---

## 9. Manual integration

If you do not use `install.sh` or CMake, add:

- `backends/vellum_assets.c`
- `third_party/plutovg/source/*.c`
- `third_party/plutosvg/source/plutosvg.c`
- `third_party/webpdec/src/dec/*.c`
- `third_party/webpdec/src/dsp/*.c`
- `third_party/webpdec/src/utils/*.c`

Include paths:

```text
-Iinclude
-Ithird_party/plutovg/include
-Ithird_party/plutosvg/source
-Ithird_party/webpdec
-Ithird_party/webpdec/src
```

Defines:

```text
-DPLUTOVG_BUILD_STATIC
-DPLUTOSVG_BUILD_STATIC
-DHAVE_CONFIG_H
```

Link `-lm`. The CMake `vellum_assets` target does exactly this. The Unix
installer archives the vendored libraries separately; the Windows direct
installer archives them together.

---

## 10. Memory ownership

| Owner | Buffer | Free with |
| --- | --- | --- |
| Caller | `vl_decode_rgba_*`, `vl_svg_rasterize_rgba` | `vl_free_rgba` |
| Context | `ui_image_register(..., borrow=false)` | `ui_image_unregister` |
| Caller | `ui_image_register(..., borrow=true)` | keep alive until unregister |
| Cache | images registered by `vl_cache_*` | `vl_asset_cache_destroy` / eviction |
| Atlas | texture and packer | `ui_atlas_destroy` |
| SVG document | `vl_svg_load_*` | `vl_svg_destroy` |

Do not free a borrowed buffer before unregistering the image. Do not unregister
an image that a cache or atlas still references.

Image IDs are generation-tagged. Reusing an ID after unregister is not
guaranteed; re-query after eviction.

---

## 11. Limitations

- GIF animation is not decoded; only the first frame is returned.
- SVG is static; no SMIL animation or scripting.
- No JPEG/WebP/AVIF encoding.
- 16-bit PNG/HDR are normalized to 8-bit RGBA.
- The atlas is a single texture; very large sheets may exceed GPU limits.
- The cache budget is bytes of decoded RGBA, not compressed source size.
- The cache is not thread-safe. Use it from the UI thread.
- Assets are hosted-only; freestanding builds use the core image registry with
  caller-provided pixels.

Next: [15-building.md](15-building.md).
