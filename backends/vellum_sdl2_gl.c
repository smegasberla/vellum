/*
 * vellum_sdl2_gl.c — Hardware-Accelerated SDL2 + OpenGL 3.3 Core Window Runner
 *
 * Supports 4K HiDPI / Retina, VSync, multi-touch + pinch-to-zoom gestures,
 * OS file drag-and-drop (SDL_DROPFILE), system cursors, and clipboard.
 */

#include "vellum_gpu.h"
#include <SDL2/SDL.h>
#include <stdlib.h>
#include <string.h>

static char *g_sdl_gl_clip = NULL;

static const char *sdl_gl_clip_get(void *ud) {
    (void)ud;
    if (g_sdl_gl_clip) { SDL_free(g_sdl_gl_clip); g_sdl_gl_clip = NULL; }
    if (SDL_HasClipboardText()) g_sdl_gl_clip = SDL_GetClipboardText();
    return g_sdl_gl_clip ? g_sdl_gl_clip : "";
}

static void sdl_gl_clip_set(const char *text, void *ud) {
    (void)ud;
    SDL_SetClipboardText(text ? text : "");
}

static ui_key sdl_gl_map_key(SDL_Keycode k) {
    switch (k) {
        case SDLK_TAB: return UI_KEY_TAB; case SDLK_RETURN: case SDLK_KP_ENTER: return UI_KEY_ENTER;
        case SDLK_ESCAPE: return UI_KEY_ESCAPE; case SDLK_SPACE: return UI_KEY_SPACE;
        case SDLK_BACKSPACE: return UI_KEY_BACKSPACE; case SDLK_DELETE: return UI_KEY_DELETE;
        case SDLK_LEFT: return UI_KEY_LEFT; case SDLK_RIGHT: return UI_KEY_RIGHT;
        case SDLK_UP: return UI_KEY_UP; case SDLK_DOWN: return UI_KEY_DOWN;
        case SDLK_HOME: return UI_KEY_HOME; case SDLK_END: return UI_KEY_END;
        case SDLK_PAGEUP: return UI_KEY_PAGE_UP; case SDLK_PAGEDOWN: return UI_KEY_PAGE_DOWN;
        case SDLK_a: return UI_KEY_A; case SDLK_c: return UI_KEY_C; case SDLK_v: return UI_KEY_V;
        case SDLK_x: return UI_KEY_X; case SDLK_y: return UI_KEY_Y; case SDLK_z: return UI_KEY_Z;
        case SDLK_k: return UI_KEY_K; case SDLK_F12: return UI_KEY_F12;
        default: return UI_KEY_NONE;
    }
}

static uint32_t sdl_gl_map_mods(Uint16 m) {
    uint32_t o = 0;
    if (m & KMOD_SHIFT) o |= UI_MOD_SHIFT;
    if (m & KMOD_CTRL)  o |= UI_MOD_CTRL;
    if (m & KMOD_ALT)   o |= UI_MOD_ALT;
    if (m & KMOD_GUI)   o |= UI_MOD_SUPER;
    return o;
}

