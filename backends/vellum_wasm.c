/*
 * vellum_wasm.c — Zero-libc Freestanding WebAssembly Bridge for Vellum UI
 *
 * Compiles with standard LLVM/Clang (`clang --target=wasm32 -nostdlib -DVELLUM_FREESTANDING`)
 * — no Emscripten SDK required! Produces a tiny ~70 KB .wasm binary driving 60fps HiDPI Canvas2D.
 */

#include "vellum.h"

#ifdef __wasm__
#define VL_WASM_EXPORT(name) __attribute__((export_name(#name)))
#define VL_WASM_IMPORT(mod, name) __attribute__((import_module(mod), import_name(name)))
#else
#define VL_WASM_EXPORT(name)
#define VL_WASM_IMPORT(mod, name)
#endif

/* Two minimal host imports implemented by vellum_canvas.js */
VL_WASM_IMPORT("env", "js_measure_text")
extern float js_measure_text(const char *ptr, uint32_t len, int family, float size, int weight);

VL_WASM_IMPORT("env", "js_set_clipboard")
extern void js_set_clipboard(const char *ptr, uint32_t len);

/* Application hooks implemented by the user's WASM entry file */
extern void vl_wasm_app_init(ui_ctx *ctx);
extern void vl_wasm_app_frame(ui_ctx *ctx);

/* Compiler-emitted freestanding memory primitives (for struct assignments) */
void *memcpy(void *dst, const void *src, size_t n) {
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    for (size_t i = 0; i < n; i++) d[i] = s[i];
    return dst;
}

void *memmove(void *dst, const void *src, size_t n) {
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    if (d < s || d >= s + n) {
        for (size_t i = 0; i < n; i++) d[i] = s[i];
    } else {
        for (size_t i = n; i > 0; i--) d[i - 1] = s[i - 1];
    }
    return dst;
}

void *memset(void *dst, int c, size_t n) {
    unsigned char *d = (unsigned char *)dst;
    unsigned char v = (unsigned char)c;
    for (size_t i = 0; i < n; i++) d[i] = v;
    return dst;
}

/* Static zero-malloc memory pool for Vellum context (12 MB) */
static uint8_t g_vl_mem[12u * 1024u * 1024u] __attribute__((aligned(16)));
static ui_ctx *g_wasm_ctx = NULL;

/* Scratch input & clipboard buffers shared with JS */
static char g_input_scratch[2048];
static char g_clip_buf[2048];

/* Flat Float32 serialized render stream for zero-overhead JS execution */
#define VL_STREAM_CAP 262144u
static float    g_stream[VL_STREAM_CAP];
static uint32_t g_stream_len = 0;

static inline void st_push(float v) {
    if (g_stream_len < VL_STREAM_CAP) g_stream[g_stream_len++] = v;
}

static inline void st_color(ui_color c) {
    st_push((float)c.r);
    st_push((float)c.g);
    st_push((float)c.b);
    st_push((float)c.a / 255.0f);
}

static inline void st_rect_rad(ui_rect r, ui_corners rad) {
    st_push(r.x); st_push(r.y); st_push(r.w); st_push(r.h);
    st_push(rad.tl); st_push(rad.tr); st_push(rad.br); st_push(rad.bl);
}

static inline void st_dash(const ui_dash *d) {
    if (!d || d->count == 0) { st_push(0.0f); return; }
    uint8_t n = d->count > 6 ? 6 : d->count;
    st_push((float)n);
    st_push(d->offset);
    for (uint8_t i = 0; i < n; i++) st_push(d->pattern[i]);
}

static inline void st_grad(const ui_gradient *g) {
    if (!g || g->type == UI_GRAD_NONE || g->stop_count < 2) {
        st_push(0.0f);
        return;
    }
    st_push((float)g->type);
    st_push(g->angle_deg);
    st_push((float)g->stop_count);
    for (int i = 0; i < g->stop_count; i++) {
        st_push(g->stops[i].pos);
        st_color(g->stops[i].color);
    }
}

static ui_vec2 wasm_measure_cb(const char *text, size_t len, ui_font_family fam,
                               float size, ui_font_weight weight, void *ud) {
    (void)ud;
    if (!text || len == 0) return (ui_vec2){ 0.0f, size };
    float w = js_measure_text(text, (uint32_t)len, (int)fam, size, (int)weight);
    return (ui_vec2){ w, size };
}

