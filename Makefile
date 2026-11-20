# Vellum UI — Portable C99 Build System (v1.1 — Phase 1 GPU, Grid, Assets & Native Platforms)
#
# Targets:
#   make all        Build static libs, single-header, WASM+WebGPU, OpenGL 3.3 app, SDL2 app,
#                   static Wayland/X11 binaries, snapshots, and full test suite
#   make test       Run strict ISO C99 tests + Clang ASan/UBSan + Single-Header + Assets + EGL GPU tests
#   make gl         Build hardware-accelerated OpenGL 3.3 Core app (bin/vellum_studio_gl)
#   make standalone Build 100% static zero-dep Linux Wayland+X11 binary (VellumStudio-linux-x86_64)
#   make liquid-glass Build the interactive refraction demo and its PlutoVG PNG
#   make pulselab   Build 100% static zero-dep Linux Wayland+X11 Pulse Lab (PulseLab-linux-x86_64)
#   make win64      Cross-compile zero-DLL native Windows 10/11 PE32+ app (VellumStudio-windows-x86_64.exe)
#   make macos      Build zero-dep native macOS Cocoa + OpenGL 3.2 Core app (bin/VellumStudio-macos)
#   make wasm       Compile zero-libc C99 -> WebAssembly + WebGPU/Canvas2D hosts (web/)
#   make sdl2       Build native SDL2 + Cairo/Pango desktop app (bin/vellum_studio)
#   make hello      Build minimal 50-line desktop starter (bin/hello_world)
#   make snapshots  Render 2x HiDPI PNGs (OpenGL 3.3 Core, PlutoVG & Cairo) into snapshots/
#   make amalgamate Regenerate single-header drop-in single_header/vellum.h
#   make clean      Remove intermediate build outputs

CC          ?= gcc
CXX         ?= c++
WASM_CC     ?= clang
MUSL_CC     ?= musl-gcc
WIN_CC      ?= x86_64-w64-mingw32-gcc
WIN_CXX     ?= x86_64-w64-mingw32-g++
WIN_AR      ?= x86_64-w64-mingw32-ar
AR          ?= ar
PYTHON      ?= python3
PKG_CONFIG  ?= pkg-config

CFLAGS_CORE  = -std=c99 -O2 -Wall -Wextra -Werror -Wpedantic -Iinclude -Isrc
ASSET_INCS   = -Ithird_party/plutovg/include -Ithird_party/plutosvg/source -Ithird_party/webpdec -Ithird_party/webpdec/src
SHAPER_INCS  = -Ibackends -Isrc -Ithird_party/harfbuzz/src -Ithird_party/fribidi/lib
SHAPER_CXXFLAGS = -std=c++11 -O2 -fno-rtti -fno-exceptions -fno-threadsafe-statics \
	-DHB_NO_MT -DHB_NO_GNU_SOURCE -D_POSIX_C_SOURCE=200809L -U_GNU_SOURCE $(SHAPER_INCS)
SHAPER_BRIDGE_FLAGS = -Wall -Wextra -Werror
SHAPER_WIN_FLAGS = -std=c++11 -O2 -fno-rtti -fno-exceptions -fno-threadsafe-statics \
	-DHB_NO_MT -DHB_NO_GNU_SOURCE $(SHAPER_INCS)
