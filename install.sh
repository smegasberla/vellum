#!/usr/bin/env bash
#
# install.sh — build and install Vellum UI headers, static libraries and
#              pkg-config metadata into a prefix.
#
# Supported platforms: Linux and other Unix-like hosts with GNU make, a C99
# compiler, ar and (optionally) a C++ compiler for the text-shaping stack.
#
# Quick start:
#   ./install.sh --prefix "$HOME/.local"
#   sudo ./install.sh --prefix /usr/local
#   ./install.sh --prefix /usr/local --components all
#   DESTDIR=/tmp/stage ./install.sh --prefix /usr
#
# Components (comma separated; "all" = core,assets,cairo,gl,platform):
#   core      libvellum.a, public headers, vellum.pc              (always)
#   assets    libvellum_assets.a + vendored PlutoVG/PlutoSVG/WebP, vellum-assets.pc
#   cairo     libvellum_sdl2_cairo.a (SDL2 + Cairo/Pango runner), vellum-sdl2-cairo.pc
#   gl        libvellum_gl.a, libvellum_text_shaper.a, libvellum_fonts.a,
#             libplutovg.a, vellum-gl.pc
#   platform  libvellum_platform.a (Linux Wayland/X11 native backend),
#             vellum-platform.pc
#
# The core component is always installed, even if it is not listed. Requested
# components that cannot be built on this host fail the install; components
# implicitly skipped by "all" print a warning and continue.
#
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

PREFIX="${PREFIX:-/usr/local}"
DESTDIR="${DESTDIR:-}"
BUILD_DIR="${BUILD_DIR:-$ROOT_DIR/build}"
COMPONENTS="${COMPONENTS:-core,assets}"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)}"
CC="${CC:-cc}"
CXX="${CXX:-c++}"
AR="${AR:-ar}"
MAKE="${MAKE:-make}"
PKG_CONFIG="${PKG_CONFIG:-pkg-config}"
VERSION="1.1.0"
DRY_RUN=0
NO_BUILD=0

usage() {
    cat <<EOF
Vellum UI $VERSION installer

Usage: $(basename "$0") [options]

Options:
  --prefix DIR        Installation prefix (default: $PREFIX)
  --destdir DIR       Staging root prepended to the prefix (default: empty)
  --components LIST   Comma-separated components (default: $COMPONENTS)
                      core, assets, cairo, gl, platform, all
  --build-dir DIR     Build directory (default: $BUILD_DIR)
  --jobs N            Parallel build jobs (default: $JOBS)
  --no-build          Install existing build artifacts; do not invoke make
  --dry-run           Print what would be done without changing files
  -h, --help          Show this help

Environment:
  CC, CXX, AR, MAKE, PKG_CONFIG, PREFIX, DESTDIR, BUILD_DIR, JOBS

Examples:
  ./install.sh --prefix "\$HOME/.local"
  sudo ./install.sh --prefix /usr/local --components all
  DESTDIR=/tmp/pkg ./install.sh --prefix /usr --components core,assets
EOF
}

while [ $# -gt 0 ]; do
    case "$1" in
        --prefix)      PREFIX="${2:?--prefix needs a value}"; shift 2 ;;
        --prefix=*)    PREFIX="${1#*=}"; shift ;;
        --destdir)     DESTDIR="${2:?--destdir needs a value}"; shift 2 ;;
        --destdir=*)   DESTDIR="${1#*=}"; shift ;;
        --components)  COMPONENTS="${2:?--components needs a value}"; shift 2 ;;
        --components=*) COMPONENTS="${1#*=}"; shift ;;
        --build-dir)   BUILD_DIR="${2:?--build-dir needs a value}"; shift 2 ;;
        --build-dir=*) BUILD_DIR="${1#*=}"; shift ;;
        --jobs)        JOBS="${2:?--jobs needs a value}"; shift 2 ;;
        --jobs=*)      JOBS="${1#*=}"; shift ;;
        --no-build)    NO_BUILD=1; shift ;;
        --dry-run)     DRY_RUN=1; shift ;;
        -h|--help)     usage; exit 0 ;;
        *) echo "error: unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
done

if [ -z "$PREFIX" ]; then
    echo "error: --prefix must not be empty" >&2
    exit 2
fi
if [ -z "$DESTDIR" ]; then
    DESTDIR=""
fi

# ---------------------------------------------------------------------------
# Logging and command execution
# ---------------------------------------------------------------------------

log()  { printf '  %s\n' "$*"; }
warn() { printf '  warning: %s\n' "$*" >&2; }
die()  { printf '  error: %s\n' "$*" >&2; exit 1; }

