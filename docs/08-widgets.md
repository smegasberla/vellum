# Widgets

Every widget is a function call or macro that appends nodes to the current
frame. Return values describe interaction in the frame that just ended. This
chapter covers all widgets except charts and the custom canvas, which have their
own chapter.

- [1. Buttons](#1-buttons)
- [2. Badges, tags, avatars, swatches](#2-badges-tags-avatars-swatches)
- [3. Toggles and choices](#3-toggles-and-choices)
- [4. Sliders and steppers](#4-sliders-and-steppers)
- [5. Select](#5-select)
- [6. Tabs, sidebar, breadcrumbs, accordion, tree](#6-tabs-sidebar-breadcrumbs-accordion-tree)
- [7. Progress, spinner, alert](#7-progress-spinner-alert)
- [8. Tooltip](#8-tooltip)
- [9. Modal](#9-modal)
- [10. Toast](#10-toast)
- [11. Command palette](#11-command-palette)
- [12. Table](#12-table)
- [13. Images and drop zones](#13-images-and-drop-zones)
- [14. Widget return-value cheat sheet](#14-widget-return-value-cheat-sheet)

---

## 1. Buttons

### `ui_button`

```c
if (ui_button("Save")) {
    save_document();
}
```

`ui_button` is the primary variant and returns true when clicked or activated
with Enter/Space while focused.

### `ui_button_opt` / `ui_button_ex`

```c
if (ui_button_ex("Deploy",
                 .id = "deploy-button",
                 .variant = UI_BTN_PRIMARY,
                 .size = UI_SZ_LG,
                 .icon = UI_ICON_ROCKET,
                 .trailing_icon = UI_ICON_ARROW_UP_RIGHT,
                 .tooltip = "Ship the current build")) {
    deploy();
}
```

Descriptor:

```c
typedef struct ui_button_desc {
    const char    *id;             /* optional; label is the ID otherwise */
    const char    *label;
    ui_btn_variant variant;
    ui_size_preset size;
    ui_icon_id     icon;
    ui_icon_id     trailing_icon;
    bool           full_width;
    bool           loading;
    bool           disabled;
    const char    *tooltip;
} ui_button_desc;
```

Variants:

| Variant | Use |
| --- | --- |
| `UI_BTN_PRIMARY` | main action |
| `UI_BTN_SECONDARY` | secondary action |
| `UI_BTN_OUTLINE` | low-emphasis bordered action |
| `UI_BTN_GHOST` | toolbar/icon action |
| `UI_BTN_SOFT` | tinted low-emphasis action |
| `UI_BTN_DANGER` | destructive action |

Sizes: `UI_SZ_MD` (default), `UI_SZ_SM`, `UI_SZ_LG`.

`loading = true` shows a spinner and disables activation. `disabled = true`
removes hover, focus, and clicks. `full_width = true` fills the available width.

### Icon buttons

```c
if (ui_icon_button("settings", UI_ICON_SETTINGS, UI_BTN_GHOST, "Settings"))
    open_settings = true;
```

`id` is required so two icon buttons in the same scope do not collide.

### Button IDs

If `id` is omitted, the visible label is hashed. Two buttons with the same label
in the same scope share an ID and interaction. Give one an explicit `id` or wrap
it in `UI_ID_SCOPE`.

---

## 2. Badges, tags, avatars, swatches

### Badges

```c
ui_badge("Beta", UI_VAR_WARNING);
ui_status_badge("Operational", UI_VAR_SUCCESS);
```

- `ui_badge` is a compact colored label.
- `ui_status_badge` adds a status dot.

Variants: `UI_VAR_NEUTRAL`, `UI_VAR_PRIMARY`, `UI_VAR_SUCCESS`,
`UI_VAR_WARNING`, `UI_VAR_DANGER`, `UI_VAR_INFO`, `UI_VAR_OUTLINE`.

Badges are non-interactive and return nothing.

### Tags

```c
if (ui_tag("rust", "Rust", UI_VAR_NEUTRAL, true)) {
    /* the dismiss button was clicked this frame */
}
```

`dismissible = true` draws an X. The function returns true when dismissed; remove
the tag from your model that frame.

### Avatars

```c
ui_avatar("AL", 36.0f, ui_get_theme()->accent, 1);
```

Initials, diameter, background, and presence status:

| Status | Meaning |
| --- | --- |
| 0 | none |
| 1 | online |
| 2 | busy |
| 3 | away |

There is no image avatar in the core widget; use `ui_image` with a circular
radius and `UI_FIT_COVER` for a photo, or draw it in a canvas.

### Color swatches

```c
if (ui_color_swatch("brand", brand_color, 28.0f, selected)) {
    /* clicked */
}
```

The swatch renders the color, a border, and an optional selected ring. Returns
true when clicked.

---

## 3. Toggles and choices

All of these return true on the frame the value changes:

```c
if (ui_checkbox("terms", "I accept the terms", &accepted)) { /* changed */ }
if (ui_switch("notify", "Notifications", &notifications)) { /* changed */ }
if (ui_switch_card("beta", "Beta channel",
                    "Receive pre-release builds", &beta)) { /* changed */ }
```

Radio groups use an integer value:

```c
int plan = 0;
ui_radio("free", "Free", &plan, 0);
ui_radio("pro", "Pro", &plan, 1);
ui_radio("team", "Team", &plan, 2);
```

`ui_radio` sets `*value = option_value` when selected and returns true when the
selection changes.

`ui_switch_card` is a larger row with title and subtitle; use it for settings
pages.

---

## 4. Sliders and steppers

### Slider

```c
ui_slider_ex("volume", &volume, 0.0f, 100.0f,
             .label = "Master volume",
             .fmt = "%.0f%%",
             .step = 1.0f);
```

Descriptor:

```c
typedef struct ui_slider_desc {
    const char *id;
    const char *label;
    float      *value;
    float       min;
    float       max;
    float       step;       /* 0 = continuous */
    const char *fmt;        /* default "%.1f" */
    bool        hide_value;
    bool        disabled;
    ui_size     width;      /* default UI_FILL */
} ui_slider_desc;
```

`ui_slider_ex` is a macro over `ui_slider_opt`. The positional form is
`ui_slider(id, value, min, max)`. Returns true when the value changes.

### Range slider

```c
float low = 20.0f, high = 80.0f;
ui_range_slider("price", &low, &high, 0.0f, 100.0f, "%.0f");
```

Two handles share one track. Returns true when either value changes. The low
handle cannot cross the high handle.

### Stepper

```c
if (ui_stepper("qty", &quantity, 1, 99, 1)) { /* changed */ }
```

Renders minus/value/plus. `step` may be larger than 1. The value is clamped to
`min..max`.

---

## 5. Select

```c
static const char *const plans[] = { "Free", "Pro", "Team" };
int selected = 1;

if (ui_select_ex("plan", &selected, plans, 3,
                 .placeholder = "Choose a plan",
                 .icon = UI_ICON_LAYERS,
                 .accessible_name = "Plan")) {
    apply_plan(selected);
}
```

`ui_select` renders a button that opens a floating popover above the rest of the
content (z 250). The popover auto-flips when there is no room below, shows a
checkmark on the selected row, and closes on selection, Escape, or backdrop
click.

Descriptor fields: `id`, `selected`, `items`, `count`, `placeholder`,
`accessible_name`, `icon`, `width`, `disabled`.

Returns true when the selection changes. The selected index is written to
`*selected`.

The popover is retained by widget ID. Use unique IDs for multiple selects.

---

## 6. Tabs, sidebar, breadcrumbs, accordion, tree

### Tabs

```c
static const char *const tabs[] = { "Overview", "Members", "Billing" };
int active = 0;

if (ui_tabs("settings-tabs", &active, tabs, 3, UI_TABS_SEGMENTED)) {
    load_page(active);
}
```

Styles:

- `UI_TABS_SEGMENTED` — pill container with a sliding elevated active indicator.
- `UI_TABS_UNDERLINE` — bottom border bar with a sliding accent indicator.

Returns true when `*active` changes.

### Sidebar item

```c
if (ui_sidebar_item("home", UI_ICON_HOME, "Home", page == 0, NULL))
    page = 0;

if (ui_sidebar_item("inbox", UI_ICON_MAIL, "Inbox", page == 1, "12"))
    page = 1;
```

Renders an icon, label, active indicator, and optional counter badge. Returns
true when clicked. The caller owns the active state; the widget does not mutate
it.

### Breadcrumbs

```c
static const char *const crumbs[] = { "Workspace", "Project", "Settings" };
int clicked = ui_breadcrumb(crumbs, 3);
if (clicked >= 0) navigate_to(clicked);
```

Returns the clicked index or -1. The last item is rendered as the current page
and is not clickable.

### Accordion

```c
bool open = false;
if (ui_accordion_begin("advanced", "Advanced settings", &open)) {
    ui_text("Hidden content");
    ui_accordion_end();
}
```

`ui_accordion_begin` draws the header and returns whether the body is open. When
it returns true, draw the body and call `ui_accordion_end`. When it returns
false, it has already closed the container. Do not call `ui_accordion_end` in
that case.

Clicking the header toggles `*open`.

### Tree node

```c
bool open = true;
if (ui_tree_node("src", "src", UI_ICON_FOLDER, 0, false, &open, selected)) {
    /* clicked */
}
if (open) {
    ui_tree_node("src-main", "main.c", UI_ICON_FILE, 1, true, NULL, false);
}
```

`depth` controls indentation. `is_leaf` hides the disclosure chevron. `open` may
be NULL for leaves. `selected` draws the active row. Returns true when clicked.

The caller recursively decides which children to render. The widget does not own
the tree model.

---

## 7. Progress, spinner, alert

```c
ui_progress("upload", 0.62f, 8.0f, ui_get_theme()->accent);
ui_progress_ring("score", 0.78f, 96.0f, 10.0f,
                 ui_get_theme()->success, "78");
ui_spinner(18.0f, ui_get_theme()->text_muted);
```

- `ui_progress(id, value_01, height, color)` is a horizontal bar.
- `ui_progress_ring(id, value_01, diameter, thickness, color, center_text)` is a
  circular indicator with optional centered text.
- `ui_spinner(size, color)` is an indeterminate rotating arc.

All values are clamped to 0..1. Progress widgets animate toward the supplied
value using retained state.

### Alert

```c
ui_alert(UI_VAR_DANGER, "Deployment failed",
         "The build exited with status 1. Check the logs.");
```

Renders a semantic icon, title, and message. Variants use the semantic theme
colors. It is informational; use a modal for a decision.

---

## 8. Tooltip

```c
ui_button_ex("Delete", .variant = UI_BTN_DANGER, .icon = UI_ICON_TRASH);
ui_tooltip("This action cannot be undone");
```

`ui_tooltip` attaches to the most recently added widget or box. It appears after
a 0.24 s hover delay, flips to stay inside the viewport, and draws at z 750.
Call it immediately after the target widget.

For an explicit button tooltip, prefer `.tooltip` on the descriptor. Both paths
use the same presentation.

---

## 9. Modal

```c
bool open = true;

if (ui_modal_begin(&(ui_modal_desc){
        .id = "rename",
        .open = &open,
        .title = "Rename project",
        .subtitle = "Choose a new name.",
        .width = 420.0f,
    })) {
    ui_input("new-name", name, sizeof name, "Project name");

    UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_END, .gap = 8) {
        if (ui_button_ex("Cancel", .variant = UI_BTN_OUTLINE)) open = false;
        if (ui_button("Rename")) { rename(name); open = false; }
    }

    ui_modal_end();
}
```

Or the macro:

```c
UI_MODAL("rename", &open, .title = "Rename project", .width = 420.0f) {
    ui_text("Modal body");
    if (ui_button("Close")) open = false;
}
```

Behavior:

- Draws a backdrop at z 400 and content at z 410.
- A click outside the content closes the modal and sets `*open = false`.
- Escape closes it.
- Focus is trapped inside the modal subtree.
- `ui_modal_begin` returns false when `*open` is false or the modal has just
  closed; in that case do not draw content and do not call `ui_modal_end`.
- Only one modal should be open at a time. The most recent one owns the focus
  trap.

`UI_MODAL` handles the conditional end automatically.

---

## 10. Toast

```c
ui_toast(UI_VAR_SUCCESS, "Saved", "Your changes are live.");
```

- Auto-dismisses after 4.2 seconds.
- Stacks up to 6 toasts; newest is slot 0.
- Draws at z 650, above content and modals.
- Variants use the semantic icon and color.
- The title and message are copied or referenced for the toast lifetime; prefer
  frame-valid strings or literals.

For formatted messages, use `ui_fmt`:

```c
ui_toast(UI_VAR_INFO, "Uploaded", ui_fmt("%d files", count));
```

Toasts are not interactive. For an actionable notification, use an alert in a
card or a modal.

---

## 11. Command palette

```c
typedef struct ui_cmd_action {
    const char *label;
    const char *category;
    const char *shortcut;
    ui_icon_id  icon;
} ui_cmd_action;

static const ui_cmd_action actions[] = {
    { "New file", "File", "Ctrl+N", UI_ICON_PLUS },
    { "Open settings", "App", "Ctrl+,", UI_ICON_SETTINGS },
    /* ... */
};

bool open = false;
int triggered = ui_command_palette("commands", &open, actions,
                                   (int)(sizeof actions / sizeof actions[0]));
if (triggered >= 0) run_action(triggered);
```

Behavior:

- Toggles with Ctrl/Cmd+K.
- Fuzzy filters by label and category.
- Up to 64 actions are matched.
- Arrow keys move the selection; Enter triggers it and closes the palette.
- Escape closes it.
- The query is retained by the palette ID, so reopening shows the previous query.
- Returns the triggered action index or -1.
- Draws at z 510 over a backdrop at z 500.

Use stable action labels. The index you receive is the index in the array you
passed, so keep the array order stable for the frame.

---

## 12. Table

```c
static const ui_table_col cols[] = {
    { "Name",     UI_GROW(2), true,  UI_ALIGN_START  },
    { "Status",   UI_GROW(1), false, UI_ALIGN_START  },
    { "Updated",  UI_PX(120), true,  UI_ALIGN_END    },
};

ui_table_begin("projects", cols, 3);

if (ui_table_header(&sort_col, &sort_asc)) {
    resort_rows(sort_col, sort_asc);
}

for (int i = 0; i < row_count; i++) {
    if (ui_table_row_begin(i, selected_row == i)) {
        selected_row = i;
    }

    UI_TABLE_CELL(0) { ui_text(rows[i].name); }
    UI_TABLE_CELL(1) { ui_status_badge(rows[i].status, UI_VAR_SUCCESS); }
    UI_TABLE_CELL(2) { ui_text(rows[i].updated); }

    ui_table_row_end();
}

ui_table_end();
```

Behavior:

- Columns support `title`, `width`, `sortable`, and `align`.
- `ui_table_header` draws the header row and updates `*sort_col` / `*sort_asc`
  when a sortable header is clicked. Returns true when the sort changed.
- `ui_table_row_begin(row_index, selected)` returns true when clicked.
- A row can contain arbitrary widgets, not just text.
- Alternating zebra rows, hover, and selected states come from the theme.
- Max 16 columns.
- You own sorting. The table reports the requested sort; it does not reorder
  rows.
- Use `UI_TABLE_CELL(col)` for automatic begin/end, or call
  `ui_table_cell_begin`/`ui_table_cell_end` manually.

---

## 13. Images and drop zones

### Simple image

```c
ui_image(image, UI_PX(240), UI_PX(160), UI_FIT_COVER);
```

`ui_image` returns a `ui_response`; images can be clickable if you wrap them in
an interactive box.

### Full descriptor

```c
ui_image_ex(avatar,
            .width = UI_PX(64),
            .height = UI_PX(64),
            .fit = UI_FIT_COVER,
            .radius = UI_RADIUS_FULL,
            .border = UI_BORDER(2.0f, ui_get_theme()->border),
            .alt = "User avatar",
            .tooltip = "Ada Lovelace");
```

`ui_image_desc` fields:

| Field | Meaning |
| --- | --- |
| `id` | optional widget ID |
| `image` | registered `ui_image_id` |
| `width`, `height` | sizes; defaults to intrinsic |
| `aspect_ratio` | optional override |
| `fit` | `UI_FIT_FILL/CONTAIN/COVER/NONE/SCALE_DOWN` |
| `uv` | sub-rectangle, zero means `UI_UV_FULL` |
| `radius` | rounded mask |
| `border` | frame border |
| `shadow` | drop shadow |
| `tint` | multiplicative color; zero means white |
| `blend_mode` | blend mode |
| `rotate_deg`, `scale` | transform |
| `alt` | screen-reader alternative text |
| `tooltip` | hover tooltip |

See [14-assets.md](14-assets.md) for decoding, registering, SVG, atlases, and
the cache.

### Nine-slice

```c
ui_image_9slice(panel, UI_9SLICE_ALL(12), UI_FILL, UI_PX(120), UI_COLOR_WHITE);
```

Nine-slice keeps the corners unscaled while stretching the edges and center.
Use it for frames, panels, and tooltips with complex borders.

### Sprite

```c
ui_sprite(atlas, sprite_id, UI_PX(32), UI_PX(32), UI_COLOR_WHITE);
```

Available only when not `VELLUM_FREESTANDING`.

### Drop zone

```c
const char *const *files = NULL;
int count = ui_drop_zone("files", UI_FILL, UI_PX(140),
                         "Drop files here",
                         "PNG, JPEG, WebP, SVG", &files);
if (count > 0) {
    for (int i = 0; i < count; i++) import_file(files[i]);
}
```

The zone highlights on drag hover. `out_files` receives the dropped paths for
this frame; the array is valid until the next frame. Input must be fed with
`ui_input_drag_hover` and `ui_input_drop_file` by the runner. See
[10-input-interaction.md](10-input-interaction.md).

---

## 14. Widget return-value cheat sheet

| Widget | Returns |
| --- | --- |
| `ui_button`, `ui_button_opt`, `ui_icon_button` | clicked |
| `ui_tag` | dismissed |
| `ui_color_swatch` | clicked |
| `ui_checkbox`, `ui_switch`, `ui_switch_card`, `ui_radio` | changed |
| `ui_slider`, `ui_slider_opt`, `ui_range_slider`, `ui_stepper` | changed |
| `ui_select`, `ui_select_opt` | changed |
| `ui_tabs` | changed |
| `ui_sidebar_item` | clicked |
| `ui_breadcrumb` | clicked index or -1 |
| `ui_accordion_begin` | open |
| `ui_tree_node` | clicked |
| `ui_modal_begin` | visible |
| `ui_command_palette` | triggered index or -1 |
| `ui_table_header` | sort changed |
| `ui_table_row_begin` | clicked |
| `ui_drop_zone` | dropped file count |
| `ui_image`, `ui_image_opt`, `ui_sprite` | `ui_response` |
| `ui_input`, `ui_input_opt`, `ui_textarea`, `ui_textarea_opt` | `ui_response` |

Widgets that return `void` are informational or decorative: `ui_badge`,
`ui_status_badge`, `ui_avatar`, `ui_progress`, `ui_progress_ring`, `ui_spinner`,
`ui_alert`, `ui_tooltip`, `ui_toast`, and all text/icon helpers.

Next: [09-data-visualization.md](09-data-visualization.md).
