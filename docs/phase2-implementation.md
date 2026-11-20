# Vellum Phase 2 — Advanced Text, Pro Widgets, Accessibility & Feedback

Phase 1 remains complete. Phase 2 is a multi-work-package effort and is **not complete**; a passing core test suite does not imply that every requested platform feature is finished or natively accepted.

## Compatibility decision

The user approved bundling a static shaping and fallback-font stack for the PlutoVG standalone build. Keep Vellum's core C99 API freestanding; isolate the C++ shaping implementation behind the text backend and preserve statically linked/no-system-runtime-dependency desktop builds. Bundle and record licenses for all third-party code and fonts. Do not silently substitute the Cairo/Pango-only path for PlutoVG coverage.

## Current implementation status

### Accessibility semantics, actions & widgets

- The public C API exposes semantic roles, names, descriptions, values, state, bounds, hierarchy snapshots, ID lookup, focus, activation, range actions and queued text replacement (`ui_accessibility_set_text`).
- Semantic annotations cover common controls and composite widgets, including text inputs/areas (password values are protected), tabs, links, tables/rows/cells/column headers, tree items, images, progress indicators and alerts.
- Selectable static text supports pointer selection, selected-state/value reporting and clipboard copy. Regression tests cover these flows and host-driven checkbox, slider, select, text-field and focus actions.
- Keyboard focus includes spatial arrow navigation and overlay filtering. High-contrast, reduced-motion and text-scale preferences are available; Windows/macOS preference polling and browser preference forwarding are implemented. Browser text scale remains 1.0.

### Native screen-reader adapters

- **Windows UI Automation:** `backends/vellum_win32.c` includes a server-side UIA fragment provider exposed through `WM_GETOBJECT`. It maps the semantic snapshot to UIA roles, names/help/values, bounds, parent/child/sibling navigation, focus and states. It implements Invoke, Value, Toggle, RangeValue and ExpandCollapse patterns where applicable, plus focus, structure and property-change notifications. UIA TextPattern/text-range selection is not implemented yet; static text is exposed through its semantic name and selected state/value. The Win64 target cross-compiles and links the Windows UI Automation/OLE system libraries. This is a build check only; Narrator/UIA runtime behavior has not been validated on Windows.
- **macOS NSAccessibility:** `backends/vellum_macos.m` implements a per-view `NSAccessibilityElement` hierarchy, role/value/state/bounds exposure, focus reporting, common actions and layout/focus/value notifications. Selected static text is reflected as value/state, but native text-range selection APIs are not implemented yet. This Objective-C file is not compiled on the current Linux host, and VoiceOver behavior has not been validated on macOS. Treat the adapter as implemented in source, not platform-accepted.
- **Not implemented:** Linux AT-SPI; a browser DOM/ARIA mirror (the browser currently forwards contrast and reduced-motion preferences only); end-to-end VoiceOver, Narrator, or Linux screen-reader tests.

### Internationalization & complex text

- Implemented: a private C ABI/C++ bridge uses vendored HarfBuzz 10.2.0 and FriBidi 1.0.16. The public/core API and layout/editing code remain C99. PlutoVG and OpenGL both shape text for measurement and rendering, reorder directional runs, choose a fallback for each grapheme cluster, and render HarfBuzz glyph IDs through PlutoVG outlines / the GL glyph atlas.
- Implemented: the shared embedded-font table is indexed by `backends/vellum_text_shaper.h`: 0–4 Inter weights/styles, 5–6 JetBrains Mono, 7 DejaVu Sans, 8 a Noto Sans JP subset, 9 Noto Emoji, and 10 a static Noto Sans Devanagari subset. Devanagari-script grapheme clusters prefer the Devanagari face. Coverage tests exercise Latin, Arabic/Hebrew directionality, Japanese, monochrome emoji, and Devanagari conjunct shaping. Linux standalone and MinGW builds statically link this stack without a system HarfBuzz/FriBidi or C++ runtime dependency.
- Implemented: the most recent layout codepoint-advancement sites use `vl_utf8_grapheme_next`; text editing and IME/preedit/cancel/commit support were added earlier in the phase.
- Validation: the official Unicode 17.0.0 `GraphemeBreakTest.txt` fixture passes all 766 vectors and 1,391 boundary checks through the C99 core function. Grapheme-aware layout advancement, editing, caret movement, and selection have targeted regressions.
- Limitations / remaining: Noto Emoji is monochrome; Noto Sans JP and Noto Sans Devanagari are subsets, and unsupported graphemes still fall back to the primary font's missing-glyph outline. A mixed-script wrap geometry regression, PlutoVG/OpenGL backend smoke tests, and a reviewed PlutoVG visual snapshot are now present; broader script-by-script visual acceptance (beyond this sample) and native/browser IME candidate-window acceptance remain outstanding. Attributed inline spans (style, links, selection) with wrapping and hit testing are also not implemented.
- IME regression coverage: a dedicated C99 test now inspects deferred draw commands and verifies that the selected preedit byte span is highlighted at the expected geometry, before the preedit glyphs, in both single-line input and multiline textarea.
- Cairo/Pango remains an optional independent backend and is not used as a substitute for PlutoVG coverage.