run() {
    if [ "$DRY_RUN" -eq 1 ]; then
        printf '  [dry-run] %s\n' "$*"
    else
        "$@"
    fi
}

# ---------------------------------------------------------------------------
# Component resolution
# ---------------------------------------------------------------------------

REQUESTED_RAW="$COMPONENTS"
WANT_CORE=0
WANT_ASSETS=0
WANT_CAIRO=0
WANT_GL=0
WANT_PLATFORM=0

IFS=',' read -r -a _comp_list <<< "$REQUESTED_RAW"
for _c in "${_comp_list[@]}"; do
    _c="$(printf '%s' "$_c" | tr '[:upper:]' '[:lower:]' | tr -d '[:space:]')"
    [ -z "$_c" ] && continue
    case "$_c" in
        core)     WANT_CORE=1 ;;
        assets)   WANT_ASSETS=1 ;;
        cairo)    WANT_CAIRO=1 ;;
        gl)       WANT_GL=1 ;;
        platform) WANT_PLATFORM=1 ;;
        all)      WANT_ASSETS=1; WANT_CAIRO=1; WANT_GL=1; WANT_PLATFORM=1 ;;
        *) die "unknown component '$_c' (expected core, assets, cairo, gl, platform or all)" ;;
    esac
done

# Core is the foundation of every other component.
WANT_CORE=1

# Track whether a component was explicitly named so that unavailable explicit
# components fail while "all" degrades gracefully.
explicitly_requested() {
    local needle="$1"
    local item
    for item in "${_comp_list[@]}"; do
        item="$(printf '%s' "$item" | tr '[:upper:]' '[:lower:]' | tr -d '[:space:]')"
        [ "$item" = "$needle" ] && return 0
    done
    return 1
}

have_pkg() {
    "$PKG_CONFIG" --exists "$@" >/dev/null 2>&1
}

have_cmd() {
    command -v "$1" >/dev/null 2>&1
}

# ---------------------------------------------------------------------------
# Installation bookkeeping
# ---------------------------------------------------------------------------

INSTALL_INCLUDE="$DESTDIR$PREFIX/include"
INSTALL_LIB="$DESTDIR$PREFIX/lib"
INSTALL_PC="$INSTALL_LIB/pkgconfig"
MANIFEST_DIR="$INSTALL_LIB/vellum"
MANIFEST="$MANIFEST_DIR/install-manifest.txt"
MANIFEST_NEW="$(mktemp "${TMPDIR:-/tmp}/vellum-manifest.XXXXXX")"
trap 'rm -f "$MANIFEST_NEW"' EXIT

if [ -f "$MANIFEST" ]; then
    cat "$MANIFEST" >> "$MANIFEST_NEW"
fi

record() {
    local rel="$1"
    if ! grep -Fqx "$rel" "$MANIFEST_NEW" 2>/dev/null; then
        printf '%s\n' "$rel" >> "$MANIFEST_NEW"
    fi
}

install_file() {
    local src="$1"
    local rel="$2"
    local dest="$DESTDIR$PREFIX/$rel"
    if [ "$DRY_RUN" -eq 0 ]; then
        [ -f "$src" ] || die "missing build artifact: $src"
    fi
    run install -d "$(dirname "$dest")"
    run install -m 644 "$src" "$dest"
    record "$rel"
}

install_text_file() {
    local rel="$1"
    local content="$2"
    local dest="$DESTDIR$PREFIX/$rel"
    run install -d "$(dirname "$dest")"
    if [ "$DRY_RUN" -eq 1 ]; then
        printf '  [dry-run] write %s\n' "$dest"
    else
        printf '%s\n' "$content" > "$dest"
    fi
    record "$rel"
}

write_pc() {
    local name="$1"
    local description="$2"
    local requires="$3"
    local libs="$4"
    local libs_private="$5"

    local content
    content="$(cat <<EOF
prefix=$PREFIX
exec_prefix=\${prefix}
libdir=\${exec_prefix}/lib
includedir=\${prefix}/include

Name: $name
Description: $description
Version: $VERSION
Requires: $requires
Libs: $libs
Libs.private: $libs_private
Cflags: -I\${includedir}
EOF
)"
    install_text_file "lib/pkgconfig/$name.pc" "$content"
}

# ---------------------------------------------------------------------------
# Build helpers
# ---------------------------------------------------------------------------

run mkdir -p "$BUILD_DIR"

