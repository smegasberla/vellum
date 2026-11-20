/*
 * vellum_sdl2_cairo.c — Portable Native Desktop Backend (SDL2 Windowing + Cairo/Pango)
 *
 * Runs cleanly on Linux (X11/Wayland), macOS (Cocoa), and Windows (Win32) with
 * HiDPI scaling, OS system cursors, native clipboard, UTF-8 IME input & VSync.
 */

#include "vellum_backends.h"
#include <SDL.h>
#include <cairo.h>
#include <stdlib.h>
#include <string.h>

typedef struct vl_sdl_clip_buf {
    vl_cairo_renderer *cairo;
    char              *last_clip;
} vl_sdl_clip_buf;

static ui_vec2 sdl_measure_cb(const char *text, size_t len, ui_font_family family,
                              float font_size, ui_font_weight weight, void *ud) {
    vl_sdl_clip_buf *b = (vl_sdl_clip_buf *)ud;
    return vl_cairo_measure_text(text, len, family, font_size, weight, b->cairo);
}

static const char *sdl_clip_get(void *ud) {
    vl_sdl_clip_buf *b = (vl_sdl_clip_buf *)ud;
    if (b->last_clip) { SDL_free(b->last_clip); b->last_clip = NULL; }
    if (SDL_HasClipboardText()) {
        b->last_clip = SDL_GetClipboardText();
        return b->last_clip;
    }
    return "";
}

static void sdl_clip_set(const char *text, void *ud) {
    (void)ud;
    SDL_SetClipboardText(text ? text : "");
}

static ui_key sdl_map_key(SDL_Keycode k) {
    switch (k) {
        case SDLK_TAB:       return UI_KEY_TAB;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:  return UI_KEY_ENTER;
        case SDLK_ESCAPE:    return UI_KEY_ESCAPE;
        case SDLK_SPACE:     return UI_KEY_SPACE;
        case SDLK_BACKSPACE: return UI_KEY_BACKSPACE;
        case SDLK_DELETE:    return UI_KEY_DELETE;
        case SDLK_LEFT:      return UI_KEY_LEFT;
        case SDLK_RIGHT:     return UI_KEY_RIGHT;
        case SDLK_UP:        return UI_KEY_UP;
        case SDLK_DOWN:      return UI_KEY_DOWN;
        case SDLK_HOME:      return UI_KEY_HOME;
        case SDLK_END:       return UI_KEY_END;
        case SDLK_PAGEUP:    return UI_KEY_PAGE_UP;
        case SDLK_PAGEDOWN:  return UI_KEY_PAGE_DOWN;
        case SDLK_a:         return UI_KEY_A;
        case SDLK_c:         return UI_KEY_C;
        case SDLK_k:         return UI_KEY_K;
        case SDLK_v:         return UI_KEY_V;
        case SDLK_x:         return UI_KEY_X;
        case SDLK_y:         return UI_KEY_Y;
        case SDLK_z:         return UI_KEY_Z;
        case SDLK_F12:       return UI_KEY_F12;
        default:             return UI_KEY_NONE;
    }
}

static uint32_t sdl_map_mods(Uint16 m) {
    uint32_t out = UI_MOD_NONE;
    if (m & KMOD_SHIFT) out |= UI_MOD_SHIFT;
    if (m & KMOD_CTRL)  out |= UI_MOD_CTRL;
    if (m & KMOD_ALT)   out |= UI_MOD_ALT;
    if (m & KMOD_GUI)   out |= UI_MOD_SUPER;
    return out;
}

