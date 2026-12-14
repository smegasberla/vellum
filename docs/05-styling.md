# Styling, Themes, and Design Tokens

Vellum styles widgets with CSS-like value structs, not strings or stylesheets.
Every visual property is a field on `ui_box_desc` (or a widget descriptor), and
every reusable design value comes from the active `ui_theme`.

- [1. Colors](#1-colors)
- [2. Borders and radii](#2-borders-and-radii)
- [3. Backgrounds and gradients](#3-backgrounds-and-gradients)
- [4. Shadows](#4-shadows)
- [5. Backdrop filter](#5-backdrop-filter)
- [6. Opacity, transforms, and blend modes](#6-opacity-transforms-and-blend-modes)
- [7. Pseudo-states and transitions](#7-pseudo-states-and-transitions)
- [8. Themes](#8-themes)
- [9. Theme tokens](#9-theme-tokens)
- [10. Accent and radius controls](#10-accent-and-radius-controls)
- [11. High contrast and text scale](#11-high-contrast-and-text-scale)
- [12. Reusable styles](#12-reusable-styles)

---

## 1. Colors

`ui_color` is straight RGBA8:

```c
typedef struct ui_color { uint8_t r, g, b, a; } ui_color;
```

Constructors:

```c
ui_hex(0x2563EB);            /* opaque RGB */
ui_hexa(0x2563EB80);         /* RGBA, 0x80 alpha */
ui_hsl(220.0f, 0.8f, 0.5f, 1.0f);
UI_RGB(37, 99, 235);
UI_RGBA(37, 99, 235, 128);
UI_COLOR_NONE;               /* transparent */
UI_COLOR_WHITE;
UI_COLOR_BLACK;
```

Manipulation:

| Function | Result |
| --- | --- |
| `ui_alpha(c, a)` | replace alpha, 0..1 |
| `ui_mix(a, b, t)` | linear mix, `t` 0..1 |
| `ui_lighten(c, amount)` | move toward white |
| `ui_darken(c, amount)` | move toward black |
| `ui_contrast_text(bg)` | black or white, whichever contrasts |
| `ui_color_eq(a, b)` | exact RGBA equality |

```c
ui_color accent = ui_get_theme()->accent;
ui_color hover = ui_lighten(accent, 0.12f);
ui_color label = ui_contrast_text(accent);
```

`ui_contrast_text` uses relative luminance and returns a foreground suitable for
the supplied background. It is a convenience, not a full WCAG contrast audit.

Color fields are always straight alpha. Image registration flags control whether
pixels are premultiplied; do not pre-multiply `ui_color` values.

---

## 2. Borders and radii

```c
UI_CARD(.border = UI_BORDER(1.0f, ui_get_theme()->border),
        .radius = UI_RADIUS(ui_get_theme()->radius_lg)) {
    ui_text("Bordered card");
}
```

Border helpers:

| Helper | Sides |
| --- | --- |
| `UI_BORDER(w, color)` | all four |
| `UI_BORDER_TOP(w, c)` | top |
| `UI_BORDER_RIGHT(w, c)` | right |
| `UI_BORDER_BOTTOM(w, c)` | bottom |
| `UI_BORDER_LEFT(w, c)` | left |

Non-uniform borders are supported. The renderer draws each side independently,
including rounded corners.

Dashed and dotted borders:

```c
UI_BOX(.border = UI_BORDER(1.0f, theme->border_strong),
        .border_dash = UI_DASH(6.0f, 4.0f, 0.0f),
        .radius = UI_RADIUS(8.0f)) { /* ... */ }
```

`ui_dash` supports 2 or 4 alternating lengths plus a phase offset. Animate the
offset for a marching-ants effect.

Radii:

| Helper | Corners |
| --- | --- |
| `UI_RADIUS(r)` | all |
| `UI_RADIUS4(tl, tr, br, bl)` | per-corner |
| `UI_RADIUS_TOP(r)` | top two |
| `UI_RADIUS_BOTTOM(r)` | bottom two |
| `UI_RADIUS_FULL` | fully rounded |

Use `ui_r(base)` to scale a radius by the active theme's `radius_scale`:

```c
.radius = UI_RADIUS(ui_r(12.0f))
```

`ui_theme_apply_radius` clamps the scale to 0..2. At 0 all radii are sharp.

---

## 3. Backgrounds and gradients

A solid background is a `bg` color. A gradient replaces it:

```c
ui_gradient g = ui_linear_gradient(135.0f, ui_hex(0x2563EB), ui_hex(0x7C3AED));
UI_CARD(.gradient = g, .radius = UI_RADIUS(16.0f)) {
    ui_h2("Gradient card");
}
```

Gradient constructors:

| Constructor | Stops |
| --- | --- |
| `ui_linear_gradient(angle, from, to)` | two |
| `ui_linear_gradient3(angle, c0, mid_pos, c1, c2)` | three |
| `ui_radial_gradient(inner, outer)` | two |

The angle follows the CSS convention: 0 points to the top, 90 to the right, 180
to the bottom. Up to four stops are stored. `UI_GRAD_NONE` means no gradient.

Canvas drawing has explicit gradient commands:

```c
ui_canvas_rect_grad(rect, UI_RADIUS(12.0f),
                    ui_linear_gradient(90, a, b));
```

For a subtle surface, combine a gradient with `border` and `shadow`:

```c
UI_CARD(.gradient = ui_linear_gradient(180,
                 ui_lighten(theme->bg_surface, 0.04f),
                 theme->bg_surface),
        .border = UI_BORDER(1.0f, theme->border_subtle),
        .shadow = theme->shadow_md) { /* ... */ }
```

---

## 4. Shadows

Vellum uses dual-layer shadows: an ambient layer and a key layer. The theme
provides `shadow_xs` through `shadow_xl`.

```c
ui_shadow s = ui_shadow_make(0, 8, 24, 0, UI_RGBA(0, 0, 0, 40));
UI_CARD(.shadow = s) { ui_text("Floating"); }
```

- `ui_shadow_make(ox, oy, blur, spread, color)`
- `ui_shadow_glow(color, blur, spread)` for accent glows
- `ui_shadow_inset(ox, oy, blur, spread, color)` for inset shadows

```c
UI_BOX(.inset_shadow = ui_shadow_inset(0, 2, 8, 0, UI_RGBA(0,0,0,60)),
        .radius = UI_RADIUS(10.0f)) { /* well */ }
```

Shadows are drawn by the backend. The Cairo backend approximates them with
layered rounded rectangles; the GL backend evaluates a closed-form Gaussian. For
pixel-identical output across renderers, prefer moderate blur and spread values.

`ui_canvas_shadow` and `ui_canvas_inset_shadow` draw one-off shadows in a canvas.

---

## 5. Backdrop filter

Backdrop blur is a CSS `backdrop-filter` equivalent:

```c
UI_CARD(.backdrop_blur = 18.0f,
        .backdrop_saturate = 1.25f,
        .backdrop_tint = UI_RGBA(255, 255, 255, 18),
        .radius = UI_RADIUS(20.0f),
        .border = UI_BORDER(1.0f, UI_RGBA(255,255,255,30))) {
    ui_h2("Frosted glass");
}
```

| Field | Meaning |
| --- | --- |
| `backdrop_blur` | blur radius in logical pixels; 0 disables |
| `backdrop_saturate` | saturation multiplier; 0 means default 1.2 |
| `backdrop_tint` | optional color wash over the blur |
| `backdrop_refraction` | edge lens displacement in logical pixels |

The GL backend performs a real scene blur with a Dual-Kawase mipmap pyramid. The
Cairo backend cannot sample the scene, so it draws the tint and honors the
geometry without a real blur. PlutoVG has no scene texture either. If blur is
essential, use the GL backend.

Canvas API:

```c
ui_canvas_backdrop_blur(rect, radius, 24.0f, 1.2f, tint);
ui_canvas_backdrop_blur_ex(rect, radius, 24.0f, 1.2f, 8.0f, tint);
```

`ui_canvas_blend_push` / `ui_canvas_blend_pop` bracket custom canvas drawing.

---

## 6. Opacity, transforms, and blend modes

```c
UI_CARD(.opacity = 0.85f, .has_opacity = true,
        .translate_y = -4.0f,
        .scale = 1.02f,
        .rotate_deg = -1.5f) {
    ui_text("Lifted");
}
```

- `opacity` is ignored unless `has_opacity` is true. This distinguishes "unset"
  from "fully transparent".
- `scale` 0 means default 1.0.
- `rotate_deg` rotates clockwise around the box center.
- `translate_x` / `translate_y` move the box after layout.
- Transforms apply to children and to hit testing.

Blend modes:

```c
UI_BOX(.blend_mode = UI_BLEND_SCREEN) { /* neon overlay */ }
```

`UI_BLEND_NORMAL`, `UI_BLEND_ADD`, `UI_BLEND_SCREEN`, `UI_BLEND_MULTIPLY`,
`UI_BLEND_OVERLAY`, `UI_BLEND_LIGHTEN`, `UI_BLEND_DARKEN`.

Blend mode is a container-level property. The GL backend implements all seven;
the Cairo backend approximates unsupported modes with source-over.

---

## 7. Pseudo-states and transitions

A container can describe hover, active, and focus overrides:

```c
UI_CARD(.interactive = true, .focusable = true,
        .transition = 0.16f,
        .hover = { .bg = theme->bg_hover,
                   .translate_y = -2.0f, .has_translate_y = true },
        .active = { .bg = theme->bg_active, .translate_y = 1.0f,
                    .has_translate_y = true },
        .focus = { .border_color = theme->focus_ring }) {
    ui_text("Interactive surface");
}
```

`ui_state_style` fields:

| Field | Effect |
| --- | --- |
| `bg` | background override |
| `border_color` | border color override |
| `text_color` | inherited text color override |
| `shadow` + `has_shadow` | shadow override |
| `translate_y` + `has_translate_y` | vertical offset |

`transition` is the duration in seconds for hover/active/focus interpolation.
The default is 0.15 s for hover and 0.14 s for focus. Reduced motion sets the
duration to zero.

State progress is smoothed, not binary. This is what makes Vellum controls feel
fluid without per-widget animation code.

For custom transitions, use `ui_animate` and `ui_animate_color`; see
[06-animation.md](06-animation.md).

---

## 8. Themes

Five curated presets:

| Preset | Name | Character |
| --- | --- | --- |
| `UI_THEME_LIGHT` | Daylight | warm white, slate, indigo |
| `UI_THEME_DARK` | Obsidian | layered charcoal, luminous indigo |
| `UI_THEME_PAPER` | Atelier Paper | editorial cream, terracotta |
| `UI_THEME_NORDIC` | Fjord | slate navy, frost sky |
| `UI_THEME_FOREST` | Botanical | moss charcoal, emerald |

```c
ui_set_theme_preset(UI_THEME_DARK);

const ui_theme *t = ui_get_theme();
ui_theme copy = *t;
ui_theme_apply_accent(&copy, ui_hex(0xE11D48));
ui_set_theme(copy);
```

APIs:

| Function | Purpose |
| --- | --- |
| `ui_theme_make(preset)` | build a theme value |
| `ui_set_theme(theme)` | copy a full theme |
| `ui_set_theme_preset(preset)` | switch preset, preserving radius scale |
| `ui_get_theme()` | read-only active theme |
| `ui_get_theme_mut()` | mutable active theme; use deliberately |
| `ui_theme_apply_accent(&theme, accent)` | derive accent family |
| `ui_theme_apply_radius(&theme, scale)` | scale all radii |

`ui_set_theme_preset` preserves the current `radius_scale`, so switching dark
mode does not reset a user's corner preference.

`ui_theme_apply_accent` derives hover, active, soft, border, focus ring, and
on-accent text from the supplied accent. Do not set those manually unless you
need a non-derived palette.

### Dark mode toggle

```c
if (ui_switch("dark", "Dark mode", &dark))
    ui_set_theme_preset(dark ? UI_THEME_DARK : UI_THEME_LIGHT);
```

The switch returns true on the frame the value changes. The theme applies
immediately for the rest of the frame.

### Per-instance theme

There is one global active theme. For per-instance colors, copy tokens into the
widget's `ui_box_desc`:

```c
UI_CARD(.bg = UI_THEME_FOREST == preset ? forest_surface : theme->bg_surface) { }
```

If you need two live themes, save and restore `ui_theme` around subtrees.

---

## 9. Theme tokens

### Surfaces

`bg_canvas`, `bg_sidebar`, `bg_surface`, `bg_elevated`, `bg_subtle`, `bg_hover`,
`bg_active`, `bg_input`.

### Borders

`border`, `border_subtle`, `border_strong`.

### Text

`text_primary`, `text_secondary`, `text_muted`, `text_on_accent`.

### Accent and focus

`accent`, `accent_hover`, `accent_active`, `accent_soft`, `accent_border`,
`focus_ring`, `selection`.

### Semantic

`success`, `success_soft`, `warning`, `warning_soft`, `danger`, `danger_soft`,
`info`, `info_soft`.

### Charts and overlays

`chart[6]`, `overlay`, `scrollbar`, `scrollbar_hover`, `tooltip_bg`,
`tooltip_text`.

### Radii

`radius_scale`, `radius_xs` (4), `radius_sm` (6), `radius_md` (8),
`radius_lg` (12), `radius_xl` (16).

### Typography

`font_size_xs` (11), `font_size_sm` (12.5), `font_size_base` (13.5),
`font_size_md` (15), `font_size_lg` (18), `font_size_xl` (22),
`font_size_2xl` (28).

Text scale from accessibility options multiplies these sizes. The scale is
clamped to 0.75..2.0.

### Elevation

`shadow_xs`, `shadow_sm`, `shadow_md`, `shadow_lg`, `shadow_xl`.

`theme->is_dark` lets widgets choose contrasting overlays or icons without
string comparisons.

### Example

```c
const ui_theme *t = ui_get_theme();

UI_CARD(.bg = t->bg_surface,
        .border = UI_BORDER(1.0f, t->border_subtle),
        .radius = UI_RADIUS(t->radius_lg),
        .shadow = t->shadow_sm,
        .padding = UI_PAD_ALL(20),
        .gap = 12) {
    ui_h3("Project");
    ui_text_muted("Updated 2 minutes ago");

    UI_ROW(.gap = 8) {
        ui_badge("Active", UI_VAR_SUCCESS);
        ui_badge("v1.1", UI_VAR_NEUTRAL);
    }
}
```

---

## 10. Accent and radius controls

```c
ui_theme t = ui_theme_make(UI_THEME_LIGHT);
ui_theme_apply_accent(&t, ui_hex(0x059669));  /* emerald */
ui_theme_apply_radius(&t, 0.75f);             /* tighter corners */
ui_set_theme(t);
```

`ui_theme_apply_radius` scales the five radius tokens and clamps the scale to
0..2. `ui_r(base)` returns `base * radius_scale`, which is useful for custom
widgets.

Accent presets are not enumerated; use any RGB color. Contrast text is derived
automatically.

---

## 11. High contrast and text scale

```c
ui_set_accessibility_options(ctx, (ui_accessibility_options){
    .high_contrast = true,
    .reduced_motion = true,
    .text_scale = 1.25f,
});
```

Effects:

- `high_contrast` applies a high-contrast theme variant with stronger borders
  and text, and adjusts semantic colors. It is applied immediately.
- `reduced_motion` zeroes transition durations, spring settling is immediate for
  most widgets, and hover/focus progress jumps.
- `text_scale` multiplies theme font sizes. Values below 0.75 or above 2.0 are
  clamped.

Read the current options with `ui_get_accessibility_options(ctx)`.

High contrast is a theme-level change. If you later call `ui_set_theme_preset`,
the accessibility theme may be replaced; re-apply the options if needed.

---

## 12. Reusable styles

`ui_box_desc.cls` points at a reusable `ui_style`:

```c
static const ui_style panel = {
    .dir = UI_DIR_COL,
    .bg = { 255, 255, 255, 255 },
    .padding = { 16, 16, 16, 16 },
    .gap = 12,
    .radius = { 12, 12, 12, 12 },
    .border = { 1, 1, 1, 1, { 220, 220, 225, 255 } },
};

UI_BOX(.cls = &panel) {
    ui_text("Reusable panel");
}
```

Inline fields override the class. This is Vellum's equivalent of CSS classes
without a parser or selector engine.

For widget-specific styling, use the descriptor structs:

- `ui_button_desc`
- `ui_input_desc`
- `ui_slider_desc`
- `ui_select_desc`
- `ui_image_desc`
- `ui_modal_desc`

They carry the same colors, radii, borders, and shadows plus widget-specific
fields such as `variant`, `size`, `icon`, and `loading`.

Next: [06-animation.md](06-animation.md).