static const char *wasm_clip_get(void *ud) {
    (void)ud;
    return g_clip_buf;
}

static void wasm_clip_set(const char *text, void *ud) {
    (void)ud;
    uint32_t n = 0;
    if (text) {
        while (text[n] && n + 1u < sizeof(g_clip_buf)) {
            g_clip_buf[n] = text[n];
            n++;
        }
    }
    g_clip_buf[n] = '\0';
    js_set_clipboard(g_clip_buf, n);
}

VL_WASM_EXPORT(vl_wasm_init)
int vl_wasm_init(int theme_preset) {
    ui_config cfg = {
        .frame_arena_size = 1536u * 1024u,
        .max_nodes        = 4096u,
        .max_cmds         = 12288u,
        .max_widgets      = 2048u,
        .measure_text     = wasm_measure_cb,
        .clipboard_get    = wasm_clip_get,
        .clipboard_set    = wasm_clip_set,
        .theme            = (ui_theme_preset)theme_preset
    };
    g_wasm_ctx = ui_create_in_memory(g_vl_mem, sizeof(g_vl_mem), &cfg);
    if (!g_wasm_ctx) return 0;
    vl_wasm_app_init(g_wasm_ctx);
    return 1;
}

VL_WASM_EXPORT(vl_wasm_accessibility)
void vl_wasm_accessibility(int high_contrast, int reduced_motion, float text_scale) {
    ui_set_accessibility_options(g_wasm_ctx, (ui_accessibility_options){
        high_contrast != 0, reduced_motion != 0, text_scale
    });
}

VL_WASM_EXPORT(vl_wasm_scratch_ptr)
char *vl_wasm_scratch_ptr(void) { return g_input_scratch; }

VL_WASM_EXPORT(vl_wasm_scratch_cap)
uint32_t vl_wasm_scratch_cap(void) { return (uint32_t)sizeof(g_input_scratch); }

VL_WASM_EXPORT(vl_wasm_mouse_move)
void vl_wasm_mouse_move(float x, float y) {
    ui_input_mouse_move(g_wasm_ctx, x, y);
}

VL_WASM_EXPORT(vl_wasm_mouse_button)
void vl_wasm_mouse_button(int btn, int down) {
    ui_input_mouse_button(g_wasm_ctx, (ui_mouse_button)btn, down != 0);
}

VL_WASM_EXPORT(vl_wasm_scroll)
void vl_wasm_scroll(float dx, float dy) {
    ui_input_scroll(g_wasm_ctx, dx, dy);
}

VL_WASM_EXPORT(vl_wasm_key)
void vl_wasm_key(int key, int down, uint32_t mods) {
    ui_input_key(g_wasm_ctx, (ui_key)key, down != 0, mods);
}

VL_WASM_EXPORT(vl_wasm_text)
void vl_wasm_text(uint32_t len) {
    if (len >= sizeof(g_input_scratch)) len = sizeof(g_input_scratch) - 1u;
    g_input_scratch[len] = '\0';
    ui_input_text(g_wasm_ctx, g_input_scratch);
}

VL_WASM_EXPORT(vl_wasm_paste)
void vl_wasm_paste(uint32_t len) {
    if (len >= sizeof(g_input_scratch)) len = sizeof(g_input_scratch) - 1u;
    g_input_scratch[len] = '\0';
    for (uint32_t i = 0; i <= len; i++) g_clip_buf[i] = g_input_scratch[i];
    ui_input_key(g_wasm_ctx, UI_KEY_V, true, UI_MOD_CTRL);
    ui_input_key(g_wasm_ctx, UI_KEY_V, false, UI_MOD_NONE);
}

VL_WASM_EXPORT(vl_wasm_touch)
void vl_wasm_touch(uint32_t id, float x, float y, int phase, float pressure) {
    (void)pressure;
    ui_input_touch(g_wasm_ctx, (int64_t)id, (ui_touch_phase)phase, x, y);
}

