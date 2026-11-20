/*
 * vellum_win32.c — Zero-Dependency Native Windows 10/11 Backend
 *
 * Links ONLY standard OS system DLLs shipped on every Windows install:
 *   -luser32 -lgdi32 -lshell32 -lcomdlg32 -lopengl32 -ldwmapi
 * ZERO third-party DLLs, ZERO SDL/GLFW, ZERO system font requirements!
 *
 * Features:
 *   - Hardware WGL OpenGL 3.3 Core Profile (wglCreateContextAttribsARB) with
 *     seamless fallback to 32-bit top-down GDI CreateDIBSection (PlutoVG)
 *   - Per-Monitor V2 HiDPI awareness (DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)
 *     + live WM_DPICHANGED window/font rescaling
 *   - Windows 10/11 DWM Immersive Dark Mode titlebar (DWMWA_USE_IMMERSIVE_DARK_MODE)
 *     + Windows 11 native rounded corners (DWMWA_WINDOW_CORNER_PREFERENCE)
 *   - True Multi-Window (up to VL_MAX_WINDOWS independent HWND windows)
 *   - Full keyboard (WM_KEYDOWN + WM_CHAR UTF-16 -> UTF-8 surrogate pair decode),
 *     mouse + smooth wheel + WM_MOUSEHWHEEL, WM_TOUCH multi-touch, WM_GESTURE pinch
 *   - Explorer OS File Drag-and-Drop (DragAcceptFiles + WM_DROPFILES + DragQueryFileW)
 *   - Native Windows System Tray icon (Shell_NotifyIconW + balloon/tooltip + click callback)
 *   - Full UTF-16 <-> UTF-8 Win32 Clipboard (CF_UNICODETEXT) & OS Cursors
 */

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <uiautomation.h>
#include <GL/gl.h>

#include "vellum_platform.h"
#include "vellum_standalone.h"
#include "vellum_gpu.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* WGL ARB extension constants (zero external wglext.h needed) */
#define WGL_DRAW_TO_WINDOW_ARB           0x2001
#define WGL_SUPPORT_OPENGL_ARB           0x2010
#define WGL_DOUBLE_BUFFER_ARB            0x2011
#define WGL_PIXEL_TYPE_ARB               0x2013
#define WGL_TYPE_RGBA_ARB                0x202B
#define WGL_COLOR_BITS_ARB               0x2014
#define WGL_ALPHA_BITS_ARB               0x201B
#define WGL_STENCIL_BITS_ARB             0x2023
#define WGL_CONTEXT_MAJOR_VERSION_ARB    0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB    0x2092
#define WGL_CONTEXT_PROFILE_MASK_ARB     0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x00000001

typedef BOOL  (WINAPI *PFNWGLCHOOSEPIXELFORMATARBPROC)(HDC, const int*, const FLOAT*, UINT, int*, UINT*);
typedef HGLRC (WINAPI *PFNWGLCREATECONTEXTATTRIBSARBPROC)(HDC, HGLRC, const int*);
typedef BOOL  (WINAPI *PFNWGLSWAPINTERVALEXTPROC)(int);

#define VL_WM_TRAYICON (WM_APP + 0x56)
#define VL_WCLASS_NAME L"VellumNativeWindowClass"

/* UTF-8 <-> UTF-16 helpers */
static int w32_u8_to_w(const char *s, wchar_t *out, int cap) {
    if (!s || cap <= 0) { if (out && cap > 0) out[0] = 0; return 0; }
    return MultiByteToWideChar(CP_UTF8, 0, s, -1, out, cap);
}
static int w32_w_to_u8(const wchar_t *w, char *out, int cap) {
    if (!w || cap <= 0) { if (out && cap > 0) out[0] = 0; return 0; }
    return WideCharToMultiByte(CP_UTF8, 0, w, -1, out, cap, NULL, NULL);
}

typedef struct w32_window {
    bool            used, closed, use_gl;
    vl_window_id    id;
    HWND            hwnd;
    HDC             hdc;
    HGLRC           hglrc;
    vl_gl_renderer *gl_ren;
    /* GDI DIBSection fallback */
    HBITMAP         dib;
    HDC             mem_dc;
    uint8_t        *dib_bits;
    int             dib_w, dib_h;
    int             phys_w, phys_h;
    float           dpi_scale;
    wchar_t         hi_surrogate;
    float           last_pinch_dist;
    ui_ctx         *ctx;
    void           *a11y_root; /* IRawElementProviderFragmentRoot owned per HWND */
    uint64_t        a11y_generation;
    uint64_t        a11y_tree_hash;
    void           *a11y_snapshot;
    uint32_t        a11y_snapshot_count;
    uint32_t        a11y_snapshot_capacity;
    ui_id           a11y_focus_id;
    uint32_t        a11y_focus_node;
    bool            a11y_snapshot_valid;
    vl_window_desc  desc;
} w32_window;

