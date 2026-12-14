# Installation

Vellum installs as public headers, static libraries, and pkg-config metadata.
There are no shared libraries, daemons, or generated code at application build
time. You can also skip installation entirely and compile the C sources or the
single header directly into your project.

- [1. Requirements](#1-requirements)
- [2. Build the framework](#2-build-the-framework)
- [3. Install on Linux and macOS](#3-install-on-linux-and-macos)
- [4. Install on Windows](#4-install-on-windows)
- [5. Install with CMake](#5-install-with-cmake)
- [6. Compile an application against the installed libraries](#6-compile-an-application-against-the-installed-libraries)
- [7. Uninstall](#7-uninstall)
- [8. Manual, no-install integration](#8-manual-no-install-integration)
- [9. Staged installs and packaging](#9-staged-installs-and-packaging)
- [10. Validation status](#10-validation-status)

---

## 1. Requirements

### Required for the core

| Tool | Version | Purpose |
| --- | --- | --- |
| C compiler | C99 | GCC, Clang, MSVC 2019+, or MinGW-w64 GCC |
| `make` | any | Convenience build; not required for CMake |
| `ar` / `lib.exe` | any | Static archives |
| `cmake` | 3.16+ | Alternative build and Windows full-stack install |
| Python 3 | 3.8+ | Generates embedded fonts for the GL/PlutoVG path |

### Optional components

| Component | Extra requirements |
| --- | --- |
| `assets` | none beyond the C compiler; PlutoVG, PlutoSVG, and the WebP decoder are vendored |
| `cairo` | `pkg-config`, Cairo, PangoCairo, and SDL2 development packages |
| `gl` | a C++ compiler, the vendored HarfBuzz/FriBidi sources, and Python 3 |
| `platform` | a C++ compiler, Python 3, and the vendored text stack; Linux is supported by `install.sh` |
| `wasm` | Clang with the WebAssembly target (built by Make, not installed) |

Linux package names vary by distribution. On Arch Linux the optional packages
are `cairo`, `pango`, `sdl2`, `mesa`, `libglvnd`, and `python`. On Debian/Ubuntu
they are `libcairo2-dev`, `libpango1.0-dev`, `libsdl2-dev`, `libgl1-mesa-dev`,
and `python3`.

### What "zero dependency" means

`libvellum.a` links only against the C math library on Unix. It does not link
SDL, Cairo, GL, X11, Wayland, or a C++ runtime. The optional backends add those
dependencies only when you use them.

---

## 2. Build the framework

From the repository root:

```bash
make lib          # build/libvellum.a and the vendored asset/text libraries
make test         # strict C99, ASan/UBSan, grapheme, text shaper, backends
```

The full default target builds applications, snapshots, and WASM demos:

```bash
make all -j"$(nproc)"
```

Artifacts are written under `build/`; applications and snapshots under `bin/`.

A CMake build uses a separate directory:

```bash
cmake -S . -B build-cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-cmake --parallel
ctest --test-dir build-cmake --output-on-failure
```

See [15-building.md](15-building.md) for every target and option.

---

## 3. Install on Linux and macOS

`install.sh` builds the selected components and copies headers, static
libraries, a manifest, and `.pc` files into a prefix.

```bash
# Per-user install, core and assets only
./install.sh --prefix "$HOME/.local"

# System install with every component available on this host
sudo ./install.sh --prefix /usr/local --components all

# Preview without changing files
./install.sh --prefix "$HOME/.local" --components all --dry-run
```

The default components are `core,assets`. Core is always installed. `all` means
`core,assets,cairo,gl,platform`; unavailable components are skipped with a
warning, while a component you explicitly name must build or the install fails.

### Options and environment

| Option | Environment | Default | Meaning |
| --- | --- | --- | --- |
| `--prefix DIR` | `PREFIX` | `/usr/local` | Install prefix |
| `--destdir DIR` | `DESTDIR` | empty | Staging root prepended to the prefix |
| `--components LIST` | `COMPONENTS` | `core,assets` | Comma-separated components |
| `--build-dir DIR` | `BUILD_DIR` | `<repo>/build` | Build artifact directory |
| `--jobs N` | `JOBS` | CPU count | Parallel make jobs |
| `--no-build` | | off | Install existing artifacts only |
| `--dry-run` | | off | Print actions without writing |
| `--help` | | | Usage |

Tool overrides: `CC`, `CXX`, `AR`, `MAKE`, `PKG_CONFIG`.

When `--build-dir` is not the repository's `build/`, the installer mirrors the
Makefile artifacts into that directory so later steps are consistent. The
Makefile itself always writes to `<repo>/build`.

### Layout produced

```text
<prefix>/
├── include/
│   ├── vellum.h
│   ├── vellum_assets.h
│   ├── vellum_backends.h
│   ├── vellum_gpu.h
│   ├── vellum_platform.h
│   └── vellum_standalone.h
└── lib/
    ├── libvellum.a
    ├── libvellum_assets.a
    ├── libplutovg.a
    ├── libplutosvg.a
    ├── libwebpdec.a
    ├── libvellum_sdl2_cairo.a
    ├── libvellum_gl.a
    ├── libvellum_fonts.a
    ├── libvellum_text_shaper.a
    ├── libvellum_platform.a
    ├── pkgconfig/
    │   ├── vellum.pc
    │   ├── vellum-assets.pc
    │   ├── vellum-sdl2-cairo.pc
    │   ├── vellum-gl.pc
    │   └── vellum-platform.pc
    └── vellum/
        └── install-manifest.txt
```

Not every library appears for every component selection.

### pkg-config names

| Name | Links | Typical use |
| --- | --- | --- |
| `vellum` | `-lvellum -lm` | Core only; use with any custom renderer |
| `vellum-assets` | `-lvellum_assets -lvellum -lplutovg -lplutosvg -lwebpdec -lm` | Image/SVG/atlas/cache |
| `vellum-sdl2-cairo` | `-lvellum_sdl2_cairo`, requires `vellum cairo pangocairo sdl2` | Turnkey SDL2 + Cairo window |
| `vellum-gl` | `-lvellum_gl -lvellum_fonts -lvellum_text_shaper -lplutovg -lvellum -lm -pthread` | OpenGL renderer and text stack |
| `vellum-platform` | `-lvellum_platform -lvellum_fonts -lvellum_text_shaper -lplutovg -lvellum -lm -pthread -ldl` | Native Wayland/X11 platform backend |

All installed libraries are static. The `.pc` files put every required system
library in `Libs:` so that a plain `pkg-config --libs` link works; they do not
rely on `--static`.

Use a non-system prefix with `PKG_CONFIG_PATH`:

```bash
export PKG_CONFIG_PATH="$HOME/.local/lib/pkgconfig:${PKG_CONFIG_PATH:-}"
pkg-config --cflags --libs vellum
```

macOS notes:

- `install.sh` installs `core`, `assets`, `cairo`, and `gl`. The `platform`
  component is Linux-only in the shell installer; use CMake for the Cocoa
  backend.
- Add `-framework Cocoa -framework QuartzCore -framework OpenGL` when linking a
  Cocoa application directly, or let CMake propagate them.
- Apple Silicon and Intel both use the same C99 sources; no architecture-specific
  code is required in the core.

---

## 4. Install on Windows

Two entry points are provided:

- `install.ps1` / `uninstall.ps1` — PowerShell 5.1 (Windows 10/11) or PowerShell 7
- `install.cmd` / `uninstall.cmd` — `cmd.exe` wrappers that prefer `pwsh.exe`
  and fall back to `powershell.exe`

Open a **Developer PowerShell for Visual Studio** for the MSVC toolchain, or a
shell where `gcc.exe` and `ar.exe` (MinGW-w64/MSYS2) are on `PATH`.

```powershell
# Default: %LOCALAPPDATA%\Vellum, core + assets
.\install.ps1

# Full stack with CMake, MinGW-w64
.\install.ps1 -Prefix C:\Vellum -Components all -Toolchain MinGW

# Core only with MSVC
.\install.ps1 -Prefix C:\Vellum -Components core -Toolchain MSVC

# Preview
.\install.ps1 -Prefix C:\Vellum -Components all -DryRun

# Uninstall
.\uninstall.ps1 -Prefix C:\Vellum
.\uninstall.ps1 -Prefix C:\Vellum -DryRun
```

From `cmd.exe`:

```bat
install.cmd -Prefix C:\Vellum -Components all
uninstall.cmd -Prefix C:\Vellum
```

### Options

| Option | Default | Meaning |
| --- | --- | --- |
| `-Prefix` | `$env:LOCALAPPDATA\Vellum` | Install prefix |
| `-Components` | `core,assets` | `core`, `assets`, `cairo`, `gl`, `platform`, `all` |
| `-BuildDir` | `<repo>\build-windows` | CMake / object build directory |
| `-Jobs` | automatic | Parallel jobs |
| `-Toolchain` | `Auto` | `Auto`, `CMake`, `MSVC`, `MinGW` |
| `-NoBuild` | off | Install an existing build |
| `-DryRun` | off | Print actions without writing |

### How the Windows installer builds

**With CMake (preferred):** it configures `VELLUM_BUILD_GL`,
`VELLUM_BUILD_ASSETS`, `VELLUM_BUILD_PLATFORM`, and `VELLUM_BUILD_SDL2` from the
requested components, builds `Release`, and runs `cmake --install` into
`-Prefix`. This is the only path that builds `gl`, `platform`, and `cairo` on
Windows.

**Without CMake (fallback):** it compiles the core directly (`gcc.exe` +
`ar.exe`, or `cl.exe` + `lib.exe`) and, if requested, compiles the asset
pipeline and its vendored PlutoVG/PlutoSVG/WebP sources into one
`vellum_assets` archive. `gl`, `platform`, and `cairo` require CMake; the script
stops with an explanatory error rather than producing a partial stack.

### Layout produced

```text
<prefix>\
├── include\
│   ├── vellum.h
│   ├── ...
│   └── vellum.props          # MSBuild property sheet
└── lib\
    ├── vellum.lib            # MSVC, or libvellum.a with MinGW
    ├── vellum_assets.lib
    ├── ...
    ├── pkgconfig\vellum.pc   # MSYS2 / pkg-config consumers
    └── vellum\install-manifest.txt
```

The manifest records only files installed by `install.ps1`. Uninstall refuses
absolute paths and paths outside the prefix, then prunes empty directories.

### Compile against a Windows install

MSVC (`cl.exe`):

```bat
cl /nologo /std:c11 /I"C:\Vellum\include" app.c /link /LIBPATH:"C:\Vellum\lib" vellum.lib
```

Or import `C:\Vellum\include\vellum.props` in a Visual Studio project and add
`vellum.lib` to the linker inputs.

MinGW-w64:

```bash
gcc -std=c99 -I/c/Vellum/include app.c -L/c/Vellum/lib -lvellum -lm -o app.exe
```

MSYS2 pkg-config:

```bash
export PKG_CONFIG_PATH=/c/Vellum/lib/pkgconfig
gcc -std=c99 app.c $(pkg-config --cflags --libs vellum) -o app.exe
```

For the asset/GL/platform libraries, add their archives in dependency order, or
build your application with CMake and `target_link_libraries(app PRIVATE
vellum_gl vellum_platform vellum_assets vellum)`.

### Windows validation status

The PowerShell and `cmd.exe` scripts were syntax-reviewed on the Linux
documentation host. PowerShell was not installed there, so the scripts were not
executed. Run `.\install.ps1 -DryRun` first on a Windows machine; it prints the
exact CMake/compiler commands without writing files.

---

## 5. Install with CMake

CMakeLists.txt now contains install rules for the public headers and every
library target that was built. There are no install rules for applications or
tests.

```bash
cmake -S . -B build-cmake \
  -DCMAKE_BUILD_TYPE=Release \
  -DVELLUM_BUILD_GL=ON \
  -DVELLUM_BUILD_ASSETS=ON \
  -DVELLUM_BUILD_PLATFORM=ON \
  -DVELLUM_BUILD_SDL2=ON \
  -DVELLUM_BUILD_TESTS=OFF

cmake --build build-cmake --parallel
cmake --install build-cmake --prefix "$HOME/.local"
```

On a multi-config generator (Visual Studio, Xcode):

```bash
cmake --build build-cmake --config Release --parallel
cmake --install build-cmake --config Release --prefix C:\Vellum
```

CMake does not generate `.pc` files. It installs headers to `include/` and
archives to `lib/` (or the platform's `GNUInstallDirs` equivalents). Use the
headers and archives directly, or generate your own `.pc` if you need one.

| Option | Default | Libraries produced |
| --- | --- | --- |
| `VELLUM_BUILD_ASSETS` | ON | `vellum_assets` |
| `VELLUM_BUILD_GL` | ON | `vellum_gl`, `vellum_text_shaper`, `vellum_harfbuzz`, `vellum_fribidi`, `vellum_fonts` |
| `VELLUM_BUILD_PLATFORM` | ON | `vellum_platform` |
| `VELLUM_BUILD_SDL2` | ON | `vellum_sdl2_cairo` and demo apps |
| `VELLUM_BUILD_TESTS` | ON | test executables (not installed) |

---

## 6. Compile an application against the installed libraries

### Core with pkg-config

```bash
cc -std=c99 app.c $(pkg-config --cflags --libs vellum) -o app
```

### Core with explicit flags

```bash
cc -std=c99 -I"$PREFIX/include" app.c -L"$PREFIX/lib" -lvellum -lm -o app
```

### Assets

```bash
cc -std=c99 app.c $(pkg-config --cflags --libs vellum-assets) -o app
```

### SDL2 + Cairo window

```bash
cc -std=c99 app.c $(pkg-config --cflags --libs vellum-sdl2-cairo) -o app
```

### OpenGL window

```bash
cc -std=c99 app.c $(pkg-config --cflags --libs vellum-gl) -o app
```

The GL pkg-config line includes the shaping and font archives but not SDL2. Add
`$(pkg-config --cflags --libs sdl2)` if your application uses
`vl_sdl_gl_run`.

### Native platform

```bash
cc -std=c99 app.c $(pkg-config --cflags --libs vellum-platform) -o app
```

### Minimal smoke program

```c
#include <vellum.h>
#include <stdio.h>

int main(void) {
    ui_config cfg = {0};
    size_t need = ui_memory_size(&cfg);
    ui_ctx *ctx = ui_create(&cfg); /* or ui_create_in_memory */
    if (!ctx) return 1;
    printf("context needs %zu bytes; id=%llu\n", need,
           (unsigned long long)ui_hash_id("hello"));
    ui_destroy(ctx);
    return 0;
}
```

---

## 7. Uninstall

The installer writes `<prefix>/lib/vellum/install-manifest.txt`. Uninstall
removes exactly those files and then removes empty directories. It never deletes
unrelated files or non-empty directories.

```bash
./uninstall.sh --prefix "$HOME/.local"
./uninstall.sh --prefix "$HOME/.local" --dry-run
./uninstall.sh --prefix "$HOME/.local" --force   # no-op if not installed
```

With `DESTDIR`, pass the same `--destdir`/`--prefix` pair used at install time:

```bash
DESTDIR=/tmp/stage ./uninstall.sh --prefix /usr
```

Windows:

```powershell
.\uninstall.ps1 -Prefix C:\Vellum -DryRun
.\uninstall.ps1 -Prefix C:\Vellum
```

CMake installations have no generated manifest. Remove the prefix manually only
after checking which files belong to Vellum; CMake may share a prefix with other
projects.

---

## 8. Manual, no-install integration

### Single header

`single_header/vellum.h` contains the implementation. In exactly one translation
unit:

```c
#define VELLUM_IMPLEMENTATION
#include "single_header/vellum.h"
```

Other translation units include it without the define. This is the simplest
integration and needs no archive or `-I` beyond the file's directory.

### Sources directly into your build

Add these files to your application target:

```text
src/vl_core.c
src/vl_style.c
src/vl_anim.c
src/vl_layout.c
src/vl_icons.c
src/vl_textedit.c
src/vl_widgets.c
src/vl_charts.c
```

with `-Iinclude -Isrc`. This is exactly what `libvellum.a` contains.

For assets, add `backends/vellum_assets.c`, the PlutoVG/PlutoSVG sources, and
the WebP decoder sources. The exact include paths and defines are listed in
[14-assets.md](14-assets.md) and in `install.sh`.

### CMake `add_subdirectory`

```cmake
add_subdirectory(vellum)
target_link_libraries(my_app PRIVATE vellum)
```

For GPU/platform consumers:

```cmake
target_link_libraries(my_app PRIVATE vellum_platform vellum_gl vellum_assets vellum)
```

`vellum` exposes its public include directory through `target_include_directories`.

### Freestanding builds

Define `VELLUM_FREESTANDING` before including `vellum.h` and provide a memory
buffer:

```c
#define VELLUM_FREESTANDING
#include "vellum.h"

static unsigned char arena[2 * 1024 * 1024];
ui_config cfg = {0};
ui_ctx *ctx = ui_create_in_memory(arena, sizeof arena, &cfg);
```

`ui_create`, `ui_destroy`, the atlas, the asset cache, and sprite APIs are
compiled out in freestanding mode. See [03-architecture.md](03-architecture.md).

---

## 9. Staged installs and packaging

`install.sh` supports `DESTDIR`:

```bash
DESTDIR=/tmp/pkg ./install.sh --prefix /usr --components all
```

Every file lands under `/tmp/pkg/usr`, while the generated `.pc` files record
`prefix=/usr`, which is what a package needs.

The installer merges its manifest with any existing manifest, so reinstalling a
subset and uninstalling later still removes the union of installed files.

For distribution packages, prefer a component split:

- `vellum` — headers, `libvellum.a`, `vellum.pc`
- `vellum-assets` — asset archive, vendored archives, `vellum-assets.pc`
- `vellum-gl` — GL/font/shaping archives, `vellum-gl.pc`
- `vellum-platform` — native backend archive, `vellum-platform.pc`
- `vellum-sdl2-cairo` — Cairo runner archive, `vellum-sdl2-cairo.pc`

---

## 10. Validation status

Executed on the reference Linux host:

- `./install.sh --prefix /tmp/vellum-prefix --components core` then compiled and
  ran a `ui_create_in_memory` / `ui_hash_id` smoke program through
  `pkg-config --cflags --libs vellum`.
- `--components core,assets`; compiled and ran an SVG load/rasterize program
  through `vellum-assets`.
- `--components core,cairo`; compiled `examples/hello_world.c` and linked it
  through `vellum-sdl2-cairo`.
- `--components core,gl`; compiled and linked a program referencing
  `vl_gl_render` through `vellum-gl`.
- `--components core,platform`; compiled and linked a program referencing
  `vl_platform_run` through `vellum-platform`.
- `--components all`, `--no-build`, `--build-dir`, and `DESTDIR` staging.
- `./uninstall.sh` dry-run and real run; removed 21 files, pruned empty
  directories, and preserved an unrelated file in `include/`.
- CMake configure/build/install for core only and core+assets; installed headers
  and `libvellum.a` / `libvellum_assets.a`.

Not executed:

- `install.ps1`, `uninstall.ps1`, `install.cmd`, `uninstall.cmd` (no PowerShell
  on the authoring host). They are syntax-reviewed, not runtime-validated.
- CMake full-stack install with GL/platform on Windows.
