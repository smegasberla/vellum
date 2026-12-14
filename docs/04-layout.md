# Layout

Vellum's layout engine is a six-pass, CSS flexbox-like system with 2D grid
support. This chapter is the practical reference for sizing, alignment, spacing,
wrapping, scrolling, and positioning.

- [1. The container macros](#1-the-container-macros)
- [2. Sizes](#2-sizes)
- [3. Rows and columns](#3-rows-and-columns)
- [4. Flex grow and shrink](#4-flex-grow-and-shrink)
- [5. Alignment and justification](#5-alignment-and-justification)
- [6. Spacing: padding, margin, gap](#6-spacing-padding-margin-gap)
- [7. Wrapping](#7-wrapping)
- [8. Grid](#8-grid)
- [9. Positioning](#9-positioning)
- [10. Overflow and scrolling](#10-overflow-and-scrolling)
- [11. Virtual lists](#11-virtual-lists)
- [12. Text sizing](#12-text-sizing)
- [13. Transforms and hit testing](#13-transforms-and-hit-testing)
- [14. Recipes](#14-recipes)

---

## 1. The container macros

| Macro | Direction | Equivalent function |
| --- | --- | --- |
| `UI_BOX(...)` | default column | `ui_box_begin` |
| `UI_ROW(...)` | horizontal | `ui_row_begin` |
| `UI_COL(...)` | vertical | `ui_col_begin` |
| `UI_GRID(cols, ...)` | grid with equal `1fr` columns | `ui_grid_cols_begin` |
| `UI_GRID_EX(...)` | grid with explicit tracks | `ui_grid_begin` |
| `UI_SCROLL(id, ...)` | scroll container | `ui_scroll_begin` / `ui_scroll_end` |
| `UI_CARD(...)` | styled surface + column | `ui_card_begin` |
| `UI_ID_SCOPE("name")` | no layout; pushes an ID scope | `ui_push_id` / `ui_pop_id` |
| `UI_ID_INDEX(i)` | no layout; pushes an integer scope | `ui_push_id_int` / `ui_pop_id` |

Each macro is a single-iteration `for` loop. The matching `ui_box_end` runs in
the loop increment. Do not use `break` or `continue` to leave an enclosing loop
from inside a builder block; set a flag and act after the block.

```c
UI_COL(.width = UI_FILL, .height = UI_FILL, .padding = UI_PAD_ALL(24), .gap = 16) {
    ui_h1("Dashboard");
    UI_ROW(.width = UI_FILL, .gap = 12, .align = UI_ALIGN_CENTER) {
        ui_badge("Live", UI_VAR_SUCCESS);
        ui_text_muted("Updated just now");
    }
}
```

`ui_card_begin` defaults: padding 20, gap 12, surface background, 1 px border,
large radius, small shadow. Pass overrides through `UI_CARD(...)`.

`ui_scroll_begin` defaults: ID `"scroll"`, vertical auto overflow, fill width and
height. Prefer a unique ID per scroll container.

---

## 2. Sizes

`ui_size` is one of:

| Constructor | Kind | Meaning |
| --- | --- | --- |
| `UI_FIT` | `UI_SIZE_FIT` | Shrink-wrap intrinsic content (default) |
| `UI_PX(n)` | `UI_SIZE_PX` | Fixed logical pixels |
| `UI_GROW(w)` | `UI_SIZE_GROW` | Flex grow weight on the main axis, fill on the cross axis |
| `UI_FILL` | `UI_SIZE_GROW` with weight 1 | Shorthand |
| `UI_PCT(p)` | `UI_SIZE_PERCENT` | Percent of the parent's inner content size |

```c
UI_ROW(.width = UI_FILL, .height = UI_PX(48), .gap = 8) {
    ui_button("Back");
    ui_spacer();
    ui_button("Continue");
}
```

### Percent reference

- Relative elements: percent resolves against the parent's inner content size,
  after padding and border and before the child's margin.
- Absolutely positioned elements: percent resolves against the parent box.
- Fixed elements: percent resolves against the viewport.

### Minimum and maximum

```c
UI_COL(.width = UI_PCT(50), .min_w = 280, .max_w = 640) { /* ... */ }
```

`min_w/max_w/min_h/max_h` are applied after the preferred size. Flex
freeze-clamping runs up to four passes so grow weights redistribute correctly
when a sibling hits a clamp.

### Aspect ratio

```c
ui_image_ex(image, .width = UI_FILL, .aspect_ratio = 16.0f / 9.0f);
```

`aspect_ratio` is width divided by height. When one axis is known and the other
is `UI_FIT`, the fit axis is derived. When both are fixed, the ratio is ignored.

---

## 3. Rows and columns

`UI_ROW` places children left to right. `UI_COL` and `UI_BOX` place children top
to bottom. The main axis is horizontal for rows and vertical for columns; the
cross axis is the other one.

| Property | Row effect | Column effect |
| --- | --- | --- |
| `width` | main axis | cross axis |
| `height` | cross axis | main axis |
| `gap` | space between columns | space between rows |
| `justify` | horizontal distribution | vertical distribution |
| `align` | vertical child alignment | horizontal child alignment |
| `wrap` | wrap to the next line | not supported by the layout pass |
| `row_gap` | gap between wrapped lines | no effect |

`UI_BOX` is a column. Use `UI_ROW` when you mean horizontal, even for a single
child; it makes intent clear.

### Nesting

```c
UI_ROW(.width = UI_FILL, .gap = 16, .align = UI_ALIGN_STRETCH) {
    UI_CARD(.width = UI_GROW(1)) {
        ui_h3("Left");
        ui_text("Equal-height cards");
    }
    UI_CARD(.width = UI_GROW(1)) {
        ui_h3("Right");
        ui_text("Because the row stretches its children.");
    }
}
```

A row's cross-axis `align = UI_ALIGN_STRETCH` makes both cards the same height.

---

## 4. Flex grow and shrink

When children ask for less than the available main-axis space, the remainder is
distributed to children with `UI_GROW(weight)` in proportion to their weights:

```c
UI_ROW(.width = UI_FILL, .gap = 12) {
    UI_CARD(.width = UI_GROW(1)) { ui_text("1x"); }
    UI_CARD(.width = UI_GROW(2)) { ui_text("2x"); }
    UI_CARD(.width = UI_GROW(1)) { ui_text("1x"); }
}
```

`UI_FILL` is `UI_GROW(1)`.

When children ask for more than the available space, flex shrink applies:

```c
ui_text_ex("A long line that may need to shrink", .width = UI_GROW(1),
           .flex_shrink = 2.0f, .has_flex_shrink = true,
           .wrap = UI_WRAP_ELLIPSIS);
```

- `flex_shrink` defaults to 1 when `has_flex_shrink` is set.
- `no_shrink = true` is shorthand for `flex-shrink: 0`.
- Shrink is proportional to the flex base size, then clamped by `min_w`.
- Text with `UI_WRAP_NONE` does not shrink below its measured width unless
  `UI_WRAP_ELLIPSIS` is used.

`UI_GROW` on the cross axis means "fill the cross axis"; weights do not apply
there.

### FIT versus FILL

```c
UI_ROW(.width = UI_FILL) {
    ui_badge("Short", UI_VAR_INFO);                 /* FIT: shrink-wraps */
    ui_text_ex("Middle", .width = UI_FILL);          /* GROW: takes remaining space */
    ui_badge("End", UI_VAR_INFO);                    /* FIT */
}
```

`UI_FIT` measures text and content. A container with `UI_FIT` width wraps its
children; a child with `UI_FILL` has no remaining space in that case.

---

## 5. Alignment and justification

### `justify` — distribution on the main axis

| Value | Behavior |
| --- | --- |
| `UI_JUSTIFY_START` | pack at the start |
| `UI_JUSTIFY_CENTER` | center the group |
| `UI_JUSTIFY_END` | pack at the end |
| `UI_JUSTIFY_BETWEEN` | first at start, last at end, equal gaps |
| `UI_JUSTIFY_AROUND` | equal space around each item |
| `UI_JUSTIFY_EVENLY` | equal space between and at the ends |

### `align` — cross-axis alignment of children

| Value | Behavior |
| --- | --- |
| `UI_ALIGN_AUTO` | default: start |
| `UI_ALIGN_START` | top in a row, left in a column |
| `UI_ALIGN_CENTER` | centered on the cross axis |
| `UI_ALIGN_END` | bottom in a row, right in a column |
| `UI_ALIGN_STRETCH` | fill the cross axis |

`align_self` overrides `align` for one child. Grid children default to
`UI_ALIGN_STRETCH`.

```c
UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
    ui_h2("Title");
    ui_button("Action");
}
```

A common pattern is a full-width row with `JUSTIFY_BETWEEN` and
`ALIGN_CENTER`: title on the left, action on the right.

### Centering a card

```c
UI_COL(.width = UI_FILL, .height = UI_FILL,
       .justify = UI_JUSTIFY_CENTER, .align = UI_ALIGN_CENTER,
       .padding = UI_PAD_ALL(24)) {
    UI_CARD(.width = UI_PX(420)) { /* ... */ }
}
```

`justify` centers vertically in a column, `align` centers horizontally.

---

## 6. Spacing: padding, margin, gap

```c
UI_CARD(.padding = UI_PAD(16, 24),          /* vertical 16, horizontal 24 */
        .margin = UI_PAD_BOTTOM(12),         /* one-sided edge value */
        .gap = 12) {
    ui_text("Title");
    ui_text("Body");
}
```

Helpers:

| Helper | Result |
| --- | --- |
| `UI_PAD_ALL(v)` | all four sides |
| `UI_PAD(vert, horiz)` | vertical/horizontal |
| `UI_PAD4(t, r, b, l)` | explicit |
| `UI_PAD_X(h)`, `UI_PAD_Y(v)` | horizontal or vertical only |
| `UI_PAD_TOP/RIGHT/BOTTOM/LEFT(v)` | one side |
| `UI_MARGIN_ALL(v)`, `UI_MARGIN(v, h)`, `UI_MARGIN4(t, r, b, l)` | margin shapes |

There is no `UI_MARGIN_BOTTOM` macro. Use `(ui_edges){0, 0, 12, 0}` or
`UI_PAD_BOTTOM(12)` for a one-sided edge value.

- `gap` is the space between children on the main axis.
- `row_gap` is the space between wrapped lines (rows) or grid rows. Zero means
  use `gap`.
- Padding is inside the border; margin is outside the box.
- Percent sizes resolve after padding and border.

`ui_spacer()` expands to consume free space in a row or column. `ui_gap_box(px)`
adds explicit space. `ui_divider()` and `ui_vdivider(height)` draw separators.

---

## 7. Wrapping

`wrap` partitions row children into lines when their intrinsic widths exceed the
available width:

```c
UI_ROW(.width = UI_FILL, .wrap = true, .gap = 8, .row_gap = 8) {
    for (int i = 0; i < tags.count; i++)
        ui_badge(tags.items[i], UI_VAR_INFO);
}
```

- Wrapping is supported for `UI_ROW`, not `UI_COL`.
- Children keep their intrinsic widths unless they are growable.
- `row_gap` controls the space between lines; `gap` controls space within a line.
- The parent height is the sum of line heights plus `row_gap`.
- `align` applies within each line; `align_self` can stretch a child to the line
  height.
- Text wrapping is a separate pass and is controlled by `ui_text_desc.wrap`.

This is a responsive toolbar without media queries:

```c
UI_ROW(.width = UI_FILL, .wrap = true, .gap = 8, .row_gap = 8) {
    ui_button("New");
    ui_button("Open");
    ui_button("Save");
    ui_button("Export");
    ui_button("Settings");
}
```

---

## 8. Grid

### Equal columns

```c
UI_GRID(3, .gap = 16) {
    UI_CARD(.gap = 8) { ui_h3("One"); }
    UI_CARD(.gap = 8) { ui_h3("Two"); }
    UI_CARD(.gap = 8) { ui_h3("Three"); }
    UI_CARD(.gap = 8) { ui_h3("Four"); }   /* row 2, column 1 */
}
```

`UI_GRID(n, ...)` is `grid-template-columns: repeat(n, 1fr)`. `n` is clamped to
`UI_MAX_GRID_COLS` (12). Rows auto-place and auto-size to the tallest cell.

### Explicit tracks

```c
UI_GRID_EX(.grid_col_count = 3,
           .grid_cols = { UI_GRID_PX(220), UI_FR(1), UI_FR(2) },
           .gap = 16, .row_gap = 16) {
    UI_CARD(.grid_col = 1, .grid_row = 1, .row_span = 2) { /* sidebar */ }
    UI_CARD(.grid_col = 2, .grid_row = 1, .col_span = 2) { /* header */ }
    UI_CARD(.grid_col = 2, .grid_row = 2) { /* main */ }
    UI_CARD(.grid_col = 3, .grid_row = 2) { /* aside */ }
}
```

Track constructors:

| Constructor | CSS equivalent |
| --- | --- |
| `UI_FR(w)` | `w fr` |
| `UI_GRID_PX(n)` | `n px` |
| `UI_GRID_AUTO` | `auto` |
| `UI_GRID_MINMAX(min_px, max_fr)` | `minmax(min_px, max_fr)` |

Placement fields are **1-based**:

| Field | Meaning |
| --- | --- |
| `grid_col` | starting column, 0 means auto |
| `grid_row` | starting row, 0 means auto |
| `col_span` | columns spanned, 0/1 means one |
| `row_span` | rows spanned, 0/1 means one |

- Default grid children are stretched across their cell.
- `grid_row_height > 0` fixes every row height; 0 auto-sizes each row.
- `VL_MAX_GRID_ROWS` is 64.
- Auto-placement fills row-major. Explicit positions do not reorder the DOM.
- A spanning item contributes its size to the tracks it spans; explicit
  `minmax` tracks resolve after placement.

### Bento layouts

```c
UI_GRID_EX(.grid_col_count = 4,
           .grid_cols = { UI_FR(1), UI_FR(1), UI_FR(1), UI_FR(1) },
           .gap = 12) {
    UI_CARD(.col_span = 2, .row_span = 2) { ui_h2("Hero"); }
    UI_CARD(.gap = 8) { ui_text("A"); }
    UI_CARD(.gap = 8) { ui_text("B"); }
    UI_CARD(.col_span = 2) { ui_text("Wide"); }
}
```

---

## 9. Positioning

### Relative (default)

Children participate in flex flow. `margin`, `gap`, `justify`, and `align`
determine placement.

### Absolute

```c
UI_CARD(.position = UI_POS_ABSOLUTE,
        .top = 12, .left = 12,
        .width = UI_PX(180), .height = UI_PX(80)) {
    ui_text("Overlay");
}
```

Absolute children are removed from the flow and positioned against the parent's
box. Use `.right` with `.has_right = true` and `.bottom` with
`.has_bottom = true`:

```c
UI_BOX(.position = UI_POS_ABSOLUTE,
        .right = 16, .bottom = 16, .has_right = true, .has_bottom = true,
        .width = UI_PX(48), .height = UI_PX(48)) { /* FAB */ }
```

When both `left` and `right` are set, width can be omitted and the box stretches
between them. When both `top` and `bottom` are set, height can be omitted.
Percent offsets resolve against the parent.

### Fixed

`UI_POS_FIXED` positions against the viewport instead of the parent. Use it for
global toasts, floating action buttons, or debug overlays. `z_index` still
applies within the frame.

### Stacking order

```c
UI_BOX(.z_index = 5) { /* painted later within its stacking context */ }
```

Higher `z_index` paints later. Modal, tooltip, toast, and command-palette layers
use reserved values; prefer their widgets over manual z values for overlays. See
[03-architecture.md](03-architecture.md).

---

## 10. Overflow and scrolling

```c
UI_SCROLL("settings", .width = UI_FILL, .height = UI_PX(320),
          .overflow_y = UI_OVERFLOW_AUTO, .gap = 12) {
    for (int i = 0; i < 100; i++) {
        UI_CARD(.gap = 8) { ui_text(ui_fmt("Row %d", i)); }
    }
}
```

Overflow values:

| Value | Behavior |
| --- | --- |
| `UI_OVERFLOW_VISIBLE` | draw outside the box, no clipping |
| `UI_OVERFLOW_HIDDEN` | clip, no scrolling |
| `UI_OVERFLOW_SCROLL` | clip, scrolling always available |
| `UI_OVERFLOW_AUTO` | clip, scrollbars and wheel handling only when needed |

`overflow_x` and `overflow_y` are independent. `UI_SCROLL` sets up a vertical
auto-scroll container by default. Use a row with `overflow_x = SCROLL` for
horizontal carousels.

```c
UI_SCROLL("carousel", .overflow_x = UI_OVERFLOW_SCROLL,
          .overflow_y = UI_OVERFLOW_HIDDEN,
          .height = UI_PX(180)) {
    UI_ROW(.gap = 12) {
        for (int i = 0; i < 20; i++)
            UI_CARD(.width = UI_PX(220), .height = UI_PX(140)) { /* card */ }
    }
}
```

### Programmatic scrolling

```c
ui_scroll_set("settings", 0.0f);        /* jump to top */
float y = ui_scroll_get("settings");    /* current offset */
```

`ui_scroll_set` changes the target and clears kinetic velocity. The next frame
smoothly approximates the new offset unless you also reset the internal state.

### Scrollbars

Scrollbars are generated by the layout pass for overflowing scroll containers.
They auto-hide when the content fits. Their style comes from theme tokens
(`scrollbar_bg`, `scrollbar_thumb`, radii, width). Wheel input is routed to the
deepest hovered scroll container; kinetic flicks decay as `exp(-dt * 5.2)`.

### Nested clipping

Clip rectangles stack. A fixed-height card with `overflow = HIDDEN` inside a
scroll container clips its children first, then the scroll container clips the
card. `ui_canvas_clip_rect` adds another clip for custom drawing.

---

## 11. Virtual lists

`ui_virtual_list_begin` renders only the visible slice of a fixed-height list:

```c
UI_SCROLL("log", .height = UI_PX(400), .overflow_y = UI_OVERFLOW_AUTO) {
    ui_virtual_range range =
        ui_virtual_list_begin("log", item_count, 28.0f, 400.0f);
    for (int i = range.start; i < range.end; i++) {
        ui_text(ui_fmt("%d  %s", i, rows[i]));
    }
    ui_virtual_list_end(range);
}
```

- `item_height` must be fixed and match the actual row height.
- The overscan is 2 items on each side.
- `ui_virtual_list_begin` returns a start/end range; iterate only that range.
- Call `ui_virtual_list_end(range)` so the layout pass knows the total extent
  and scrollbar size.
- Use a unique ID; the scroll offset is retained by that ID.
- For variable-height rows, render a measured window yourself or use a regular
  scroll container. The built-in virtual list assumes a fixed height.

---

## 12. Text sizing

Text participates in layout as a fit-size child:

```c
ui_text_ex("A long paragraph that wraps at the card width.",
           .width = UI_FILL, .wrap = UI_WRAP_WORDS);
```

- `UI_FIT` uses the measured text width.
- `UI_FILL`/`UI_GROW` gives the text a known width, then wraps.
- `UI_WRAP_WORDS` breaks on grapheme-aware word boundaries.
- `UI_WRAP_NONE` keeps one line and can overflow or clip.
- `UI_WRAP_ELLIPSIS` truncates with `...` when the width is constrained.
- Explicit `\n` is always a line break, including in `UI_WRAP_NONE`.
- `ui_measure_text_ex` returns the measured size for the same font parameters.

`measure_text` in `ui_config` is required. A backend's measurement must match its
rendering, or text will clip or leave gaps. Use the backend's function:

- `vl_cairo_measure_text`
- `vl_gl_measure_text`
- `vl_pvg_measure_text`
- your own for a custom renderer

See [07-typography-icons.md](07-typography-icons.md).

---

## 13. Transforms and hit testing

`ui_box_desc.scale`, `.rotate_deg`, `.translate_x`, and `.translate_y` transform
a widget and its subtree around its center.

```c
UI_CARD(.rotate_deg = -8.0f, .scale = 1.05f) {
    ui_text("Tilted");
}
```

Hit testing inverts the affine transform, so clicks work in the transformed
space. `ui_point_in_node_str("card", x, y)` and `ui_lookup_rect_str` use the same
resolved geometry. Text and canvas drawing inherit the transform.

Prefer transforms over manually rotating vertices. Nested transforms compose.

---

## 14. Recipes

### Responsive two-column page

```c
UI_COL(.width = UI_FILL, .height = UI_FILL, .padding = UI_PAD_ALL(24), .gap = 20) {
    UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        ui_h2("Workspace");
        ui_button_ex("New", .icon = UI_ICON_PLUS);
    }

    UI_ROW(.width = UI_FILL, .gap = 20, .align = UI_ALIGN_STRETCH) {
        UI_COL(.width = UI_PX(260), .gap = 8) { /* sidebar */ }
        UI_COL(.width = UI_GROW(1), .gap = 16) { /* content */ }
    }
}
```

### Sticky footer

```c
UI_COL(.width = UI_FILL, .height = UI_FILL) {
    UI_SCROLL("main", .width = UI_FILL, .height = UI_GROW(1)) {
        /* content */
    }
    UI_ROW(.width = UI_FILL, .padding = UI_PAD_ALL(16),
           .justify = UI_JUSTIFY_END, .gap = 8) {
        ui_button_ex("Cancel", .variant = UI_BTN_OUTLINE);
        ui_button("Save");
    }
}
```

### Centered modal card

```c
UI_COL(.width = UI_FILL, .height = UI_FILL,
       .justify = UI_JUSTIFY_CENTER, .align = UI_ALIGN_CENTER) {
    UI_CARD(.width = UI_PX(480), .max_w = 640, .padding = UI_PAD_ALL(24), .gap = 16) {
        ui_h2("Preferences");
        /* fields */
    }
}
```

### Sidebar with flexible content

```c
UI_ROW(.width = UI_FILL, .height = UI_FILL, .gap = 0) {
    UI_COL(.width = UI_PX(240), .height = UI_FILL,
           .padding = UI_PAD_ALL(12), .gap = 4) {
        /* navigation */
    }
    UI_COL(.width = UI_GROW(1), .height = UI_FILL,
           .overflow_y = UI_OVERFLOW_AUTO, .padding = UI_PAD_ALL(24)) {
        /* page */
    }
}
```

Next: [05-styling.md](05-styling.md).
