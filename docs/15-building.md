# Building and Compiling Projects

This chapter covers the repository build, every Make and CMake target, the exact
artifacts, and how to compile an application against Vellum. For installing into
a prefix, see [01-installation.md](01-installation.md).

- [1. Build systems at a glance](#1-build-systems-at-a-glance)
- [2. Make targets](#2-make-targets)
- [3. CMake options and targets](#3-cmake-options-and-targets)
- [4. Build artifacts](#4-build-artifacts)
- [5. Compiling an application](#5-compiling-an-application)
- [6. Single-header build](#6-single-header-build)
- [7. WASM build](#7-wasm-build)
- [8. Windows cross-build](#8-windows-cross-build)
- [9. Static Linux and musl](#9-static-linux-and-musl)
- [10. Regenerating generated files](#10-regenerating-generated-files)
- [11. Reproducible and clean builds](#11-reproducible-and-clean-builds)
- [12. Compiler support and flags](#12-compiler-support-and-flags)

---

## 1. Build systems at a glance

### Make

```bash
make lib          # core + assets + text shaper
make test         # all tests and sanitizers
make all          # everything, including apps and WASM
```

Fast, Linux-first, produces `build/` and `bin/`. Uses `gcc`, `c++`, `clang`,
`musl-gcc`, and MinGW cross-compilers.

### CMake

```bash
cmake -S . -B build-cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-cmake --parallel
ctest --test-dir build-cmake --output-on-failure
```

Portable, multi-config on Visual Studio/Xcode, exposes targets for
`add_subdirectory`, and has install rules.

Use CMake when:

- you build on Windows with MSVC
- you want an IDE project (Visual Studio, Xcode)
- you consume Vellum through `add_subdirectory`
- you need macOS/Obj-C or Win32 compilation

Use Make when:

- you want the full demo gallery and snapshots on Linux
- you want the static musl standalone binaries
- you want the WASM demos
- you want the fastest path to `make test`

---

## 2. Make targets

Run `make help` if the Makefile provides one; otherwise the table below is the
authoritative target list.

### Core and assets

| Target | Output | Description |
| --- | --- | --- |
| `lib` | `build/libvellum.a`, `libplutovg.a`, `libplutosvg.a`, `libwebpdec.a`, `libvellum_text_shaper.a` | core and vendored dependencies |
| `text-shaper` | `build/libvellum_text_shaper.a` | HarfBuzz/FriBidi bridge only |
| `amalgamate` | `single_header/vellum.h` | regenerate the single header |

### Applications

| Target | Output | Description |
| --- | --- | --- |
| `sdl2` | `bin/vellum_studio` | SDL2 + Cairo/Pango showcase |
| `hello` | `bin/hello_world` | minimal starter |
| `gl` | `bin/vellum_studio_gl` | SDL2 + OpenGL 3.3 showcase |
| `standalone` | `VellumStudio-linux-x86_64` | static native Wayland/X11 app |
| `pulselab` | `PulseLab-linux-x86_64` | static PulseLab demo |
| `liquid-glass` | `LiquidGlass-linux-x86_64` | glass effect demo |
| `glass-prism` | `GlassPrismHero-linux-x86_64` | hero demo |
| `win64` | `bin/VellumStudio-windows-x86_64.exe` | MinGW cross-build |
| `macos` | `bin/VellumStudio-macos` | macOS build |

### Tests, snapshots, housekeeping

| Target | Output |
| --- | --- |
| `test` | strict C99, Clang ASan/UBSan, text shaper, grapheme, single-header smoke, Phase 1 backends with EGL |
| `snapshots` | `bin/vellum_snapshot` plus PNG/SVG gallery |
| `wasm` | `web/showcase.wasm`, `web/pulselab.wasm` |
| `clean` | removes `build/` and `bin/` |

### Typical sessions

```bash
# Core development
make lib -j"$(nproc)"
make test

# Desktop apps
make sdl2 hello gl -j"$(nproc)"
./bin/hello_world

# Full gallery
make all -j"$(nproc)"

# Static distribution binaries
make standalone pulselab liquid-glass glass-prism -j"$(nproc)"
```

### Variables

| Variable | Default | Purpose |
| --- | --- | --- |
| `CC` | `gcc` | C compiler |
| `CXX` | `c++` | C++ compiler for the text shaper |
| `AR` | `ar` | archiver |
| `WASM_CC` | `clang` | WASM compiler |
| `MUSL_CC` | `musl-gcc` | static Linux compiler |
| `WIN_CC` / `WIN_CXX` / `WIN_AR` | `x86_64-w64-mingw32-*` | Windows cross-compilers |
| `PKG_CONFIG` | `pkg-config` | optional feature discovery |

```bash
make lib CC=clang CXX=clang++
make test CC=clang
make wasm WASM_CC=clang
```

### Feature discovery

The Makefile uses `pkg-config` for:

- Cairo + Pango (`cairo`, `pangocairo`)
- SDL2 (`sdl2`)
- EGL (`egl`)

If a package is missing, the corresponding app target fails with a compiler or
link error. The core, assets, static standalone, and test targets (except the EGL
backend test) do not need those packages.

---

## 3. CMake options and targets

```cmake
cmake_minimum_required(VERSION 3.16)
project(vellum VERSION 1.1.0 LANGUAGES C)
```

C99, no compiler extensions.

### Options

| Option | Default | Requires |
| --- | --- | --- |
| `VELLUM_BUILD_ASSETS` | ON | vendored sources |
| `VELLUM_BUILD_GL` | ON | assets, C++, Python 3 |
| `VELLUM_BUILD_PLATFORM` | ON | GL, platform SDK |
| `VELLUM_BUILD_SDL2` | ON | pkg-config SDL2 + Cairo/Pango |
| `VELLUM_BUILD_TESTS` | ON | — |

Disable optional components on minimal systems:

```bash
cmake -S . -B build \
  -DVELLUM_BUILD_ASSETS=OFF \
  -DVELLUM_BUILD_GL=OFF \
  -DVELLUM_BUILD_PLATFORM=OFF \
  -DVELLUM_BUILD_SDL2=OFF \
  -DVELLUM_BUILD_TESTS=ON
cmake --build build --parallel
```

### Targets

| Target | Type | Description |
| --- | --- | --- |
| `vellum` | static | core |
| `vellum_assets` | static | assets + PlutoVG + PlutoSVG + WebP |
| `vellum_fribidi` | static | vendored FriBidi C sources |
| `vellum_harfbuzz` | static | vendored HarfBuzz C++ |
| `vellum_text_shaper` | static | C ABI shaping bridge |
| `vellum_fonts` | static | generated embedded fonts |
| `vellum_gl` | static | OpenGL renderer |
| `vellum_platform` | static | native platform backend |
| `vellum_sdl2_cairo` | static | Cairo renderer + SDL2 runner |
| `test_vellum` | executable | core suite (291 assertions) |
| `test_grapheme_break` | executable | Unicode 17.0 conformance |
| `test_text_shaper` | executable | shaping/bidi/fallback |
| `vellum_studio_gl` | executable | GL demo |
| `vellum_studio` | executable | Cairo demo |
| `hello_world` | executable | minimal app |

There is no Phase 1 backend test target in CMake; that test is wired in the
Makefile.

### Build and test

```bash
cmake -S . -B build-cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-cmake --parallel 20
ctest --test-dir build-cmake --output-on-failure
```

Multi-config generators:

```bash
cmake --build build-cmake --config Release --parallel 20
ctest --test-dir build-cmake -C Release --output-on-failure
```

### `add_subdirectory`

```cmake
set(VELLUM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(VELLUM_BUILD_SDL2 OFF CACHE BOOL "" FORCE)
add_subdirectory(vellum)
target_link_libraries(my_app PRIVATE vellum)
```

For GPU:

```cmake
target_link_libraries(my_app PRIVATE vellum_gl vellum_assets vellum)
```

For native platform:

```cmake
target_link_libraries(my_app PRIVATE vellum_platform vellum_gl vellum_assets vellum)
```

The `vellum` target exposes `include/` publicly. Internal includes stay private.

### Install

```bash
cmake --install build-cmake --prefix "$HOME/.local"
```

Installs headers and archives, not applications or tests. CMake does not generate
`.pc` files; use the headers and archives directly or generate your own package
metadata. See [01-installation.md](01-installation.md).

---

## 4. Build artifacts

### `build/`

| Artifact | Contents |
| --- | --- |
| `libvellum.a` | the eight core translation units |
| `libplutovg.a` | PlutoVG rasterizer |
| `libplutosvg.a` | PlutoSVG parser/rasterizer |
| `libwebpdec.a` | WebP decoder |
| `libvellum_text_shaper.a` | HarfBuzz + FriBidi + bridge, glibc build |
| `libvellum_text_shaper_musl.a` | static musl build |
| `libvellum_text_shaper_win.a` | MinGW build |
| `vl_embedded_fonts.c` / `.o` | generated fonts |
| `vl_embedded_fonts.musl.o` / `.win.o` | static/cross variants |
| `test_*` | test executables |

The Unix installer additionally creates:

- `libvellum_assets.a`
- `libvellum_gl.a`
- `libvellum_fonts.a`
- `libvellum_sdl2_cairo.a`
- `libvellum_platform.a`

These are not Makefile targets; the scripts compile the corresponding sources
and archive them for installation.

### `bin/`

`vellum_studio`, `vellum_studio_gl`, `hello_world`, `vellum_snapshot`, and the
Windows executable.

### Repository root

- `VellumStudio-linux-x86_64`
- `PulseLab-linux-x86_64`
- `LiquidGlass-linux-x86_64`
- `GlassPrismHero-linux-x86_64`

These are the static musl standalone outputs.

---

## 5. Compiling an application

### Installed, pkg-config

```bash
cc -std=c99 app.c $(pkg-config --cflags --libs vellum) -o app
```

### Installed, explicit

```bash
cc -std=c99 -I"$PREFIX/include" app.c \
   -L"$PREFIX/lib" -lvellum -lm -o app
```

### Source tree, archives

```bash
cc -std=c99 -Iinclude -Isrc app.c \
   build/libvellum.a -lm -o app
```

For assets:

```bash
cc -std=c99 -Iinclude -Ithird_party/plutovg/include \
   -Ithird_party/plutosvg/source -Ithird_party/webpdec -Ithird_party/webpdec/src \
   -DPLUTOVG_BUILD_STATIC -DPLUTOSVG_BUILD_STATIC -DHAVE_CONFIG_H \
   app.c backends/vellum_assets.c third_party/plutovg/source/*.c \
   third_party/plutosvg/source/plutosvg.c \
   third_party/webpdec/src/dec/*.c third_party/webpdec/src/dsp/*.c \
   third_party/webpdec/src/utils/*.c \
   build/libvellum.a -lm -o app
```

For Cairo:

```bash
cc -std=c99 -Iinclude $(pkg-config --cflags sdl2 cairo pangocairo) app.c \
   backends/vellum_cairo.c backends/vellum_sdl2_cairo.c \
   build/libvellum.a $(pkg-config --libs sdl2 cairo pangocairo) -lm -o app
```

For GL:

```bash
cc -std=c99 -Iinclude -Ibackends -Ithird_party/plutovg/include \
   $(pkg-config --cflags sdl2) app.c backends/vellum_gl.c \
   backends/vellum_sdl2_gl.c backends/vellum_assets.c \
   build/vl_embedded_fonts.o build/libvellum_text_shaper.a \
   build/libvellum.a build/libplutosvg.a build/libplutovg.a build/libwebpdec.a \
   $(pkg-config --libs sdl2) -lm -o app
```

This mirrors `make gl`. Use pkg-config or CMake when possible.

### Single file

```bash
cc -std=c99 -Isingle_header app.c -lm -o app
```

with one translation unit defining `VELLUM_IMPLEMENTATION`.

---

## 6. Single-header build

`tools/amalgamate.py` generates `single_header/vellum.h` from the public headers
and core sources. It is a drop-in release artifact.

Usage in exactly one `.c`:

```c
#define VELLUM_IMPLEMENTATION
#include "vellum.h"
```

Every other translation unit:

```c
#include "vellum.h"
```

Build:

```bash
cc -std=c99 -Isingle_header main.c other.c -lm -o app
```

Regenerate after changing core sources:

```bash
make amalgamate
```

The generated header does not include the optional backends. For Cairo/GL/assets,
include their headers and link their sources as usual.

The header comment in `tools/amalgamate.py` may show an older version string than
the generated file. `VELLUM_VERSION_STRING` in `include/vellum.h` is
authoritative: currently `1.1.0`.

`make test` compiles a single-header smoke test to catch amalgamation drift.

---

## 7. WASM build

```bash
make wasm
```

The Makefile compiles with Clang:

```text
--target=wasm32 -nostdlib -ffreestanding -fno-builtin
-DVELLUM_FREESTANDING
-Wl,--no-entry,--export-memory,--initial-memory=16777216,--max-memory=33554432,--allow-undefined
```

Sources: core, `backends/vellum_wasm.c`, `examples/showcase_app.c`, and a
`main_wasm.c`.

Outputs:

- `web/showcase.wasm`
- `web/pulselab.wasm`

Serve:

```bash
python3 web/server.py 8080
```

The server is threaded and sets `.wasm` MIME type and CORS.

Custom WASM app:

1. Define `vl_wasm_app_init(ui_ctx *)` and `vl_wasm_app_frame(ui_ctx *)`.
2. Compile the core and `backends/vellum_wasm.c` with the flags above.
3. Host it with `mountVellum` or `mountVellumWebGPU`.

See [12-backends.md](12-backends.md).

---

## 8. Windows cross-build

```bash
make win64
```

Requires `x86_64-w64-mingw32-gcc`, `g++`, and `ar`. Output:
`bin/VellumStudio-windows-x86_64.exe`.

The link line includes:

```text
-luser32 -lgdi32 -lshell32 -lcomdlg32 -lole32 -loleaut32
-luiautomationcore -luuid -lopengl32 -ldwmapi -lm
```

`-mwindows` produces a GUI subsystem executable.

The cross-build compiles `backends/vellum_win32.c`, `vellum_dialogs.c`,
`vellum_gl.c`, assets, and the text shaper. It does not test runtime behavior.

Native Windows build:

1. Install CMake and Visual Studio (or MinGW-w64).
2. `cmake -S . -B build-windows -DVELLUM_BUILD_TESTS=OFF`.
3. `cmake --build build-windows --config Release --parallel`.

Or use [install.ps1](../install.ps1) with `-Components all`.

macOS cross-compilation from Linux is not supported. Build on macOS with CMake.

---

## 9. Static Linux and musl

The standalone targets use `musl-gcc -static`:

```bash
make standalone pulselab liquid-glass glass-prism
```

They link the musl variants of the text stack:

- `build/libvellum_text_shaper_musl.a`
- `build/libplutovg_musl.a`
- `build/libplutosvg_musl.a`
- `build/libwebpdec_musl.a`
- `build/vl_embedded_fonts.musl.o`

Result:

```text
VellumStudio-linux-x86_64
PulseLab-linux-x86_64
LiquidGlass-linux-x86_64
GlassPrismHero-linux-x86_64
```

These binaries have no shared-library dependencies and no libstdc++ requirement
(the shaping bridge is compiled without RTTI/exceptions and with no threadsafe
statics).

`install.sh --components platform` builds the same backend against glibc, not
musl, because it installs a library rather than a standalone executable.

If `musl-gcc` is missing, install your distribution's `musl` package or skip the
static targets.

---

## 10. Regenerating generated files

### Single header

```bash
make amalgamate
# or
python3 tools/amalgamate.py
```

Output: `single_header/vellum.h`. Regenerate after changing public headers or
core sources.

### Unicode grapheme tables

```bash
python3 tools/gen_unicode_grapheme.py
```

Input: `tests/data/GraphemeBreakTest-17.0.0.txt` (or the configured Unicode
data). Output: `src/vl_unicode_grapheme.h`.

### Embedded fonts

```bash
python3 tools/embed_fonts.py build/vl_embedded_fonts.c
```

Reads `web/fonts/` and writes `const uint8_t vl_font_*_data[]` plus lengths.
`make gl`, `make standalone`, and CMake's `vellum_fonts` target invoke this
automatically. The generated file is large (tens of MB); do not commit build
output.

Font licenses and attributions are in `web/fonts/ATTRIBUTIONS.md` and the license
files beside the fonts.

---

## 11. Reproducible and clean builds

```bash
make clean          # rm -rf build bin
```

This removes build artifacts, test executables, and generated binaries. The
checked-in `single_header/vellum.h` is not deleted; regenerate it with
`make amalgamate` after changing the core.

For a clean CMake build:

```bash
rm -rf build-cmake
cmake -S . -B build-cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-cmake --parallel
```

For deterministic binaries:

- Pin the compiler version.
- Use `-O2`.
- Strip static binaries for release (`strip`).
- Avoid embedding build paths in debug info.
- The core has no timestamps or random data.

The generated font file is deterministic for a given `web/fonts/` input.

---

## 12. Compiler support and flags

The core compiles with:

```bash
gcc -std=c99 -O2 -Wall -Wextra -Werror -Wpedantic -Iinclude -Isrc
clang -std=c99 -O2 -Wall -Wextra -Werror -Wpedantic -Iinclude -Isrc
```

`make test` runs both GCC and Clang, with Clang ASan/UBSan:

```text
-fsanitize=address,undefined -fno-omit-frame-pointer
```

MSVC:

- C11 mode (`/std:c11`) is sufficient for the core.
- CMake sets C99 and handles MSVC's C mode.
- The vendored HarfBuzz C++ is compiled with `/GR- /EHs-c-` (no RTTI/exceptions).

C++ standard for the shaper: C++11 (`CMAKE_CXX_STANDARD 11`).

### Warnings

The tests build with `-Werror` and `-Wpedantic`. Keep new core code C99-clean:

- no VLAs for large buffers
- no `//` comments if a strict C89 tool is a target (the project uses C99, so
  `//` is allowed)
- no nested functions
- no GNU statement expressions
- no `typeof`
- no zero-length arrays in public structs

### Feature macros

| Define | Effect |
| --- | --- |
| `VELLUM_FREESTANDING` | no libc, no hosted allocation, WASM/bare metal |
| `VELLUM_IMPLEMENTATION` | include the single-header implementation |
| `VL_NO_WEBP` | disable the WebP decoder in `vellum_assets.c` |
| `PLUTOVG_BUILD_STATIC` | PlutoVG static build |
| `PLUTOSVG_BUILD_STATIC` | PlutoSVG static build |
| `HAVE_CONFIG_H` | vendored WebP config |

Next: [16-testing.md](16-testing.md).
