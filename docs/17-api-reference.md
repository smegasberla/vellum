# API Reference

This is a lookup index for the public C API. The normative declarations are in
`include/vellum.h`, `vellum_assets.h`, `vellum_gpu.h`, `vellum_backends.h`,
`vellum_platform.h`, and `vellum_standalone.h`. Function names link to the
chapter that explains the behavior.

Version macros:

```c
#define VELLUM_VERSION_MAJOR 1
#define VELLUM_VERSION_MINOR 1
#define VELLUM_VERSION_PATCH 0
#define VELLUM_VERSION_STRING "1.1.0"
```

- [Core types](#core-types)
- [Color, gradients, shadows](#color-gradients-shadows)
- [Themes and accessibility options](#themes-and-accessibility-options)
- [Lifecycle and frames](#lifecycle-and-frames)
- [Input](#input)
- [Queries](#queries)
- [Accessibility](#accessibility)
- [Images and atlases](#images-and-atlases)
- [Inspector, clipboard, arena](#inspector-clipboard-arena)
- [Animation and IDs](#animation-and-ids)
- [Containers](#containers)
- [Typography and icons](#typography-and-icons)
- [Widgets](#widgets)
- [Canvas](#canvas)
- [Charts](#charts)
- [Assets](#assets)
- [Cairo and SDL2](#cairo-and-sdl2)
- [OpenGL and EGL](#opengl-and-egl)
- [Platform](#platform)
- [Standalone](#standalone)
- [Macros](#macros)
- [Enums](#enums)

---

## Core types

```c
typedef struct ui_ctx ui_ctx;
typedef uint64_t ui_id;
typedef uint32_t ui_image_id;   /* 0 = invalid */
typedef int32_t  ui_sprite_id;  /* -1 = failure */

typedef struct ui_vec2 { float x, y; } ui_vec2;
typedef struct ui_rect { float x, y, w, h; } ui_rect;
typedef struct ui_color { uint8_t r, g, b, a; } ui_color;
typedef struct ui_edges { float top, right, bottom, left; } ui_edges;
typedef struct ui_corners { float tl, tr, br, bl; } ui_corners;
```

Important structs, all documented in their chapters:

| Type | Used by |
| --- | --- |
| `ui_config` | `ui_create`, `ui_create_in_memory`, `ui_memory_size` |
| `ui_box_desc` | `ui_box_begin` and all container macros |
| `ui_style` | `ui_box_desc.cls` |
| `ui_state_style` | `ui_box_desc.hover/active/focus` |
| `ui_response` | interactive containers, inputs, images |
| `ui_text_desc` | `ui_text_opt`, `ui_text_ex` |
| `ui_button_desc` | `ui_button_opt`, `ui_button_ex` |
| `ui_input_desc` | `ui_input_opt`, `ui_textarea_opt`, `ui_input_ex` |
| `ui_slider_desc` | `ui_slider_opt`, `ui_slider_ex` |
| `ui_select_desc` | `ui_select_opt`, `ui_select_ex` |
| `ui_table_col` | `ui_table_begin` |
| `ui_modal_desc` | `ui_modal_begin`, `UI_MODAL` |
| `ui_cmd_action` | `ui_command_palette` |
| `ui_image_desc` | `ui_image_opt`, `ui_image_ex` |
| `ui_chart_series` | `ui_line_chart` |
| `ui_donut_slice` | `ui_donut_chart` |
| `ui_canvas` | `ui_canvas_begin*` |
| `ui_path_op` | `ui_canvas_path*`, `ui_build_ring_segment` |
| `ui_accessible_node` | `ui_accessibility_node_at/find` |
| `ui_accessible_semantics` | `ui_accessibility_set*` |

`ui_cmd_list` and `ui_cmd` are backend-facing; see [12-backends.md](12-backends.md).

---

## Color, gradients, shadows

| Function | Description |
| --- | --- |
| `ui_color ui_hex(uint32_t rgb)` | opaque RGB |
| `ui_color ui_hexa(uint32_t rgba)` | RGBA with alpha byte |
| `ui_color ui_hsl(float h_deg, float s_01, float l_01, float a_01)` | HSL to RGB |
| `ui_color ui_alpha(ui_color c, float alpha_01)` | replace alpha |
| `ui_color ui_mix(ui_color a, ui_color b, float t)` | linear mix |
| `ui_color ui_lighten(ui_color c, float amount_01)` | toward white |
| `ui_color ui_darken(ui_color c, float amount_01)` | toward black |
| `ui_color ui_contrast_text(ui_color bg)` | black or white foreground |
| `bool ui_color_eq(ui_color a, ui_color b)` | exact equality |
| `ui_gradient ui_linear_gradient(float angle_deg, ui_color from, ui_color to)` | two-stop linear |
| `ui_gradient ui_linear_gradient3(float angle_deg, ui_color c0, float mid_pos, ui_color c1, ui_color c2)` | three-stop linear |
| `ui_gradient ui_radial_gradient(ui_color inner, ui_color outer)` | radial |
| `ui_shadow ui_shadow_make(float ox, float oy, float blur, float spread, ui_color color)` | ambient/key shadow |
| `ui_shadow ui_shadow_glow(ui_color color, float blur, float spread)` | accent glow |
| `ui_inset_shadow ui_shadow_inset(float ox, float oy, float blur, float spread, ui_color color)` | inner shadow |

Types: `ui_gradient`, `ui_gradient_stop`, `ui_border`, `ui_shadow`, `ui_inset_shadow`, `ui_dash`, `ui_blend_mode`.

---

## Themes and accessibility options

| Function | Description |
| --- | --- |
| `ui_theme ui_theme_make(ui_theme_preset preset)` | build a theme value |
| `void ui_theme_apply_accent(ui_theme *theme, ui_color accent)` | derive accent family |
| `void ui_theme_apply_radius(ui_theme *theme, float radius_scale)` | scale radii, clamped 0..2 |
| `const ui_theme *ui_get_theme(void)` | active theme |
| `ui_theme *ui_get_theme_mut(void)` | mutable active theme |
| `void ui_set_theme(ui_theme theme)` | copy a theme |
| `void ui_set_theme_preset(ui_theme_preset preset)` | switch preset, preserve radius scale |
| `void ui_set_accessibility_options(ui_ctx *ctx, ui_accessibility_options options)` | high contrast, reduced motion, text scale |
| `ui_accessibility_options ui_get_accessibility_options(const ui_ctx *ctx)` | read options |
| `float ui_r(float base_radius)` | scale by `radius_scale` |

See [05-styling.md](05-styling.md), [06-animation.md](06-animation.md), and
[11-accessibility.md](11-accessibility.md).

---

## Lifecycle and frames

| Function | Description |
| --- | --- |
| `size_t ui_memory_size(const ui_config *cfg)` | bytes needed for a context |
| `ui_ctx *ui_create_in_memory(void *buffer, size_t buffer_size, const ui_config *cfg)` | caller-owned context |
| `ui_ctx *ui_create(const ui_config *cfg)` | hosted allocation; not freestanding |
| `void ui_destroy(ui_ctx *ctx)` | destroy a hosted context |
| `void ui_set_context(ui_ctx *ctx)` | install the global context |
| `ui_ctx *ui_get_context(void)` | current global context |
| `void ui_begin_frame(ui_ctx *ctx, float viewport_w, float viewport_h, float dt)` | latch input, reset the frame |
| `ui_cmd_list ui_end_frame(ui_ctx *ctx)` | finish layout, return commands |

`ui_create`/`ui_destroy` are compiled out with `VELLUM_FREESTANDING`.

---

## Input

| Function | Description |
| --- | --- |
| `void ui_input_mouse_move(ui_ctx *ctx, float x, float y)` | pointer position |
| `void ui_input_mouse_button(ui_ctx *ctx, ui_mouse_button btn, bool down)` | press/release |
| `void ui_input_scroll(ui_ctx *ctx, float dx, float dy)` | wheel/scroll |
| `void ui_input_key(ui_ctx *ctx, ui_key key, bool down, uint32_t mods)` | key event |
| `void ui_input_text(ui_ctx *ctx, const char *utf8)` | printable UTF-8 |
| `void ui_input_ime_preedit(ui_ctx *ctx, const char *utf8, size_t cursor_byte, size_t selection_len_bytes)` | IME preedit |
| `void ui_input_ime_commit(ui_ctx *ctx, const char *utf8)` | commit composition |
| `void ui_input_ime_cancel(ui_ctx *ctx)` | cancel composition |
| `bool ui_text_input_caret_rect(const ui_ctx *ctx, ui_rect *out_rect)` | caret rect for IME UI |
| `void ui_input_modifiers(ui_ctx *ctx, uint32_t mods)` | modifier state |
| `void ui_input_touch(ui_ctx *ctx, int64_t touch_id, ui_touch_phase phase, float x, float y)` | touch point |
| `void ui_input_pinch(ui_ctx *ctx, float cx, float cy, float scale_delta, float rotate_delta_rad)` | pinch/twist |
| `void ui_input_drag_hover(ui_ctx *ctx, bool active, float x, float y)` | OS drag hover; call before other drag input |
| `void ui_input_drop_file(ui_ctx *ctx, const char *path, float x, float y)` | file drop |

See [10-input-interaction.md](10-input-interaction.md).

---

## Queries

| Function | Description |
| --- | --- |
| `ui_cursor ui_get_cursor(const ui_ctx *ctx)` | requested cursor |
| `ui_stats ui_get_stats(const ui_ctx *ctx)` | frame counters |
| `bool ui_wants_keyboard(const ui_ctx *ctx)` | IME/soft keyboard |
| `ui_vec2 ui_mouse_pos(void)` | latched pointer |
| `bool ui_key_pressed(ui_key key)` | key pressed this frame |
| `uint32_t ui_modifiers(void)` | latched modifiers |
| `ui_gesture ui_get_gesture(void)` | global gesture |
| `ui_gesture ui_gesture_in_rect(ui_rect rect)` | gesture inside rect |
| `bool ui_is_drag_hovering(void)` | OS drag active |
| `ui_vec2 ui_drag_hover_pos(void)` | OS drag position |
| `const char *const *ui_dropped_files(int *out_count)` | dropped files |
| `const char *const *ui_dropped_files_in_rect(ui_rect rect, int *out_count)` | dropped files in rect |
| `bool ui_point_in_node(ui_id id, float x, float y)` | hit test by ID |
| `bool ui_point_in_node_str(const char *id, float x, float y)` | hit test by string ID |
| `void ui_set_clipboard(const char *text)` | set clipboard |
| `const char *ui_get_clipboard(void)` | get clipboard |
| `const char *ui_fmt(const char *fmt, ...)` | frame-arena format |
| `const char *ui_vfmt(const char *fmt, va_list ap)` | frame-arena format |
| `void *ui_frame_alloc(size_t size, size_t align)` | frame-arena allocation |
| `float ui_time(void)` | animation time |
| `ui_rect ui_lookup_rect(ui_id id)` | resolved rect |
| `ui_rect ui_lookup_rect_str(const char *id)` | resolved rect by string |
| `ui_vec2 ui_measure_text_ex(const char *text, ui_font_family family, float size, ui_font_weight weight, float letter_spacing)` | measure one line |

---

## Accessibility

| Function | Description |
| --- | --- |
| `uint32_t ui_accessibility_node_count(const ui_ctx *ctx)` | snapshot size |
| `bool ui_accessibility_node_at(const ui_ctx *ctx, uint32_t accessible_index, ui_accessible_node *out_node)` | read by index |
| `bool ui_accessibility_find(const ui_ctx *ctx, ui_id id, ui_accessible_node *out_node)` | find by ID |
| `void ui_accessibility_set_last(ui_accessible_semantics semantics)` | attach to last node |
| `void ui_accessibility_set(ui_ctx *ctx, ui_id id, ui_accessible_semantics semantics)` | attach by ID |
| `bool ui_accessibility_focus(ui_ctx *ctx, ui_id id)` | focus programmatically |
| `bool ui_accessibility_perform_action(ui_ctx *ctx, ui_id id, ui_accessible_action action, float value)` | perform action |
| `bool ui_accessibility_set_text(ui_ctx *ctx, ui_id id, const char *utf8)` | replace text |

See [11-accessibility.md](11-accessibility.md).

---

## Images and atlases

| Function | Description |
| --- | --- |
| `ui_image_id ui_image_register(ui_ctx *ctx, const uint8_t *rgba8, uint16_t w, uint16_t h, uint32_t flags, bool borrow_pixels)` | register RGBA8 |
| `bool ui_image_update(ui_ctx *ctx, ui_image_id id, const uint8_t *rgba8, uint16_t w, uint16_t h)` | update and bump generation |
| `void ui_image_unregister(ui_ctx *ctx, ui_image_id id)` | remove |
| `bool ui_image_info(const ui_ctx *ctx, ui_image_id id, ui_image_info_t *out_info)` | read info |
| `ui_atlas *ui_atlas_create(ui_ctx *ctx, uint16_t width, uint16_t height, uint32_t flags)` | create atlas (hosted) |
| `void ui_atlas_destroy(ui_atlas *atlas)` | destroy |
| `ui_sprite_id ui_atlas_add_rgba(ui_atlas *atlas, const uint8_t *rgba8, uint16_t w, uint16_t h)` | pack RGBA |
| `ui_image_id ui_atlas_image(const ui_atlas *atlas)` | atlas texture ID |
| `ui_uv_rect ui_atlas_uv(const ui_atlas *atlas, ui_sprite_id sprite)` | sprite UV |
| `ui_vec2 ui_atlas_sprite_size(const ui_atlas *atlas, ui_sprite_id sprite)` | sprite size |
| `int ui_atlas_sprite_count(const ui_atlas *atlas)` | packed count |
| `float ui_atlas_occupancy(const ui_atlas *atlas)` | occupancy 0..1 |
| `void ui_set_inspector(ui_ctx *ctx, bool enabled)` | toggle DevTools |
| `bool ui_get_inspector(const ui_ctx *ctx)` | read DevTools |
| `void ui_toggle_inspector(ui_ctx *ctx)` | flip DevTools (F12) |

The atlas functions are `#ifndef VELLUM_FREESTANDING`.

---

## Inspector, clipboard, arena

Covered in the query table. The inspector draws margins, padding, content boxes,
and IDs over the frame. F12 toggles it.

---

## Animation and IDs

| Function | Description |
| --- | --- |
| `float ui_ease_eval(ui_ease ease, float t)` | evaluate easing |
| `float ui_animate(const char *id, float target, float duration_sec)` | retained cubic transition |
| `float ui_spring(const char *id, float target, float stiffness, float damping)` | retained damped spring |
| `ui_color ui_animate_color(const char *id, ui_color target, float duration_sec)` | retained color transition |
| `ui_id ui_hash_id(const char *str)` | FNV-1a hash |
| `void ui_push_id(const char *str)` | push scope |
| `void ui_push_id_int(int index)` | push integer scope |
| `void ui_pop_id(void)` | pop scope |

See [06-animation.md](06-animation.md) and [03-architecture.md](03-architecture.md).

---

## Containers

| Function | Description |
| --- | --- |
| `ui_response ui_box_begin(const ui_box_desc *desc)` | default column |
| `ui_response ui_row_begin(const ui_box_desc *desc)` | row |
| `ui_response ui_col_begin(const ui_box_desc *desc)` | column |
| `ui_response ui_grid_begin(const ui_box_desc *desc)` | explicit grid |
| `ui_response ui_grid_cols_begin(uint8_t equal_cols, const ui_box_desc *desc)` | equal-column grid |
| `void ui_box_end(void)` | close any container |
| `ui_response ui_scroll_begin(const char *id, const ui_box_desc *desc)` | scroll container |
| `void ui_scroll_end(void)` | close scroll |
| `void ui_scroll_set(const char *id, float scroll_y)` | set scroll offset |
| `float ui_scroll_get(const char *id)` | read scroll offset |
| `ui_virtual_range ui_virtual_list_begin(const char *id, int item_count, float item_height, float viewport_height)` | fixed-height window |
| `void ui_virtual_list_end(ui_virtual_range range)` | finish window |
| `void ui_spacer(void)` | flexible space |
| `void ui_gap_box(float px)` | explicit gap |
| `void ui_divider(void)` | horizontal divider |
| `void ui_vdivider(float height)` | vertical divider |
| `void ui_divider_label(const char *label)` | labeled divider |
| `ui_response ui_card_begin(const ui_box_desc *overrides)` | card surface |

`ui_virtual_range` has `start` and `end` fields.

See [04-layout.md](04-layout.md).

---

## Typography and icons

| Function | Description |
| --- | --- |
| `void ui_text_opt(const ui_text_desc *desc)` | styled text |
| `void ui_text_selectable(const char *id, const char *text)` | selectable text |
| `void ui_text(const char *text)` | body text |
| `void ui_text_muted(const char *text)` | muted body |
| `void ui_text_small(const char *text, ui_color color)` | small caption |
| `void ui_h1(const char *text)` | heading 1 |
| `void ui_h2(const char *text)` | heading 2 |
| `void ui_h3(const char *text)` | heading 3 |
| `void ui_h4(const char *text)` | heading 4 |
| `void ui_label(const char *text)` | form label |
| `void ui_code(const char *text)` | monospace pill |
| `void ui_kbd(const char *shortcut)` | keycap |
| `void ui_icon(ui_icon_id icon, float size, ui_color color)` | vector icon |

See [07-typography-icons.md](07-typography-icons.md).

---

## Widgets

### Actions and identity

| Function | Description |
| --- | --- |
| `bool ui_button(const char *label)` | primary button |
| `bool ui_button_opt(const ui_button_desc *desc)` | full button |
| `bool ui_icon_button(const char *id, ui_icon_id icon, ui_btn_variant variant, const char *tooltip)` | icon button |
| `void ui_badge(const char *text, ui_variant variant)` | badge |
| `void ui_status_badge(const char *text, ui_variant variant)` | badge with dot |
| `bool ui_tag(const char *id, const char *label, ui_variant variant, bool dismissible)` | tag, returns dismissed |
| `void ui_avatar(const char *initials, float size, ui_color bg, int status)` | initials avatar |
| `bool ui_color_swatch(const char *id, ui_color color, float size, bool selected)` | color swatch |

### Inputs and choices

| Function | Description |
| --- | --- |
| `ui_response ui_input_opt(const ui_input_desc *desc)` | text input |
| `ui_response ui_input(const char *id, char *buf, size_t cap, const char *placeholder)` | positional input |
| `ui_response ui_textarea_opt(const ui_input_desc *desc)` | multiline input |
| `ui_response ui_textarea(const char *id, char *buf, size_t cap, const char *placeholder, float height)` | positional textarea |
| `bool ui_checkbox(const char *id, const char *label, bool *checked)` | checkbox |
| `bool ui_switch(const char *id, const char *label, bool *on)` | switch |
| `bool ui_switch_card(const char *id, const char *title, const char *subtitle, bool *on)` | settings card switch |
| `bool ui_radio(const char *id, const char *label, int *value, int option_value)` | radio |
| `bool ui_slider_opt(const ui_slider_desc *desc)` | slider |
| `bool ui_slider(const char *id, float *value, float min, float max)` | positional slider |
| `bool ui_range_slider(const char *id, float *low, float *high, float min, float max, const char *fmt)` | dual handle |
| `bool ui_stepper(const char *id, int *value, int min, int max, int step)` | numeric stepper |
| `bool ui_select_opt(const ui_select_desc *desc)` | dropdown |
| `bool ui_select(const char *id, int *selected, const char *const *items, int count)` | positional select |

### Navigation and disclosure

| Function | Description |
| --- | --- |
| `bool ui_tabs(const char *id, int *active, const char *const *labels, int count, ui_tab_style style)` | tabs |
| `bool ui_sidebar_item(const char *id, ui_icon_id icon, const char *label, bool active, const char *badge)` | sidebar row |
| `int ui_breadcrumb(const char *const *items, int count)` | clicked index or -1 |
| `bool ui_accordion_begin(const char *id, const char *title, bool *open)` | accordion header/body |
| `void ui_accordion_end(void)` | close open accordion |
| `bool ui_tree_node(const char *id, const char *label, ui_icon_id icon, int depth, bool is_leaf, bool *open, bool selected)` | tree row |

### Feedback and overlays

| Function | Description |
| --- | --- |
| `void ui_progress(const char *id, float value_01, float height, ui_color color)` | progress bar |
| `void ui_progress_ring(const char *id, float value_01, float diameter, float thickness, ui_color color, const char *center_text)` | ring |
| `void ui_spinner(float size, ui_color color)` | indeterminate spinner |
| `void ui_alert(ui_variant variant, const char *title, const char *message)` | alert |
| `void ui_tooltip(const char *text)` | tooltip on last widget |
| `bool ui_modal_begin(const ui_modal_desc *desc)` | modal visible |
| `void ui_modal_end(void)` | close modal |
| `void ui_toast(ui_variant variant, const char *title, const char *message)` | toast |
| `int ui_command_palette(const char *id, bool *open, const ui_cmd_action *actions, int count)` | Ctrl/Cmd+K palette |

### Tables and images

| Function | Description |
| --- | --- |
| `void ui_table_begin(const char *id, const ui_table_col *cols, int col_count)` | start table |
| `bool ui_table_header(int *sort_col, bool *sort_asc)` | header; true if sort changed |
| `bool ui_table_row_begin(int row_index, bool selected)` | row; true if clicked |
| `void ui_table_cell_begin(int col_index)` | cell open |
| `void ui_table_cell_end(void)` | cell close |
| `void ui_table_row_end(void)` | row close |
| `void ui_table_end(void)` | table close |
| `ui_response ui_image_opt(const ui_image_desc *desc)` | image |
| `ui_response ui_image(ui_image_id image, ui_size width, ui_size height, ui_object_fit fit)` | simple image |
| `ui_response ui_image_9slice(ui_image_id image, ui_9slice nine, ui_size width, ui_size height, ui_color tint)` | nine-slice |
| `ui_response ui_sprite(const ui_atlas *atlas, ui_sprite_id sprite, ui_size width, ui_size height, ui_color tint)` | atlas sprite (hosted) |
| `int ui_drop_zone(const char *id, ui_size width, ui_size height, const char *title, const char *subtitle, const char *const **out_files)` | file drop target |

See [08-widgets.md](08-widgets.md).

---

## Canvas

| Function | Description |
| --- | --- |
| `ui_canvas ui_canvas_begin(const char *id, ui_size width, ui_size height)` | screen-space canvas |
| `ui_canvas ui_canvas_begin_ex(const char *id, ui_size width, ui_size height, bool clip, ui_cursor cursor)` | local-space canvas |
| `void ui_canvas_end(void)` | close canvas |
| `void ui_canvas_rect(ui_rect rect, ui_corners radius, ui_color color)` | filled rect |
| `void ui_canvas_rect_grad(ui_rect rect, ui_corners radius, ui_gradient grad)` | gradient rect |
| `void ui_canvas_border(ui_rect rect, ui_corners radius, float width, ui_color color)` | border |
| `void ui_canvas_shadow(ui_rect rect, ui_corners radius, ui_shadow shadow)` | drop shadow |
| `void ui_canvas_inset_shadow(ui_rect rect, ui_corners radius, ui_inset_shadow shadow)` | inset shadow |
| `void ui_canvas_backdrop_blur(ui_rect rect, ui_corners radius, float blur_px, float saturate, ui_color tint)` | backdrop blur |
| `void ui_canvas_backdrop_blur_ex(ui_rect rect, ui_corners radius, float blur_px, float saturate, float refraction_px, ui_color tint)` | blur with refraction |
| `void ui_canvas_blend_push(ui_blend_mode mode)` | push blend |
| `void ui_canvas_blend_pop(void)` | pop blend |
| `void ui_canvas_glow(float cx, float cy, float radius, ui_color color)` | radial glow |
| `void ui_canvas_border_dashed(ui_rect rect, ui_corners radius, float width, ui_color color, ui_dash dash)` | dashed border |
| `void ui_canvas_line(float x0, float y0, float x1, float y1, float width, ui_color color)` | line |
| `void ui_canvas_line_dashed(float x0, float y0, float x1, float y1, float width, ui_color color, ui_dash dash)` | dashed line |
| `void ui_canvas_circle(float cx, float cy, float r, ui_color fill, float stroke_w, ui_color stroke)` | circle |
| `void ui_canvas_arc(float cx, float cy, float r, float a0, float a1, float width, ui_color color, bool round_cap)` | arc |
| `void ui_canvas_arc_dashed(float cx, float cy, float r, float a0, float a1, float width, ui_color color, bool round_cap, ui_dash dash)` | dashed arc |
| `void ui_canvas_path(const ui_path_op *ops, uint32_t count, float stroke_w, ui_color color, bool filled)` | vector path |
| `void ui_canvas_path_dashed(const ui_path_op *ops, uint32_t count, float stroke_w, ui_color color, ui_line_cap cap, ui_dash dash)` | dashed path |
| `void ui_canvas_path_grad(const ui_path_op *ops, uint32_t count, ui_gradient grad, ui_rect bounds)` | gradient path |
| `float ui_path_length(const ui_path_op *ops, uint32_t count)` | exact path length |
| `void ui_canvas_image(ui_image_id image, ui_rect rect, ui_corners radius, ui_color tint)` | image |
| `void ui_canvas_image_uv(ui_image_id image, ui_rect rect, ui_uv_rect uv, ui_corners radius, ui_color tint)` | UV image |
| `void ui_canvas_image_9slice(ui_image_id image, ui_rect rect, ui_9slice nine, ui_color tint)` | nine-slice |
| `void ui_canvas_clip_rect(ui_rect rect, ui_corners radius)` | rect clip |
| `void ui_canvas_clip_path(const ui_path_op *ops, uint32_t count)` | path clip |
| `void ui_canvas_clip_pop(void)` | pop clip |
| `void ui_canvas_transform_push(float origin_x, float origin_y, float scale, float rotate_deg)` | push transform |
| `void ui_canvas_transform_pop(void)` | pop transform |
| `void ui_canvas_text(float x, float y, const char *text, float size, ui_font_weight weight, ui_color color)` | text |
| `void ui_canvas_text_ex(float x, float y, const char *text, ui_font_family family, float size, ui_font_weight weight, float letter_spacing, ui_color color)` | text with family |
| `void ui_canvas_text_centered(float cx, float cy, const char *text, ui_font_family family, float size, ui_font_weight weight, float letter_spacing, ui_color color)` | centered text |
| `uint32_t ui_build_ring_segment(ui_path_op *out_ops, uint32_t max_ops, float cx, float cy, float r_inner, float r_outer, float a0, float a1, float corner_r)` | build ring path |
| `void ui_canvas_ring_segment(float cx, float cy, float r_inner, float r_outer, float a0, float a1, float corner_r, ui_color fill, float stroke_w, ui_color stroke)` | draw ring |

See [09-data-visualization.md](09-data-visualization.md).

---

## Charts

| Function | Description |
| --- | --- |
| `void ui_line_chart(const char *id, const ui_chart_series *series, int series_count, const char *const *labels, int point_count, float height, const char *value_prefix, const char *value_suffix)` | multi-series spline chart |
| `void ui_bar_chart(const char *id, const float *values, const char *const *labels, int count, float height, ui_color bar_color, const char *value_suffix)` | bar chart |
| `void ui_donut_chart(const char *id, const ui_donut_slice *slices, int count, float diameter, float thickness, const char *center_title, const char *center_subtitle)` | donut chart |
| `void ui_sparkline(const char *id, const float *values, int count, float width, float height, ui_color color)` | compact trend line |

`ui_chart_series` fields: `name`, `values`, `color`, `area_fill`.
`ui_donut_slice` fields: `label`, `value`, `color`.

See [09-data-visualization.md](09-data-visualization.md).

---

## Assets

Header: `include/vellum_assets.h`. All are hosted-only in practice.

### Decoders and registration

| Function | Description |
| --- | --- |
| `uint8_t *vl_decode_rgba_mem(const void *data, size_t size, int *out_w, int *out_h)` | decode to RGBA8 |
| `uint8_t *vl_decode_rgba_file(const char *filepath, int *out_w, int *out_h)` | decode file |
| `void vl_free_rgba(uint8_t *pixels)` | free decoded pixels |
| `ui_image_id vl_image_load_mem(ui_ctx *ctx, const void *data, size_t size, uint32_t flags)` | decode + register |
| `ui_image_id vl_image_load_file(ui_ctx *ctx, const char *filepath, uint32_t flags)` | load + register |
| `bool vl_image_save_png(const ui_ctx *ctx, ui_image_id id, const char *filepath)` | save PNG |
| `ui_image_id vl_image_make_9slice_frame(ui_ctx *ctx, int size, float radius, float border_w, ui_color fill_top, ui_color fill_bot, ui_color border_col, ui_color inner_glow)` | procedural frame |

### SVG

| Function | Description |
| --- | --- |
| `vl_svg *vl_svg_load_mem(const char *svg_data, size_t len)` | parse memory |
| `vl_svg *vl_svg_load_file(const char *filepath)` | parse file |
| `void vl_svg_destroy(vl_svg *svg)` | free document |
| `ui_vec2 vl_svg_size(const vl_svg *svg)` | intrinsic size |
| `uint8_t *vl_svg_rasterize_rgba(const vl_svg *svg, const char *element_id, int px_w, int px_h, ui_color current_color, int *out_w, int *out_h)` | rasterize |
| `ui_image_id vl_svg_render_image(ui_ctx *ctx, const vl_svg *svg, int px_w, int px_h, ui_color current_color)` | rasterize + register |

### Atlas

| Function | Description |
| --- | --- |
| `ui_sprite_id vl_atlas_add_mem(ui_atlas *atlas, const void *data, size_t size)` | pack memory image |
| `ui_sprite_id vl_atlas_add_file(ui_atlas *atlas, const char *filepath)` | pack file |
| `ui_sprite_id vl_atlas_add_svg(ui_atlas *atlas, const char *svg_utf8, int px_w, int px_h, ui_color current_color)` | pack SVG |

### Cache

| Function | Description |
| --- | --- |
| `vl_asset_cache *vl_asset_cache_create(ui_ctx *ctx, size_t max_bytes)` | create; 0 = 64 MB |
| `void vl_asset_cache_destroy(vl_asset_cache *cache)` | destroy |
| `void vl_asset_cache_clear(vl_asset_cache *cache)` | clear entries |
| `void vl_asset_cache_invalidate(vl_asset_cache *cache, const char *key_or_path)` | drop one |
| `vl_cache_stats vl_asset_cache_get_stats(const vl_asset_cache *cache)` | counters |
| `ui_image_id vl_cache_image(vl_asset_cache *cache, const char *filepath, uint32_t flags)` | cached raster |
| `ui_image_id vl_cache_svg_file(vl_asset_cache *cache, const char *filepath, int px_w, int px_h, ui_color current_color)` | cached SVG file |
| `ui_image_id vl_cache_svg_inline(vl_asset_cache *cache, const char *key, const char *svg_utf8, int px_w, int px_h, ui_color current_color)` | cached inline SVG |
| `ui_response ui_image_file(vl_asset_cache *cache, const char *filepath, ui_size width, ui_size height, ui_object_fit fit, ui_corners radius)` | cached image widget |
| `ui_response ui_svg_file(vl_asset_cache *cache, const char *filepath, float width, float height, ui_color current_color, float dpi_scale)` | cached SVG widget |
| `ui_response ui_svg_inline(vl_asset_cache *cache, const char *key, const char *svg_utf8, float width, float height, ui_color current_color, float dpi_scale)` | cached inline widget |

`vl_cache_stats` fields: `entry_count`, `bytes_used`, `bytes_budget`, `hits`,
`misses`, `evictions`.

See [14-assets.md](14-assets.md).

---

## Cairo and SDL2

| Function | Description |
| --- | --- |
| `vl_cairo_renderer *vl_cairo_create(const char *sans_font, const char *mono_font)` | create renderer |
| `void vl_cairo_destroy(vl_cairo_renderer *r)` | destroy |
| `ui_vec2 vl_cairo_measure_text(const char *text, size_t len, ui_font_family family, float font_size, ui_font_weight weight, void *user_data)` | measure callback |
| `void vl_cairo_render(vl_cairo_renderer *r, void *cairo_ctx, ui_cmd_list cmds)` | render onto Cairo |
| `bool vl_cairo_export_png(vl_cairo_renderer *r, ui_cmd_list cmds, int logical_w, int logical_h, float dpi_scale, const char *filepath)` | export PNG |
| `bool vl_cairo_export_svg(vl_cairo_renderer *r, ui_cmd_list cmds, float logical_w, float logical_h, const char *filepath)` | export SVG |
| `int vl_sdl2_run(const vl_sdl2_app_desc *desc)` | SDL2 + Cairo runner |

See [12-backends.md](12-backends.md).

---

## OpenGL and EGL

| Function | Description |
| --- | --- |
| `vl_gl_renderer *vl_gl_create(vl_gl_load_fn load_proc)` | create renderer |
| `void vl_gl_destroy(vl_gl_renderer *r)` | destroy |
| `ui_vec2 vl_gl_measure_text(const char *utf8, size_t len, ui_font_family family, float size_px, ui_font_weight weight, void *user_data)` | measure callback |
| `void vl_gl_render(vl_gl_renderer *r, ui_cmd_list cmds, int phys_w, int phys_h, float dpi_scale, uint32_t target_fbo)` | render |
| `void vl_gl_render_ex(vl_gl_renderer *r, ui_cmd_list cmds, int phys_w, int phys_h, float dpi_scale, uint32_t target_fbo, float fullscreen_blur_px)` | render + full blur |
| `bool vl_gl_read_rgba(vl_gl_renderer *r, uint8_t *out_rgba, int phys_w, int phys_h)` | readback |
| `bool vl_gl_export_png(vl_gl_renderer *r, ui_cmd_list cmds, float logical_w, float logical_h, float dpi_scale, const char *filepath)` | export PNG |
| `void vl_gl_invalidate_image(vl_gl_renderer *r, ui_image_id id)` | evict texture |
| `vl_gl_stats vl_gl_get_stats(const vl_gl_renderer *r)` | telemetry |
| `vl_egl_ctx *vl_egl_create_headless(int max_w, int max_h)` | headless EGL |
| `void vl_egl_destroy(vl_egl_ctx *egl)` | destroy EGL |
| `bool vl_egl_make_current(vl_egl_ctx *egl)` | make current |
| `vl_gl_load_fn vl_egl_get_proc_loader(void)` | GL loader |
| `int vl_sdl_gl_run(const vl_sdl_gl_config *cfg)` | SDL2 + GL runner |

See [12-backends.md](12-backends.md).

---

## Platform

| Function | Description |
| --- | --- |
| `int vl_platform_run(const vl_app_desc *desc)` | cross-platform event loop |
| `vl_window_id vl_window_open(const vl_window_desc *desc)` | open secondary window |
| `void vl_window_close(vl_window_id win)` | close window |
| `void vl_window_set_title(vl_window_id win, const char *title)` | set title |
| `void vl_window_request_quit(void)` | quit loop |
| `int vl_window_active_count(void)` | live windows |
| `const char *vl_platform_active_backend(void)` | active backend name |
| `int vl_wayland_run(const vl_app_desc *desc)` | Wayland entry point |
| `bool vl_wayland_available(void)` | probe Wayland |
| `void vl_tray_set_tooltip(const char *tooltip)` | tray tooltip |
| `void vl_tray_set_visible(bool visible)` | tray visibility |
| `bool vl_dialog_open_file(const vl_file_dialog_desc *desc, char *out_path, size_t out_cap)` | native open dialog |
| `bool vl_dialog_save_file(const vl_file_dialog_desc *desc, char *out_path, size_t out_cap)` | native save dialog |
| `bool vl_dialog_pick_folder(const char *title, const char *default_path, char *out_path, size_t out_cap)` | native folder dialog |
| `void vl_file_modal_open(vl_file_modal *m, bool save_mode, const char *title, const char *start_dir, const char *default_name, const char *filter_ext)` | init in-app file modal |
| `bool ui_file_dialog(vl_file_modal *m, char *out_path, size_t out_cap)` | draw in-app file modal |

See [13-platform.md](13-platform.md).

---

## Standalone

| Function | Description |
| --- | --- |
| `vl_pvg_renderer *vl_pvg_create(void)` | create PlutoVG renderer |
| `void vl_pvg_destroy(vl_pvg_renderer *r)` | destroy |
| `ui_vec2 vl_pvg_measure_text(const char *utf8, size_t len, ui_font_family family, float size_px, ui_font_weight weight, void *user_data)` | measure callback |
| `void vl_pvg_render_buffer(vl_pvg_renderer *r, ui_cmd_list cmds, uint8_t *argb32_pixels, int phys_w, int phys_h, int stride, float dpi_scale)` | render to ARGB32 |
| `bool vl_pvg_export_png(vl_pvg_renderer *r, ui_cmd_list cmds, float logical_w, float logical_h, float dpi_scale, const char *filepath)` | export PNG |
| `void vl_pvg_render_app_icon(uint32_t *out_argb, int size)` | render app icon |
| `int vl_x11_standalone_run(const vl_standalone_app_desc *desc)` | X11 runner |
| `int vl_linux_auto_run(const vl_standalone_app_desc *desc)` | Wayland/X11 runner |
| `int vl_win32_standalone_run(const vl_standalone_app_desc *desc)` | Win32 runner |

See [12-backends.md](12-backends.md) and [13-platform.md](13-platform.md).

---

## Macros

### Sizes and spacing

`UI_FIT`, `UI_PX(px)`, `UI_GROW(w)`, `UI_FILL`, `UI_PCT(pct)`,
`UI_PAD_ALL(v)`, `UI_PAD(vert,horiz)`, `UI_PAD4(t,r,b,l)`, `UI_PAD_X(h)`,
`UI_PAD_Y(v)`, `UI_PAD_TOP(t)`, `UI_PAD_RIGHT(r)`, `UI_PAD_BOTTOM(b)`,
`UI_PAD_LEFT(l)`, `UI_MARGIN_ALL(v)`, `UI_MARGIN(v,h)`, `UI_MARGIN4(t,r,b,l)`.

### Radius, border, color, dash

`UI_RADIUS(r)`, `UI_RADIUS4(tl,tr,br,bl)`, `UI_RADIUS_TOP(r)`,
`UI_RADIUS_BOTTOM(r)`, `UI_RADIUS_FULL`, `UI_BORDER(w,c)`,
`UI_BORDER_TOP/RIGHT/BOTTOM/LEFT(w,c)`, `UI_RGB(r,g,b)`, `UI_RGBA(r,g,b,a)`,
`UI_COLOR_NONE`, `UI_COLOR_WHITE`, `UI_COLOR_BLACK`, `UI_DASH_NONE`,
`UI_DASH(on,off,phase)`, `UI_DOTTED(dot,gap,phase)`, `UI_DASH4(a,b,c,d,phase)`.

### Grid

`UI_MAX_GRID_COLS` (12), `UI_FR(w)`, `UI_GRID_PX(px)`, `UI_GRID_AUTO`,
`UI_GRID_MINMAX(min_px,max_fr)`.

### Containers

`UI_BOX(...)`, `UI_ROW(...)`, `UI_COL(...)`, `UI_GRID(cols, ...)`,
`UI_GRID_EX(...)`, `UI_SCROLL(id, ...)`, `UI_CARD(...)`, `UI_ID_SCOPE(id)`,
`UI_ID_INDEX(i)`.

### Text, buttons, inputs, overlays

`ui_text_ex(str, ...)`, `ui_button_ex(label, ...)`,
`ui_input_ex(id,buf,cap, ...)`, `ui_slider_ex(id,val,min,max, ...)`,
`ui_select_ex(id,sel,items,count, ...)`, `ui_image_ex(image, ...)`,
`UI_MODAL(id, open, ...)`, `UI_TABLE_CELL(col)`.

### Images and 9-slice

`UI_UV_FULL`, `UI_9SLICE_ALL(px)`, `UI_9SLICE(t,r,b,l,scale)`.

### Utility

`UI_CAT(a,b)`, `UI_CAT_(a,b)`, `UI_MAX_TOUCH_POINTS` (10),
`UI_MAX_DROPPED_FILES` (16), `VL_MAX_WINDOWS` (8).

---

## Enums

| Enum | Values |
| --- | --- |
| `ui_theme_preset` | `LIGHT`, `DARK`, `PAPER`, `NORDIC`, `FOREST`, `COUNT` |
| `ui_font_family` | `SANS`, `MONO`, `DISPLAY` |
| `ui_font_weight` | `DEFAULT`, `REGULAR` 400, `MEDIUM` 500, `SEMIBOLD` 600, `BOLD` 700 |
| `ui_text_align` | `LEFT`, `CENTER`, `RIGHT` |
| `ui_text_wrap` | `WORDS`, `NONE`, `ELLIPSIS` |
| `ui_size_kind` | `FIT`, `PX`, `GROW`, `PERCENT` |
| `ui_dir` | `COL`, `ROW`, `GRID` |
| `ui_grid_track_kind` | `FR`, `PX`, `AUTO`, `MINMAX` |
| `ui_justify` | `START`, `CENTER`, `END`, `BETWEEN`, `AROUND`, `EVENLY` |
| `ui_align` | `AUTO`, `START`, `CENTER`, `END`, `STRETCH` |
| `ui_position` | `RELATIVE`, `ABSOLUTE`, `FIXED` |
| `ui_overflow` | `VISIBLE`, `HIDDEN`, `SCROLL`, `AUTO` |
| `ui_cursor` | `AUTO`, `DEFAULT`, `POINTER`, `TEXT`, `EW_RESIZE`, `NS_RESIZE`, `GRAB`, `NOT_ALLOWED` |
| `ui_blend_mode` | `NORMAL`, `ADD`, `SCREEN`, `MULTIPLY`, `OVERLAY`, `LIGHTEN`, `DARKEN` |
| `ui_gradient_type` | `NONE`, `LINEAR`, `RADIAL` |
| `ui_ease` | `LINEAR`, `OUT_CUBIC`, `IN_OUT_CUBIC`, `OUT_EXPO`, `OUT_BACK` |
| `ui_btn_variant` | `PRIMARY`, `SECONDARY`, `OUTLINE`, `GHOST`, `SOFT`, `DANGER` |
| `ui_size_preset` | `MD`, `SM`, `LG` |
| `ui_variant` | `NEUTRAL`, `PRIMARY`, `SUCCESS`, `WARNING`, `DANGER`, `INFO`, `OUTLINE` |
| `ui_tab_style` | `SEGMENTED`, `UNDERLINE` |
| `ui_object_fit` | `FILL`, `CONTAIN`, `COVER`, `NONE`, `SCALE_DOWN` |
| `ui_image_flags` | `DEFAULT`, `NEAREST`, `PREMULTIPLIED`, `REPEAT` |
| `ui_mouse_button` | `LEFT`, `RIGHT`, `MIDDLE` |
| `ui_key` | `NONE`, `TAB`, `ENTER`, `ESCAPE`, `SPACE`, `BACKSPACE`, `DELETE`, `LEFT`, `RIGHT`, `UP`, `DOWN`, `HOME`, `END`, `PAGE_UP`, `PAGE_DOWN`, `A`, `C`, `K`, `V`, `X`, `Y`, `Z`, `F12` |
| `ui_mod` | `NONE`, `SHIFT`, `CTRL`, `ALT`, `SUPER` |
| `ui_touch_phase` | `DOWN`, `MOVE`, `UP`, `CANCEL` |
| `ui_path_op_type` | `MOVE`, `LINE`, `CUBIC`, `CLOSE` |
| `ui_line_cap` | `ROUND`, `BUTT`, `SQUARE` |
| `ui_accessible_role` | 35 roles, see [11-accessibility.md](11-accessibility.md) |
| `ui_accessible_action` | `FOCUS`, `ACTIVATE`, `INCREMENT`, `DECREMENT`, `SET_VALUE` |
| `vl_display_backend` | `AUTO`, `WAYLAND`, `X11`, `WIN32`, `COCOA` |
| `vl_render_backend` | `AUTO`, `GPU_GL`, `CPU_PVG` |

`ui_icon_id` has 50 values plus `NONE` and `COUNT`; see
[07-typography-icons.md](07-typography-icons.md).

---

## Return-value summary

| Return | Functions |
| --- | --- |
| `bool` clicked | buttons, tags, swatches, sidebar items, tree nodes |
| `bool` changed | checkbox, switch, radio, slider, range slider, stepper, select, tabs |
| `bool` open | accordion |
| `bool` visible | modal |
| `int` index | breadcrumb, command palette |
| `ui_response` | inputs, textareas, images, sprites, containers |
| `ui_cmd_list` | `ui_end_frame` |
| `ui_canvas` | `ui_canvas_begin*` |
| `void` | text, badges, progress, alerts, overlays, canvas drawing |

For struct fields and exact enum members, `include/vellum.h` is normative.

Next: [18-troubleshooting.md](18-troubleshooting.md).