make_targets() {
    if [ "$NO_BUILD" -eq 1 ]; then
        log "skipping build (--no-build): $*"
        return 0
    fi
    run "$MAKE" -C "$ROOT_DIR" -j"$JOBS" \
        CC="$CC" CXX="$CXX" AR="$AR" \
        "$@"

    # The repository Makefile always writes to <repo>/build. Mirror the
    # requested artifacts into --build-dir when the user chose another path,
    # so every later install step reads from one consistent location.
    if [ "$DRY_RUN" -eq 0 ] && [ "$BUILD_DIR" != "$ROOT_DIR/build" ]; then
        local target base
        for target in "$@"; do
            base="$(basename "$target")"
            if [ -f "$ROOT_DIR/$target" ]; then
                install -d "$BUILD_DIR"
                install -m 644 "$ROOT_DIR/$target" "$BUILD_DIR/$base"
            fi
        done
    fi
}

compile_object() {
    local src="$1"
    local obj="$2"
    shift 2
    if [ "$NO_BUILD" -eq 1 ]; then
        [ -f "$obj" ] || die "missing build object: $obj (run without --no-build)"
        return 0
    fi
    run "$CC" -std=c99 -O2 -fPIC "$@" -c "$ROOT_DIR/$src" -o "$obj"
}

archive_objects() {
    local out="$1"
    shift
    if [ "$NO_BUILD" -eq 1 ]; then
        [ -f "$out" ] || die "missing build artifact: $out (run without --no-build)"
        return 0
    fi
    run "$AR" rcs "$out" "$@"
}

# ---------------------------------------------------------------------------
# Build + install: core
# ---------------------------------------------------------------------------

install_headers() {
    log "Installing public headers"
    local header
    for header in vellum.h vellum_assets.h vellum_backends.h vellum_gpu.h \
                  vellum_platform.h vellum_standalone.h; do
        install_file "$ROOT_DIR/include/$header" "include/$header"
    done
}

build_core() {
    log "Building core library (libvellum.a)"
    make_targets build/libvellum.a
    [ "$DRY_RUN" -eq 1 ] || [ -f "$BUILD_DIR/libvellum.a" ] || die "libvellum.a was not produced"
}

install_core() {
    install_file "$BUILD_DIR/libvellum.a" "lib/libvellum.a"
    write_pc "vellum" "Vellum UI portable declarative C99 UI framework (core)" "" \
        "-L\${libdir} -lvellum -lm" ""
}

# ---------------------------------------------------------------------------
# Build + install: assets
# ---------------------------------------------------------------------------

build_assets() {
    log "Building asset pipeline (libvellum_assets.a + PlutoVG/PlutoSVG/WebP)"
    make_targets build/libplutovg.a build/libplutosvg.a build/libwebpdec.a

    local objdir="$BUILD_DIR/install-assets"
    run mkdir -p "$objdir"
    compile_object "backends/vellum_assets.c" "$objdir/vellum_assets.o" \
        -I"$ROOT_DIR/include" \
        -I"$ROOT_DIR/third_party/plutovg/include" \
        -I"$ROOT_DIR/third_party/plutosvg/source" \
        -I"$ROOT_DIR/third_party/webpdec" \
        -I"$ROOT_DIR/third_party/webpdec/src" \
        -DPLUTOVG_BUILD_STATIC -DPLUTOSVG_BUILD_STATIC -DHAVE_CONFIG_H
    archive_objects "$BUILD_DIR/libvellum_assets.a" "$objdir/vellum_assets.o"
}

install_assets() {
    install_file "$BUILD_DIR/libvellum_assets.a" "lib/libvellum_assets.a"
    install_file "$BUILD_DIR/libplutovg.a"        "lib/libplutovg.a"
    install_file "$BUILD_DIR/libplutosvg.a"       "lib/libplutosvg.a"
    install_file "$BUILD_DIR/libwebpdec.a"        "lib/libwebpdec.a"
    write_pc "vellum-assets" \
        "Vellum UI raster/SVG/texture asset pipeline (PlutoVG, PlutoSVG, WebP)" \
        "vellum" \
        "-L\${libdir} -lvellum_assets -lvellum -lplutovg -lplutosvg -lwebpdec -lm" ""
}

# ---------------------------------------------------------------------------
# Build + install: SDL2 + Cairo/Pango runner
# ---------------------------------------------------------------------------

