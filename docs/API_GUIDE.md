# Vellum UI — Developer & Porting Guide

## 1. CSS Flexbox to Vellum C99 Cheat Sheet

If you know HTML & CSS, you already know Vellum:

| HTML / CSS | Vellum C99 |
|---|---|
| `display: flex; flex-direction: row` | `UI_ROW(...) { ... }` |
| `display: flex; flex-direction: column` | `UI_COL(...) { ... }` |
| `width: 240px` / `width: 50%` | `.width = UI_PX(240)` / `.width = UI_PCT(50)` |
| `width: fit-content` | `.width = UI_FIT` *(default)* |
| `flex: 1` / `flex: 2` | `.width = UI_GROW(1)` / `.width = UI_GROW(2)` (or `UI_FILL`) |
| `min-width: 180px; max-width: 600px` | `.min_w = 180, .max_w = 600` |
| `flex-shrink: 0` | `.no_shrink = true` |
| `flex-wrap: wrap; gap: 16px` | `.wrap = true, .gap = 16` |
| `padding: 16px 24px` | `.padding = UI_PAD_XY(24, 16)` |
| `padding: 12px 16px 8px 16px` | `.padding = UI_PAD_TRBL(12, 16, 8, 16)` |
| `justify-content: space-between` | `.justify = UI_JUSTIFY_BETWEEN` |
| `align-items: center` | `.align = UI_ALIGN_CENTER` |
| `align-self: stretch` | `.align_self = UI_ALIGN_STRETCH` |
| `position: absolute; top: 8px; right: 8px` | `.position = UI_POS_ABSOLUTE, .top = 8, .right = 8, .has_right = true` |
| `position: fixed; z-index: 100` | `.position = UI_POS_FIXED, .z_index = 100` |
| `overflow-y: auto` | `UI_SCROLL("my_scroll", .height = UI_FILL) { ... }` |
| `border-radius: 12px` | `.radius = UI_RAD_ALL(12)` |
| `border: 1px solid #E2E8F0` | `.border = UI_BORDER_ALL(1, ui_hex(0xE2E8F0))` |
| `box-shadow: var(--shadow-md)` | `.shadow = ui_get_theme()->shadow_md` |
| `background: linear-gradient(135deg, a, b)` | `.gradient = ui_grad_linear(135.0f, a, b)` |

---

## 2. Declarative State & Loop ID Scoping

Widgets retain internal UI state (hover transitions, spring velocities, scroll offsets, text cursors, undo history) keyed by a hierarchical 64-bit FNV-1a hash of their string ID. Inside loops, push an integer or string scope with `UI_ID_INDEX(i)` or `UI_ID_SCOPE("section")`:

```c
for (int i = 0; i < item_count; i++) {
    UI_ID_INDEX(i) {
        UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
            ui_checkbox("done", items[i].title, &items[i].completed);
            if (ui_icon_button("del", UI_ICON_TRASH, .variant = UI_VAR_GHOST)) {
                remove_item(i);
            }
        }
    }
}
```

---

## 3. Animations & Springs

```c
/* CSS-like eased transition (220ms cubic ease-out) */
float opacity = ui_animate("panel_fade", panel_open ? 1.0f : 0.0f, 0.22f, UI_EASE_OUT_CUBIC);

/* Physical damped harmonic oscillator (stiffness=420, damping=28) */
float scale = ui_spring("card_pop", hovered ? 1.03f : 1.0f, 420.0f, 28.0f);

/* Smooth RGBA color transition */
ui_color bg = ui_animate_color("row_bg", selected ? t->accent_soft : t->bg_surface, 0.16f);
```

---

## 4. Custom 2D Vector Canvas

Reserve a Flexbox layout box and emit arbitrary resolution-independent vector primitives — automatically translated to the widget's post-layout origin and clipped cleanly inside scroll views:

```c
ui_rect r;
UI_CANVAS("oscilloscope", UI_FILL, UI_PX(180), &r) {
    ui_canvas_rect(UI_RECT(0, 0, r.w, r.h), 10.0f, ui_hex(0x0B0F1A));
    ui_canvas_path_begin();
    for (int x = 0; x <= (int)r.w; x += 4) {
        float y = r.h * 0.5f + sinf(x * 0.03f + phase) * 48.0f;
        if (x == 0) ui_canvas_move_to((float)x, y);
        else        ui_canvas_line_to((float)x, y);
    }
    ui_canvas_stroke(ui_get_theme()->accent, 2.2f, true);
}
```

---

## 5. Writing a Custom Renderer Backend (~150 Lines of C)

Vellum core never touches the OS, GPU, or filesystem. To port Vellum to any graphics API (Skia, Metal, Direct2D, CoreGraphics, NanoVG, OpenGL, Vulkan, Raylib, or an embedded framebuffer):

1. **Provide a text-measurement callback** in `ui_config.measure_text`:
   ```c
   ui_vec2 my_measure(const char *utf8, size_t len, ui_font_family family,
                      float size_px, ui_font_weight weight, void *user) {
       return (ui_vec2){ width_in_logical_px, height_in_logical_px };
   }
   ```
2. **Forward input events** before `ui_begin_frame()`:
   `ui_input_mouse_move`, `ui_input_mouse_button`, `ui_input_scroll`, `ui_input_key`, `ui_input_text`.
3. **Iterate `ui_cmd_list cmds = ui_end_frame(ctx)`** and dispatch the 10 primitives:
   - `UI_CMD_CLIP_PUSH` / `UI_CMD_CLIP_ROUNDED` / `UI_CMD_CLIP_POP` — scissor/stencil clip stack
   - `UI_CMD_SHADOW` — blurred rounded rect shadow (+ crisp spread ring when `blur == 0 && spread > 0`)
   - `UI_CMD_RECT` — rounded rectangle filled with solid color or `ui_gradient` (linear/radial)
   - `UI_CMD_BORDER` — rounded rectangle stroke (uniform or per-side widths)
   - `UI_CMD_TEXT` — UTF-8 text run at `(x, y)` with family, pixel size, weight, italic, and RGBA
   - `UI_CMD_LINE` — anti-aliased line segment
   - `UI_CMD_ARC` — filled pie/circle or stroked ring arc
   - `UI_CMD_PATH` — filled or stroked cubic Bezier vector path (`MOVE`, `LINE`, `CUBIC`, `CLOSE`)

See `backends/vellum_cairo.c` (408 lines) and `backends/vellum_wasm.c` + `vellum_canvas.js` for complete, production-ready reference implementations.