typedef struct w32_state {
    HINSTANCE        hinst;
    HMODULE          gl_dll;
    vl_pvg_renderer *pvg;
    w32_window       wins[VL_MAX_WINDOWS];
    uint64_t         a11y_generation;
    vl_render_backend render_pref;
    float             dpi_override;
    bool             quit;
    bool             tray_active;
    NOTIFYICONDATAW  nid;
    vl_tray_desc     tray_desc;
    char            *clip_utf8;
    PFNWGLCHOOSEPIXELFORMATARBPROC    wglChoosePixelFormatARB;
    PFNWGLCREATECONTEXTATTRIBSARBPROC wglCreateContextAttribsARB;
    PFNWGLSWAPINTERVALEXTPROC         wglSwapIntervalEXT;
    bool             wgl_inited, wgl_ok;
} w32_state;

static w32_state g_w32;

#include "vellum_win32_a11y.inc"

/* GL proc loader bridging wglGetProcAddress + opengl32.dll GetProcAddress */
static void *w32_gl_get_proc(const char *name) {
    PROC p = wglGetProcAddress(name);
    if (p && p != (PROC)1 && p != (PROC)2 && p != (PROC)3 && p != (PROC)(intptr_t)-1)
        return (void *)(uintptr_t)p;
    if (!g_w32.gl_dll) g_w32.gl_dll = GetModuleHandleW(L"opengl32.dll");
    return g_w32.gl_dll ? (void *)(uintptr_t)GetProcAddress(g_w32.gl_dll, name) : NULL;
}

static void w32_enable_hidpi(void) {
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32) {
        typedef BOOL (WINAPI *SetCtxFn)(HANDLE);
        SetCtxFn fn = (SetCtxFn)(uintptr_t)GetProcAddress(u32, "SetProcessDpiAwarenessContext");
        if (fn && fn((HANDLE)(intptr_t)-4 /* PER_MONITOR_AWARE_V2 */)) return;
        typedef BOOL (WINAPI *SetAwareFn)(void);
        SetAwareFn fa = (SetAwareFn)(uintptr_t)GetProcAddress(u32, "SetProcessDPIAware");
        if (fa) fa();
    }
}

static float w32_query_dpi(HWND hwnd) {
    if (g_w32.dpi_override > 0.25f) return g_w32.dpi_override;
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32 && hwnd) {
        typedef UINT (WINAPI *GetDpiFn)(HWND);
        GetDpiFn fn = (GetDpiFn)(uintptr_t)GetProcAddress(u32, "GetDpiForWindow");
        if (fn) { UINT d = fn(hwnd); if (d >= 72) return (float)d / 96.0f; }
    }
    HDC sdc = GetDC(NULL);
    int dpi = sdc ? GetDeviceCaps(sdc, LOGPIXELSX) : 96;
    if (sdc) ReleaseDC(NULL, sdc);
    return dpi >= 72 ? (float)dpi / 96.0f : 1.0f;
}

static void w32_apply_dwm_style(HWND hwnd, bool dark) {
    BOOL use_dark = dark ? TRUE : FALSE;
    /* DWMWA_USE_IMMERSIVE_DARK_MODE = 20 (Win10 2004+ / Win11), 19 (older Win10) */
    if (FAILED(DwmSetWindowAttribute(hwnd, 20, &use_dark, sizeof(use_dark))))
        DwmSetWindowAttribute(hwnd, 19, &use_dark, sizeof(use_dark));
    /* DWMWA_WINDOW_CORNER_PREFERENCE = 33, DWMWCP_ROUND = 2 (Windows 11) */
    DWORD corner = 2;
    DwmSetWindowAttribute(hwnd, 33, &corner, sizeof(corner));
}

static void w32_apply_accessibility_preferences(ui_ctx *ctx) {
    if (!ctx) return;
    ui_accessibility_options options = ui_get_accessibility_options(ctx);
    HIGHCONTRASTW contrast;
    memset(&contrast, 0, sizeof(contrast));
    contrast.cbSize = sizeof(contrast);
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0))
        options.high_contrast = (contrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
    BOOL animations = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0))
        options.reduced_motion = animations == FALSE;
    ui_set_accessibility_options(ctx, options);
}