build_cairo() {
    log "Building SDL2 + Cairo/Pango runner (libvellum_sdl2_cairo.a)"
    if ! have_pkg cairo pangocairo sdl2; then
        return 1
    fi
    make_targets build/libvellum.a

    local cflags
    cflags="$("$PKG_CONFIG" --cflags cairo pangocairo sdl2)"
    local objdir="$BUILD_DIR/install-cairo"
    run mkdir -p "$objdir"
    # shellcheck disable=SC2086
    compile_object "backends/vellum_cairo.c" "$objdir/vellum_cairo.o" \
        -D_POSIX_C_SOURCE=200809L -I"$ROOT_DIR/include" $cflags
    # shellcheck disable=SC2086
    compile_object "backends/vellum_sdl2_cairo.c" "$objdir/vellum_sdl2_cairo.o" \
        -D_POSIX_C_SOURCE=200809L -I"$ROOT_DIR/include" $cflags
    archive_objects "$BUILD_DIR/libvellum_sdl2_cairo.a" \
        "$objdir/vellum_cairo.o" "$objdir/vellum_sdl2_cairo.o"
    return 0
}

install_cairo() {
    install_file "$BUILD_DIR/libvellum_sdl2_cairo.a" "lib/libvellum_sdl2_cairo.a"
    write_pc "vellum-sdl2-cairo" \
        "Vellum UI SDL2 + Cairo/Pango desktop runner and renderer" \
        "vellum cairo pangocairo sdl2" \
        "-L\${libdir} -lvellum_sdl2_cairo -lm" ""
}

# ---------------------------------------------------------------------------
# Build + install: OpenGL renderer + shaping + embedded fonts
# ---------------------------------------------------------------------------

build_gl() {
    log "Building OpenGL renderer and embedded-font text stack"
    if [ ! -d "$ROOT_DIR/third_party/harfbuzz/src" ] || [ ! -d "$ROOT_DIR/third_party/fribidi/lib" ]; then
        return 1
    fi
    if ! have_cmd "$CXX"; then
        return 1
    fi
    make_targets build/libplutovg.a build/libvellum_text_shaper.a build/vl_embedded_fonts.o

    if [ "$DRY_RUN" -eq 1 ] || [ ! -f "$BUILD_DIR/libvellum_fonts.a" ]; then
        run "$AR" rcs "$BUILD_DIR/libvellum_fonts.a" "$BUILD_DIR/vl_embedded_fonts.o"
    fi

    local objdir="$BUILD_DIR/install-gl"
    run mkdir -p "$objdir"
    compile_object "backends/vellum_gl.c" "$objdir/vellum_gl.o" \
        -D_POSIX_C_SOURCE=200809L \
        -I"$ROOT_DIR/include" -I"$ROOT_DIR/backends" \
        -I"$ROOT_DIR/third_party/plutovg/include"
    archive_objects "$BUILD_DIR/libvellum_gl.a" "$objdir/vellum_gl.o"
    return 0
}

install_gl() {
    install_file "$BUILD_DIR/libvellum_gl.a"           "lib/libvellum_gl.a"
    install_file "$BUILD_DIR/libvellum_text_shaper.a"  "lib/libvellum_text_shaper.a"
    install_file "$BUILD_DIR/libvellum_fonts.a"        "lib/libvellum_fonts.a"
    install_file "$BUILD_DIR/libplutovg.a"             "lib/libplutovg.a"
    write_pc "vellum-gl" \
        "Vellum UI OpenGL 3.3 Core / GLES 3.0 renderer with shaped text and embedded fonts" \
        "vellum" \
        "-L\${libdir} -lvellum_gl -lvellum_fonts -lvellum_text_shaper -lplutovg -lvellum -lm -pthread" ""
}

# ---------------------------------------------------------------------------
# Build + install: native Linux platform backend
# ---------------------------------------------------------------------------

build_platform() {
    log "Building native Linux platform backend (Wayland + X11 + PlutoVG)"
    case "$(uname -s)" in
        Linux) ;;
        *) return 1 ;;
    esac

    make_targets build/libplutovg.a build/libvellum_text_shaper.a build/vl_embedded_fonts.o

    if [ "$DRY_RUN" -eq 1 ] || [ ! -f "$BUILD_DIR/libvellum_fonts.a" ]; then
        run "$AR" rcs "$BUILD_DIR/libvellum_fonts.a" "$BUILD_DIR/vl_embedded_fonts.o"
    fi

    local objdir="$BUILD_DIR/install-platform"
    run mkdir -p "$objdir"
    local inc=(-I"$ROOT_DIR/include" -I"$ROOT_DIR/src" -I"$ROOT_DIR/backends"
               -I"$ROOT_DIR/third_party/plutovg/include")
    compile_object "backends/vellum_wayland.c" "$objdir/vellum_wayland.o" \
        -D_POSIX_C_SOURCE=200809L -pthread "${inc[@]}"
    compile_object "backends/vellum_x11_standalone.c" "$objdir/vellum_x11_standalone.o" \
        -D_POSIX_C_SOURCE=200809L -pthread "${inc[@]}"
    compile_object "backends/vellum_plutovg.c" "$objdir/vellum_plutovg.o" \
        -D_POSIX_C_SOURCE=200809L -pthread "${inc[@]}"
    compile_object "backends/vellum_dialogs.c" "$objdir/vellum_dialogs.o" \
        -D_POSIX_C_SOURCE=200809L -pthread "${inc[@]}"
    archive_objects "$BUILD_DIR/libvellum_platform.a" \
        "$objdir/vellum_wayland.o" \
        "$objdir/vellum_x11_standalone.o" \
        "$objdir/vellum_plutovg.o" \
        "$objdir/vellum_dialogs.o"
    return 0
}

