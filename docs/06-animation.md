# Animation

Vellum is an immediate-mode UI, but its animation values are retained per widget
ID. You request a target every frame; Vellum stores the current value, velocity,
start time, and progress, and advances them with the frame delta.

All animation respects `ui_accessibility_options.reduced_motion`.

- [1. The frame clock](#1-the-frame-clock)
- [2. Easing](#2-easing)
- [3. `ui_animate`](#3-ui_animate)
- [4. `ui_spring`](#4-ui_spring)
- [5. Color animation](#5-color-animation)
- [6. Reduced motion](#6-reduced-motion)
- [7. Patterns](#7-patterns)

---

## 1. The frame clock

`ui_time()` returns the accumulated animation time in seconds. `ui_begin_frame`
advances it by `dt` (clamped by the runner).

`dt` drives:

- `ui_animate` progress
- `ui_spring` integration
- hover/active/focus smoothing
- smooth scroll and kinetic flicks
- toast lifetime
- tooltip delay
- caret blink
- chart hover

Clamp large deltas in your own runner, for example to 0.1 s, so a paused
debugger does not teleport animations.

---

## 2. Easing

```c
typedef enum ui_ease {
    UI_EASE_LINEAR = 0,
    UI_EASE_OUT_CUBIC,
    UI_EASE_IN_OUT_CUBIC,
    UI_EASE_OUT_EXPO,
    UI_EASE_OUT_BACK
} ui_ease;

float ui_ease_eval(ui_ease ease, float t); /* t in 0..1 */
```

| Ease | Character |
| --- | --- |
| `UI_EASE_LINEAR` | constant speed |
| `UI_EASE_OUT_CUBIC` | fast start, soft finish; default for `ui_animate` |
| `UI_EASE_IN_OUT_CUBIC` | soft start and finish |
| `UI_EASE_OUT_EXPO` | very fast start, long tail |
| `UI_EASE_OUT_BACK` | overshoots slightly, then settles |

`ui_ease_eval` is pure; use it for canvas-driven values when you already track
progress yourself.

```c
float t = ui_time() * 0.5f;
t = t - floorf(t);
float pulse = ui_ease_eval(UI_EASE_IN_OUT_CUBIC, t);
```

---

## 3. `ui_animate`

```c
float target = selected ? 1.0f : 0.0f;
float t = ui_animate("panel-reveal", target, 0.22f);
```

Signature:

```c
float ui_animate(const char *id, float target, float duration_sec);
```

Behavior:

- The first call snaps to `target`.
- If `target` changes, the current value becomes the new start, and progress
  restarts.
- Progress uses `UI_EASE_OUT_CUBIC`.
- A duration of 0 or less snaps immediately.
- The value is retained under the hashed string ID.
- The returned value is the current interpolated value.

Use it for one-dimensional values: opacity, height, translate, progress,
scale.

```c
float reveal = ui_animate("reveal", open ? 1.0f : 0.0f, 0.18f);
UI_CARD(.opacity = reveal, .has_opacity = true,
        .translate_y = (1.0f - reveal) * -8.0f) {
    ui_text("Details");
}
```

IDs must be unique and stable. Two calls with the same ID share one animation.

### Discrete transitions

For a value that should flip at the midpoint rather than interpolate:

```c
float t = ui_animate("mode", dark ? 1.0f : 0.0f, 0.2f);
if (t > 0.5f) {
    /* apply the target state */
}
```

---

## 4. `ui_spring`

```c
float x = ui_spring("sheet", open ? 0.0f : 480.0f, 340.0f, 26.0f);
```

Signature:

```c
float ui_spring(const char *id, float target, float stiffness, float damping);
```

- `stiffness <= 0` uses 340.
- `damping <= 0` uses 26.
- The integrator uses semi-implicit Euler with substeps of at most 4 ms, so it is
  stable independent of frame rate.
- The first call snaps to the target and starts at rest.
- The spring keeps a velocity; changing the target mid-flight preserves momentum.

Use it for physical motion: sheets, drawers, pointer-following highlights,
reorderable cards, and playful buttons.

```c
float lift = ui_spring("fab", hovered ? -4.0f : 0.0f, 420.0f, 30.0f);
UI_BOX(.translate_y = lift) { /* ... */ }
```

Springs never overshoot the target by default unless damping is low. For a
bouncy feel, try `stiffness = 500`, `damping = 12`; for a critically damped feel,
try `stiffness = 340`, `damping = 26`.

### Spring versus animate

| Need | Use |
| --- | --- |
| A known duration, deterministic timeline | `ui_animate` |
| Physical follow, interruption without restart | `ui_spring` |
| Opacity, fades, simple reveals | `ui_animate` |
| Dragging, sheets, cursors, playful overshoot | `ui_spring` |

---

## 5. Color animation

```c
ui_color accent = ui_animate_color("accent", ui_get_theme()->success, 0.25f);
UI_BOX(.bg = accent) { /* ... */ }
```

Signature:

```c
ui_color ui_animate_color(const char *id, ui_color target, float duration_sec);
```

Channels are interpolated independently in straight RGBA. The same retained-ID
rules apply. Use a unique ID per animated color.

For gradients, animate the stop colors and rebuild the gradient each frame:

```c
float t = ui_animate("hero-t", 1.0f, 0.4f);
ui_color a = ui_mix(ui_hex(0x2563EB), ui_hex(0x059669), t);
ui_color b = ui_mix(ui_hex(0x7C3AED), ui_hex(0x0EA5E9), t);
UI_CARD(.gradient = ui_linear_gradient(135.0f, a, b)) { /* ... */ }
```

---

## 6. Reduced motion

With reduced motion enabled:

- `ui_animate` returns the target immediately.
- `ui_spring` returns the target and zeroes velocity.
- `ui_animate_color` returns the target immediately.
- hover, active, and focus transitions complete immediately.
- kinetic scrolling is reduced or disabled by the input layer.

No application code changes are required. Respect the setting by not adding
independent timers that ignore it.

Check the option when you animate outside the built-in helpers:

```c
ui_accessibility_options a11y = ui_get_accessibility_options(ctx);
float t = a11y.reduced_motion ? 1.0f : custom_progress;
```

---

## 7. Patterns

### Accordion reveal

```c
bool open = false;
if (ui_accordion_begin("details", "Advanced", &open)) {
    float t = ui_animate("details-h", open ? 1.0f : 0.0f, 0.2f);
    UI_COL(.opacity = t, .has_opacity = true, .gap = 8) {
        ui_text("Hidden content");
    }
    ui_accordion_end();
}
```

`ui_accordion_begin` returns whether it is open and must be paired with
`ui_accordion_end`.

### Animated progress

```c
static float shown = 0.0f;
shown = ui_spring("progress", target_progress, 260.0f, 28.0f);
ui_progress("upload", shown, 8.0f, ui_get_theme()->accent);
```

### Page transition

```c
static int page = 0;
float slide = ui_animate("page", (float)page, 0.28f);
UI_BOX(.translate_x = (slide - (float)page) * 24.0f,
        .opacity = 1.0f - fabsf(slide - (float)page) * 0.4f,
        .has_opacity = true) {
    /* current page */
}
```

Store the visible page separately if you need to render both pages during the
transition.

### Hover lift

```c
float hover = ui_animate("card-hover", hovered ? 1.0f : 0.0f, 0.15f);
UI_CARD(.translate_y = -3.0f * hover,
        .shadow = hover > 0.5f ? theme->shadow_lg : theme->shadow_sm) {
    ui_text("Hover me");
}
```

Switch discrete properties such as shadows at a threshold; interpolate
continuous ones.

### Canvas pulse

```c
float phase = ui_time() * 2.0f;
float pulse = 0.5f + 0.5f * sinf(phase);
ui_canvas_glow(cx, cy, 40.0f, ui_alpha(theme->accent, 0.25f * pulse));
```

Canvas drawing is immediate; there is no retained value unless you call
`ui_animate` or keep your own state.

Next: [07-typography-icons.md](07-typography-icons.md).
