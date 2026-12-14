# Testing and Validation

Vellum ships four test suites and a visual snapshot gallery. `make test` is the
release gate; CMake's CTest runs the core and text suites.

- [1. Quick commands](#1-quick-commands)
- [2. What `make test` runs](#2-what-make-test-runs)
- [3. Test suites](#3-test-suites)
- [4. CMake / CTest](#4-cmake--ctest)
- [5. Sanitizers](#5-sanitizers)
- [6. GPU and EGL integration](#6-gpu-and-egl-integration)
- [7. Visual snapshots](#7-visual-snapshots)
- [8. Current results](#8-current-results)
- [9. Adding a test](#9-adding-a-test)
- [10. CI recommendations](#10-ci-recommendations)

---

## 1. Quick commands

```bash
# Everything the release gate runs
make test

# Core C99 suite only
make build/test_vellum && ./build/test_vellum

# Shaping and Unicode
make build/test_text_shaper && ./build/test_text_shaper
make build/test_grapheme_break && \
  ./build/test_grapheme_break tests/data/GraphemeBreakTest-17.0.0.txt

# Asset/PlutoVG/GL/EGL integration
make build/test_phase1_backends && ./build/test_phase1_backends
```

CMake:

```bash
cmake -S . -B build-cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-cmake --parallel
ctest --test-dir build-cmake --output-on-failure
```

---

## 2. What `make test` runs

The Makefile target performs:

1. **Strict C99 core suite** with GCC:
   `-std=c99 -Wall -Wextra -Werror -Wpedantic`, 291 assertions.
2. **Clang ASan/UBSan rerun** of the same suite with
   `-fsanitize=address,undefined -fno-omit-frame-pointer`.
3. **Text shaper suite**: HarfBuzz shaping, FriBidi directionality, fallback
   fonts, Devanagari conjuncts, measurement.
4. **Unicode grapheme conformance**: every vector in
   `tests/data/GraphemeBreakTest-17.0.0.txt`.
5. **Single-header smoke test**: compile and run against
   `single_header/vellum.h` to catch amalgamation drift.
6. **Phase 1 backend suite**: 48 assertions covering assets, PlutoVG/GL shaping,
   mixed-script wrapping, and a live EGL GL context.

The target depends on `build/libvellum.a`, the vendored libraries, the text
shaper, the embedded font object, the single header, and the test executables.

A successful run ends with lines similar to:

```text
[PASS] All 291 assertions passed with zero errors!
[PASS] All 291 assertions passed with zero errors!      # ASan/UBSan
[PASS] Text shaper suite passed.
[PASS] Unicode 17.0 GraphemeBreakTest: 766 vectors, 1391 boundaries
[PASS] Single-header smoke test passed.
[PASS] Phase 1 backends: 48 assertions passed.
```

Exact wording may differ; the exit status is authoritative.

---

## 3. Test suites

### `tests/test_vellum.c`

The core suite covers:

- arena, IDs, scopes, and hashing
- config resolution and memory sizing
- retained state and eviction
- layout: px, percent, grow, fill, fit, min/max, wrap, grid, aspect
- text measurement, wrapping, ellipsis
- widgets and return values
- input latches, hit testing, focus, modal focus trap
- animation and springs
- themes, color math, gradients, shadows
- accessibility snapshot and actions
- charts and canvas commands
- asset registry
- single-header behavior (in the separate smoke test)

It is a plain C99 executable with a small assertion counter. A failure prints the
expression, file, and line.

### `tests/test_text_shaper.c`

Covers:

- Latin shaping and advances
- Arabic and Hebrew runs with FriBidi
- Japanese fallback
- monochrome emoji
- Devanagari conjuncts
- mixed-script fallback
- shaped measurement versus the renderer

Requires the vendored HarfBuzz/FriBidi sources and the embedded fonts.

### `tests/test_grapheme_break.c`

Reads the official Unicode 17.0 `GraphemeBreakTest-17.0.0.txt` and checks every
boundary. Current result: 766 vectors, 1,391 boundaries.

The data file lives in `tests/data/`. The test takes the path as an argument;
CMake passes it automatically.

### `tests/test_phase1_backends.c`

48 assertions covering:

- asset decode/register/atlas/cache
- PlutoVG render output
- GL shaping
- mixed-script wrapping
- EGL context creation and a live GL frame

The EGL test requires a working Mesa/EGL driver. On a headless CI machine,
install `mesa` and use surfaceless EGL or Xvfb. The test reports the GL driver:

```text
OpenGL GPU (3.3.0 NVIDIA 620.70.06 | NVIDIA GeForce RTX 3060 Laptop GPU/PCIe/SSE2):
107 draws, 42780 verts, 5 blur passes, 3 textures, 489 glyphs!
```

If EGL/GL is unavailable, the suite should be skipped or run on a machine with a
GPU; it is not part of CTest.

---

## 4. CMake / CTest

CMake registers:

- `vellum_core_suite` → `test_vellum`
- `vellum_grapheme_break_suite` → `test_grapheme_break` with the data path
- `vellum_text_shaper_suite` → `test_text_shaper` when GL/fonts are enabled

```bash
ctest --test-dir build-cmake --output-on-failure
ctest --test-dir build-cmake -C Release --output-on-failure   # multi-config
ctest --test-dir build-cmake -R vellum_core --output-on-failure
```

CMake does not build `test_phase1_backends`; use the Makefile for the EGL
integration test.

To run tests under a sanitizer with CMake:

```bash
cmake -S . -B build-asan \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-asan --parallel
ctest --test-dir build-asan --output-on-failure
```

---

## 5. Sanitizers

`make test` always runs the Clang ASan/UBSan variant, so a normal Linux test run
catches:

- out-of-bounds node/state/image accesses
- use-after-free in the arena or retained state
- signed integer overflow in layout math
- undefined shifts and misaligned accesses

For a longer fuzz-style run, build a target with:

```bash
clang -std=c99 -g -O1 \
  -fsanitize=address,undefined,integer \
  -fno-omit-frame-pointer \
  -Iinclude -Isrc \
  tests/test_vellum.c examples/showcase_app.c \
  src/*.c -lm -o /tmp/test_vellum_san
/tmp/test_vellum_san
```

The core suite exercises the widget library, so it is a useful corpus. Add
application-specific pages to a separate harness if you need more coverage.

For leak checking, ASan's LeakSanitizer is enabled by default on Linux. Set
`ASAN_OPTIONS=detect_leaks=1` explicitly in CI.

---

## 6. GPU and EGL integration

`test_phase1_backends` creates a headless EGL context:

```c
vl_egl_ctx *egl = vl_egl_create_headless(1280, 800);
if (!egl || !vl_egl_make_current(egl)) {
    /* skip with a diagnostic */
}
vl_gl_renderer *gl = vl_gl_create(vl_egl_get_proc_loader());
```

It then renders a frame, reads stats, and checks:

- shader compilation
- glyph atlas upload
- texture upload
- blur passes
- draw/vertex counts
- no GL errors

The Makefile links `$(EGL_LIBS)` (from `pkg-config --libs egl`, or `-lEGL`).

Troubleshooting:

| Symptom | Likely cause |
| --- | --- |
| `eglCreateContext` fails | no GPU driver, no surfaceless support, or running over SSH without X |
| GL 3.3 unavailable | software Mesa too old; install a newer Mesa |
| GLES only | the renderer falls back to GLES 3.0; stats report `is_gles` |
| Blank readback | wrong framebuffer size or no `glFinish`; the backend handles this |
| `EGL_NOT_INITIALIZED` | `eglInitialize` failed; check `libEGL` and driver |

On CI without a GPU, use Mesa's software rasterizer (`LIBGL_ALWAYS_SOFTWARE=1`)
or skip the test.

---

## 7. Visual snapshots

`make snapshots` builds `bin/vellum_snapshot` and writes the gallery:

- Cairo and PlutoVG HiDPI PNGs
- vector SVG exports
- GPU effect comparisons

Key files include:

- `09_phase1_gpu_fx_cairo.png`
- `10_phase1_gpu_fx_pvg.png`
- `11_phase2_text_scripts_pvg.png`
- the live EGL capture `08_phase1_gpu_fx_gl.png` written by `make test`

Snapshots are golden images, not pixel-perfect assertions. Review them when
changing layout, text shaping, shadows, or theme tokens.

`bin/vellum_snapshot` can also be used directly for a single page; inspect
`examples/main_snapshot.c` for the command-line options.

---

## 8. Current results

Reference Linux host (gcc 16.2.1, clang 23.1.5, Mesa/NVIDIA 620):

| Suite | Result |
| --- | --- |
| `test_vellum` (GCC, strict C99) | 291 assertions, PASS |
| `test_vellum` (Clang ASan/UBSan) | 291 assertions, PASS |
| `test_text_shaper` | PASS |
| `test_grapheme_break` | 766 vectors, 1,391 boundaries, PASS |
| single-header smoke | PASS |
| `test_phase1_backends` | 48 assertions, PASS; live GL 107 draws / 42,780 verts / 5 blur passes / 3 textures / 489 glyphs |

`make test` exits 0.

The Windows PowerShell installer and the macOS Objective-C backend were not
executed on this host. See [01-installation.md](01-installation.md) and
[13-platform.md](13-platform.md) for their validation status.

---

## 9. Adding a test

For a core behavior:

1. Add an assertion to `tests/test_vellum.c` using the existing macro/helper.
2. Build and run:
   ```bash
   make build/test_vellum && ./build/test_vellum
   ```
3. Run the sanitizer variant:
   ```bash
   clang -std=c99 -g -O1 -fsanitize=address,undefined \
     -Iinclude -Isrc tests/test_vellum.c examples/showcase_app.c \
     src/*.c -lm -o /tmp/test_vellum_san && /tmp/test_vellum_san
   ```
4. If the behavior is backend-specific, add it to
   `tests/test_phase1_backends.c`.
5. If it changes public behavior, update the relevant document.

For a new test file:

- Add it to `tests/`.
- Add a Makefile target and wire it into `test`.
- Add a CMake executable and `add_test` if it is portable.
- Keep it C99 and include only public headers unless it is an internal test.

Assertions should be deterministic. Avoid timing-dependent checks; use a fixed
`dt` and enough frames to settle springs.

---

## 10. CI recommendations

A practical pipeline:

```yaml
# Linux
- run: sudo apt-get install build-essential clang cmake pkg-config \
         libcairo2-dev libpango1.0-dev libsdl2-dev libegl1-mesa-dev mesa-utils
- run: make test
- run: make all -j"$(nproc)"
- run: ./install.sh --prefix /tmp/vellum-prefix --components all
- run: PKG_CONFIG_PATH=/tmp/vellum-prefix/lib/pkgconfig \
         cc -std=c99 tests/smoke.c $(pkg-config --cflags --libs vellum) -o /tmp/smoke

# CMake matrix
- run: cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
- run: cmake --build build --parallel
- run: ctest --test-dir build --output-on-failure

# Windows
- run: .\install.ps1 -Prefix C:\Vellum -Components core -DryRun
- run: cmake -S . -B build -DVELLUM_BUILD_PLATFORM=ON -DVELLUM_BUILD_GL=ON
- run: cmake --build build --config Release --parallel
```

Do not gate the release on a GPU test unless the runner has a GPU or a working
software Mesa. The EGL test is valuable but environment-dependent.

Cache `build/` only if your CI supports artifact caching; the full build compiles
HarfBuzz and is the dominant cost.

Next: [17-api-reference.md](17-api-reference.md).
