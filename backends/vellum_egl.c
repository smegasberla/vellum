/*
 * vellum_egl.c — Surfaceless / Pbuffer EGL OpenGL 3.3 Core & GLES 3.0 Context Helper
 *
 * Creates a hardware-accelerated (DRM/GBM/EGL_EXT_platform_device) or Mesa surfaceless
 * OpenGL 3.3 Core (with automatic GLES 3.0 fallback) context without requiring X11!
 */

#include "vellum_gpu.h"
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <stdlib.h>
#include <string.h>

struct vl_egl_ctx {
    EGLDisplay dpy;
    EGLContext ctx;
    EGLSurface surf;
};

static void *vl_egl_proc(const char *name) {
    return (void *)(uintptr_t)eglGetProcAddress(name);
}

vl_gl_load_fn vl_egl_get_proc_loader(void) {
    return vl_egl_proc;
}

vl_egl_ctx *vl_egl_create_headless(int max_w, int max_h) {
    EGLDisplay dpy = EGL_NO_DISPLAY;

    /* Prefer EGL_PLATFORM_SURFACELESS_MESA so it works with zero X11/Wayland server */
    PFNEGLGETPLATFORMDISPLAYEXTPROC get_plat =
        (PFNEGLGETPLATFORMDISPLAYEXTPROC)(uintptr_t)eglGetProcAddress("eglGetPlatformDisplayEXT");
    if (get_plat) {
#ifdef EGL_PLATFORM_SURFACELESS_MESA
        dpy = get_plat(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL);
#endif
    }
    if (dpy == EGL_NO_DISPLAY) dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (dpy == EGL_NO_DISPLAY) return NULL;

    EGLint maj = 0, min = 0;
    if (!eglInitialize(dpy, &maj, &min)) return NULL;

    /* Try Desktop OpenGL 3.3 Core first, then fall back to OpenGL ES 3.0 */
    bool use_gles = false;
    if (!eglBindAPI(EGL_OPENGL_API)) {
        if (!eglBindAPI(EGL_OPENGL_ES_API)) { eglTerminate(dpy); return NULL; }
        use_gles = true;
    }

    EGLint cfg_attr[] = {
        EGL_SURFACE_TYPE,    EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE, use_gles ? EGL_OPENGL_ES3_BIT : EGL_OPENGL_BIT,
        EGL_RED_SIZE,        8,
        EGL_GREEN_SIZE,      8,
        EGL_BLUE_SIZE,       8,
        EGL_ALPHA_SIZE,      8,
        EGL_STENCIL_SIZE,    8,
        EGL_NONE
    };
    EGLConfig cfg = NULL;
    EGLint ncfg = 0;
    if (!eglChooseConfig(dpy, cfg_attr, &cfg, 1, &ncfg) || ncfg == 0) {
        /* Surfaceless config fallback */
        cfg_attr[0] = EGL_RENDERABLE_TYPE;
        cfg_attr[1] = use_gles ? EGL_OPENGL_ES3_BIT : EGL_OPENGL_BIT;
        cfg_attr[2] = EGL_NONE;
        if (!eglChooseConfig(dpy, cfg_attr, &cfg, 1, &ncfg)) ncfg = 0;
    }

    EGLContext ctx = EGL_NO_CONTEXT;
    if (!use_gles) {
        const EGLint gl33[] = {
            EGL_CONTEXT_MAJOR_VERSION, 3,
            EGL_CONTEXT_MINOR_VERSION, 3,
            EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,
            EGL_NONE
        };
        ctx = eglCreateContext(dpy, ncfg ? cfg : EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, gl33);
    }
    if (ctx == EGL_NO_CONTEXT) {
        eglBindAPI(EGL_OPENGL_ES_API);
        const EGLint es3[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
        ctx = eglCreateContext(dpy, ncfg ? cfg : EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, es3);
    }
    if (ctx == EGL_NO_CONTEXT) { eglTerminate(dpy); return NULL; }

    EGLSurface surf = EGL_NO_SURFACE;
    const char *exts = eglQueryString(dpy, EGL_EXTENSIONS);
    bool surfaceless = exts && strstr(exts, "EGL_KHR_surfaceless_context");
    if (!surfaceless && ncfg) {
        EGLint pb[] = { EGL_WIDTH, max_w > 0 ? max_w : 16, EGL_HEIGHT, max_h > 0 ? max_h : 16, EGL_NONE };
        surf = eglCreatePbufferSurface(dpy, cfg, pb);
    }
    if (!eglMakeCurrent(dpy, surf, surf, ctx)) {
        if (surf != EGL_NO_SURFACE) eglDestroySurface(dpy, surf);
        eglDestroyContext(dpy, ctx);
        eglTerminate(dpy);
        return NULL;
    }

    vl_egl_ctx *out = (vl_egl_ctx *)calloc(1, sizeof(*out));
    if (!out) return NULL;
    out->dpy = dpy; out->ctx = ctx; out->surf = surf;
    return out;
}

bool vl_egl_make_current(vl_egl_ctx *egl) {
    if (!egl) return false;
    return eglMakeCurrent(egl->dpy, egl->surf, egl->surf, egl->ctx) == EGL_TRUE;
}

void vl_egl_destroy(vl_egl_ctx *egl) {
    if (!egl) return;
    eglMakeCurrent(egl->dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (egl->surf != EGL_NO_SURFACE) eglDestroySurface(egl->dpy, egl->surf);
    if (egl->ctx  != EGL_NO_CONTEXT) eglDestroyContext(egl->dpy, egl->ctx);
    if (egl->dpy  != EGL_NO_DISPLAY) eglTerminate(egl->dpy);
    free(egl);
}