### Pro widgets

- Existing: flex/grid, scroll containers, floating selects, modal/command palette, sortable table and vector canvas.
- Implemented: fixed-row-height `ui_virtual_list_begin/end()` with two-row overscan and top/bottom spacers; a 100,000-item test checks that the builder emits only a visible window.
- Remaining: nested context menus; split/dock/tab panels; virtualized-table integration and variable-height list policy; HSV picker; date/time picker; reorderable list; node graph editor.

### Audio/haptics

- Implemented: optional callback configured per context and runtime setter; automatic hover/press/activate events plus custom event emission.
- Remaining: wire value-change/menu/drag events consistently, add a PulseLab sound/haptic example, document platform haptic adapters, and verify callback lifetime/reentrancy behavior.

## Validation

Host-side builds are separate from native OS acceptance; a cross-compile is not a screen-reader test.

- `make test`: **290/290** core assertions passed in normal and ASan/UBSan runs; this includes selected-preedit-span highlight geometry checks for both input and textarea. The single-header compile/run passed; **48/48** backend assertions passed, including shaped mixed-script wrapping and nonempty PlutoVG/OpenGL rendering. The text-shaper suite passed Latin shaping, Arabic RTL cluster order, mixed Hebrew/punctuation ordering, Japanese and emoji fallback, Devanagari conjunct shaping, and measured-advance checks. The Unicode 17.0.0 grapheme fixture passed **766 vectors / 1,391 boundary checks**. `make snapshots` generated and we inspected `snapshots/11_phase2_text_scripts_pvg.png`.
- `make standalone pulselab`: both Linux executables built with `musl-gcc -static`; `file` reports statically linked ELF binaries, and `ldd` reports no dynamic dependencies. The HarfBuzz/FriBidi bridge objects contain no C++ runtime symbols.
- `make win64`: MinGW cross-build passed with the new static shaping archive. The PE imports OS libraries (including UI Automation/OLE and the Windows C runtime) but no HarfBuzz/FriBidi or libstdc++ runtime DLL. This is a cross-build only; Windows runtime, Narrator, and UIA client behavior remain unvalidated.
- Release CMake build and CTest passed **3/3** suites (core, Unicode grapheme fixture, and text shaper). `make gl` and `make snapshots` passed; snapshot output includes both Cairo and PlutoVG variants.
- macOS Objective-C source was not compiled or run here. Linux AT-SPI, browser semantic export, native IME acceptance, and real screen-reader acceptance remain outstanding.

## Acceptance checklist

- [x] Unicode 17.0 `GraphemeBreakTest.txt` (766 vectors / 1,391 boundaries) and targeted grapheme-aware caret/selection regressions.
- [ ] Broader Arabic/Hebrew BiDi and punctuation acceptance; full script-by-script visual acceptance beyond the checked samples.
- [x] Devanagari fallback font and conjunct shaping regression; mixed-script wrapped-text geometry and PlutoVG/OpenGL rendering smoke tests; reviewed PlutoVG snapshot at `snapshots/11_phase2_text_scripts_pvg.png`.
- [x] Static fallback-font bundle and third-party/font license notices are recorded; direct coverage/shaping tests exercise Arabic, Japanese, Devanagari, and monochrome emoji fallback.
- [ ] Color emoji and PlutoVG-vs-Pango reference captures.
- [x] Selected-preedit-span highlight regression for single-line input and multiline textarea (command geometry/color/order verified).
- [ ] IME preedit, commit, cancel, candidate-window positioning, CJK input and dead-key input on SDL/native and browser paths.
- [ ] Nested menus, split resizing, dock/undock/reorder, 100k-row virtualization, HSV/date/time pickers, drag-reorder and graph interactions are keyboard- and pointer-operable.
- [ ] Focus traversal/traps across widgets and overlays; browser DOM/ARIA and Linux AT-SPI; real screen-reader tree, actions and live updates on Windows/macOS/Linux/browser; OS contrast/reduced-motion settings honored.
- [ ] Feedback events are deterministic and optional; app example produces hover/click micro-sounds and platform haptics without audio dependencies in the core.
- [ ] C99, sanitizer, single-header, WASM, Cairo/Pango, PlutoVG standalone, OpenGL, Windows and macOS build/test coverage updated; native platform acceptance recorded separately.
