# Canvas and Data Visualization

Vellum exposes a backend-neutral 2D canvas and four chart widgets. The canvas
records drawing commands into the current frame; it is not a retained scene and
does not own GPU resources.

- [1. Canvas coordinate spaces](#1-canvas-coordinate-spaces)
- [2. Simple shapes](#2-simple-shapes)
- [3. Paths](#3-paths)
- [4. Images](#4-images)
- [5. Clipping and transforms](#5-clipping-and-transforms)
- [6. Text](#6-text)
- [7. Blend modes and effects](#7-blend-modes-and-effects)
- [8. Animation and interaction](#8-animation-and-interaction)
- [9. Line chart](#9-line-chart)
- [10. Bar chart](#10-bar-chart)
- [11. Donut chart](#11-donut-chart)
- [12. Sparkline](#12-sparkline)
- [13. Canvas framework recipe](#13-canvas-framework-recipe)

---

## 1. Canvas coordinate spaces

There are two entry points, and the coordinate convention differs.

### Screen-space: `ui_canvas_begin`

```c
ui_canvas cv = ui_canvas_begin("overlay", UI_FILL, UI_PX(260));
ui_canvas_rect((ui_rect){ cv.rect.x, cv.rect.y, cv.rect.w, cv.rect.h },
               UI_RADIUS(12.0f), ui_alpha(theme->accent, 0.2f));
ui_canvas_end();
```

The canvas origin is the resolved rectangle's top-left, so drawing uses absolute
screen coordinates. `cv.rect` is the previous frame's resolved rectangle; use
it directly.

### Local-space: `ui_canvas_begin_ex`

```c
ui_canvas cv = ui_canvas_begin_ex("plot", UI_FILL, UI_PX(220),
                                  true, UI_CURSOR_POINTER);
ui_canvas_rect((ui_rect){ 0.0f, 0.0f, 200.0f, 120.0f },
               UI_RADIUS(8.0f), theme->accent_soft);
ui_canvas_end();
```

The origin is `(0, 0)` in the canvas's local space. The renderer translates by
`resolved_rect - canvas_origin`, so local coordinates work regardless of where
the canvas lands. Prefer `begin_ex` for reusable drawing code and charts.

Both return `ui_canvas`:

```c
typedef struct ui_canvas {
    ui_id   id;
    ui_rect rect;       /* previous-frame resolved rect */
    ui_vec2 mouse;      /* mouse position */
    bool    hovered;
    bool    held;
    bool    pressed;
    bool    clicked;
    float   hover_t;
    float   active_t;
} ui_canvas;
```

`ui_canvas_begin_ex` also accepts `clip` and a `ui_cursor`. `ui_canvas_begin`
enables clipping and the automatic cursor.

Always call `ui_canvas_end()` before leaving the scope. Nesting canvases is not
supported; finish one before starting another.

---

## 2. Simple shapes

```c
ui_canvas_rect(rect, UI_RADIUS(10.0f), theme->bg_surface);
ui_canvas_rect_grad(rect, UI_RADIUS(16.0f),
                    ui_linear_gradient(135, theme->accent, theme->accent_active));
ui_canvas_border(rect, UI_RADIUS(10.0f), 1.0f, theme->border);
ui_canvas_border_dashed(rect, UI_RADIUS(10.0f), 1.0f, theme->border_strong,
                        UI_DASH(6.0f, 4.0f, 0.0f));
ui_canvas_circle(cx, cy, 24.0f, theme->accent, 2.0f, theme->text_on_accent);
ui_canvas_line(x0, y0, x1, y1, 2.0f, theme->accent);
ui_canvas_line_dashed(x0, y0, x1, y1, 2.0f, theme->accent,
                      UI_DASH(4.0f, 4.0f, 0.0f));
ui_canvas_arc(cx, cy, r, a0, a1, 3.0f, theme->accent, true);
ui_canvas_arc_dashed(cx, cy, r, a0, a1, 3.0f, theme->accent, true,
                     UI_DASH(5.0f, 5.0f, 0.0f));
ui_canvas_glow(cx, cy, 80.0f, ui_alpha(theme->accent, 0.25f));
```

Angles are radians. Arcs use a start and end angle in the canvas's coordinate
space; `round_cap` adds rounded endpoints.

`ui_canvas_shadow` draws an ambient/key shadow under a rounded rectangle, and
`ui_canvas_inset_shadow` draws a cavity.

```c
ui_canvas_shadow(rect, UI_RADIUS(12.0f), theme->shadow_lg);
ui_canvas_inset_shadow(well, UI_RADIUS(10.0f),
                       ui_shadow_inset(0, 2, 10, 0, UI_RGBA(0,0,0,80)));
```

`ui_canvas_backdrop_blur` is available but only the GL backend has a scene
texture to sample. See [12-backends.md](12-backends.md).

---

## 3. Paths

```c
ui_path_op ops[32];
uint32_t n = 0;

ops[n++] = (ui_path_op){ .op = UI_PATH_MOVE, .x1 = 20, .y1 = 20 };
ops[n++] = (ui_path_op){ .op = UI_PATH_LINE, .x1 = 120, .y1 = 20 };
ops[n++] = (ui_path_op){ .op = UI_PATH_CUBIC,
                         .x1 = 160, .y1 = 20,
                         .x2 = 180, .y2 = 60,
                         .x  = 160, .y  = 100 };
ops[n++] = (ui_path_op){ .op = UI_PATH_CLOSE };

ui_canvas_path(ops, n, 2.0f, theme->accent, false);
ui_canvas_path_dashed(ops, n, 2.0f, theme->accent, UI_CAP_ROUND,
                      UI_DASH(6.0f, 4.0f, 0.0f));
ui_canvas_path_grad(ops, n, ui_linear_gradient(90, a, b),
                    (ui_rect){0, 0, 200, 120});
```

Path op fields:

- `UI_PATH_MOVE`: `x1, y1` is the start point.
- `UI_PATH_LINE`: `x1, y1` is the endpoint.
- `UI_PATH_CUBIC`: `x1,y1` and `x2,y2` are control points, `x,y` is the end.
- `UI_PATH_CLOSE`: closes the subpath. Other fields are ignored.

`ui_canvas_path` fills and/or strokes. `ui_path_length` computes the exact
polyline/Bezier arc length, which is useful for dash offsets and animated
reveals.

```c
float len = ui_path_length(ops, n);
ui_dash dash = UI_DASH(8.0f, 6.0f, ui_time() * 30.0f);
ui_canvas_path_dashed(ops, n, 2.0f, theme->accent, UI_CAP_ROUND, dash);
```

### Ring segments

```c
uint32_t n = ui_build_ring_segment(ops, 48, cx, cy,
                                   r_inner, r_outer,
                                   a0, a1, 6.0f);
ui_canvas_path(ops, n, 0, theme->accent, true);
```

or draw directly:

```c
ui_canvas_ring_segment(cx, cy, 40.0f, 56.0f, -1.57f, 1.57f, 4.0f,
                       theme->accent_soft, 2.0f, theme->accent);
```

`ui_build_ring_segment` needs capacity for at least 48 operations and returns
the count.

---

## 4. Images

```c
ui_canvas_image(image, rect, UI_RADIUS(12.0f), UI_COLOR_WHITE);
ui_canvas_image_uv(image, rect, (ui_uv_rect){0.25f, 0, 0.75f, 1},
                    UI_RADIUS(8.0f), tint);
ui_canvas_image_9slice(panel, rect, UI_9SLICE_ALL(12), UI_COLOR_WHITE);
```

The canvas image commands share the registered `ui_image_id` table with
`ui_image`. The renderer applies the current clip and transform.

- `ui_canvas_image` stretches the whole texture.
- `ui_canvas_image_uv` samples a normalized sub-rectangle.
- `ui_canvas_image_9slice` keeps corners fixed and stretches edges/center.

See [14-assets.md](14-assets.md).

---

## 5. Clipping and transforms

```c
ui_canvas_clip_rect((ui_rect){ 0, 0, 200, 120 }, UI_RADIUS(8.0f));

ui_path_op clip_ops[16];
uint32_t n = build_clip(clip_ops);
ui_canvas_clip_path(clip_ops, n);

/* nested drawing */
ui_canvas_clip_pop();
```

Clip pushes are stack-based and must be balanced. `ui_canvas_clip_path` clips to
an arbitrary vector path; `ui_canvas_clip_pop` pops either kind.

Transforms:

```c
ui_canvas_transform_push(cx, cy, 1.2f, -8.0f);
ui_canvas_rect(local_rect, UI_RADIUS(6.0f), theme->accent);
ui_canvas_transform_pop();
```

`origin_x/origin_y` is the pivot, followed by scale and clockwise rotation in
degrees. Transforms compose and apply to all subsequent canvas drawing and
clips until popped.

Widget-level transforms (`ui_box_desc.rotate_deg`, `.scale`) are separate but
compose with the canvas transform.

---

## 6. Text

```c
ui_canvas_text(x, y, "Label", 14.0f, UI_WEIGHT_MEDIUM, theme->text_primary);
ui_canvas_text_ex(x, y, "Mono", UI_FONT_MONO, 12.0f,
                  UI_WEIGHT_REGULAR, 0.0f, theme->text_muted);
ui_canvas_text_centered(cx, cy, "78%", UI_FONT_SANS, 24.0f,
                        UI_WEIGHT_BOLD, 0.0f, theme->text_primary);
```

`x`, `y` is the text origin (baseline or top-left depending on backend
convention; use the same convention as your backend). `ui_canvas_text_centered`
centers both axes at `cx, cy`.

Text is shaped by the active backend. Canvas text does not wrap; use
`ui_text_ex` inside a container for wrapping.

---

## 7. Blend modes and effects

```c
ui_canvas_blend_push(UI_BLEND_SCREEN);
ui_canvas_circle(cx, cy, 40.0f, theme->accent, 0, UI_COLOR_NONE);
ui_canvas_blend_pop();
```

Blend pushes are balanced. The GL backend implements all seven modes. Other
backends may approximate.

Backdrop blur:

```c
ui_canvas_backdrop_blur(rect, UI_RADIUS(16.0f), 20.0f, 1.2f,
                        UI_RGBA(255,255,255,20));
```

This draws a blurred and tinted backdrop behind the rect. Real blur requires a
renderer with access to the scene texture (GL).

---

## 8. Animation and interaction

The returned `ui_canvas` exposes mouse state relative to the canvas:

```c
ui_canvas cv = ui_canvas_begin_ex("paint", UI_FILL, UI_PX(240),
                                  true, UI_CURSOR_POINTER);
if (cv.hovered) {
    float x = cv.mouse.x;
    float y = cv.mouse.y;
    /* cursor ring */
}
if (cv.pressed) {
    /* start a stroke */
}
ui_canvas_end();
```

Coordinates are already in the canvas's coordinate space. Use `cv.hover_t` and
`cv.active_t` for smooth hover/press effects, or drive your own animation with
`ui_animate` / `ui_spring`.

`ui_canvas` is interactive even without `ui_box_desc` fields. Set a cursor
through `ui_canvas_begin_ex` if you need one.

For a freehand drawing surface, keep stroke points in application state, append
on `pressed`/`held`, and redraw the path each frame.

---

## 9. Line chart

```c
static const float cpu[] = { 12, 18, 15, 24, 30, 26, 34, 42 };
static const float mem[] = { 40, 42, 39, 44, 48, 46, 50, 52 };

ui_chart_series series[] = {
    { .name = "CPU", .values = cpu, .color = ui_hex(0x2563EB), .area_fill = true },
    { .name = "Memory", .values = mem, .color = ui_hex(0x059669) },
};

static const char *const labels[] = {
    "00", "04", "08", "12", "16", "20", "24", "28"
};

ui_line_chart("usage", series, 2, labels, 8, 240.0f, "", "%");
```

Behavior:

- Up to 6 series and 64 points per series.
- Values are `float` arrays; missing colors fall back to the theme chart palette.
- Smooth Catmull-Rom spline interpolation.
- `area_fill = true` adds a translucent fill under the line.
- Hovering shows a crosshair and a value card.
- Axis labels come from `labels`; `value_prefix`/`value_suffix` format the hover
  card values.
- The chart is a custom-painted node, not a canvas you draw into.

`ui_line_chart` returns nothing. Keep the value arrays alive for at least the
frame.

---

## 10. Bar chart

```c
static const float values[] = { 12, 28, 19, 42, 31 };
static const char *const labels[] = { "Mon", "Tue", "Wed", "Thu", "Fri" };

ui_bar_chart("week", values, labels, 5, 180.0f,
             ui_get_theme()->accent, " tasks");
```

- Bars share the available width, with sensible minimum and maximum widths.
- Hover highlights a bar and shows its value.
- `bar_color` of zero uses the theme accent.
- `height` below 60 is clamped to a usable default.

`ui_bar_chart` returns nothing.

---

## 11. Donut chart

```c
ui_donut_slice slices[] = {
    { .label = "Design",  .value = 38.0f, .color = ui_hex(0x2563EB) },
    { .label = "Build",   .value = 27.0f, .color = ui_hex(0x7C3AED) },
    { .label = "Review",  .value = 20.0f, .color = ui_hex(0x059669) },
    { .label = "Blocked", .value = 15.0f, .color = ui_hex(0xDC2626) },
};

ui_donut_chart("work", slices, 4, 180.0f, 18.0f,
               "12", "open tasks");
```

- Values are normalized to their sum.
- Optional gaps separate slices.
- Hovering a slice highlights it and shows its label.
- `center_title` and `center_subtitle` draw centered labels.
- Colors of zero fall back to the chart palette.

`ui_donut_chart` returns nothing.

---

## 12. Sparkline

```c
static const float trend[] = { 2, 3, 3, 5, 4, 6, 8, 7, 9 };
ui_sparkline("trend", trend, 9, 96.0f, 28.0f, ui_get_theme()->success);
```

A compact line with no axes, labels, or hover. Use it inside a card or metric
tile. Fewer than 2 points draws nothing.

---

## 13. Canvas framework recipe

```c
static void draw_grid(ui_canvas cv, float spacing, ui_color color) {
    float w = cv.rect.w;
    float h = cv.rect.h;
    for (float x = 0.0f; x <= w; x += spacing)
        ui_canvas_line(x, 0, x, h, 1.0f, color);
    for (float y = 0.0f; y <= h; y += spacing)
        ui_canvas_line(0, y, w, y, 1.0f, color);
}

static void on_frame(ui_ctx *ctx, void *ud) {
    const ui_theme *t = ui_get_theme();
    (void)ctx; (void)ud;

    ui_canvas cv = ui_canvas_begin_ex("grid", UI_FILL, UI_PX(300),
                                      true, UI_CURSOR_POINTER);
    ui_canvas_rect((ui_rect){0, 0, cv.rect.w, cv.rect.h},
                   UI_RADIUS(12.0f), t->bg_subtle);
    draw_grid(cv, 24.0f, ui_alpha(t->border, 0.5f));

    for (float x = 0.0f; x < cv.rect.w; x += 4.0f) {
        float y = cv.rect.h * 0.5f
                + sinf(x * 0.05f + ui_time() * 2.0f) * 30.0f;
        ui_canvas_circle(x, y, 1.5f, t->accent, 0, UI_COLOR_NONE);
    }

    ui_canvas_end();
}
```

Remember that canvas commands are recorded immediately in the current frame's
command stream. A canvas nested in a card is painted with the card's z-order and
clipped by its ancestors.

Next: [10-input-interaction.md](10-input-interaction.md).