/* Bootstrap WGL ARB extensions via a hidden dummy window */
static bool w32_init_wgl(void) {
    if (g_w32.wgl_inited) return g_w32.wgl_ok;
    g_w32.wgl_inited = true;
    HWND dummy = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 1, 1,
                                 NULL, NULL, g_w32.hinst, NULL);
    if (!dummy) return false;
    HDC dc = GetDC(dummy);
    PIXELFORMATDESCRIPTOR pfd;
    memset(&pfd, 0, sizeof(pfd));
    pfd.nSize = sizeof(pfd); pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA; pfd.cColorBits = 32; pfd.cAlphaBits = 8; pfd.cStencilBits = 8;
    int pf = ChoosePixelFormat(dc, &pfd);
    if (pf && SetPixelFormat(dc, pf, &pfd)) {
        HGLRC rc = wglCreateContext(dc);
        if (rc && wglMakeCurrent(dc, rc)) {
            g_w32.wglChoosePixelFormatARB    = (PFNWGLCHOOSEPIXELFORMATARBPROC)(uintptr_t)wglGetProcAddress("wglChoosePixelFormatARB");
            g_w32.wglCreateContextAttribsARB = (PFNWGLCREATECONTEXTATTRIBSARBPROC)(uintptr_t)wglGetProcAddress("wglCreateContextAttribsARB");
            g_w32.wglSwapIntervalEXT         = (PFNWGLSWAPINTERVALEXTPROC)(uintptr_t)wglGetProcAddress("wglSwapIntervalEXT");
            g_w32.wgl_ok = (g_w32.wglChoosePixelFormatARB && g_w32.wglCreateContextAttribsARB);
            wglMakeCurrent(NULL, NULL);
            wglDeleteContext(rc);
        }
    }
    ReleaseDC(dummy, dc);
    DestroyWindow(dummy);
    return g_w32.wgl_ok;
}

static bool w32_attach_gl(w32_window *wn) {
    if (!w32_init_wgl()) return false;
    const int pf_att[] = {
        WGL_DRAW_TO_WINDOW_ARB, 1, WGL_SUPPORT_OPENGL_ARB, 1,
        WGL_DOUBLE_BUFFER_ARB,  1, WGL_PIXEL_TYPE_ARB, WGL_TYPE_RGBA_ARB,
        WGL_COLOR_BITS_ARB, 32, WGL_ALPHA_BITS_ARB, 8, WGL_STENCIL_BITS_ARB, 8, 0
    };
    int pf = 0; UINT num = 0;
    if (!g_w32.wglChoosePixelFormatARB(wn->hdc, pf_att, NULL, 1, &pf, &num) || num == 0)
        return false;
    PIXELFORMATDESCRIPTOR pfd;
    DescribePixelFormat(wn->hdc, pf, sizeof(pfd), &pfd);
    if (!SetPixelFormat(wn->hdc, pf, &pfd)) return false;
    const int ctx_att[] = {
        WGL_CONTEXT_MAJOR_VERSION_ARB, 3, WGL_CONTEXT_MINOR_VERSION_ARB, 3,
        WGL_CONTEXT_PROFILE_MASK_ARB,  WGL_CONTEXT_CORE_PROFILE_BIT_ARB, 0
    };
    wn->hglrc = g_w32.wglCreateContextAttribsARB(wn->hdc, NULL, ctx_att);
    if (!wn->hglrc || !wglMakeCurrent(wn->hdc, wn->hglrc)) {
        if (wn->hglrc) { wglDeleteContext(wn->hglrc); wn->hglrc = NULL; }
        return false;
    }
    if (g_w32.wglSwapIntervalEXT) g_w32.wglSwapIntervalEXT(1);
    wn->gl_ren = vl_gl_create(w32_gl_get_proc);
    if (!wn->gl_ren) {
        wglMakeCurrent(NULL, NULL);
        wglDeleteContext(wn->hglrc);
        wn->hglrc = NULL;
        return false;
    }
    wn->use_gl = true;
    return true;
}

static void w32_ensure_dib(w32_window *wn, int pw, int ph) {
    if (wn->dib && wn->dib_w == pw && wn->dib_h == ph) return;
    if (wn->dib) { DeleteObject(wn->dib); wn->dib = NULL; wn->dib_bits = NULL; }
    if (!wn->mem_dc) wn->mem_dc = CreateCompatibleDC(wn->hdc);
    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = pw;
    bmi.bmiHeader.biHeight      = -ph; /* top-down ARGB32 */
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void *bits = NULL;
    wn->dib = CreateDIBSection(wn->hdc, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (wn->dib) {
        SelectObject(wn->mem_dc, wn->dib);
        wn->dib_bits = (uint8_t *)bits;
        wn->dib_w = pw; wn->dib_h = ph;
    }
}

/* Win32 UTF-16 <-> UTF-8 Clipboard */
static void w32_clip_set(const char *utf8, void *ud) {
    (void)ud;
    HWND hwnd = g_w32.wins[0].hwnd;
    if (!utf8 || !OpenClipboard(hwnd)) return;
    EmptyClipboard();
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
    if (wlen > 0) {
        HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, (size_t)wlen * sizeof(wchar_t));
        if (hg) {
            wchar_t *dst = (wchar_t *)GlobalLock(hg);
            if (dst) {
                MultiByteToWideChar(CP_UTF8, 0, utf8, -1, dst, wlen);
                GlobalUnlock(hg);
                SetClipboardData(CF_UNICODETEXT, hg);
            } else GlobalFree(hg);
        }
    }
    CloseClipboard();
}