FRIBIDI_SRCS = $(wildcard third_party/fribidi/lib/*.c)
FRIBIDI_DEPS = $(wildcard third_party/fribidi/lib/*)
HB_DEPS = $(shell find third_party/harfbuzz/src -type f 2>/dev/null)
LDFLAGS_MATH = -lm

CAIRO_CFLAGS := $(shell $(PKG_CONFIG) --cflags cairo pangocairo 2>/dev/null)
CAIRO_LIBS   := $(shell $(PKG_CONFIG) --libs cairo pangocairo 2>/dev/null)
SDL2_CFLAGS  := $(shell $(PKG_CONFIG) --cflags sdl2 2>/dev/null)
SDL2_LIBS    := $(shell $(PKG_CONFIG) --libs sdl2 2>/dev/null)
EGL_LIBS     := $(shell $(PKG_CONFIG) --libs egl 2>/dev/null || echo -lEGL)

CORE_SRCS = \
	src/vl_core.c \
	src/vl_style.c \
	src/vl_anim.c \
	src/vl_layout.c \
	src/vl_icons.c \
	src/vl_textedit.c \
	src/vl_widgets.c \
	src/vl_charts.c

CORE_OBJS   = $(patsubst src/%.c,build/%.o,$(CORE_SRCS))
PVG_SRCS    = $(wildcard third_party/plutovg/source/*.c)
PSVG_SRCS   = third_party/plutosvg/source/plutosvg.c
WEBP_SRCS   = $(wildcard third_party/webpdec/src/dec/*.c third_party/webpdec/src/dsp/*.c third_party/webpdec/src/utils/*.c)

.PHONY: all lib text-shaper amalgamate wasm gl sdl2 hello standalone pulselab liquid-glass win64 macos snapshots test clean

all: lib amalgamate wasm gl sdl2 hello standalone pulselab snapshots test

build bin:
	@mkdir -p $@

build/%.o: src/%.c include/vellum.h src/vl_internal.h | build
	$(CC) $(CFLAGS_CORE) -c $< -o $@

lib: build/libvellum.a build/libplutovg.a build/libplutosvg.a build/libwebpdec.a build/libvellum_text_shaper.a

text-shaper: build/libvellum_text_shaper.a

build/libvellum.a: $(CORE_OBJS) | build
	$(AR) rcs $@ $^

# Vendored backend-only text stack: HarfBuzz (C++ amalgamation) + FriBidi (C99).
# The bridge is freestanding at link time: no libstdc++/C++ runtime symbols are used.
FRIBIDI_GLIBC_OBJS = $(patsubst third_party/fribidi/lib/%.c,build/fribidi_glibc/%.o,$(FRIBIDI_SRCS))
FRIBIDI_MUSL_OBJS  = $(patsubst third_party/fribidi/lib/%.c,build/fribidi_musl/%.o,$(FRIBIDI_SRCS))
FRIBIDI_WIN_OBJS   = $(patsubst third_party/fribidi/lib/%.c,build/fribidi_win/%.o,$(FRIBIDI_SRCS))

build/vellum_text_shaper.o: backends/vellum_text_shaper.cpp backends/vellum_text_shaper.h src/vl_internal.h | build
	$(CXX) $(SHAPER_CXXFLAGS) $(SHAPER_BRIDGE_FLAGS) -c $< -o $@

build/harfbuzz.o: third_party/harfbuzz/src/harfbuzz.cc $(HB_DEPS) | build
	$(CXX) $(SHAPER_CXXFLAGS) -c $< -o $@

build/fribidi_glibc/%.o: third_party/fribidi/lib/%.c $(FRIBIDI_DEPS) | build
	@mkdir -p $(@D)
	$(CC) -std=c99 -O2 -DHAVE_CONFIG_H -Ithird_party/fribidi/lib -c $< -o $@

build/fribidi_musl/%.o: third_party/fribidi/lib/%.c $(FRIBIDI_DEPS) | build
	@mkdir -p $(@D)
	$(MUSL_CC) -std=c99 -O2 -DHAVE_CONFIG_H -Ithird_party/fribidi/lib -c $< -o $@

build/fribidi_win/%.o: third_party/fribidi/lib/%.c $(FRIBIDI_DEPS) | build
	@mkdir -p $(@D)
	$(WIN_CC) -std=c99 -O2 -DHAVE_CONFIG_H -Ithird_party/fribidi/lib -c $< -o $@

build/libvellum_text_shaper.a: build/vellum_text_shaper.o build/harfbuzz.o $(FRIBIDI_GLIBC_OBJS) | build
	$(AR) rcs $@ $^

build/libvellum_text_shaper_musl.a: build/vellum_text_shaper.o build/harfbuzz.o $(FRIBIDI_MUSL_OBJS) | build
	$(AR) rcs $@ $^

build/vellum_text_shaper.win.o: backends/vellum_text_shaper.cpp backends/vellum_text_shaper.h src/vl_internal.h | build
	$(WIN_CXX) $(SHAPER_WIN_FLAGS) $(SHAPER_BRIDGE_FLAGS) -c $< -o $@

build/harfbuzz.win.o: third_party/harfbuzz/src/harfbuzz.cc $(HB_DEPS) | build
	$(WIN_CXX) $(SHAPER_WIN_FLAGS) -c $< -o $@

build/libvellum_text_shaper_win.a: build/vellum_text_shaper.win.o build/harfbuzz.win.o $(FRIBIDI_WIN_OBJS) | build
	$(WIN_AR) rcs $@ $^

build/vl_embedded_fonts.c: tools/embed_fonts.py $(wildcard web/fonts/*) | build
	$(PYTHON) tools/embed_fonts.py $@

build/vl_embedded_fonts.o: build/vl_embedded_fonts.c | build
	$(CC) -std=c99 -O2 -c $< -o $@

build/vl_embedded_fonts.musl.o: build/vl_embedded_fonts.c | build
	$(MUSL_CC) -std=c99 -O2 -c $< -o $@

build/vl_embedded_fonts.win.o: build/vl_embedded_fonts.c | build
	$(WIN_CC) -std=c99 -O2 -c $< -o $@

# Vendored pure-C99 static archives (glibc, musl static, and MinGW-w64 Windows)
build/libplutovg.a: $(PVG_SRCS) | build
	@mkdir -p build/pvg_glibc
	@for f in $(PVG_SRCS); do \
		$(CC) -std=c99 -O3 -DPLUTOVG_BUILD_STATIC -Ithird_party/plutovg/include \
			-c $$f -o build/pvg_glibc/$$(basename $$f .c).o || exit 1; \
	done
	$(AR) rcs $@ build/pvg_glibc/*.o

build/libplutosvg.a: $(PSVG_SRCS) | build
	@mkdir -p build/psvg_glibc
	$(CC) -std=c99 -O3 -DPLUTOVG_BUILD_STATIC -DPLUTOSVG_BUILD_STATIC \
		-Ithird_party/plutovg/include -Ithird_party/plutosvg/source \
		-c $(PSVG_SRCS) -o build/psvg_glibc/plutosvg.o
	$(AR) rcs $@ build/psvg_glibc/plutosvg.o

build/libwebpdec.a: $(WEBP_SRCS) third_party/webpdec/src/webp/config.h | build
	@mkdir -p build/webp_glibc
	@for f in $(WEBP_SRCS); do \
		rel=$$(echo $$f | sed 's|third_party/webpdec/src/||;s|/|_|g;s|\.c$$|.o|'); \
		$(CC) -std=c99 -O3 -DHAVE_CONFIG_H -ffunction-sections -fdata-sections -Ithird_party/webpdec -Ithird_party/webpdec/src \
			-c $$f -o build/webp_glibc/$$rel || exit 1; \
	done
	$(AR) rcs $@ build/webp_glibc/*.o

build/libplutovg_musl.a: $(PVG_SRCS) | build
	@mkdir -p build/pvg_musl
	@for f in $(PVG_SRCS); do \
		$(MUSL_CC) -std=c99 -O3 -DPLUTOVG_BUILD_STATIC -Ithird_party/plutovg/include \
			-c $$f -o build/pvg_musl/$$(basename $$f .c).o || exit 1; \
	done
	$(AR) rcs $@ build/pvg_musl/*.o

build/libplutosvg_musl.a: $(PSVG_SRCS) | build
	@mkdir -p build/psvg_musl
	$(MUSL_CC) -std=c99 -O3 -DPLUTOVG_BUILD_STATIC -DPLUTOSVG_BUILD_STATIC \
		-Ithird_party/plutovg/include -Ithird_party/plutosvg/source \
		-c $(PSVG_SRCS) -o build/psvg_musl/plutosvg.o
	$(AR) rcs $@ build/psvg_musl/plutosvg.o

build/libwebpdec_musl.a: $(WEBP_SRCS) third_party/webpdec/src/webp/config.h | build
	@mkdir -p build/webp_musl
	@for f in $(WEBP_SRCS); do \
		rel=$$(echo $$f | sed 's|third_party/webpdec/src/||;s|/|_|g;s|\.c$$|.o|'); \
		$(MUSL_CC) -std=c99 -O3 -DHAVE_CONFIG_H -ffunction-sections -fdata-sections -Ithird_party/webpdec -Ithird_party/webpdec/src \
			-c $$f -o build/webp_musl/$$rel || exit 1; \
	done
	$(AR) rcs $@ build/webp_musl/*.o

build/libplutovg_win.a: $(PVG_SRCS) | build
	@mkdir -p build/pvg_win
	@for f in $(PVG_SRCS); do \
		$(WIN_CC) -std=c99 -O3 -DPLUTOVG_BUILD_STATIC -Ithird_party/plutovg/include \
			-c $$f -o build/pvg_win/$$(basename $$f .c).o || exit 1; \
	done
	$(WIN_AR) rcs $@ build/pvg_win/*.o

build/libplutosvg_win.a: $(PSVG_SRCS) | build
	@mkdir -p build/psvg_win
	$(WIN_CC) -std=c99 -O3 -DPLUTOVG_BUILD_STATIC -DPLUTOSVG_BUILD_STATIC \
		-Ithird_party/plutovg/include -Ithird_party/plutosvg/source \
		-c $(PSVG_SRCS) -o build/psvg_win/plutosvg.o
	$(WIN_AR) rcs $@ build/psvg_win/plutosvg.o

build/libwebpdec_win.a: $(WEBP_SRCS) third_party/webpdec/src/webp/config.h | build
	@mkdir -p build/webp_win
	@for f in $(WEBP_SRCS); do \
		rel=$$(echo $$f | sed 's|third_party/webpdec/src/||;s|/|_|g;s|\.c$$|.o|'); \
		$(WIN_CC) -std=c99 -O3 -DHAVE_CONFIG_H -ffunction-sections -fdata-sections -Ithird_party/webpdec -Ithird_party/webpdec/src \
			-c $$f -o build/webp_win/$$rel || exit 1; \
	done
	$(WIN_AR) rcs $@ build/webp_win/*.o

amalgamate: single_header/vellum.h

single_header/vellum.h: include/vellum.h src/vl_internal.h $(CORE_SRCS) tools/amalgamate.py
	$(PYTHON) tools/amalgamate.py

# Zero-libc Freestanding C99 -> WebAssembly + WebGPU (WGSL) + Canvas2D
wasm: web/showcase.wasm web/pulselab.wasm web/vellum_canvas.js web/vellum_webgpu.js

web/vellum_canvas.js: backends/vellum_canvas.js
	cp $< $@

web/vellum_webgpu.js: backends/vellum_webgpu.js
	cp $< $@

web/showcase.wasm: $(CORE_SRCS) backends/vellum_wasm.c examples/showcase_app.c examples/main_wasm.c include/vellum.h
	$(WASM_CC) --target=wasm32 -std=c99 -O2 -Wall -Wextra -Werror \
		-nostdlib -ffreestanding -fno-builtin \
		-DVELLUM_FREESTANDING \
		-Iinclude -Isrc -Iexamples \
		-Wl,--no-entry \
		-Wl,--export-memory \
		-Wl,--initial-memory=16777216 \
		-Wl,--max-memory=33554432 \
		-Wl,--allow-undefined \
		$(CORE_SRCS) backends/vellum_wasm.c examples/showcase_app.c examples/main_wasm.c \
		-o $@

web/pulselab.wasm: $(CORE_SRCS) backends/vellum_wasm.c examples/pulselab_app.c examples/main_pulselab_wasm.c include/vellum.h
	$(WASM_CC) --target=wasm32 -std=c99 -O2 -Wall -Wextra -Werror \
		-nostdlib -ffreestanding -fno-builtin \
		-DVELLUM_FREESTANDING \
		-Iinclude -Isrc -Iexamples \
		-Wl,--no-entry \
		-Wl,--export-memory \
		-Wl,--initial-memory=16777216 \
		-Wl,--max-memory=33554432 \
		-Wl,--allow-undefined \
		$(CORE_SRCS) backends/vellum_wasm.c examples/pulselab_app.c examples/main_pulselab_wasm.c \
		-o $@

# Hardware-Accelerated OpenGL 3.3 Core / GLES 3.0 Desktop App
gl: bin/vellum_studio_gl

bin/vellum_studio_gl: build/libvellum.a build/libplutovg.a build/libplutosvg.a build/libwebpdec.a \
		build/libvellum_text_shaper.a build/vl_embedded_fonts.o backends/vellum_text_shaper.h \
		backends/vellum_gl.c backends/vellum_sdl2_gl.c backends/vellum_assets.c \
		examples/showcase_app.c examples/main_sdl2_gl.c | bin
	$(CC) -std=c99 -O2 -Wl,--gc-sections -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L \
		-Iinclude -Iexamples -Ibackends $(ASSET_INCS) $(SDL2_CFLAGS) \
		examples/main_sdl2_gl.c examples/showcase_app.c \
		backends/vellum_gl.c backends/vellum_sdl2_gl.c backends/vellum_assets.c \
		build/vl_embedded_fonts.o build/libvellum_text_shaper.a build/libvellum.a \
		build/libplutosvg.a build/libplutovg.a build/libwebpdec.a \
		$(SDL2_LIBS) $(LDFLAGS_MATH) \
		-o $@

# Native Desktop Applications (SDL2 + Cairo/Pango)
sdl2: bin/vellum_studio

bin/vellum_studio: build/libvellum.a backends/vellum_cairo.c backends/vellum_sdl2_cairo.c examples/showcase_app.c examples/main_sdl2.c | bin
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L \
		-Iinclude -Iexamples $(CAIRO_CFLAGS) $(SDL2_CFLAGS) \
		examples/main_sdl2.c examples/showcase_app.c \
		backends/vellum_cairo.c backends/vellum_sdl2_cairo.c \
		build/libvellum.a $(SDL2_LIBS) $(CAIRO_LIBS) $(LDFLAGS_MATH) \
		-o $@

hello: bin/hello_world

bin/hello_world: build/libvellum.a backends/vellum_cairo.c backends/vellum_sdl2_cairo.c examples/hello_world.c | bin
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L \
		-Iinclude $(CAIRO_CFLAGS) $(SDL2_CFLAGS) \
		examples/hello_world.c backends/vellum_cairo.c backends/vellum_sdl2_cairo.c \
		build/libvellum.a $(SDL2_LIBS) $(CAIRO_LIBS) $(LDFLAGS_MATH) \
		-o $@

# Liquid Glass optics playground (100% static Linux GUI + deterministic PlutoVG PNG export)
liquid-glass: LiquidGlass-linux-x86_64 snapshots/liquid_glass_demo.png

LiquidGlass-linux-x86_64: $(CORE_SRCS) backends/vellum_plutovg.c backends/vellum_wayland.c \
		backends/vellum_x11_standalone.c backends/vellum_dialogs.c backends/vellum_assets.c \
		examples/liquid_glass_demo.c \
		include/vellum.h include/vellum_standalone.h include/vellum_platform.h include/vellum_assets.h \
		backends/vellum_text_shaper.h build/vl_embedded_fonts.musl.o \
		build/libvellum_text_shaper_musl.a build/libplutovg_musl.a build/libplutosvg_musl.a build/libwebpdec_musl.a
	$(MUSL_CC) -static -std=c99 -O3 -s -ffunction-sections -fdata-sections -Wl,--gc-sections \
		-Wall -Wextra -Werror \
		-Iinclude -Isrc -Iexamples -Ibackends $(ASSET_INCS) \
		$(CORE_SRCS) backends/vellum_plutovg.c backends/vellum_wayland.c \
		backends/vellum_x11_standalone.c backends/vellum_dialogs.c backends/vellum_assets.c \
		examples/liquid_glass_demo.c \
		build/vl_embedded_fonts.musl.o build/libvellum_text_shaper_musl.a \
		build/libplutosvg_musl.a build/libplutovg_musl.a build/libwebpdec_musl.a -lm \
		-o $@
	chmod +x $@

build/liquid_glass_snapshot: $(CORE_SRCS) backends/vellum_plutovg.c \
		backends/vellum_assets.c examples/liquid_glass_demo.c \
		include/vellum.h include/vellum_standalone.h backends/vellum_text_shaper.h \
		build/vl_embedded_fonts.o build/libvellum_text_shaper.a \
		build/libplutovg.a build/libplutosvg.a build/libwebpdec.a
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -Wpedantic -DVL_LIQUID_GLASS_HEADLESS_ONLY \
		-Iinclude -Isrc -Iexamples -Ibackends $(ASSET_INCS) \
		$(CORE_SRCS) backends/vellum_plutovg.c backends/vellum_assets.c \
		examples/liquid_glass_demo.c \
		build/vl_embedded_fonts.o build/libvellum_text_shaper.a \
		build/libplutosvg.a build/libplutovg.a build/libwebpdec.a -lm \
		-o $@

snapshots/liquid_glass_demo.png: build/liquid_glass_snapshot
	./build/liquid_glass_snapshot --size 1360x900 --scale 1.0 --screenshot $@

# Zero-Dependency 100% Statically Linked Universal Linux x86_64 Executables
# (Native Wayland wire-protocol + Native X11 MIT-SHM/XDND/SysTray + PlutoVG/PlutoSVG/WebP + Embedded Fonts)
standalone: VellumStudio-linux-x86_64

pulselab: PulseLab-linux-x86_64

VellumStudio-linux-x86_64: $(CORE_SRCS) backends/vellum_plutovg.c backends/vellum_wayland.c \
		backends/vellum_x11_standalone.c backends/vellum_dialogs.c backends/vellum_assets.c \
		examples/showcase_app.c examples/main_standalone.c \
		include/vellum.h include/vellum_standalone.h include/vellum_platform.h include/vellum_assets.h \
		backends/vellum_text_shaper.h build/vl_embedded_fonts.musl.o \
		build/libvellum_text_shaper_musl.a build/libplutovg_musl.a build/libplutosvg_musl.a build/libwebpdec_musl.a
	$(MUSL_CC) -static -std=c99 -O3 -s -ffunction-sections -fdata-sections -Wl,--gc-sections \
		-Wall -Wextra -Werror \
		-Iinclude -Isrc -Iexamples -Ibackends $(ASSET_INCS) \
		$(CORE_SRCS) backends/vellum_plutovg.c backends/vellum_wayland.c \
		backends/vellum_x11_standalone.c backends/vellum_dialogs.c backends/vellum_assets.c \
		examples/showcase_app.c examples/main_standalone.c \
		build/vl_embedded_fonts.musl.o build/libvellum_text_shaper_musl.a \
		build/libplutosvg_musl.a build/libplutovg_musl.a build/libwebpdec_musl.a -lm \
		-o $@
	chmod +x $@

PulseLab-linux-x86_64: $(CORE_SRCS) backends/vellum_plutovg.c backends/vellum_wayland.c \
		backends/vellum_x11_standalone.c examples/pulselab_app.c examples/main_pulselab.c \
		include/vellum.h include/vellum_standalone.h include/vellum_platform.h backends/vellum_text_shaper.h \
		build/vl_embedded_fonts.musl.o build/libvellum_text_shaper_musl.a build/libplutovg_musl.a
	$(MUSL_CC) -static -std=c99 -O3 -s -ffunction-sections -fdata-sections -Wl,--gc-sections \
		-Wall -Wextra -Werror \
		-Iinclude -Isrc -Iexamples -Ibackends -Ithird_party/plutovg/include \
		$(CORE_SRCS) backends/vellum_plutovg.c backends/vellum_wayland.c backends/vellum_x11_standalone.c \
		examples/pulselab_app.c examples/main_pulselab.c \
		build/vl_embedded_fonts.musl.o build/libvellum_text_shaper_musl.a build/libplutovg_musl.a -lm \
		-o $@
	chmod +x $@

# Zero-3rd-Party-DLL Native Windows 10/11 x86_64 Executable (WGL OpenGL 3.3 Core + GDI + DWM + Embedded Fonts)
win64: VellumStudio-windows-x86_64.exe

VellumStudio-windows-x86_64.exe: $(CORE_SRCS) backends/vellum_win32.c backends/vellum_win32_a11y.inc backends/vellum_gl.c \
		backends/vellum_plutovg.c backends/vellum_dialogs.c backends/vellum_assets.c \
		examples/showcase_app.c examples/main_standalone.c \
		include/vellum.h include/vellum_gpu.h include/vellum_platform.h include/vellum_assets.h include/vellum_standalone.h \
		backends/vellum_text_shaper.h build/vl_embedded_fonts.win.o build/libvellum_text_shaper_win.a \
		build/libplutovg_win.a build/libplutosvg_win.a build/libwebpdec_win.a
	$(WIN_CC) -std=c99 -O3 -s -mwindows -ffunction-sections -fdata-sections -Wl,--gc-sections \
		-Wall -Wextra -Werror -DPLUTOVG_BUILD_STATIC -DPLUTOSVG_BUILD_STATIC \
		-Iinclude -Isrc -Iexamples -Ibackends $(ASSET_INCS) \
		$(CORE_SRCS) backends/vellum_win32.c backends/vellum_gl.c backends/vellum_plutovg.c \
		backends/vellum_dialogs.c backends/vellum_assets.c \
		examples/showcase_app.c examples/main_standalone.c \
		build/vl_embedded_fonts.win.o build/libvellum_text_shaper_win.a \
		build/libplutosvg_win.a build/libplutovg_win.a build/libwebpdec_win.a \
		-luser32 -lgdi32 -lshell32 -lcomdlg32 -lole32 -loleaut32 -luiautomationcore -luuid -lopengl32 -ldwmapi -lm \
		-o $@

# Zero-Dependency Native macOS Cocoa + OpenGL 3.2 Core Executable (run on macOS host)
macos: bin/VellumStudio-macos

bin/VellumStudio-macos: $(CORE_SRCS) backends/vellum_macos.m backends/vellum_gl.c \
		backends/vellum_plutovg.c backends/vellum_assets.c backends/vellum_text_shaper.h \
		build/vl_embedded_fonts.o build/libvellum_text_shaper.a build/libplutovg.a build/libplutosvg.a build/libwebpdec.a | bin
	clang -O3 -Iinclude -Isrc -Iexamples -Ibackends $(ASSET_INCS) \
		$(CORE_SRCS) backends/vellum_macos.m backends/vellum_gl.c backends/vellum_plutovg.c \
		backends/vellum_assets.c examples/showcase_app.c examples/main_sdl2_gl.c \
		build/vl_embedded_fonts.o build/libvellum_text_shaper.a \
		build/libplutosvg.a build/libplutovg.a build/libwebpdec.a \
		-framework Cocoa -framework QuartzCore -framework OpenGL -lm \
		-o $@

# Headless HiDPI Cairo/Pango PNG & SVG Renderer
snapshots: bin/vellum_snapshot
	@mkdir -p snapshots
	./bin/vellum_snapshot

bin/vellum_snapshot: build/libvellum.a build/libplutovg.a build/libvellum_text_shaper.a build/vl_embedded_fonts.o \
		backends/vellum_cairo.c backends/vellum_plutovg.c backends/vellum_text_shaper.h \
		examples/showcase_app.c examples/main_snapshot.c | bin
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L \
		-Iinclude -Iexamples -Ibackends -Ithird_party/plutovg/include $(CAIRO_CFLAGS) \
		examples/main_snapshot.c examples/showcase_app.c backends/vellum_cairo.c backends/vellum_plutovg.c \
		build/vl_embedded_fonts.o build/libvellum_text_shaper.a build/libvellum.a build/libplutovg.a \
		$(CAIRO_LIBS) $(LDFLAGS_MATH) \
		-o $@

build/test_text_shaper: tests/test_text_shaper.c build/vl_embedded_fonts.o build/libvellum_text_shaper.a build/libvellum.a | build
	$(CC) $(CFLAGS_CORE) -Ibackends tests/test_text_shaper.c build/vl_embedded_fonts.o \
		build/libvellum_text_shaper.a build/libvellum.a $(LDFLAGS_MATH) -o $@

build/test_grapheme_break: tests/test_grapheme_break.c tests/data/GraphemeBreakTest-17.0.0.txt build/libvellum.a | build
	$(CC) $(CFLAGS_CORE) tests/test_grapheme_break.c build/libvellum.a $(LDFLAGS_MATH) -o $@

# Strict ISO C99 (-Wpedantic) + Clang ASan/UBSan + Single-Header + Asset Pipeline + Live EGL OpenGL 3.3 Core Tests
test: build/libvellum.a build/libplutovg.a build/libplutosvg.a build/libwebpdec.a build/libvellum_text_shaper.a build/vl_embedded_fonts.o single_header/vellum.h build/test_text_shaper build/test_grapheme_break | build
	$(CC) $(CFLAGS_CORE) tests/test_vellum.c examples/showcase_app.c build/libvellum.a $(LDFLAGS_MATH) -o build/test_vellum
	./build/test_vellum
	$(WASM_CC) -std=c99 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
		-Iinclude -Isrc tests/test_vellum.c examples/showcase_app.c $(CORE_SRCS) $(LDFLAGS_MATH) \
		-o build/test_vellum_asan
	./build/test_vellum_asan
	./build/test_text_shaper
	./build/test_grapheme_break tests/data/GraphemeBreakTest-17.0.0.txt
	@printf '#define VELLUM_IMPLEMENTATION\n#include "single_header/vellum.h"\nint main(void){ui_ctx *c=ui_create(0);ui_begin_frame(c,800,600,0.016f);ui_h1("OK");ui_end_frame(c);ui_destroy(c);return 0;}\n' \
		| $(CC) -x c - -std=c99 -O2 -Wall -Wextra -Werror -I. $(LDFLAGS_MATH) -o build/test_single_hdr
	./build/test_single_hdr
	@echo "  [PASS] Single-header single_header/vellum.h compiled & ran cleanly!"
	$(CC) -std=c99 -O2 -Wl,--gc-sections -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L \
		-Iinclude -Iexamples -Ibackends $(ASSET_INCS) \
		tests/test_phase1_backends.c examples/showcase_app.c \
		backends/vellum_assets.c backends/vellum_gl.c backends/vellum_egl.c \
		backends/vellum_plutovg.c backends/vellum_dialogs.c \
		build/vl_embedded_fonts.o build/libvellum_text_shaper.a build/libvellum.a \
		build/libplutosvg.a build/libplutovg.a build/libwebpdec.a \
		$(EGL_LIBS) $(LDFLAGS_MATH) -o build/test_phase1_backends
	./build/test_phase1_backends

clean:
	rm -rf build bin
