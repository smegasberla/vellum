# Vellum UI Documentation

Vellum UI (`libvellum`, `single_header/vellum.h`) is a portable, zero-dependency
ISO C99 hybrid declarative UI framework. You describe a frame with scoped builder
macros and function calls; Vellum measures, lays out, animates, hit-tests, and
emits a backend-neutral 2D command stream that any renderer can execute.

This documentation set covers the framework end to end: installation, the frame
model, layout, styling, every widget, input, accessibility, all backends,
assets, building, testing, and an API reference.

- Framework version: **1.1.0**
- License: **MIT** (see the file headers)
- Language: **ISO C99** for the public API, optional C++ only inside the
  HarfBuzz/FriBidi text-shaping bridge
- 291 core assertions, 48 backend assertions, and the Unicode 17.0 grapheme
  conformance suite pass on the reference Linux build

## Documentation map

| Document | Read it when you want to... |
| --- | --- |
| [01-installation.md](01-installation.md) | Install headers and libraries on Linux, macOS, or Windows; use pkg-config; uninstall |
| [02-quickstart.md](02-quickstart.md) | Build a first window and understand the frame lifecycle |
| [03-architecture.md](03-architecture.md) | Understand nodes, arenas, IDs, retained state, the six layout passes, and the command stream |
| [04-layout.md](04-layout.md) | Master `UI_ROW`, `UI_COL`, `UI_GRID`, sizing, flex, wrapping, scrolling, and positioning |
| [05-styling.md](05-styling.md) | Colors, gradients, shadows, borders, radii, transforms, themes, and design tokens |
| [06-animation.md](06-animation.md) | Easing, springs, color animation, and reduced-motion behavior |
| [07-typography-icons.md](07-typography-icons.md) | Text options, fonts, wrapping, text editing, keyboard shortcuts, and the icon set |
| [08-widgets.md](08-widgets.md) | Use every widget: forms, navigation, feedback, overlays, tables, and images |
| [09-data-visualization.md](09-data-visualization.md) | Draw canvases, paths, charts, and custom vector content |
| [10-input-interaction.md](10-input-interaction.md) | Feed mouse, keyboard, touch, IME, drag, and drop input; manage focus |
| [11-accessibility.md](11-accessibility.md) | Expose roles, states, actions, focus, and accessibility preferences |
| [12-backends.md](12-backends.md) | Render with Cairo, OpenGL, PlutoVG, Canvas2D/WebGPU, or write your own backend |
| [13-platform.md](13-platform.md) | Use native windows, trays, dialogs, file modals, and platform-specific builds |
| [14-assets.md](14-assets.md) | Decode images, parse SVG, build atlases, and use the LRU asset cache |
| [15-building.md](15-building.md) | Build with Make or CMake, compile applications, and cross-compile |
| [16-testing.md](16-testing.md) | Run the test suites, sanitizers, snapshots, and EGL integration tests |
| [17-api-reference.md](17-api-reference.md) | Look up a function, macro, type, or enum |
| [18-troubleshooting.md](18-troubleshooting.md) | Diagnose linker, font, backend, and platform problems |

## Recommended learning paths

**Application developer**

1. [01-installation.md](01-installation.md)
2. [02-quickstart.md](02-quickstart.md)
3. [04-layout.md](04-layout.md)
4. [05-styling.md](05-styling.md)
5. [08-widgets.md](08-widgets.md)
6. [10-input-interaction.md](10-input-interaction.md)
7. [13-platform.md](13-platform.md)

**Renderer or backend developer**

1. [03-architecture.md](03-architecture.md)
2. [09-data-visualization.md](09-data-visualization.md)
3. [12-backends.md](12-backends.md)
4. [17-api-reference.md](17-api-reference.md)

**Library integrator**

1. [01-installation.md](01-installation.md)
2. [15-building.md](15-building.md)
3. [13-platform.md](13-platform.md)
4. [18-troubleshooting.md](18-troubleshooting.md)

## The smallest useful mental model

```c
/* Once, outside the frame loop. */
ui_config cfg = {0};
ui_ctx *ctx = ui_create(&cfg);

/* Every frame. */
ui_begin_frame(ctx, width, height, dt);

UI_COL(.width = UI_FILL, .height = UI_FILL) {
    ui_h1("Hello");
    if (ui_button("Save")) { /* ... */ }
}

ui_cmd_list cmds = ui_end_frame(ctx);
renderer_draw(cmds); /* Cairo, OpenGL, PlutoVG, Canvas2D, or your backend */
```

Everything else in these documents elaborates on those six lines.

## Conventions used in these documents

- `ui_*` functions are the public core API.
- `vl_*` functions are optional backends, asset helpers, or platform helpers.
- `UI_*` macros are declarative builders, size constructors, or style helpers.
- `ui_size`, `ui_color`, `ui_theme`, and descriptors are value types unless a
  document explicitly says otherwise.
- A "frame" is one `ui_begin_frame` to `ui_end_frame` interval. Widget return
  values describe the frame that just ended.
- `ctx` is the context returned by `ui_create` or `ui_create_in_memory`.
- All colors are straight (non-premultiplied) RGBA unless an image flag says
  otherwise.
- Coordinates are logical pixels. The backend applies the DPI scale.

## Platform support at a glance

| Host | Core | Cairo | OpenGL | PlutoVG | Native platform | WASM |
| --- | --- | --- | --- | --- | --- | --- |
| Linux | yes | yes | yes | yes | Wayland + X11 | yes |
| macOS | yes | yes | yes | source exists | Cocoa source exists | yes |
| Windows | yes | via SDL2/Cairo | yes | yes | Win32 + WGL | yes |
| Bare metal / WASM | yes | no | no | no | no | yes |

The core, asset decoders, and Cairo/PlutoVG renderers are pure C99. The OpenGL
renderer uses a C ABI and loads GL entry points at runtime. The optional
HarfBuzz/FriBidi text shaper is the only C++ component in the repository; it is
compiled without exceptions and RTTI.

## Documentation validation status

The Linux commands, builds, installers, pkg-config files, and smoke programs in
these documents were executed on the reference machine. The Windows PowerShell
and `cmd.exe` scripts were written for Windows PowerShell 5.1 and PowerShell 7
and reviewed statically; PowerShell was not available on the documentation
authoring host, so they could not be executed here. See
[01-installation.md](01-installation.md) for the exact Windows validation status.

## Getting help

- Start with [18-troubleshooting.md](18-troubleshooting.md).
- For an API signature, check [17-api-reference.md](17-api-reference.md), then
  the corresponding public header in `include/`.
- The public headers are the normative API. If a document and a header disagree,
  the header wins.