static const char *w32_clip_get(void *ud) {
    (void)ud;
    HWND hwnd = g_w32.wins[0].hwnd;
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT) || !OpenClipboard(hwnd)) return "";
    HANDLE hg = GetClipboardData(CF_UNICODETEXT);
    if (hg) {
        const wchar_t *ws = (const wchar_t *)GlobalLock(hg);
        if (ws) {
            int n = WideCharToMultiByte(CP_UTF8, 0, ws, -1, NULL, 0, NULL, NULL);
            if (n > 0) {
                free(g_w32.clip_utf8);
                g_w32.clip_utf8 = (char *)malloc((size_t)n);
                if (g_w32.clip_utf8) WideCharToMultiByte(CP_UTF8, 0, ws, -1, g_w32.clip_utf8, n, NULL, NULL);
            }
            GlobalUnlock(hg);
        }
    }
    CloseClipboard();
    return g_w32.clip_utf8 ? g_w32.clip_utf8 : "";
}

static uint32_t w32_mods(void) {
    uint32_t m = 0;
    if (GetKeyState(VK_SHIFT)   & 0x8000) m |= UI_MOD_SHIFT;
    if (GetKeyState(VK_CONTROL) & 0x8000) m |= UI_MOD_CTRL;
    if (GetKeyState(VK_MENU)    & 0x8000) m |= UI_MOD_ALT;
    if ((GetKeyState(VK_LWIN) | GetKeyState(VK_RWIN)) & 0x8000) m |= UI_MOD_SUPER;
    return m;
}

static ui_key w32_vk_to_key(WPARAM vk) {
    switch (vk) {
        case VK_TAB: return UI_KEY_TAB; case VK_RETURN: return UI_KEY_ENTER;
        case VK_ESCAPE: return UI_KEY_ESCAPE; case VK_SPACE: return UI_KEY_SPACE;
        case VK_BACK: return UI_KEY_BACKSPACE; case VK_DELETE: return UI_KEY_DELETE;
        case VK_LEFT: return UI_KEY_LEFT; case VK_RIGHT: return UI_KEY_RIGHT;
        case VK_UP: return UI_KEY_UP; case VK_DOWN: return UI_KEY_DOWN;
        case VK_HOME: return UI_KEY_HOME; case VK_END: return UI_KEY_END;
        case VK_PRIOR: return UI_KEY_PAGE_UP; case VK_NEXT: return UI_KEY_PAGE_DOWN;
        case VK_F12: return UI_KEY_F12;
        case 'A': return UI_KEY_A; case 'C': return UI_KEY_C; case 'K': return UI_KEY_K;
        case 'V': return UI_KEY_V; case 'X': return UI_KEY_X; case 'Y': return UI_KEY_Y;
        case 'Z': return UI_KEY_Z;
        default: return UI_KEY_NONE;
    }
}

static void w32_emit_cp(ui_ctx *ctx, uint32_t cp) {
    if (cp < 0x20u || cp == 0x7Fu) return;
    char u[5] = { 0 };
    if (cp < 0x80u) { u[0] = (char)cp; }
    else if (cp < 0x800u) { u[0] = (char)(0xC0u|(cp>>6)); u[1] = (char)(0x80u|(cp&0x3Fu)); }
    else if (cp < 0x10000u) { u[0] = (char)(0xE0u|(cp>>12)); u[1] = (char)(0x80u|((cp>>6)&0x3Fu)); u[2] = (char)(0x80u|(cp&0x3Fu)); }
    else { u[0] = (char)(0xF0u|(cp>>18)); u[1] = (char)(0x80u|((cp>>12)&0x3Fu)); u[2] = (char)(0x80u|((cp>>6)&0x3Fu)); u[3] = (char)(0x80u|(cp&0x3Fu)); }
    ui_input_text(ctx, u);
}

static void w32_apply_cursor(ui_cursor c) {
    LPCWSTR id = IDC_ARROW;
    switch (c) {
        case UI_CURSOR_POINTER:     id = IDC_HAND;     break;
        case UI_CURSOR_GRAB:        id = IDC_HAND;     break;
        case UI_CURSOR_TEXT:        id = IDC_IBEAM;    break;
        case UI_CURSOR_EW_RESIZE:   id = IDC_SIZEWE;   break;
        case UI_CURSOR_NS_RESIZE:   id = IDC_SIZENS;   break;
        case UI_CURSOR_NOT_ALLOWED: id = IDC_NO;       break;
        default:                    id = IDC_ARROW;    break;
    }
    SetCursor(LoadCursorW(NULL, id));
}

static w32_window *w32_find(HWND hwnd) {
    for (int i = 0; i < VL_MAX_WINDOWS; i++)
        if (g_w32.wins[i].used && g_w32.wins[i].hwnd == hwnd) return &g_w32.wins[i];
    return NULL;
}