int vl_sdl_gl_run(const vl_sdl_gl_config *cfg) {
    if (!cfg || !cfg->on_frame) return 1;
    SDL_SetHint(SDL_HINT_VIDEO_HIGHDPI_DISABLED, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_EVENTS) != 0) return 1;

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

    int lw = cfg->width > 0 ? cfg->width : 1280;
    int lh = cfg->height > 0 ? cfg->height : 820;
    Uint32 wflags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_SHOWN;
    if (cfg->allow_hidpi) wflags |= SDL_WINDOW_ALLOW_HIGHDPI;

    SDL_Window *win = SDL_CreateWindow(cfg->title ? cfg->title : "Vellum GPU",
                                       SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, lw, lh, wflags);
    if (!win) { SDL_Quit(); return 1; }
    if (cfg->min_width > 0 && cfg->min_height > 0)
        SDL_SetWindowMinimumSize(win, cfg->min_width, cfg->min_height);

    SDL_GLContext glctx = SDL_GL_CreateContext(win);
    if (!glctx) {
        /* Fallback to OpenGL ES 3.0 */
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        glctx = SDL_GL_CreateContext(win);
    }
    if (!glctx) { SDL_DestroyWindow(win); SDL_Quit(); return 1; }
    SDL_GL_SetSwapInterval(cfg->vsync ? 1 : 0);
    SDL_EventState(SDL_DROPFILE, SDL_ENABLE);

    vl_gl_renderer *gl = vl_gl_create((vl_gl_load_fn)SDL_GL_GetProcAddress);
    if (!gl) { SDL_GL_DeleteContext(glctx); SDL_DestroyWindow(win); SDL_Quit(); return 1; }

    ui_config ucfg = {
        .measure_text = vl_gl_measure_text, .user_data = gl,
        .clipboard_get = sdl_gl_clip_get,   .clipboard_set = sdl_gl_clip_set,
        .theme = cfg->theme
    };
    ui_ctx *ctx = ui_create(&ucfg);
    if (cfg->on_init) cfg->on_init(ctx, gl, cfg->user_data);

    SDL_Cursor *cursors[9] = { 0 };
    cursors[UI_CURSOR_DEFAULT]     = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW);
    cursors[UI_CURSOR_POINTER]     = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
    cursors[UI_CURSOR_TEXT]        = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_IBEAM);
    cursors[UI_CURSOR_EW_RESIZE]   = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZEWE);
    cursors[UI_CURSOR_NS_RESIZE]   = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZENS);
    cursors[UI_CURSOR_GRAB]        = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
    cursors[UI_CURSOR_NOT_ALLOWED] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NO);

    SDL_StartTextInput();
    Uint64 prev = SDL_GetPerformanceCounter(), freq = SDL_GetPerformanceFrequency();
    bool running = true;

    while (running) {
        SDL_GetWindowSize(win, &lw, &lh);
        int dw = lw, dh = lh;
        SDL_GL_GetDrawableSize(win, &dw, &dh);
        float dpi = (lw > 0) ? (float)dw / (float)lw : 1.0f;

        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
                case SDL_QUIT: running = false; break;
                case SDL_MOUSEMOTION: ui_input_mouse_move(ctx, (float)e.motion.x, (float)e.motion.y); break;
                case SDL_MOUSEBUTTONDOWN:
                case SDL_MOUSEBUTTONUP: {
                    bool dn = (e.type == SDL_MOUSEBUTTONDOWN);
                    if (e.button.button == SDL_BUTTON_LEFT)   ui_input_mouse_button(ctx, UI_MOUSE_LEFT, dn);
                    if (e.button.button == SDL_BUTTON_RIGHT)  ui_input_mouse_button(ctx, UI_MOUSE_RIGHT, dn);
                    if (e.button.button == SDL_BUTTON_MIDDLE) ui_input_mouse_button(ctx, UI_MOUSE_MIDDLE, dn);
                    break;
                }
                case SDL_MOUSEWHEEL: {
                    float s = (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) ? -1.0f : 1.0f;
                    ui_input_scroll(ctx, e.wheel.preciseX * s, -e.wheel.preciseY * s);
                    break;
                }
                case SDL_FINGERDOWN:
                    ui_input_touch(ctx, (int64_t)e.tfinger.fingerId, UI_TOUCH_DOWN, e.tfinger.x * lw, e.tfinger.y * lh);
                    break;
                case SDL_FINGERMOTION:
                    ui_input_touch(ctx, (int64_t)e.tfinger.fingerId, UI_TOUCH_MOVE, e.tfinger.x * lw, e.tfinger.y * lh);
                    break;
                case SDL_FINGERUP:
                    ui_input_touch(ctx, (int64_t)e.tfinger.fingerId, UI_TOUCH_UP, e.tfinger.x * lw, e.tfinger.y * lh);
                    break;
                case SDL_MULTIGESTURE:
                    if (e.mgesture.numFingers >= 2)
                        ui_input_pinch(ctx, e.mgesture.x * lw, e.mgesture.y * lh, e.mgesture.dDist * 4.0f, e.mgesture.dTheta);
                    break;
                case SDL_DROPFILE:
                    if (e.drop.file) {
                        int mx = 0, my = 0; SDL_GetMouseState(&mx, &my);
                        ui_input_drop_file(ctx, e.drop.file, (float)mx, (float)my);
                        SDL_free(e.drop.file);
                    }
                    break;
                case SDL_KEYDOWN:
                case SDL_KEYUP: {
                    ui_key k = sdl_gl_map_key(e.key.keysym.sym);
                    if (k) ui_input_key(ctx, k, e.type == SDL_KEYDOWN, sdl_gl_map_mods(e.key.keysym.mod));
                    break;
                }
                case SDL_TEXTINPUT: ui_input_text(ctx, e.text.text); break;
                default: break;
            }
        }

        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)((double)(now - prev) / (double)freq);
        prev = now;
        if (dt > 0.05f) dt = 0.05f;

        ui_begin_frame(ctx, (float)lw, (float)lh, dt);
        cfg->on_frame(ctx, dt, cfg->user_data);
        ui_cmd_list cmds = ui_end_frame(ctx);

        vl_gl_render(gl, cmds, dw, dh, dpi, 0);
        SDL_GL_SwapWindow(win);

        ui_cursor cur = ui_get_cursor(ctx);
        if ((int)cur >= 0 && (int)cur < 9 && cursors[cur]) SDL_SetCursor(cursors[cur]);
    }

    if (cfg->on_shutdown) cfg->on_shutdown(ctx, cfg->user_data);
    if (g_sdl_gl_clip) { SDL_free(g_sdl_gl_clip); g_sdl_gl_clip = NULL; }
    for (int i = 0; i < 9; i++) if (cursors[i]) SDL_FreeCursor(cursors[i]);
    ui_destroy(ctx);
    vl_gl_destroy(gl);
    SDL_GL_DeleteContext(glctx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
