cmake_minimum_required(VERSION 3.16)
project(vellum VERSION 1.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(VELLUM_BUILD_GL       "Build OpenGL 3.3 Core / GLES 3.0 GPU renderer & apps" ON)
option(VELLUM_BUILD_ASSETS   "Build zero-dep PNG/JPEG/WebP/SVG & LRU asset library" ON)
option(VELLUM_BUILD_PLATFORM "Build zero-dep native OS backend (Wayland/X11/Win32/Cocoa)" ON)
option(VELLUM_BUILD_SDL2     "Build SDL2 desktop applications" ON)
option(VELLUM_BUILD_TESTS    "Build Vellum unit & backend test suites" ON)

# 1. Core zero-dependency pure ISO C99 UI library
add_library(vellum STATIC
    src/vl_core.c
    src/vl_style.c
    src/vl_anim.c
    src/vl_layout.c
    src/vl_icons.c
    src/vl_textedit.c
    src/vl_widgets.c
    src/vl_charts.c
)
target_include_directories(vellum
    PUBLIC  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)
if(UNIX)
    target_link_libraries(vellum PUBLIC m)
endif()

# 2. Vendored PlutoVG + PlutoSVG + WebP + Asset Decoder library (vellum_assets)
if(VELLUM_BUILD_ASSETS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/plutovg/source")
    file(GLOB PVG_SRCS  "third_party/plutovg/source/*.c")
    file(GLOB WEBP_SRCS "third_party/webpdec/src/dec/*.c"
                        "third_party/webpdec/src/dsp/*.c"
                        "third_party/webpdec/src/utils/*.c")
    add_library(vellum_assets STATIC
        backends/vellum_assets.c
        third_party/plutosvg/source/plutosvg.c
        ${PVG_SRCS}
        ${WEBP_SRCS}
    )
    target_compile_definitions(vellum_assets PUBLIC PLUTOVG_BUILD_STATIC PLUTOSVG_BUILD_STATIC PRIVATE HAVE_CONFIG_H)
    target_include_directories(vellum_assets
        PUBLIC  include third_party/plutovg/include
        PRIVATE third_party/plutosvg/source third_party/webpdec third_party/webpdec/src
    )
    target_link_libraries(vellum_assets PUBLIC vellum)
endif()

# 3. Hardware GPU OpenGL 3.3 Core / GLES 3.0 renderer (vellum_gl)
if(VELLUM_BUILD_GL AND TARGET vellum_assets)
    enable_language(CXX)
    set(CMAKE_CXX_STANDARD 11)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)

    # Static shaping and Unicode bidi stack. HarfBuzz is backend-only C++; the
    # application/core API remains C99 and has no C++ runtime dependency.
    file(GLOB FRIBIDI_SRCS CONFIGURE_DEPENDS "third_party/fribidi/lib/*.c")
    add_library(vellum_fribidi STATIC ${FRIBIDI_SRCS})
    target_include_directories(vellum_fribidi PRIVATE third_party/fribidi/lib)
    target_compile_definitions(vellum_fribidi PRIVATE HAVE_CONFIG_H)
    set_target_properties(vellum_fribidi PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)

    add_library(vellum_harfbuzz STATIC third_party/harfbuzz/src/harfbuzz.cc)
    target_include_directories(vellum_harfbuzz PRIVATE third_party/harfbuzz/src)
    target_compile_definitions(vellum_harfbuzz PRIVATE HB_NO_MT HB_NO_GNU_SOURCE _POSIX_C_SOURCE=200809L)
    add_library(vellum_text_shaper STATIC backends/vellum_text_shaper.cpp)
    target_include_directories(vellum_text_shaper PRIVATE
        backends src third_party/harfbuzz/src third_party/fribidi/lib)
    target_compile_definitions(vellum_text_shaper PRIVATE HB_NO_MT HB_NO_GNU_SOURCE _POSIX_C_SOURCE=200809L)
    target_link_libraries(vellum_text_shaper PRIVATE vellum_harfbuzz vellum_fribidi vellum)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(vellum_harfbuzz PRIVATE -fno-rtti -fno-exceptions -fno-threadsafe-statics -U_GNU_SOURCE)
        target_compile_options(vellum_text_shaper PRIVATE -fno-rtti -fno-exceptions -fno-threadsafe-statics -U_GNU_SOURCE)
    elseif(MSVC)
        target_compile_options(vellum_harfbuzz PRIVATE /GR- /EHs-c-)
        target_compile_options(vellum_text_shaper PRIVATE /GR- /EHs-c-)
    endif()

    find_package(Python3 COMPONENTS Interpreter QUIET)
    set(VL_EMBED_FONTS "${CMAKE_CURRENT_BINARY_DIR}/vl_embedded_fonts.c")
    file(GLOB VELLUM_FONT_ASSETS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/web/fonts/*")
    if(Python3_Interpreter_FOUND)
        add_custom_command(
            OUTPUT  "${VL_EMBED_FONTS}"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_fonts.py" "${VL_EMBED_FONTS}"
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            DEPENDS tools/embed_fonts.py ${VELLUM_FONT_ASSETS}
        )
        add_library(vellum_fonts STATIC "${VL_EMBED_FONTS}")
        target_include_directories(vellum_fonts PUBLIC include)
        add_library(vellum_gl STATIC backends/vellum_gl.c)
        target_include_directories(vellum_gl PUBLIC include third_party/plutovg/include PRIVATE backends)
        target_link_libraries(vellum_gl PUBLIC vellum_assets vellum_text_shaper vellum_fonts)
    endif()
endif()

# 4. Zero-dependency Native OS Platform library (Win32 / macOS Cocoa / Linux Wayland + X11)
if(VELLUM_BUILD_PLATFORM AND TARGET vellum_gl)
    if(WIN32)
        add_library(vellum_platform STATIC
            backends/vellum_win32.c backends/vellum_plutovg.c backends/vellum_dialogs.c)
        target_link_libraries(vellum_platform PUBLIC
            vellum_gl user32 gdi32 shell32 comdlg32 ole32 oleaut32
            uiautomationcore uuid opengl32 dwmapi)
    elseif(APPLE)
        enable_language(OBJC)
        add_library(vellum_platform STATIC
            backends/vellum_macos.m backends/vellum_plutovg.c)
        target_link_libraries(vellum_platform PUBLIC
            vellum_gl "-framework Cocoa" "-framework QuartzCore" "-framework OpenGL")
    elseif(UNIX)
        add_library(vellum_platform STATIC
            backends/vellum_wayland.c backends/vellum_x11_standalone.c
            backends/vellum_plutovg.c backends/vellum_dialogs.c)
        target_link_libraries(vellum_platform PUBLIC vellum_gl)
    endif()
endif()
if(TARGET vellum_platform)
    target_include_directories(vellum_platform PRIVATE backends)
endif()

# 5. Unit & Integration Test Suite
if(VELLUM_BUILD_TESTS)
    enable_testing()
    add_executable(test_vellum tests/test_vellum.c examples/showcase_app.c)
    target_link_libraries(test_vellum PRIVATE vellum)
    add_test(NAME vellum_core_suite COMMAND test_vellum)
    add_executable(test_grapheme_break tests/test_grapheme_break.c)
    target_link_libraries(test_grapheme_break PRIVATE vellum)
    add_test(NAME vellum_grapheme_break_suite COMMAND test_grapheme_break
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/GraphemeBreakTest-17.0.0.txt")
    if(TARGET vellum_text_shaper AND TARGET vellum_fonts)
        add_executable(test_text_shaper tests/test_text_shaper.c)
        target_include_directories(test_text_shaper PRIVATE backends)
        target_link_libraries(test_text_shaper PRIVATE vellum_text_shaper vellum_fonts vellum)
        set_target_properties(test_text_shaper PROPERTIES LINKER_LANGUAGE C)
        add_test(NAME vellum_text_shaper_suite COMMAND test_text_shaper)
    endif()
endif()

# 6. SDL2 Desktop Applications (OpenGL 3.3 Core + Cairo/Pango)
if(VELLUM_BUILD_SDL2)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(SDL2  QUIET sdl2)
        pkg_check_modules(CAIRO QUIET cairo pangocairo)
    endif()
    if(SDL2_FOUND AND TARGET vellum_gl)
        add_executable(vellum_studio_gl
            examples/main_sdl2_gl.c examples/showcase_app.c backends/vellum_sdl2_gl.c)
        target_include_directories(vellum_studio_gl PRIVATE examples ${SDL2_INCLUDE_DIRS})
        target_link_libraries(vellum_studio_gl PRIVATE vellum_gl ${SDL2_LIBRARIES})
        set_target_properties(vellum_studio_gl PROPERTIES LINKER_LANGUAGE C)
    endif()
    if(SDL2_FOUND AND CAIRO_FOUND)
        add_library(vellum_sdl2_cairo STATIC backends/vellum_cairo.c backends/vellum_sdl2_cairo.c)
        target_include_directories(vellum_sdl2_cairo PUBLIC include ${SDL2_INCLUDE_DIRS} ${CAIRO_INCLUDE_DIRS})
        target_link_libraries(vellum_sdl2_cairo PUBLIC vellum ${SDL2_LIBRARIES} ${CAIRO_LIBRARIES})

        add_executable(vellum_studio examples/main_sdl2.c examples/showcase_app.c)
        target_link_libraries(vellum_studio PRIVATE vellum_sdl2_cairo)

        add_executable(hello_world examples/hello_world.c)
        target_link_libraries(hello_world PRIVATE vellum_sdl2_cairo)
    endif()
endif()

# 7. Installation (headers + static libraries)
#
# `cmake --install build --prefix <dir>` installs every library target that was
# built. Applications and tests are intentionally not installed.
include(GNUInstallDirs)

install(FILES
    include/vellum.h
    include/vellum_assets.h
    include/vellum_backends.h
    include/vellum_gpu.h
    include/vellum_platform.h
    include/vellum_standalone.h
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
)

if(TARGET vellum)
    install(TARGETS vellum ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
endif()

foreach(_vellum_lib
        vellum_assets
        vellum_gl
        vellum_platform
        vellum_text_shaper
        vellum_harfbuzz
        vellum_fribidi
        vellum_fonts
        vellum_sdl2_cairo)
    if(TARGET ${_vellum_lib})
        install(TARGETS ${_vellum_lib} ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
    endif()
endforeach()