static LRESULT CALLBACK w32_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == VL_WM_TRAYICON) {
        if (g_w32.tray_desc.on_click) {
            if (lp == WM_LBUTTONUP)      g_w32.tray_desc.on_click(0, g_w32.tray_desc.user_data);
            else if (lp == WM_RBUTTONUP) g_w32.tray_desc.on_click(1, g_w32.tray_desc.user_data);
        }
        return 0;
    }
    w32_window *wn = w32_find(hwnd);
    if (msg == WM_GETOBJECT && lp == UiaRootObjectId && wn && wn->ctx) {
        w32_a11y_node *root = w32_a11y_get_root(wn);
        if (root) return UiaReturnRawElementProvider(hwnd, wp, lp, &root->simple);
    }
    if (!wn || !wn->ctx) return DefWindowProcW(hwnd, msg, wp, lp);
    float s = wn->dpi_scale > 0.25f ? wn->dpi_scale : 1.0f;

    switch (msg) {
        case WM_CLOSE:
            wn->closed = true;
            if (wn->id == 1) g_w32.quit = true;
            return 0;
        case WM_SIZE:
            wn->phys_w = (int)LOWORD(lp);
            wn->phys_h = (int)HIWORD(lp);
            return 0;
        case WM_SETTINGCHANGE:
            w32_apply_accessibility_preferences(wn->ctx);
            return DefWindowProcW(hwnd, msg, wp, lp);
        case WM_GETMINMAXINFO: {
            MINMAXINFO *mmi = (MINMAXINFO *)lp;
            int mw = wn->desc.min_width  > 0 ? wn->desc.min_width  : 360;
            int mh = wn->desc.min_height > 0 ? wn->desc.min_height : 240;
            mmi->ptMinTrackSize.x = (LONG)((float)mw * s);
            mmi->ptMinTrackSize.y = (LONG)((float)mh * s);
            return 0;
        }
        case WM_DPICHANGED: {
            wn->dpi_scale = (float)HIWORD(wp) / 96.0f;
            const RECT *rc = (const RECT *)lp;
            if (rc) SetWindowPos(hwnd, NULL, rc->left, rc->top,
                                 rc->right - rc->left, rc->bottom - rc->top,
                                 SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT) { w32_apply_cursor(ui_get_cursor(wn->ctx)); return TRUE; }
            break;
        case WM_MOUSEMOVE:
            ui_input_mouse_move(wn->ctx, (float)GET_X_LPARAM(lp) / s, (float)GET_Y_LPARAM(lp) / s);
            return 0;
        case WM_LBUTTONDOWN: SetCapture(hwnd); ui_input_mouse_button(wn->ctx, UI_MOUSE_LEFT,   true);  return 0;
        case WM_LBUTTONUP:   ReleaseCapture(); ui_input_mouse_button(wn->ctx, UI_MOUSE_LEFT,   false); return 0;
        case WM_RBUTTONDOWN: SetCapture(hwnd); ui_input_mouse_button(wn->ctx, UI_MOUSE_RIGHT,  true);  return 0;
        case WM_RBUTTONUP:   ReleaseCapture(); ui_input_mouse_button(wn->ctx, UI_MOUSE_RIGHT,  false); return 0;
        case WM_MBUTTONDOWN: SetCapture(hwnd); ui_input_mouse_button(wn->ctx, UI_MOUSE_MIDDLE, true);  return 0;
        case WM_MBUTTONUP:   ReleaseCapture(); ui_input_mouse_button(wn->ctx, UI_MOUSE_MIDDLE, false); return 0;
        case WM_MOUSEWHEEL: {
            float dy = -(float)GET_WHEEL_DELTA_WPARAM(wp) / (float)WHEEL_DELTA * 48.0f;
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
                ScreenToClient(hwnd, &pt);
                ui_input_pinch(wn->ctx, (float)pt.x / s, (float)pt.y / s, dy < 0.0f ? 1.08f : 0.925f, 0.0f);
            } else
                ui_input_scroll(wn->ctx, 0.0f, dy);
            return 0;
        }
        case WM_MOUSEHWHEEL:
            ui_input_scroll(wn->ctx, (float)GET_WHEEL_DELTA_WPARAM(wp) / (float)WHEEL_DELTA * 48.0f, 0.0f);
            return 0;
        case WM_KEYDOWN: case WM_SYSKEYDOWN: {
            ui_key k = w32_vk_to_key(wp);
            if (k != UI_KEY_NONE) ui_input_key(wn->ctx, k, true, w32_mods());
            return 0;
        }
        case WM_KEYUP: case WM_SYSKEYUP: {
            ui_key k = w32_vk_to_key(wp);
            if (k != UI_KEY_NONE) ui_input_key(wn->ctx, k, false, w32_mods());
            return 0;
        }
        case WM_CHAR: {
            wchar_t wc = (wchar_t)wp;
            if (wc >= 0xD800 && wc <= 0xDBFF) { wn->hi_surrogate = wc; return 0; }
            uint32_t cp = wc;
            if (wc >= 0xDC00 && wc <= 0xDFFF && wn->hi_surrogate) {
                cp = 0x10000u + (((uint32_t)(wn->hi_surrogate - 0xD800) << 10) | (uint32_t)(wc - 0xDC00));
                wn->hi_surrogate = 0;
            } else wn->hi_surrogate = 0;
            w32_emit_cp(wn->ctx, cp);
            return 0;
        }
        case WM_TOUCH: {
            UINT cnt = LOWORD(wp);
            if (cnt > 0 && cnt <= 16) {
                TOUCHINPUT ti[16];
                if (GetTouchInputInfo((HTOUCHINPUT)lp, cnt, ti, sizeof(TOUCHINPUT))) {
                    for (UINT i = 0; i < cnt; i++) {
                        POINT pt = { ti[i].x / 100, ti[i].y / 100 };
                        ScreenToClient(hwnd, &pt);
                        ui_touch_phase ph = (ti[i].dwFlags & TOUCHEVENTF_DOWN) ? UI_TOUCH_DOWN
                                          : (ti[i].dwFlags & TOUCHEVENTF_UP)   ? UI_TOUCH_UP : UI_TOUCH_MOVE;
                        ui_input_touch(wn->ctx, (int64_t)ti[i].dwID, ph, (float)pt.x / s, (float)pt.y / s);
                    }
                    CloseTouchInputHandle((HTOUCHINPUT)lp);
                    return 0;
                }
            }
            break;
        }
        case WM_DROPFILES: {
            HDROP hd = (HDROP)wp;
            POINT pt = { 0, 0 };
            DragQueryPoint(hd, &pt);
            UINT n = DragQueryFileW(hd, 0xFFFFFFFFu, NULL, 0);
            for (UINT i = 0; i < n; i++) {
                wchar_t wpath[MAX_PATH * 2];
                if (DragQueryFileW(hd, i, wpath, MAX_PATH * 2) > 0) {
                    char u8[2048];
                    w32_w_to_u8(wpath, u8, (int)sizeof(u8));
                    ui_input_drop_file(wn->ctx, u8, (float)pt.x / s, (float)pt.y / s);
                }
            }
            DragFinish(hd);
            return 0;
        }
        default: break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static vl_window_id w32_create_window(const vl_window_desc *d) {
    if (!d || !d->on_frame) return 0;
    int slot = -1;
    for (int i = 0; i < VL_MAX_WINDOWS; i++) if (!g_w32.wins[i].used) { slot = i; break; }
    if (slot < 0) return 0;

    w32_window *wn = &g_w32.wins[slot];
    memset(wn, 0, sizeof(*wn));
    wn->used = true; wn->id = slot + 1; wn->desc = *d;
    wn->a11y_generation = ++g_w32.a11y_generation;
    if (wn->a11y_generation == 0) wn->a11y_generation = ++g_w32.a11y_generation;
    wn->dpi_scale = w32_query_dpi(NULL);

    int lw = d->width  > 0 ? d->width  : 1280;
    int lh = d->height > 0 ? d->height : 820;
    DWORD style = (d->resizable || d->min_width == 0)
                ? WS_OVERLAPPEDWINDOW
                : (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX);
    DWORD ex_style = 0;

    RECT rc = { 0, 0, (LONG)((float)lw * wn->dpi_scale), (LONG)((float)lh * wn->dpi_scale) };
    AdjustWindowRectEx(&rc, style, FALSE, ex_style);
    wchar_t wtitle[256];
    w32_u8_to_w(d->title ? d->title : "Vellum", wtitle, 256);

    wn->hwnd = CreateWindowExW(ex_style, VL_WCLASS_NAME, wtitle, style,
                               CW_USEDEFAULT, CW_USEDEFAULT,
                               rc.right - rc.left, rc.bottom - rc.top,
                               NULL, NULL, g_w32.hinst, NULL);
    if (!wn->hwnd) { memset(wn, 0, sizeof(*wn)); return 0; }
    wn->hdc = GetDC(wn->hwnd);
    wn->dpi_scale = w32_query_dpi(wn->hwnd);
    w32_apply_dwm_style(wn->hwnd, d->theme != UI_THEME_LIGHT);
    DragAcceptFiles(wn->hwnd, TRUE);
    RegisterTouchWindow(wn->hwnd, 0);

    if (g_w32.render_pref != VL_RENDER_CPU_PVG) w32_attach_gl(wn);
    if (!wn->use_gl && g_w32.render_pref == VL_RENDER_GPU_GL) {
        ReleaseDC(wn->hwnd, wn->hdc); DestroyWindow(wn->hwnd);
        memset(wn, 0, sizeof(*wn)); return 0;
    }

    wn->ctx = ui_create(&(ui_config){
        .measure_text   = wn->use_gl ? vl_gl_measure_text : vl_pvg_measure_text,
        .user_data      = wn->use_gl ? (void *)wn->gl_ren : (void *)g_w32.pvg,
        .clipboard_set  = w32_clip_set,
        .clipboard_get  = w32_clip_get,
        .theme          = d->theme
    });
    w32_apply_accessibility_preferences(wn->ctx);
    RECT cr; GetClientRect(wn->hwnd, &cr);
    wn->phys_w = cr.right - cr.left; wn->phys_h = cr.bottom - cr.top;
    ShowWindow(wn->hwnd, SW_SHOW);
    UpdateWindow(wn->hwnd);
    if (d->on_init && wn->ctx) d->on_init(wn->ctx, wn->id, d->user_data);
    return wn->id;
}

static void w32_destroy_window(w32_window *wn) {
    if (!wn->used) return;
    w32_a11y_destroy_root(wn);
    w32_a11y_snapshot_clear(wn);
    if (wn->desc.on_close && wn->ctx) wn->desc.on_close(wn->ctx, wn->id, wn->desc.user_data);
    if (wn->ctx) ui_destroy(wn->ctx);
    if (wn->gl_ren) {
        if (wn->hglrc) wglMakeCurrent(wn->hdc, wn->hglrc);
        vl_gl_destroy(wn->gl_ren);
    }
    if (wn->hglrc) { wglMakeCurrent(NULL, NULL); wglDeleteContext(wn->hglrc); }
    if (wn->dib) DeleteObject(wn->dib);
    if (wn->mem_dc) DeleteDC(wn->mem_dc);
    if (wn->hdc && wn->hwnd) ReleaseDC(wn->hwnd, wn->hdc);
    if (wn->hwnd) DestroyWindow(wn->hwnd);
    memset(wn, 0, sizeof(*wn));
}

static void w32_init_tray(HWND owner, const vl_tray_desc *td) {
    if (!td || !td->enable || !owner) return;
    g_w32.tray_desc = *td;
    memset(&g_w32.nid, 0, sizeof(g_w32.nid));
    g_w32.nid.cbSize = sizeof(NOTIFYICONDATAW);
    g_w32.nid.hWnd   = owner;
    g_w32.nid.uID    = 1;
    g_w32.nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g_w32.nid.uCallbackMessage = VL_WM_TRAYICON;
    g_w32.nid.hIcon  = LoadIconW(NULL, IDI_APPLICATION);
    if (td->tooltip) w32_u8_to_w(td->tooltip, g_w32.nid.szTip, 128);
    if (Shell_NotifyIconW(NIM_ADD, &g_w32.nid)) g_w32.tray_active = true;
}

int vl_platform_run(const vl_app_desc *desc) {
    if (!desc || !desc->main_window.on_frame) return 1;
    HRESULT com_result = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    bool com_initialized = SUCCEEDED(com_result);
    memset(&g_w32, 0, sizeof(g_w32));
    g_w32.hinst        = GetModuleHandleW(NULL);
    g_w32.render_pref  = desc->renderer;
    g_w32.dpi_override = desc->dpi_override;
    w32_enable_hidpi();

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    wc.lpfnWndProc   = w32_wndproc;
    wc.hInstance     = g_w32.hinst;
    wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
    wc.hIcon         = LoadIconW(NULL, IDI_APPLICATION);
    wc.lpszClassName = VL_WCLASS_NAME;
    RegisterClassExW(&wc);

    g_w32.pvg = vl_pvg_create();
    vl_window_desc md = desc->main_window;
    if (!md.resizable && md.min_width == 0) md.resizable = true;
    if (w32_create_window(&md) == 0) {
        vl_pvg_destroy(g_w32.pvg);
        if (com_initialized) CoUninitialize();
        return 1;
    }
    w32_init_tray(g_w32.wins[0].hwnd, &desc->tray);

    LARGE_INTEGER freq, t_prev, t_now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t_prev);

    while (!g_w32.quit) {
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { g_w32.quit = true; break; }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (g_w32.quit) break;

        QueryPerformanceCounter(&t_now);
        float dt = (float)(t_now.QuadPart - t_prev.QuadPart) / (float)freq.QuadPart;
        t_prev = t_now;
        if (dt < 0.0005f) dt = 0.0005f;
        if (dt > 0.1f)    dt = 0.1f;

        int alive = 0;
        for (int i = 0; i < VL_MAX_WINDOWS; i++) {
            w32_window *wn = &g_w32.wins[i];
            if (!wn->used) continue;
            if (wn->closed) { w32_destroy_window(wn); continue; }
            alive++;
            if (wn->phys_w < 4 || wn->phys_h < 4 || IsIconic(wn->hwnd)) continue;
            float s = wn->dpi_scale > 0.25f ? wn->dpi_scale : 1.0f;
            ui_begin_frame(wn->ctx, (float)wn->phys_w / s, (float)wn->phys_h / s, dt);
            wn->desc.on_frame(wn->ctx, wn->id, wn->desc.user_data);
            ui_cmd_list cmds = ui_end_frame(wn->ctx);
            w32_a11y_after_frame(wn);
            if (wn->use_gl) {
                wglMakeCurrent(wn->hdc, wn->hglrc);
                vl_gl_render(wn->gl_ren, cmds, wn->phys_w, wn->phys_h, s, 0u);
                SwapBuffers(wn->hdc);
            } else if (g_w32.pvg) {
                w32_ensure_dib(wn, wn->phys_w, wn->phys_h);
                if (wn->dib_bits) {
                    vl_pvg_render_buffer(g_w32.pvg, cmds, wn->dib_bits,
                                         wn->phys_w, wn->phys_h, wn->phys_w * 4, s);
                    BitBlt(wn->hdc, 0, 0, wn->phys_w, wn->phys_h, wn->mem_dc, 0, 0, SRCCOPY);
                }
                Sleep(8);
            }
        }
        if (alive == 0) break;
    }

    if (g_w32.tray_active) { Shell_NotifyIconW(NIM_DELETE, &g_w32.nid); g_w32.tray_active = false; }
    for (int i = 0; i < VL_MAX_WINDOWS; i++) if (g_w32.wins[i].used) w32_destroy_window(&g_w32.wins[i]);
    free(g_w32.clip_utf8);
    if (g_w32.pvg) vl_pvg_destroy(g_w32.pvg);
    UnregisterClassW(VL_WCLASS_NAME, g_w32.hinst);
    if (com_initialized) CoUninitialize();
    return 0;
}