VL_WASM_EXPORT(vl_wasm_pinch)
void vl_wasm_pinch(float cx, float cy, float scale_delta, float rot_rad) {
    ui_input_pinch(g_wasm_ctx, cx, cy, scale_delta, rot_rad);
}

VL_WASM_EXPORT(vl_wasm_drag_hover)
void vl_wasm_drag_hover(float x, float y, int active) {
    ui_input_drag_hover(g_wasm_ctx, active != 0, x, y);
}

VL_WASM_EXPORT(vl_wasm_drop_file)
void vl_wasm_drop_file(uint32_t len, float x, float y) {
    if (len >= sizeof(g_input_scratch)) len = sizeof(g_input_scratch) - 1u;
    g_input_scratch[len] = '\0';
    ui_input_drop_file(g_wasm_ctx, g_input_scratch, x, y);
}

VL_WASM_EXPORT(vl_wasm_frame)
uint32_t vl_wasm_frame(float w, float h, float dt) {
    if (!g_wasm_ctx) return 0;

    ui_begin_frame(g_wasm_ctx, w, h, dt);
    vl_wasm_app_frame(g_wasm_ctx);
    ui_cmd_list cmds = ui_end_frame(g_wasm_ctx);

    g_stream_len = 0;
    for (uint32_t i = 0; i < cmds.count; i++) {
        if (g_stream_len + 64u >= VL_STREAM_CAP) break;
        const ui_cmd *c = &cmds.items[i];
        switch (c->type) {
            case UI_CMD_CLIP_PUSH:
                st_push(1.0f);
                st_rect_rad(c->rect, c->radius);
                break;
            case UI_CMD_CLIP_POP:
            case UI_CMD_TRANSFORM_POP:
                st_push(2.0f);
                break;
            case UI_CMD_SHADOW:
                st_push(3.0f);
                st_rect_rad(c->rect, c->radius);
                st_color(c->color);
                st_push(c->u.shadow.offset_x);
                st_push(c->u.shadow.offset_y);
                st_push(c->u.shadow.blur);
                st_push(c->u.shadow.spread);
                break;
            case UI_CMD_RECT:
                st_push(4.0f);
                st_rect_rad(c->rect, c->radius);
                st_color(c->color);
                st_grad(&c->u.rect_fill.gradient);
                break;
            case UI_CMD_BORDER:
                st_push(5.0f);
                st_rect_rad(c->rect, c->radius);
                st_push(c->u.border.border.top);
                st_push(c->u.border.border.right);
                st_push(c->u.border.border.bottom);
                st_push(c->u.border.border.left);
                st_color(c->u.border.border.color);
                st_dash(&c->u.border.dash);
                break;
            case UI_CMD_TEXT:
                st_push(6.0f);
                st_push(c->rect.x);
                st_push(c->rect.y);
                st_push((float)(uintptr_t)c->u.text.str);
                st_push((float)c->u.text.len);
                st_push((float)c->u.text.family);
                st_push(c->u.text.size);
                st_push((float)c->u.text.weight);
                st_push(c->u.text.italic ? 1.0f : 0.0f);
                st_push(c->u.text.letter_spacing);
                st_color(c->color);
                break;
            case UI_CMD_LINE:
                st_push(7.0f);
                st_push(c->u.line.x0);
                st_push(c->u.line.y0);
                st_push(c->u.line.x1);
                st_push(c->u.line.y1);
                st_push(c->u.line.width);
                st_push((float)c->u.line.cap);
                st_color(c->color);
                st_dash(&c->u.line.dash);
                break;
            case UI_CMD_ARC:
                st_push(8.0f);
                st_push(c->u.arc.cx);
                st_push(c->u.arc.cy);
                st_push(c->u.arc.r);
                st_push(c->u.arc.a0);
                st_push(c->u.arc.a1);
                st_push(c->u.arc.width);
                st_push(c->u.arc.round_cap ? 1.0f : 0.0f);
                st_color(c->color);
                st_dash(&c->u.arc.dash);
                break;
            case UI_CMD_PATH:
                if (g_stream_len + 40u + c->u.path.op_count * 7u >= VL_STREAM_CAP) break;
                st_push(9.0f);
                st_push(c->u.path.filled ? 1.0f : 0.0f);
                st_push(c->u.path.stroke_width);
                st_push((float)c->u.path.cap);
                st_color(c->color);
                st_dash(&c->u.path.dash);
                st_grad(&c->u.path.gradient);
                st_push(c->u.path.grad_bounds.x);
                st_push(c->u.path.grad_bounds.y);
                st_push(c->u.path.grad_bounds.w);
                st_push(c->u.path.grad_bounds.h);
                st_push((float)c->u.path.op_count);
                for (uint32_t k = 0; k < c->u.path.op_count; k++) {
                    const ui_path_op *op = &c->u.path.ops[k];
                    st_push((float)op->op);
                    st_push(op->x1); st_push(op->y1);
                    st_push(op->x2); st_push(op->y2);
                    st_push(op->x);  st_push(op->y);
                }
                break;
            case UI_CMD_TRANSFORM_PUSH:
                st_push(10.0f);
                st_push(c->u.xform.origin_x);
                st_push(c->u.xform.origin_y);
                st_push(c->u.xform.scale);
                st_push(c->u.xform.rotate_rad);
                break;
            case UI_CMD_CLIP_PATH:
                if (g_stream_len + 16u + c->u.path.op_count * 7u >= VL_STREAM_CAP) break;
                st_push(11.0f);
                st_push((float)c->u.path.op_count);
                for (uint32_t k = 0; k < c->u.path.op_count; k++) {
                    const ui_path_op *op = &c->u.path.ops[k];
                    st_push((float)op->op);
                    st_push(op->x1); st_push(op->y1);
                    st_push(op->x2); st_push(op->y2);
                    st_push(op->x);  st_push(op->y);
                }
                break;
            case UI_CMD_INSET_SHADOW:
                st_push(12.0f);
                st_rect_rad(c->rect, c->radius);
                st_color(c->color);
                st_push(c->u.shadow.offset_x);
                st_push(c->u.shadow.offset_y);
                st_push(c->u.shadow.blur);
                st_push(c->u.shadow.spread);
                break;
            case UI_CMD_BACKDROP_BLUR:
                st_push(13.0f);
                st_rect_rad(c->rect, c->radius);
                st_color(c->color);
                st_push(c->u.backdrop.blur);
                st_push(c->u.backdrop.saturate);
                st_push(c->u.backdrop.refraction);
                break;
            case UI_CMD_BLEND_MODE:
                st_push(14.0f);
                st_push((float)c->u.blend.mode);
                break;
            case UI_CMD_IMAGE:
                st_push(15.0f);
                st_rect_rad(c->rect, c->radius);
                st_color(c->color);
                st_push((float)c->u.image.image_id);
                st_push((float)(uintptr_t)c->u.image.pixels);
                st_push((float)c->u.image.tex_w);
                st_push((float)c->u.image.tex_h);
                st_push((float)c->u.image.generation);
                st_push((float)c->u.image.flags);
                st_push(c->u.image.uv.u0);
                st_push(c->u.image.uv.v0);
                st_push(c->u.image.uv.u1);
                st_push(c->u.image.uv.v1);
                st_push(c->u.image.is_9slice ? 1.0f : 0.0f);
                if (c->u.image.is_9slice) {
                    float bsc = c->u.image.nine.border_scale > 0.01f ? c->u.image.nine.border_scale : 1.0f;
                    st_push(c->u.image.nine.slice.left * bsc);
                    st_push(c->u.image.nine.slice.top * bsc);
                    st_push(c->u.image.nine.slice.right * bsc);
                    st_push(c->u.image.nine.slice.bottom * bsc);
                }
                break;
            default:
                break;
        }
    }
    return g_stream_len;
}

VL_WASM_EXPORT(vl_wasm_stream_ptr)
const float *vl_wasm_stream_ptr(void) { return g_stream; }

VL_WASM_EXPORT(vl_wasm_cursor)
int vl_wasm_cursor(void) { return g_wasm_ctx ? (int)ui_get_cursor(g_wasm_ctx) : 0; }

VL_WASM_EXPORT(vl_wasm_wants_keyboard)
int vl_wasm_wants_keyboard(void) { return (g_wasm_ctx && ui_wants_keyboard(g_wasm_ctx)) ? 1 : 0; }