install_platform() {
    install_file "$BUILD_DIR/libvellum_platform.a"     "lib/libvellum_platform.a"
    install_file "$BUILD_DIR/libvellum_text_shaper.a"  "lib/libvellum_text_shaper.a"
    install_file "$BUILD_DIR/libvellum_fonts.a"        "lib/libvellum_fonts.a"
    install_file "$BUILD_DIR/libplutovg.a"             "lib/libplutovg.a"
    write_pc "vellum-platform" \
        "Vellum UI native Linux Wayland/X11 platform backend (PlutoVG renderer)" \
        "vellum" \
        "-L\${libdir} -lvellum_platform -lvellum_fonts -lvellum_text_shaper -lplutovg -lvellum -lm -pthread -ldl" ""
}

# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------

printf '\nVellum UI %s installer\n' "$VERSION"
printf '  source:      %s\n' "$ROOT_DIR"
printf '  prefix:      %s\n' "$PREFIX"
printf '  destdir:     %s\n' "${DESTDIR:-<none>}"
printf '  components:  %s\n' "$REQUESTED_RAW"
printf '  build dir:   %s\n' "$BUILD_DIR"
[ "$DRY_RUN" -eq 1 ] && printf '  mode:        dry-run\n'
printf '\n'

# Ensure the header sources exist before touching the build system.
[ -f "$ROOT_DIR/include/vellum.h" ] || die "include/vellum.h not found; run this script from the Vellum repository"

build_core
install_headers
install_core

if [ "$WANT_ASSETS" -eq 1 ]; then
    build_assets || die "failed to build the assets component"
    install_assets
fi

if [ "$WANT_CAIRO" -eq 1 ]; then
    if build_cairo; then
        install_cairo
    elif explicitly_requested cairo; then
        die "cairo component requested but cairo, pangocairo or sdl2 was not found via pkg-config"
    else
        warn "skipping cairo component (cairo, pangocairo or sdl2 not found)"
    fi
fi

if [ "$WANT_GL" -eq 1 ]; then
    if build_gl; then
        install_gl
    elif explicitly_requested gl; then
        die "gl component requested but third_party/harfbuzz, third_party/fribidi or a C++ compiler is unavailable"
    else
        warn "skipping gl component (HarfBuzz/FriBidi sources or C++ compiler unavailable)"
    fi
fi

if [ "$WANT_PLATFORM" -eq 1 ]; then
    if build_platform; then
        install_platform
    elif explicitly_requested platform; then
        die "platform component is only supported on Linux by this installer; see docs/13-platform.md"
    else
        warn "skipping platform component (native installer supports Linux only)"
    fi
fi

# Write the manifest last so that a failed run does not leave a manifest that
# claims files which were never installed.
if [ "$DRY_RUN" -eq 1 ]; then
    printf '  [dry-run] write %s\n' "$MANIFEST"
else
    install -d "$MANIFEST_DIR"
    cp "$MANIFEST_NEW" "$MANIFEST"
fi

printf '\nInstalled into %s%s\n' "$DESTDIR" "$PREFIX"
printf '  headers:   %s/include\n' "$PREFIX"
printf '  libraries: %s/lib\n' "$PREFIX"
printf '  pkg-config:%s/lib/pkgconfig\n' "$PREFIX"
printf '\nCompile a project with:\n'
printf '  cc -std=c99 app.c $(pkg-config --cflags --libs vellum) -o app\n'
printf '  cc -std=c99 app.c $(pkg-config --cflags --libs vellum-assets) -o app\n'
printf '  cc -std=c99 app.c $(pkg-config --cflags --libs vellum-sdl2-cairo) -o app\n'
printf '\nUninstall with:\n'
printf '  %s/uninstall.sh --prefix %s\n' "$ROOT_DIR" "$PREFIX"
