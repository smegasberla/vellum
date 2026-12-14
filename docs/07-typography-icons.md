# Typography, Text, and Icons

Vellum uses the backend's text measurement and rendering. The core handles
UTF-8, grapheme clusters, wrapping, ellipsis, selection, editing, and IME. Font
files and shaping live in the optional backends.

- [1. Text options](#1-text-options)
- [2. Built-in text widgets](#2-built-in-text-widgets)
- [3. Fonts and weights](#3-fonts-and-weights)
- [4. Wrapping and alignment](#4-wrapping-and-alignment)
- [5. Measurement](#5-measurement)
- [6. Text inputs](#6-text-inputs)
- [7. Text editing behavior](#7-text-editing-behavior)
- [8. Selectable static text](#8-selectable-static-text)
- [9. Icons](#9-icons)
- [10. Code and keyboard shortcuts](#10-code-and-keyboard-shortcuts)
- [11. Accessibility and text scale](#11-accessibility-and-text-scale)

---

## 1. Text options

```c
ui_text_opt(&(ui_text_desc){
    .text = "A complete paragraph",
    .family = UI_FONT_SANS,
    .size = ui_get_theme()->font_size_base,
    .weight = UI_WEIGHT_REGULAR,
    .line_height = 1.42f,
    .letter_spacing = 0.0f,
    .color = ui_get_theme()->text_primary,
    .align = UI_TEXT_LEFT,
    .wrap = UI_WRAP_WORDS,
    .italic = false,
    .width = UI_FILL,
});
```

The macro form is shorter:

```c
ui_text_ex("A complete paragraph",
           .width = UI_FILL,
           .wrap = UI_WRAP_WORDS,
           .color = ui_get_theme()->text_secondary);
```

`ui_text_desc` fields:

| Field | Default | Meaning |
| --- | --- | --- |
| `text` | required | UTF-8 string, not copied |
| `family` | `UI_FONT_SANS` | `UI_FONT_SANS`, `UI_FONT_MONO`, `UI_FONT_DISPLAY` |
| `size` | theme base | logical pixels |
| `weight` | `UI_WEIGHT_DEFAULT` | 400, 500, 600, 700 |
| `line_height` | 1.42 | multiplier |
| `letter_spacing` | 0 | logical pixels between glyphs |
| `color` | text primary | RGBA |
| `align` | left | left, center, right |
| `wrap` | words | words, none, ellipsis |
| `italic` | false | requests the italic face |
| `width` | fit | `ui_size` |

The string must remain valid for the frame. Literals and application buffers
are fine; `ui_fmt` strings are valid until the next frame.

---

## 2. Built-in text widgets

| Function | Intent |
| --- | --- |
| `ui_h1(text)` | largest heading |
| `ui_h2(text)` | section heading |
| `ui_h3(text)` | subsection heading |
| `ui_h4(text)` | minor heading |
| `ui_text(text)` | body text, primary color |
| `ui_text_muted(text)` | secondary/muted body |
| `ui_text_small(text, color)` | small caption with explicit color |
| `ui_label(text)` | form label, medium weight |
| `ui_text_selectable(id, text)` | body text with selection and copy |
| `ui_code(text)` | inline monospace pill |
| `ui_kbd(shortcut)` | keyboard keycap |
| `ui_icon(icon, size, color)` | vector icon |

Example:

```c
UI_CARD(.padding = UI_PAD_ALL(20), .gap = 8) {
    ui_h3("Deploy");
    ui_text_muted("Ship the current build to production.");
    UI_ROW(.gap = 8, .align = UI_ALIGN_CENTER) {
        ui_code("main");
        ui_kbd("Ctrl+Enter");
    }
}
```

Headings pull their sizes and weights from the active theme. Change the theme's
font size tokens or text scale to change all typography globally.

---

## 3. Fonts and weights

Families:

```c
UI_FONT_SANS
UI_FONT_MONO
UI_FONT_DISPLAY
```

`UI_FONT_DISPLAY` is a semantic request; the backend may map it to the sans face
or a display face. The GL and PlutoVG text shaper uses the embedded font set
described below.

Weights:

```c
UI_WEIGHT_DEFAULT
UI_WEIGHT_REGULAR   /* 400 */
UI_WEIGHT_MEDIUM    /* 500 */
UI_WEIGHT_SEMIBOLD  /* 600 */
UI_WEIGHT_BOLD      /* 700 */
```

Italic is a boolean on `ui_text_desc`. The GL/PlutoVG stack includes an Inter
Italic face. The Cairo backend asks Pango for italic synthesis or the installed
italic face.

### Embedded fonts and shaping

`tools/embed_fonts.py` turns `web/fonts/` into `vl_embedded_fonts.c`:

- Inter Regular, Italic, Medium, SemiBold, Bold
- JetBrains Mono Regular, Medium
- DejaVu Sans
- Noto Sans JP subset
- Noto Emoji
- Noto Sans Devanagari subset

The GL and PlutoVG backends shape with HarfBuzz 10.2.0 and FriBidi 1.0.16. The
shaper handles:

- Latin and general scripts
- Arabic/Hebrew right-to-left runs
- Japanese
- monochrome emoji
- Devanagari conjuncts
- mixed-script fallback and wrapping

Font indices for the shaper are defined in `backends/vellum_text_shaper.h`
(`VL_SHAPE_FONT_COUNT` is 11). Applications do not need to reference them.

The Cairo backend uses the system font stack through Pango, with configurable
family names:

```c
vl_sdl2_run(&(vl_sdl2_app_desc){
    .sans_font = "Inter",
    .mono_font = "JetBrains Mono",
});
```

If those families are missing, Pango substitutes. For reproducible typography,
install the fonts or use the GL/PlutoVG embedded stack.

---

## 4. Wrapping and alignment

`UI_WRAP_WORDS` breaks on word boundaries. The engine is grapheme-aware, so it
does not split a combining sequence or a Unicode grapheme cluster.

`UI_WRAP_NONE` keeps one line. The text can overflow its box or be clipped by a
parent.

`UI_WRAP_ELLIPSIS` keeps one line and truncates with `...`.

```c
ui_text_ex("A very long title that must fit one line",
           .width = UI_PX(220), .wrap = UI_WRAP_ELLIPSIS);
```

Explicit `\n` always starts a new line, including with `UI_WRAP_NONE`.

Alignment applies to wrapped lines:

```c
ui_text_ex("Centered over multiple lines",
           .width = UI_FILL, .align = UI_TEXT_CENTER);
```

`ui_text_desc.width` participates in layout exactly like a container width. A
`UI_FILL` text takes the parent's content width, then wraps.

### Line height

`line_height` is a multiplier of the font size. The default 1.42 is tuned for
Inter. Monospace code often looks better at 1.5 or 1.6.

`letter_spacing` is in logical pixels, not ems. Positive values loosen text;
negative values tighten it. The measurement callback must include it.

---

## 5. Measurement

```c
ui_vec2 size = ui_measure_text_ex("Hello", UI_FONT_SANS, 14.0f,
                                  UI_WEIGHT_REGULAR, 0.0f);
```

This calls the active context's `measure_text` callback. It returns the size for
one unwrapped line.

Backends expose compatible callbacks:

```c
vl_cairo_measure_text(text, len, family, size, weight, renderer);
vl_gl_measure_text(utf8, len, family, size, weight, gl);
vl_pvg_measure_text(utf8, len, family, size, weight, pvg);
```

`ui_config.measure_text` is required for layout. If it is missing, text nodes
fall back to an estimate or zero, and wrapping will be wrong.

Measurement and rendering must agree exactly. If you replace a font or scale
text manually, update the measurement callback too.

---

## 6. Text inputs

Single line:

```c
ui_response r = ui_input_ex("email", buf, sizeof buf,
                            .placeholder = "you@example.com",
                            .icon = UI_ICON_MAIL,
                            .invalid = !valid,
                            .clearable = true,
                            .accessible_name = "Email address");

if (r.changed) { /* value changed this frame */ }
if (r.focused) { /* the field has keyboard focus */ }
```

Multiline:

```c
ui_textarea_opt(&(ui_input_desc){
    .id = "notes", .buf = notes, .cap = sizeof notes,
    .placeholder = "Notes...",
    .height = 160.0f,
    .monospace = true,
    .width = UI_FILL,
});
```

There is no `ui_textarea_ex` macro; use `ui_textarea_opt` with a descriptor, or
the positional `ui_textarea(id, buf, cap, placeholder, height)` form.

`ui_input_desc`:

| Field | Meaning |
| --- | --- |
| `id` | stable widget ID |
| `buf` | mutable UTF-8 buffer |
| `cap` | buffer capacity in bytes |
| `placeholder` | hint when empty |
| `accessible_name` | screen-reader label |
| `accessible_description` | optional help text |
| `icon` | leading icon |
| `password` | mask text and show an eye toggle |
| `clearable` | show a clear button |
| `disabled` | no input, dimmed |
| `invalid` | error border/state |
| `monospace` | monospace face |
| `auto_focus` | focus on first appearance |
| `width` | default `UI_FILL` |
| `height` | textarea height, default 96 |

`ui_response` fields relevant to inputs:

| Field | Meaning |
| --- | --- |
| `changed` | the text changed this frame |
| `focused` | the field has focus |
| `clicked` | clicked this frame |
| `hovered` | pointer over the field |
| `id` | resolved ID |
| `rect` | previous-frame rectangle |

`ui_input` and `ui_textarea` are the short forms. `ui_input_ex` is a macro over
the input descriptor; for a textarea, use `ui_textarea_opt` with a descriptor.

### Password fields

```c
ui_input_ex("password", pw, sizeof pw, .password = true);
```

The eye button toggles visibility. The underlying buffer is always plain UTF-8;
masking is visual only.

### Validation

```c
bool invalid = strlen(email) > 0 && !strchr(email, '@');
ui_input_ex("email", email, sizeof email, .invalid = invalid);
```

Vellum does not validate for you. Set `invalid` from application logic.

### Enter behavior

In a single-line input, Enter reports a change/activation to the widget but does
not insert a newline. In a textarea, Enter inserts `\n`. Escape blurs the field.

---

## 7. Text editing behavior

The editor supports:

| Action | Input |
| --- | --- |
| Move caret | Left/Right, Home/End |
| Move by word | Ctrl/Cmd+Left/Right |
| Select | Shift+arrows/Home/End |
| Select word | double click |
| Select line | triple click |
| Select all | Ctrl/Cmd+A |
| Copy | Ctrl/Cmd+C |
| Cut | Ctrl/Cmd+X |
| Paste | Ctrl/Cmd+V |
| Undo | Ctrl/Cmd+Z |
| Redo | Ctrl/Cmd+Y |
| Delete previous/next | Backspace/Delete |
| Delete word | Ctrl/Cmd+Backspace/Delete |
| Blur | Escape |
| Submit | Enter (single line) |

Behavior details:

- Movement is grapheme-aware, not byte- or codepoint-based.
- Selection can span wrapped lines.
- The undo stack holds 16 levels (`VL_MAX_UNDO`).
- The undo buffer capacity is 512 bytes (`VL_UNDO_BUF_CAP`); long edits may be
  grouped or truncated.
- The text buffer limit is 4096 bytes (`VL_MAX_TEXT_INPUT`).
- Clipboard uses `ui_set_clipboard`/`ui_get_clipboard` or the runner's OS hooks.
- IME preedit is rendered with the selection highlight; commit/cancel replace it.
- `ui_text_input_caret_rect` reports the caret rectangle for IME candidate
  windows.
- `ui_wants_keyboard(ctx)` tells a soft-keyboard host whether to show the IME.

Do not modify `buf` while the field is focused except through the widget. If an
application must replace the value, use the accessibility set-text path or wait
until the field is not focused.

---

## 8. Selectable static text

```c
ui_text_selectable("license", "MIT License\nCopyright (c) ...");
```

Selectable text supports mouse and keyboard selection and copy. It uses the
widget ID to retain selection across frames. Use a stable ID per block.

For read-only logs or code, prefer selectable text over a textarea; it has no
caret and no editing overhead.

---

## 9. Icons

`ui_icon` draws a crisp procedural stroke icon:

```c
ui_icon(UI_ICON_SEARCH, 18.0f, ui_get_theme()->text_muted);
```

Icons are vector paths rendered by the backend. They scale cleanly and inherit
the supplied color. `UI_ICON_NONE` is 0 and draws nothing.

Available icons:

| Navigation | Content | Actions | Media | Status |
| --- | --- | --- | --- | --- |
| `HOME` | `LAYERS` | `SEARCH` | `SUN` | `INFO` |
| `CHEVRON_DOWN` | `CHART` | `PLUS` | `MOON` | `ALERT` |
| `CHEVRON_UP` | `TABLE` | `MINUS` | `BELL` | `CHECK_CIRCLE` |
| `CHEVRON_LEFT` | `PALETTE` | `CHECK` | `STAR` | `X_CIRCLE` |
| `CHEVRON_RIGHT` | `LAYOUT` | `X` | `HEART` | `SPARKLES` |
| `ARROW_UP_RIGHT` | `SLIDERS` | `EDIT` | `EYE` | `REFRESH` |
| `ARROW_DOWN_RIGHT` | `SETTINGS` | `COPY` | `EYE_OFF` | `USERS` |
| | | `TRASH` | `DOWNLOAD` | `MAIL` |
| | | `UPLOAD` | `FOLDER` | `LOCK` |
| | | `FILE` | `CODE` | `GLOBE` |
| | | `TERMINAL` | `ZAP` | `INSPECT` |
| | | `ROCKET` | `SHIELD` | `FILTER` |
| | | | | `COMMAND` |

The enum is `ui_icon_id`; the final sentinel is `UI_ICON_COUNT`.

Icon buttons:

```c
if (ui_icon_button("settings", UI_ICON_SETTINGS, UI_BTN_GHOST, "Settings"))
    open_settings = true;
```

`ui_button_ex` also accepts `.icon` and `.trailing_icon`.

---

## 10. Code and keyboard shortcuts

```c
ui_code("cc -std=c99 app.c $(pkg-config --cflags --libs vellum)");
ui_kbd("Ctrl+K");
```

`ui_code` renders an inline monospace pill, not a code block. For multiline code,
use `ui_text_ex(code, .family = UI_FONT_MONO, .wrap = UI_WRAP_NONE)` inside a
scroll container.

`ui_kbd` renders one keycap. Split chords into separate keycaps:

```c
UI_ROW(.gap = 2, .align = UI_ALIGN_CENTER) {
    ui_kbd("Ctrl");
    ui_kbd("K");
}
```

Platform conventions: use Ctrl on Linux/Windows and Cmd on macOS. The built-in
command palette accepts both.

---

## 11. Accessibility and text scale

`ui_accessibility_options.text_scale` multiplies theme font sizes and is clamped
to 0.75..2.0. It applies to named text styles (`ui_h1`, `ui_text`, and so on)
and to text descriptors that use `0` for size. If you pass an explicit size, you
are responsible for scaling it.

```c
float scale = ui_get_accessibility_options(ctx).text_scale;
ui_text_ex("Custom", .size = 14.0f * scale);
```

Every text widget reports a text accessibility node. Inputs report their value,
placeholder, and invalid/disabled state. See
[11-accessibility.md](11-accessibility.md).

Next: [08-widgets.md](08-widgets.md).