/* Bridge vl_standalone_app_desc so main_standalone.c & main_pulselab.c compile into native .exe! */
typedef struct w32_sa_wrap { const vl_standalone_app_desc *sa; } w32_sa_wrap;
static void w32_sa_thunk(ui_ctx *ctx, vl_window_id w, void *ud) {
    (void)w; const w32_sa_wrap *wr = (const w32_sa_wrap *)ud; wr->sa->on_frame(ctx, wr->sa->user_data);
}
int vl_win32_standalone_run(const vl_standalone_app_desc *sa) {
    if (!sa || !sa->on_frame) return 1;
    w32_sa_wrap wr = { sa };
    vl_app_desc ad; memset(&ad, 0, sizeof(ad));
    ad.display  = VL_DISPLAY_WIN32;
    ad.renderer = VL_RENDER_AUTO;
    ad.dpi_override = sa->scale;
    ad.main_window.title      = sa->title;
    ad.main_window.width      = sa->width;
    ad.main_window.height     = sa->height;
    ad.main_window.min_width  = sa->min_width;
    ad.main_window.min_height = sa->min_height;
    ad.main_window.resizable  = true;
    ad.main_window.theme      = sa->theme;
    ad.main_window.on_frame   = w32_sa_thunk;
    ad.main_window.user_data  = &wr;
    return vl_platform_run(&ad);
}

