# Accessibility

Vellum builds a queryable accessibility snapshot every frame alongside the draw
command stream. Widgets publish semantic roles, names, values, states, and
actions. Native backends can consume the snapshot or map it to their platform
API.

Accessibility is **work in progress** at the platform integration level. The core
snapshot, roles, actions, and preferences are implemented and tested; the Win32
UI Automation provider exists; the macOS provider source exists but has not been
compiled on Linux; Linux AT-SPI is not implemented.

- [1. Options](#1-options)
- [2. Semantic descriptors](#2-semantic-descriptors)
- [3. Roles](#3-roles)
- [4. States](#4-states)
- [5. Setting semantics](#5-setting-semantics)
- [6. Reading the snapshot](#6-reading-the-snapshot)
- [7. Actions](#7-actions)
- [8. Focus and text](#8-focus-and-text)
- [9. Built-in widget semantics](#9-built-in-widget-semantics)
- [10. High contrast and reduced motion](#10-high-contrast-and-reduced-motion)
- [11. Platform providers](#11-platform-providers)
- [12. Testing](#12-testing)

---

## 1. Options

```c
typedef struct ui_accessibility_options {
    bool  high_contrast;
    bool  reduced_motion;
    float text_scale;   /* clamped to 0.75 .. 2.0 */
} ui_accessibility_options;

ui_set_accessibility_options(ctx, (ui_accessibility_options){
    .high_contrast = true,
    .reduced_motion = true,
    .text_scale = 1.25f,
});

ui_accessibility_options a11y = ui_get_accessibility_options(ctx);
```

Effects:

| Option | Effect |
| --- | --- |
| `high_contrast` | applies a high-contrast theme with stronger borders/text and adjusted semantic colors |
| `reduced_motion` | zeroes transitions, snaps animations, reduces kinetic motion |
| `text_scale` | multiplies theme font sizes; clamped to 0.75..2.0 |

The options are stored on the context. The WASM host exports
`vl_wasm_accessibility(hc, rm, scale)` so the browser can forward user
preferences.

High contrast applies immediately. If you replace the theme afterward, re-apply
the options or the high-contrast theme may be lost.

---

## 2. Semantic descriptors

Widgets accept accessibility fields directly:

```c
UI_CARD(.accessible_role = UI_A11Y_ROLE_GROUP,
        .accessible_name = "Account settings",
        .accessible_description = "Profile and security options") {
    /* ... */
}
```

`ui_box_desc` fields:

| Field | Meaning |
| --- | --- |
| `accessible_role` | semantic role; empty defaults to BUTTON for interactive boxes, GROUP for named boxes, NONE for decorative |
| `accessible_name` | short label |
| `accessible_description` | help text |
| `accessible_value` | textual value (inputs, combo boxes) |
| `accessible_state` | `UI_A11Y_STATE_*` bits |
| `accessible_value_min/max/now` | numeric range for sliders, progress, steppers |

For widgets, the widget itself registers the expected role and state. You only
need to add a name when there is no visible label:

```c
ui_input_ex("search", query, sizeof query,
            .icon = UI_ICON_SEARCH,
            .accessible_name = "Search projects",
            .accessible_description = "Filters the project list");
```

`ui_text_desc` and image descriptors expose equivalent `alt`/label fields where
applicable.

### Decorative elements

Leave `accessible_role` as `UI_A11Y_ROLE_NONE` for purely decorative dividers,
background gradients, and spacer boxes. Do not name them; they pollute the
screen-reader tree.

---

## 3. Roles

```c
typedef enum ui_accessible_role {
    UI_A11Y_ROLE_NONE = 0,
    UI_A11Y_ROLE_GROUP,
    UI_A11Y_ROLE_TEXT,
    UI_A11Y_ROLE_HEADING,
    UI_A11Y_ROLE_BUTTON,
    UI_A11Y_ROLE_LINK,
    UI_A11Y_ROLE_CHECKBOX,
    UI_A11Y_ROLE_SWITCH,
    UI_A11Y_ROLE_RADIO,
    UI_A11Y_ROLE_SLIDER,
    UI_A11Y_ROLE_TEXTBOX,
    UI_A11Y_ROLE_SEARCHBOX,
    UI_A11Y_ROLE_COMBOBOX,
    UI_A11Y_ROLE_OPTION,
    UI_A11Y_ROLE_TAB,
    UI_A11Y_ROLE_TAB_LIST,
    UI_A11Y_ROLE_MENU,
    UI_A11Y_ROLE_MENU_ITEM,
    UI_A11Y_ROLE_SEPARATOR,
    UI_A11Y_ROLE_DIALOG,
    UI_A11Y_ROLE_LIST,
    UI_A11Y_ROLE_LIST_ITEM,
    UI_A11Y_ROLE_TABLE,
    UI_A11Y_ROLE_ROW,
    UI_A11Y_ROLE_CELL,
    UI_A11Y_ROLE_IMAGE,
    UI_A11Y_ROLE_STATUS,
    UI_A11Y_ROLE_PROGRESS,
    UI_A11Y_ROLE_TREE,
    UI_A11Y_ROLE_TREE_ITEM,
    UI_A11Y_ROLE_SPIN_BUTTON,
    UI_A11Y_ROLE_MENU_BAR,
    UI_A11Y_ROLE_COLOR_WELL,
    UI_A11Y_ROLE_DATE_EDITOR,
    UI_A11Y_ROLE_TIME_EDITOR,
    UI_A11Y_ROLE_COLUMN_HEADER
} ui_accessible_role;
```

Map roles to the closest native API:

| Vellum | ARIA | UI Automation | NSAccessibility |
| --- | --- | --- | --- |
| `BUTTON` | button | Button | Button |
| `LINK` | link | Hyperlink | Link |
| `CHECKBOX` | checkbox | CheckBox | CheckBox |
| `SWITCH` | switch | ToggleButton | CheckBox |
| `RADIO` | radio | RadioButton | RadioButton |
| `SLIDER` | slider | Slider | Slider |
| `TEXTBOX` | textbox | Edit | TextField |
| `SEARCHBOX` | searchbox | Edit | SearchField |
| `COMBOBOX` | combobox | ComboBox | PopUpButton |
| `TAB` / `TAB_LIST` | tab / tablist | TabItem / Tab | Tab / TabGroup |
| `MENU` / `MENU_ITEM` | menu / menuitem | Menu / MenuItem | Menu / MenuItem |
| `DIALOG` | dialog | Window | Window |
| `TABLE` / `ROW` / `CELL` | table / row / cell | Table / DataItem | Table / Row |
| `TREE` / `TREE_ITEM` | tree / treeitem | Tree / TreeItem | Outline |
| `PROGRESS` | progressbar | ProgressBar | ProgressIndicator |
| `IMAGE` | img | Image | Image |

A role is a semantic claim. Do not mark a layout `GROUP` as `BUTTON`.

---

## 4. States

```c
enum {
    UI_A11Y_STATE_FOCUSABLE       = 1u << 0,
    UI_A11Y_STATE_FOCUSED         = 1u << 1,
    UI_A11Y_STATE_DISABLED        = 1u << 2,
    UI_A11Y_STATE_CHECKED         = 1u << 3,
    UI_A11Y_STATE_SELECTED        = 1u << 4,
    UI_A11Y_STATE_EXPANDED        = 1u << 5,
    UI_A11Y_STATE_REQUIRED        = 1u << 6,
    UI_A11Y_STATE_READONLY        = 1u << 7,
    UI_A11Y_STATE_INVALID         = 1u << 8,
    UI_A11Y_STATE_BUSY            = 1u << 9,
    UI_A11Y_STATE_HIDDEN          = 1u << 10,
    UI_A11Y_STATE_PRESSED         = 1u << 11,
    UI_A11Y_STATE_MULTISELECTABLE = 1u << 12,
    UI_A11Y_STATE_PROTECTED       = 1u << 13,
    UI_A11Y_STATE_MULTI_LINE      = 1u << 14
};
```

Combine with `|`. Dynamic states such as focused, disabled, and pressed are added
automatically by the interaction layer; you usually only set semantic states such
as checked, selected, expanded, required, invalid, and read-only.

```c
ui_checkbox("terms", "Accept terms", &accepted); /* checked is automatic */
ui_input_ex("email", email, sizeof email, .invalid = !valid_email);
```

For `ui_input_ex`, `invalid`, `disabled`, and multi-line are reflected
automatically. For containers, set them explicitly.

---

## 5. Setting semantics

Three paths:

### Descriptor fields

Preferred for boxes and custom interactive regions:

```c
UI_CARD(.interactive = true, .focusable = true,
        .accessible_role = UI_A11Y_ROLE_BUTTON,
        .accessible_name = "Open project") { /* ... */ }
```

### Apply to the last widget

```c
ui_button("Open");
ui_accessibility_set_last((ui_accessible_semantics){
    .role = UI_A11Y_ROLE_BUTTON,
    .name = "Open selected project",
    .description = "Opens the highlighted project in a new window",
    .state = UI_A11Y_STATE_FOCUSABLE,
});
```

`ui_accessibility_set_last` attaches to the most recently created node. This is
useful for composite widgets that draw themselves.

### Apply by ID

```c
ui_accessibility_set(ctx, id, (ui_accessible_semantics){
    .role = UI_A11Y_ROLE_BUTTON,
    .name = "Save",
    .state = UI_A11Y_STATE_FOCUSABLE,
});
```

`ui_accessibility_set` requires a stable ID that exists in the current frame.

`ui_accessible_semantics` fields: `role`, `name`, `description`, `value`,
`state`, `value_min`, `value_max`, `value_now`.

---

## 6. Reading the snapshot

```c
uint32_t count = ui_accessibility_node_count(ctx);

for (uint32_t i = 0; i < count; i++) {
    ui_accessible_node node;
    if (!ui_accessibility_node_at(ctx, i, &node)) continue;
    printf("role=%d name=%s value=%s\n", node.role,
           node.name ? node.name : "",
           node.value ? node.value : "");
}
```

`ui_accessible_node`:

| Field | Meaning |
| --- | --- |
| `id` | widget ID, 0 if none |
| `node_index` | ephemeral index, valid until next frame |
| `parent_node_index` | parent index or `UINT32_MAX` |
| `role` | semantic role |
| `state` | state bits |
| `rect` | resolved screen rectangle |
| `name`, `description`, `value` | UTF-8 strings, frame-valid |
| `value_min/max/now` | numeric range |

Find a node by ID:

```c
ui_accessible_node node;
if (ui_accessibility_find(ctx, ui_hash_id("search"), &node)) {
    /* ... */
}
```

The snapshot is rebuilt every frame. Do not retain node pointers or indices
across frames. Copy strings if you need them longer than the frame.

Ordering is paint order (depth-first). `parent_node_index` lets a provider build
a tree. Nodes with role `NONE` and no name are usually omitted from the exported
tree; check the provider implementation.

---

## 7. Actions

```c
bool ui_accessibility_focus(ui_ctx *ctx, ui_id id);
bool ui_accessibility_perform_action(ui_ctx *ctx, ui_id id,
                                     ui_accessible_action action, float value);
bool ui_accessibility_set_text(ui_ctx *ctx, ui_id id, const char *utf8);
```

Actions:

| Action | Meaning |
| --- | --- |
| `UI_A11Y_ACTION_FOCUS` | move focus to the widget |
| `UI_A11Y_ACTION_ACTIVATE` | press/click a button, toggle a checkbox, select a tab |
| `UI_A11Y_ACTION_INCREMENT` | increase a slider/stepper by one step |
| `UI_A11Y_ACTION_DECREMENT` | decrease a slider/stepper by one step |
| `UI_A11Y_ACTION_SET_VALUE` | set a numeric value (use `value`) |

`perform_action` returns true if the widget accepted the action. It runs at the
next interaction resolution, so the visual result appears in the next frame.

`ui_accessibility_set_text` replaces a text field's value and queues the change
for the next frame. Use it for IME or voice dictation; do not write into the
buffer while the field is focused.

### Custom actions

For a custom widget, handle actions in your own code by checking `id` and
performing the operation. There is no registration callback for widget actions;
the built-in widgets implement the mapping.

---

## 8. Focus and text

- Focus traversal is documented in [10-input-interaction.md](10-input-interaction.md).
- A modal traps focus in its subtree.
- `ui_accessibility_focus` focuses programmatically and works even if the widget
  is not currently under the pointer.
- Text nodes expose their text as `name` or `value`, depending on role.
- Selectable text reports selection state and supports copy.
- Text inputs expose placeholder, value, invalid, disabled, required, read-only,
  and multi-line states.
- Password fields expose `UI_A11Y_STATE_PROTECTED` and do not expose the plain
  value; check the provider. Do not leak the password into `accessible_value`.

`ui_text_input_caret_rect` is for IME candidate placement, not screen readers.

---

## 9. Built-in widget semantics

| Widget | Role | Notable states |
| --- | --- | --- |
| Heading | `HEADING` | level implied by order |
| Text | `TEXT` | — |
| Button | `BUTTON` | focusable, focused, pressed, disabled |
| Icon button | `BUTTON` | name from tooltip |
| Checkbox | `CHECKBOX` | checked, focusable |
| Switch | `SWITCH` | checked |
| Radio | `RADIO` | checked |
| Slider | `SLIDER` | value min/max/now |
| Stepper | `SPIN_BUTTON` | value min/max/now |
| Input | `TEXTBOX` or `SEARCHBOX` | invalid, required, protected, multi-line |
| Select | `COMBOBOX` | expanded, value |
| Tabs | `TAB` / `TAB_LIST` | selected |
| Sidebar item | `LINK` or `BUTTON` | selected |
| Breadcrumb | `LINK` | selected on current |
| Accordion | `BUTTON` | expanded |
| Tree node | `TREE_ITEM` | expanded, selected |
| Progress | `PROGRESS` | value min/max/now |
| Alert | `STATUS` | — |
| Modal | `DIALOG` | modal focus trap |
| Table | `TABLE` / `ROW` / `CELL` / `COLUMN_HEADER` | selected |
| Image | `IMAGE` | alt text |
| Color swatch | `COLOR_WELL` | selected |
| Tag | `GROUP` | dismiss button if dismissible |

Composite widgets such as the command palette publish a dialog/list/menu tree.
Inspect the snapshot in the inspector or tests if you need the exact shape.

---

## 10. High contrast and reduced motion

High contrast:

- stronger borders and dividers
- higher text contrast
- adjusted semantic colors
- focus ring remains visible

Reduced motion:

- transitions snap
- springs snap
- hover/press/focus progress jumps
- kinetic scrolling is reduced

Both are runtime options, not compile-time flags. A host should expose them in
application settings or read them from the OS.

Text scale clamps to 0.75..2.0. Layout reflows automatically because text
measurement uses the scaled size.

---

## 11. Platform providers

| Platform | Provider | Status |
| --- | --- | --- |
| Windows | UI Automation (`vellum_win32_a11y.inc`) | implemented; tree, bounds, focus/structure/property events, invoke/value/toggle/range/expand-collapse patterns; cross-compiles for Win64 |
| macOS | `NSAccessibilityElement` tree in `vellum_macos.m` | source implemented; not compiled on the Linux reference host; not exercised with VoiceOver |
| Linux | none | AT-SPI is not implemented; the snapshot is available to applications and tests |
| Web | none built in | the Canvas2D host does not export a semantic DOM; a host could mirror the snapshot to ARIA |
| WASM | snapshot available | `vl_wasm_accessibility` sets preferences |

Known gaps:

- UIA TextPattern and NSAccessibility text-range selection are not implemented.
- Browser semantic DOM export is not implemented.
- Linux AT-SPI is not implemented.
- Native providers have not been end-to-end tested with Narrator or VoiceOver on
  the reference host.
- Color emoji and broader script-by-script visual acceptance remain open.

Treat the platform accessibility story as incomplete. The core snapshot and
actions are stable; the adapters are not yet production-verified.

---

## 12. Testing

The core tests exercise roles, states, names, and actions through the snapshot.
A minimal test:

```c
ui_begin_frame(ctx, 400, 300, 1.0f / 60.0f);
ui_button("Save");
ui_cmd_list cmds = ui_end_frame(ctx);

ui_accessible_node node;
bool found = ui_accessibility_find(ctx, ui_hash_id("Save"), &node);
assert(found);
assert(node.role == UI_A11Y_ROLE_BUTTON);
assert(node.name && strcmp(node.name, "Save") == 0);
assert(node.state & UI_A11Y_STATE_FOCUSABLE);
```

Run `make test` for the core suite. See [16-testing.md](16-testing.md) for the
exact commands and current counts.

For a real audit, test with:

- Windows Narrator and Accessibility Insights
- macOS VoiceOver
- Orca on Linux once an AT-SPI provider exists
- keyboard-only navigation with the mouse disconnected
- 200% text scale and high contrast

Next: [12-backends.md](12-backends.md).