int vl_sdl2_run(const vl_sdl2_app_desc *desc) {
    if (!desc || !desc->on_frame) return -1;

    SDL_SetHint(SDL_HINT_VIDEO_HIGHDPI_DISABLED, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return -1;
    }

    int init_w = desc->width > 0 ? desc->width : 1280;
    int init_h = desc->height > 0 ? desc->height : 820;

    SDL_Window *win = SDL_CreateWindow(
        desc->title ? desc->title : "Vellum App",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        init_w, init_h,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI
    );
    if (!win) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return -1;
    }
    SDL_SetWindowMinimumSize(win,
        desc->min_width > 0 ? desc->min_width : 640,
        desc->min_height > 0 ? desc->min_height : 480);

    SDL_Renderer *sdl_ren = SDL_CreateRenderer(
        win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!sdl_ren) {
        sdl_ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    }

    SDL_Cursor *cursors[8] = { 0 };
    cursors[UI_CURSOR_DEFAULT]     = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW);
    cursors[UI_CURSOR_POINTER]     = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
    cursors[UI_CURSOR_TEXT]        = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_IBEAM);
    cursors[UI_CURSOR_EW_RESIZE]   = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZEWE);
    cursors[UI_CURSOR_NS_RESIZE]   = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SIZENS);
    cursors[UI_CURSOR_GRAB]        = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
    cursors[UI_CURSOR_NOT_ALLOWED] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NO);

    vl_sdl_clip_buf cb;
    cb.cairo = vl_cairo_create(desc->sans_font, desc->mono_font);
    cb.last_clip = NULL;

    ui_ctx *ctx = ui_create(&(ui_config){
        .measure_text  = sdl_measure_cb,
        .clipboard_get = sdl_clip_get,
        .clipboard_set = sdl_clip_set,
        .user_data     = &cb,
        .theme         = desc->theme
    });

    SDL_StartTextInput();

    SDL_Texture *tex = NULL;
    cairo_surface_t *surf = NULL;
    int tex_w = 0, tex_h = 0;
    ui_cursor cur_cursor = UI_CURSOR_DEFAULT;

    Uint64 perf_freq = SDL_GetPerformanceFrequency();
    Uint64 last_tick = SDL_GetPerformanceCounter();
    bool running = true;

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
                case SDL_QUIT:
                    running = false;
                    break;
                case SDL_MOUSEMOTION:
                    ui_input_mouse_move(ctx, (float)ev.motion.x, (float)ev.motion.y);
                    break;
                case SDL_MOUSEBUTTONDOWN:
                case SDL_MOUSEBUTTONUP: {
                    bool down = (ev.type == SDL_MOUSEBUTTONDOWN);
                    if (ev.button.button == SDL_BUTTON_LEFT)
                        ui_input_mouse_button(ctx, UI_MOUSE_LEFT, down);
                    else if (ev.button.button == SDL_BUTTON_RIGHT)
                        ui_input_mouse_button(ctx, UI_MOUSE_RIGHT, down);
                    else if (ev.button.button == SDL_BUTTON_MIDDLE)
                        ui_input_mouse_button(ctx, UI_MOUSE_MIDDLE, down);
                    break;
                }
                case SDL_MOUSEWHEEL: {
                    float mult = (ev.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) ? -1.0f : 1.0f;
                    ui_input_scroll(ctx, ev.wheel.preciseX * 42.0f * mult,
                                    -ev.wheel.preciseY * 48.0f * mult);
                    break;
                }
                case SDL_KEYDOWN:
                case SDL_KEYUP: {
                    ui_key uk = sdl_map_key(ev.key.keysym.sym);
                    uint32_t mods = sdl_map_mods(ev.key.keysym.mod);
                    if (uk != UI_KEY_NONE) {
                        ui_input_key(ctx, uk, ev.type == SDL_KEYDOWN, mods);
                    } else {
                        ui_input_modifiers(ctx, mods);
                    }
                    break;
                }
                case SDL_TEXTINPUT:
                    ui_input_text(ctx, ev.text.text);
                    break;
                case SDL_FINGERDOWN:
                case SDL_FINGERMOTION:
                case SDL_FINGERUP: {
                    int ww = 0, wh = 0; SDL_GetWindowSize(win, &ww, &wh);
                    ui_touch_phase ph = (ev.type == SDL_FINGERDOWN) ? UI_TOUCH_DOWN
                                      : (ev.type == SDL_FINGERUP)   ? UI_TOUCH_UP : UI_TOUCH_MOVE;
                    ui_input_touch(ctx, (int64_t)ev.tfinger.fingerId, ph,
                                   ev.tfinger.x * (float)ww, ev.tfinger.y * (float)wh);
                    break;
                }
                case SDL_MULTIGESTURE: {
                    int ww = 0, wh = 0; SDL_GetWindowSize(win, &ww, &wh);
                    if (ev.mgesture.numFingers >= 2)
                        ui_input_pinch(ctx, ev.mgesture.x * (float)ww, ev.mgesture.y * (float)wh,
                                       1.0f + ev.mgesture.dDist * 2.5f, ev.mgesture.dTheta);
                    break;
                }
                case SDL_DROPFILE: {
                    if (ev.drop.file) {
                        int mx = 0, my = 0; SDL_GetMouseState(&mx, &my);
                        ui_input_drop_file(ctx, ev.drop.file, (float)mx, (float)my);
                        SDL_free(ev.drop.file);
                    }
                    break;
                }
                default:
                    break;
            }
        }

        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)((double)(now - last_tick) / (double)perf_freq);
        last_tick = now;

        int win_w = 0, win_h = 0, draw_w = 0, draw_h = 0;
        SDL_GetWindowSize(win, &win_w, &win_h);
        SDL_GetRendererOutputSize(sdl_ren, &draw_w, &draw_h);
        if (win_w <= 0 || win_h <= 0) { SDL_Delay(16); continue; }
        float scale_x = (float)draw_w / (float)win_w;
        float scale_y = (float)draw_h / (float)win_h;

        if (draw_w != tex_w || draw_h != tex_h) {
            if (tex) SDL_DestroyTexture(tex);
            if (surf) cairo_surface_destroy(surf);
            tex = SDL_CreateTexture(sdl_ren, SDL_PIXELFORMAT_ARGB8888,
                                    SDL_TEXTUREACCESS_STREAMING, draw_w, draw_h);
            surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, draw_w, draw_h);
            tex_w = draw_w;
            tex_h = draw_h;
        }

        ui_begin_frame(ctx, (float)win_w, (float)win_h, dt);
        desc->on_frame(ctx, desc->user_data);
        ui_cmd_list cmds = ui_end_frame(ctx);

        ui_cursor wanted = ui_get_cursor(ctx);
        if (wanted != cur_cursor && wanted < 8 && cursors[wanted]) {
            SDL_SetCursor(cursors[wanted]);
            cur_cursor = wanted;
        }

        cairo_t *cr = cairo_create(surf);
        cairo_scale(cr, scale_x, scale_y);
        vl_cairo_render(cb.cairo, cr, cmds);
        cairo_destroy(cr);
        cairo_surface_flush(surf);

        SDL_UpdateTexture(tex, NULL, cairo_image_surface_get_data(surf),
                          cairo_image_surface_get_stride(surf));
        SDL_RenderClear(sdl_ren);
        SDL_RenderCopy(sdl_ren, tex, NULL, NULL);
        SDL_RenderPresent(sdl_ren);
    }

    SDL_StopTextInput();
    if (cb.last_clip) SDL_free(cb.last_clip);
    if (surf) cairo_surface_destroy(surf);
    if (tex) SDL_DestroyTexture(tex);
    for (int i = 0; i < 8; i++) if (cursors[i]) SDL_FreeCursor(cursors[i]);
    ui_destroy(ctx);
    vl_cairo_destroy(cb.cairo);
    SDL_DestroyRenderer(sdl_ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