vl_window_id vl_window_open(const vl_window_desc *desc) { return w32_create_window(desc); }
void vl_window_close(vl_window_id w) {
    if (w >= 1 && w <= VL_MAX_WINDOWS && g_w32.wins[w-1].used) g_w32.wins[w-1].closed = true;
}
void vl_window_set_title(vl_window_id w, const char *title) {
    if (title && w >= 1 && w <= VL_MAX_WINDOWS && g_w32.wins[w-1].used) {
        wchar_t wt[256]; w32_u8_to_w(title, wt, 256); SetWindowTextW(g_w32.wins[w-1].hwnd, wt);
    }
}
void vl_window_request_quit(void) { g_w32.quit = true; }
int  vl_window_active_count(void) {
    int c = 0; for (int i = 0; i < VL_MAX_WINDOWS; i++) if (g_w32.wins[i].used && !g_w32.wins[i].closed) c++;
    return c;
}
const char *vl_platform_active_backend(void) {
    return (g_w32.wins[0].used && g_w32.wins[0].use_gl) ? "win32+opengl33" : "win32+gdi";
}
void vl_tray_set_tooltip(const char *tooltip) {
    if (g_w32.tray_active && tooltip) {
        w32_u8_to_w(tooltip, g_w32.nid.szTip, 128);
        Shell_NotifyIconW(NIM_MODIFY, &g_w32.nid);
    }
}
void vl_tray_set_visible(bool visible) {
    if (visible && !g_w32.tray_active && g_w32.nid.hWnd) {
        if (Shell_NotifyIconW(NIM_ADD, &g_w32.nid)) g_w32.tray_active = true;
    } else if (!visible && g_w32.tray_active) {
        Shell_NotifyIconW(NIM_DELETE, &g_w32.nid); g_w32.tray_active = false;
    }
}

#else
typedef int vl_win32_unused_tu;
#endif /* _WIN32 */
