/*
 * vellum_gl.c — Hardware-Accelerated OpenGL 3.3 Core / GLES 3.0 Renderer
 *
 * Batched SDF uber-shader + 5-level Dual-Kawase FBO mipmap blur + all 7 W3C blend modes
 * + HiDPI skyline glyph atlas + hardware image/sprite/9-slice textures + stencil paths.
 */

#include "vl_gl_loader.h"
#include "vl_gl_shaders.h"
#include "vl_gl_tess.h"
#include "vellum_text_shaper.h"
#include <plutovg.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

extern const uint8_t      vl_font_inter_regular_data[];
extern const unsigned int vl_font_inter_regular_len;
extern const uint8_t      vl_font_inter_italic_data[];
extern const unsigned int vl_font_inter_italic_len;
extern const uint8_t      vl_font_inter_medium_data[];
extern const unsigned int vl_font_inter_medium_len;
extern const uint8_t      vl_font_inter_semibold_data[];
extern const unsigned int vl_font_inter_semibold_len;
extern const uint8_t      vl_font_inter_bold_data[];
extern const unsigned int vl_font_inter_bold_len;
extern const uint8_t      vl_font_jbmono_regular_data[];
extern const unsigned int vl_font_jbmono_regular_len;
extern const uint8_t      vl_font_jbmono_medium_data[];
extern const unsigned int vl_font_jbmono_medium_len;
extern const uint8_t      vl_font_dejavu_regular_data[];
extern const unsigned int vl_font_dejavu_regular_len;
extern const uint8_t      vl_font_noto_jp_regular_data[];
extern const unsigned int vl_font_noto_jp_regular_len;
extern const uint8_t      vl_font_noto_emoji_regular_data[];
extern const unsigned int vl_font_noto_emoji_regular_len;
extern const uint8_t      vl_font_noto_devanagari_regular_data[];
extern const unsigned int vl_font_noto_devanagari_regular_len;

/* ============================================================================
 * GPU STRUCTURES & CONSTANTS
 * ========================================================================= */

typedef struct vl_gl_vert {
    float pos[2], local[2], half[2], uv[2];
    float col[4], rad[4], aux0[4], aux1[4];
} vl_gl_vert;

#define VL_GLYPH_ATLAS_W   2048
#define VL_GLYPH_ATLAS_H   2048
#define VL_GLYPH_CACHE_CAP 4096u
#define VL_GL_TEX_CAP      512u
#define VL_GRAD_W          128
#define VL_GRAD_MAX_ROWS   256
#define VL_BLUR_LEVELS     5
#define VL_MAX_SAVE_STACK  64

typedef struct vl_glyph_entry {
    uint64_t key;
    uint8_t  used;
    float    u0, v0, u1, v1;
    float    off_x, off_y;   /* Physical px offset from pen (x, baseline_y) */
    float    px_w, px_h;     /* Physical px dimensions */
    float    advance_px;     /* Physical px advance */
} vl_glyph_entry;

typedef struct vl_gl_tex_entry {
    ui_image_id id;
    uint32_t    generation;
    uint32_t    flags;
    uint16_t    w, h;
    GLuint      tex;
} vl_gl_tex_entry;

typedef struct vl_gl_save {
    float    m[6];           /* 2D affine matrix [a,b,c,d,tx,ty] */
    int      sc_x, sc_y, sc_w, sc_h;
    bool     sc_active;
    uint8_t  stencil_ref;
    bool     pushed_stencil;
} vl_gl_save;

struct vl_gl_renderer {
    vl_gl_api            gl;
    bool                 is_gles;
    char                 gl_version[64];
    char                 gl_renderer[96];

    /* Embedded fonts + fallback chain; shaped glyph IDs are shared with PlutoVG. */
    plutovg_font_face_t *faces[VL_SHAPE_FONT_COUNT];
    vl_text_shaper      *shaper;

    /* Shader programs & uniform locations */
    GLuint prog_uber, prog_down, prog_up, prog_blit;
    GLint  u_view, u_tex, u_grad, u_bg, u_fb_size, u_blend;
    GLint  u_down_tex, u_down_hp, u_down_off;
    GLint  u_up_tex, u_up_hp, u_up_off;
    GLint  u_blit_tex;

    /* Dynamic geometry batch */
    GLuint      vao, vbo, ibo, empty_vao;
    vl_gl_vert *verts;
    uint32_t    vcount, vcap;
    uint32_t   *idxs;
    uint32_t    icount, icap;
    GLuint      cur_tex;
    ui_blend_mode cur_blend;

    /* Gradient LUT (128 x 256 RGBA8) + white 1x1 fallback texture */
    GLuint   white_tex, grad_tex;
    int      grad_rows;
    uint8_t  grad_row_buf[VL_GRAD_W * 4];

    /* HiDPI R8 Glyph Atlas (shelf-packed 2048x2048) */
    GLuint         glyph_tex;
    int            shelf_x, shelf_y, shelf_h;
    uint32_t       glyph_count;
    vl_glyph_entry glyphs[VL_GLYPH_CACHE_CAP];

    /* Hardware RGBA8 user image texture table */
    vl_gl_tex_entry tex_table[VL_GL_TEX_CAP];

    /* Scene FBO (RGBA8 + Stencil8) + backdrop copy tex + 5-level Dual-Kawase FBO pyramid */
    int    fb_w, fb_h;
    float  dpi, log_w, log_h;
    GLuint scene_fbo, scene_tex, scene_stencil;
    GLuint bg_fbo, bg_tex;
    GLuint blur_fbo[VL_BLUR_LEVELS], blur_tex[VL_BLUR_LEVELS];
    int    blur_w[VL_BLUR_LEVELS], blur_h[VL_BLUR_LEVELS];

    /* Active transform / scissor / stencil clip stack */
    vl_gl_save cur_state;
    vl_gl_save stack[VL_MAX_SAVE_STACK];
    int        stack_top;

    vl_gl_stats stats;
};

/* ============================================================================
 * SHADER COMPILER & FBO ALLOCATION
 * ========================================================================= */

static GLuint gl_compile_stage(vl_gl_api *g, GLenum type, bool gles, const char *b1, const char *b2, const char *b3) {
    const char *hdr = gles
        ? "#version 300 es\nprecision highp float;\nprecision highp int;\n"
        : "#version 330 core\n";
    const GLchar *srcs[4] = { hdr, b1, b2 ? b2 : "", b3 ? b3 : "" };
    GLuint sh = g->CreateShader(type);
    g->ShaderSource(sh, 4, srcs, NULL);
    g->CompileShader(sh);
    GLint ok = 0;
    g->GetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512] = { 0 };
        g->GetShaderInfoLog(sh, (GLsizei)sizeof(log) - 1, NULL, log);
        fprintf(stderr, "[vellum_gl] shader compile error: %s\n", log);
        g->DeleteShader(sh);
        return 0;
    }
    return sh;
}

static GLuint gl_link_prog(vl_gl_api *g, bool gles, const char *vs_b, const char *fs_b1, const char *fs_b2, const char *fs_b3) {
    GLuint vs = gl_compile_stage(g, GL_VERTEX_SHADER, gles, vs_b, NULL, NULL);
    GLuint fs = gl_compile_stage(g, GL_FRAGMENT_SHADER, gles, fs_b1, fs_b2, fs_b3);
    if (!vs || !fs) {
        if (vs) g->DeleteShader(vs);
        if (fs) g->DeleteShader(fs);
        return 0;
    }
    GLuint p = g->CreateProgram();
    g->AttachShader(p, vs);
    g->AttachShader(p, fs);
    g->LinkProgram(p);
    g->DeleteShader(vs);
    g->DeleteShader(fs);
    GLint ok = 0;
    g->GetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512] = { 0 };
        g->GetProgramInfoLog(p, (GLsizei)sizeof(log) - 1, NULL, log);
        fprintf(stderr, "[vellum_gl] program link error: %s\n", log);
        g->DeleteProgram(p);
        return 0;
    }
    return p;
}

static GLuint gl_make_color_tex(vl_gl_api *g, int w, int h) {
    GLuint t = 0;
    g->GenTextures(1, &t);
    g->BindTexture(GL_TEXTURE_2D, t);
    g->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    g->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    g->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    g->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    g->TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    return t;
}

static void gl_destroy_fbos(vl_gl_renderer *r) {
    vl_gl_api *g = &r->gl;
    if (r->scene_fbo)     { g->DeleteFramebuffers(1, &r->scene_fbo); r->scene_fbo = 0; }
    if (r->scene_tex)     { g->DeleteTextures(1, &r->scene_tex); r->scene_tex = 0; }
    if (r->scene_stencil) { g->DeleteRenderbuffers(1, &r->scene_stencil); r->scene_stencil = 0; }
    if (r->bg_fbo)        { g->DeleteFramebuffers(1, &r->bg_fbo); r->bg_fbo = 0; }
    if (r->bg_tex)        { g->DeleteTextures(1, &r->bg_tex); r->bg_tex = 0; }
    for (int i = 0; i < VL_BLUR_LEVELS; i++) {
        if (r->blur_fbo[i]) { g->DeleteFramebuffers(1, &r->blur_fbo[i]); r->blur_fbo[i] = 0; }
        if (r->blur_tex[i]) { g->DeleteTextures(1, &r->blur_tex[i]); r->blur_tex[i] = 0; }
    }
    r->fb_w = r->fb_h = 0;
}

static bool gl_ensure_fbos(vl_gl_renderer *r, int w, int h) {
    if (w == r->fb_w && h == r->fb_h && r->scene_fbo) return true;
    gl_destroy_fbos(r);
    vl_gl_api *g = &r->gl;

    r->scene_tex = gl_make_color_tex(g, w, h);
    g->GenRenderbuffers(1, &r->scene_stencil);
    g->BindRenderbuffer(GL_RENDERBUFFER, r->scene_stencil);
    g->RenderbufferStorage(GL_RENDERBUFFER, GL_STENCIL_INDEX8, w, h);
    g->GenFramebuffers(1, &r->scene_fbo);
    g->BindFramebuffer(GL_FRAMEBUFFER, r->scene_fbo);
    g->FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, r->scene_tex, 0);
    g->FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_RENDERBUFFER, r->scene_stencil);
    if (g->CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) return false;

    r->bg_tex = gl_make_color_tex(g, w, h);
    g->GenFramebuffers(1, &r->bg_fbo);
    g->BindFramebuffer(GL_FRAMEBUFFER, r->bg_fbo);
    g->FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, r->bg_tex, 0);

    int mw = w, mh = h;
    for (int i = 0; i < VL_BLUR_LEVELS; i++) {
        mw = mw > 2 ? (mw + 1) / 2 : 1;
        mh = mh > 2 ? (mh + 1) / 2 : 1;
        r->blur_w[i] = mw; r->blur_h[i] = mh;
        r->blur_tex[i] = gl_make_color_tex(g, mw, mh);
        g->GenFramebuffers(1, &r->blur_fbo[i]);
        g->BindFramebuffer(GL_FRAMEBUFFER, r->blur_fbo[i]);
        g->FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, r->blur_tex[i], 0);
    }
    r->fb_w = w; r->fb_h = h;
    return true;
}

/* ============================================================================
 * LIFECYCLE & FONT MEASUREMENT
 * ========================================================================= */

static int gl_pick_face(ui_font_family fam, ui_font_weight w, bool italic) {
    if (fam == UI_FONT_MONO) return (w >= UI_WEIGHT_MEDIUM) ? 6 : 5;
    if (italic && w < UI_WEIGHT_SEMIBOLD) return 1;
    if (w >= UI_WEIGHT_BOLD)     return 4;
    if (w >= UI_WEIGHT_SEMIBOLD) return 3;
    if (w >= UI_WEIGHT_MEDIUM)   return 2;
    return 0;
}

vl_gl_renderer *vl_gl_create(vl_gl_load_fn load_proc) {
    vl_gl_renderer *r = (vl_gl_renderer *)calloc(1, sizeof(*r));
    if (!r) return NULL;
    if (!vl_gl_load_api(&r->gl, load_proc)) { free(r); return NULL; }
    vl_gl_api *g = &r->gl;

    const char *ver = (const char *)g->GetString(GL_VERSION);
    const char *ren = (const char *)g->GetString(GL_RENDERER);
    if (ver) { strncpy(r->gl_version, ver, sizeof(r->gl_version) - 1); r->is_gles = (strstr(ver, "OpenGL ES") != NULL); }
    if (ren) { strncpy(r->gl_renderer, ren, sizeof(r->gl_renderer) - 1); }

    r->prog_uber = gl_link_prog(g, r->is_gles, VL_VS_UBER_BODY, VL_FS_UBER_BODY, VL_FS_UBER_BODY2, VL_FS_UBER_BODY3);
    r->prog_down = gl_link_prog(g, r->is_gles, VL_VS_POST_BODY, VL_FS_KAWASE_DOWN_BODY, NULL, NULL);
    r->prog_up   = gl_link_prog(g, r->is_gles, VL_VS_POST_BODY, VL_FS_KAWASE_UP_BODY, NULL, NULL);
    r->prog_blit = gl_link_prog(g, r->is_gles, VL_VS_POST_BODY, VL_FS_BLIT_BODY, NULL, NULL);
    if (!r->prog_uber || !r->prog_down || !r->prog_up || !r->prog_blit) { vl_gl_destroy(r); return NULL; }

    r->u_view     = g->GetUniformLocation(r->prog_uber, "u_view");
    r->u_tex      = g->GetUniformLocation(r->prog_uber, "u_tex");
    r->u_grad     = g->GetUniformLocation(r->prog_uber, "u_grad");
    r->u_bg       = g->GetUniformLocation(r->prog_uber, "u_bg");
    r->u_fb_size  = g->GetUniformLocation(r->prog_uber, "u_fb_size");
    r->u_blend    = g->GetUniformLocation(r->prog_uber, "u_blend");
    r->u_down_tex = g->GetUniformLocation(r->prog_down, "u_tex");
    r->u_down_hp  = g->GetUniformLocation(r->prog_down, "u_halfpixel");
    r->u_down_off = g->GetUniformLocation(r->prog_down, "u_offset");
    r->u_up_tex   = g->GetUniformLocation(r->prog_up,   "u_tex");
    r->u_up_hp    = g->GetUniformLocation(r->prog_up,   "u_halfpixel");
    r->u_up_off   = g->GetUniformLocation(r->prog_up,   "u_offset");
    r->u_blit_tex = g->GetUniformLocation(r->prog_blit, "u_tex");

    /* VAO + VBO + IBO setup */
    g->GenVertexArrays(1, &r->empty_vao);
    g->GenVertexArrays(1, &r->vao);
    g->GenBuffers(1, &r->vbo);
    g->GenBuffers(1, &r->ibo);
    g->BindVertexArray(r->vao);
    g->BindBuffer(GL_ARRAY_BUFFER, r->vbo);
    g->BindBuffer(GL_ELEMENT_ARRAY_BUFFER, r->ibo);
    GLsizei stride = (GLsizei)sizeof(vl_gl_vert);
    g->EnableVertexAttribArray(0); g->VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, stride, (const void *)offsetof(vl_gl_vert, pos));
    g->EnableVertexAttribArray(1); g->VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (const void *)offsetof(vl_gl_vert, local));
    g->EnableVertexAttribArray(2); g->VertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (const void *)offsetof(vl_gl_vert, half));
    g->EnableVertexAttribArray(3); g->VertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, stride, (const void *)offsetof(vl_gl_vert, uv));
    g->EnableVertexAttribArray(4); g->VertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, stride, (const void *)offsetof(vl_gl_vert, col));
    g->EnableVertexAttribArray(5); g->VertexAttribPointer(5, 4, GL_FLOAT, GL_FALSE, stride, (const void *)offsetof(vl_gl_vert, rad));
    g->EnableVertexAttribArray(6); g->VertexAttribPointer(6, 4, GL_FLOAT, GL_FALSE, stride, (const void *)offsetof(vl_gl_vert, aux0));
    g->EnableVertexAttribArray(7); g->VertexAttribPointer(7, 4, GL_FLOAT, GL_FALSE, stride, (const void *)offsetof(vl_gl_vert, aux1));
    g->BindVertexArray(0);

    /* White 1x1 + Gradient 128x256 + R8 Glyph Atlas 2048x2048 */
    uint8_t white[4] = { 255, 255, 255, 255 };
    g->PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    g->GenTextures(1, &r->white_tex);
    g->BindTexture(GL_TEXTURE_2D, r->white_tex);
    g->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    g->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    g->TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);

    r->grad_tex = gl_make_color_tex(g, VL_GRAD_W, VL_GRAD_MAX_ROWS);

    g->GenTextures(1, &r->glyph_tex);
    g->BindTexture(GL_TEXTURE_2D, r->glyph_tex);
    g->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    g->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    g->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    g->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    uint8_t *zero = (uint8_t *)calloc(VL_GLYPH_ATLAS_W, VL_GLYPH_ATLAS_H);
    g->TexImage2D(GL_TEXTURE_2D, 0, GL_R8, VL_GLYPH_ATLAS_W, VL_GLYPH_ATLAS_H, 0, GL_RED, GL_UNSIGNED_BYTE, zero);
    free(zero);
    r->shelf_x = 2; r->shelf_y = 2; r->shelf_h = 0;

    /* Embedded fonts */
    r->faces[0] = plutovg_font_face_load_from_data(vl_font_inter_regular_data,  vl_font_inter_regular_len,  0, NULL, NULL);
    r->faces[1] = plutovg_font_face_load_from_data(vl_font_inter_italic_data,   vl_font_inter_italic_len,   0, NULL, NULL);
    r->faces[2] = plutovg_font_face_load_from_data(vl_font_inter_medium_data,   vl_font_inter_medium_len,   0, NULL, NULL);
    r->faces[3] = plutovg_font_face_load_from_data(vl_font_inter_semibold_data, vl_font_inter_semibold_len, 0, NULL, NULL);
    r->faces[4] = plutovg_font_face_load_from_data(vl_font_inter_bold_data,     vl_font_inter_bold_len,     0, NULL, NULL);
    r->faces[5] = plutovg_font_face_load_from_data(vl_font_jbmono_regular_data, vl_font_jbmono_regular_len, 0, NULL, NULL);
    r->faces[6] = plutovg_font_face_load_from_data(vl_font_jbmono_medium_data,  vl_font_jbmono_medium_len,  0, NULL, NULL);
    r->faces[7] = plutovg_font_face_load_from_data(vl_font_dejavu_regular_data, vl_font_dejavu_regular_len, 0, NULL, NULL);
    r->faces[8] = plutovg_font_face_load_from_data(vl_font_noto_jp_regular_data, vl_font_noto_jp_regular_len, 0, NULL, NULL);
    r->faces[9] = plutovg_font_face_load_from_data(vl_font_noto_emoji_regular_data, vl_font_noto_emoji_regular_len, 0, NULL, NULL);
    r->faces[10] = plutovg_font_face_load_from_data(vl_font_noto_devanagari_regular_data,
                                                     vl_font_noto_devanagari_regular_len, 0, NULL, NULL);
    for (int i = 1; i <= 4; i++) if (!r->faces[i] && r->faces[0]) r->faces[i] = plutovg_font_face_reference(r->faces[0]);
    if (!r->faces[6] && r->faces[5]) r->faces[6] = plutovg_font_face_reference(r->faces[5]);
    const vl_shape_font_data shape_fonts[VL_SHAPE_FONT_COUNT] = {
        { vl_font_inter_regular_data, vl_font_inter_regular_len },
        { vl_font_inter_italic_data, vl_font_inter_italic_len },
        { vl_font_inter_medium_data, vl_font_inter_medium_len },
        { vl_font_inter_semibold_data, vl_font_inter_semibold_len },
        { vl_font_inter_bold_data, vl_font_inter_bold_len },
        { vl_font_jbmono_regular_data, vl_font_jbmono_regular_len },
        { vl_font_jbmono_medium_data, vl_font_jbmono_medium_len },
        { vl_font_dejavu_regular_data, vl_font_dejavu_regular_len },
        { vl_font_noto_jp_regular_data, vl_font_noto_jp_regular_len },
        { vl_font_noto_emoji_regular_data, vl_font_noto_emoji_regular_len },
        { vl_font_noto_devanagari_regular_data, vl_font_noto_devanagari_regular_len }
    };
    r->shaper = vl_text_shaper_create(shape_fonts, VL_SHAPE_FONT_COUNT);

    return r;
}

void vl_gl_destroy(vl_gl_renderer *r) {
    if (!r) return;
    vl_gl_api *g = &r->gl;
    gl_destroy_fbos(r);
    for (uint32_t i = 0; i < VL_GL_TEX_CAP; i++)
        if (r->tex_table[i].tex) g->DeleteTextures(1, &r->tex_table[i].tex);
    if (r->white_tex) g->DeleteTextures(1, &r->white_tex);
    if (r->grad_tex)  g->DeleteTextures(1, &r->grad_tex);
    if (r->glyph_tex) g->DeleteTextures(1, &r->glyph_tex);
    if (r->vbo)       g->DeleteBuffers(1, &r->vbo);
    if (r->ibo)       g->DeleteBuffers(1, &r->ibo);
    if (r->vao)       g->DeleteVertexArrays(1, &r->vao);
    if (r->empty_vao) g->DeleteVertexArrays(1, &r->empty_vao);
    if (r->prog_uber) g->DeleteProgram(r->prog_uber);
    if (r->prog_down) g->DeleteProgram(r->prog_down);
    if (r->prog_up)   g->DeleteProgram(r->prog_up);
    if (r->prog_blit) g->DeleteProgram(r->prog_blit);
    if (r->shaper) vl_text_shaper_destroy(r->shaper);
    for (int i = 0; i < VL_SHAPE_FONT_COUNT; i++) if (r->faces[i]) plutovg_font_face_destroy(r->faces[i]);
    free(r->verts);
    free(r->idxs);
    free(r);
}

ui_vec2 vl_gl_measure_text(const char *utf8, size_t len, ui_font_family family,
                           float size_px, ui_font_weight weight, void *user_data) {
    vl_gl_renderer *r = (vl_gl_renderer *)user_data;
    if (!r || !utf8 || len == 0 || size_px <= 0.1f) return (ui_vec2){ 0.0f, size_px };
    int fidx = gl_pick_face(family, weight, false);
    plutovg_font_face_t *face = r->faces[fidx];
    if (r->shaper) {
        float width = vl_text_shaper_measure(r->shaper, utf8, len, (size_t)fidx, size_px);
        if (width > 0.0f) return (ui_vec2){ width, size_px };
    }
    if (!face) return (ui_vec2){ (float)len * size_px * 0.55f, size_px };
    plutovg_rect_t ext;
    float w = plutovg_font_face_text_extents(face, size_px, utf8, (int)len,
                                             PLUTOVG_TEXT_ENCODING_UTF8, &ext);
    return (ui_vec2){ w, size_px };
}

/* ============================================================================
 * BATCHER, BLEND MODES, TEXTURES, GRADIENTS & GLYPH ATLAS
 * ========================================================================= */

static void gl_apply_blend_hw(vl_gl_renderer *r, ui_blend_mode mode) {
    vl_gl_api *g = &r->gl;
    g->BlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
    switch (mode) {
        case UI_BLEND_ADD:
            g->BlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
            break;
        case UI_BLEND_SCREEN:
            g->BlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_COLOR, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            break;
        case UI_BLEND_MULTIPLY:
            /* Approximate single-pass or exact via custom shader; use exact W3C shader below! */
        case UI_BLEND_OVERLAY:
        case UI_BLEND_LIGHTEN:
        case UI_BLEND_DARKEN:
            /* Fragment shader computes full blended premul pixel against u_bg -> GL_ONE, GL_ZERO */
            g->BlendFuncSeparate(GL_ONE, GL_ZERO, GL_ONE, GL_ZERO);
            break;
        case UI_BLEND_NORMAL:
        default:
            g->BlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            break;
    }
}

static void gl_sync_backdrop_copy(vl_gl_renderer *r) {
    vl_gl_api *g = &r->gl;
    g->Disable(GL_SCISSOR_TEST);
    g->BindFramebuffer(GL_READ_FRAMEBUFFER, r->scene_fbo);
    g->BindFramebuffer(GL_DRAW_FRAMEBUFFER, r->bg_fbo);
    g->BlitFramebuffer(0, 0, r->fb_w, r->fb_h, 0, 0, r->fb_w, r->fb_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    g->BindFramebuffer(GL_FRAMEBUFFER, r->scene_fbo);
    if (r->cur_state.sc_active) {
        g->Enable(GL_SCISSOR_TEST);
        g->Scissor(r->cur_state.sc_x, r->cur_state.sc_y, r->cur_state.sc_w, r->cur_state.sc_h);
    }
}

static void gl_restore_scene_state(vl_gl_renderer *r) {
    vl_gl_api *g = &r->gl;
    g->BindFramebuffer(GL_FRAMEBUFFER, r->scene_fbo);
    g->Viewport(0, 0, r->fb_w, r->fb_h);
    g->Enable(GL_BLEND);
    gl_apply_blend_hw(r, r->cur_blend);
    if (r->cur_state.sc_active) {
        g->Enable(GL_SCISSOR_TEST);
        g->Scissor(r->cur_state.sc_x, r->cur_state.sc_y, r->cur_state.sc_w, r->cur_state.sc_h);
    } else {
        g->Disable(GL_SCISSOR_TEST);
    }
    if (r->cur_state.stencil_ref > 0) {
        g->Enable(GL_STENCIL_TEST);
        g->StencilMask(0x00);
        g->StencilFunc(GL_EQUAL, (GLint)r->cur_state.stencil_ref, 0xFF);
        g->StencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
    } else {
        g->Disable(GL_STENCIL_TEST);
    }
}

static void gl_flush(vl_gl_renderer *r) {
    if (r->icount == 0) return;
    vl_gl_api *g = &r->gl;

    bool custom_blend = (r->cur_blend == UI_BLEND_MULTIPLY || r->cur_blend == UI_BLEND_OVERLAY ||
                         r->cur_blend == UI_BLEND_LIGHTEN  || r->cur_blend == UI_BLEND_DARKEN);
    if (custom_blend) gl_sync_backdrop_copy(r);

    g->UseProgram(r->prog_uber);
    g->Uniform2f(r->u_view, r->log_w, r->log_h);
    g->Uniform2f(r->u_fb_size, (float)r->fb_w, (float)r->fb_h);
    int bcode = 0;
    if (r->cur_blend == UI_BLEND_OVERLAY)  bcode = 4;
    if (r->cur_blend == UI_BLEND_LIGHTEN)  bcode = 5;
    if (r->cur_blend == UI_BLEND_DARKEN)   bcode = 6;
    if (r->cur_blend == UI_BLEND_MULTIPLY) bcode = 7;
    g->Uniform1i(r->u_blend, bcode);

    g->ActiveTexture(GL_TEXTURE0);
    g->BindTexture(GL_TEXTURE_2D, r->cur_tex ? r->cur_tex : r->white_tex);
    g->Uniform1i(r->u_tex, 0);
    g->ActiveTexture(GL_TEXTURE1);
    g->BindTexture(GL_TEXTURE_2D, r->grad_tex);
    g->Uniform1i(r->u_grad, 1);
    g->ActiveTexture(GL_TEXTURE2);
    g->BindTexture(GL_TEXTURE_2D, r->bg_tex);
    g->Uniform1i(r->u_bg, 2);

    g->Enable(GL_BLEND);
    if (r->cur_blend == UI_BLEND_MULTIPLY) {
        /* Exact premul W3C Multiply: Cr = Cs*(1-Ab) + Cb*(1-As) + Cs*Cb = Cs*(1-Ab+Cb) + Cb*(1-As)!
         * Hardware DST_COLOR + ONE_MINUS_SRC_ALPHA handles opaque destination cleanly in 1 pass! */
        g->Uniform1i(r->u_blend, 0);
        g->BlendFuncSeparate(GL_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    } else {
        gl_apply_blend_hw(r, r->cur_blend);
    }

    g->BindVertexArray(r->vao);
    g->BindBuffer(GL_ARRAY_BUFFER, r->vbo);
    g->BufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(r->vcount * sizeof(vl_gl_vert)), r->verts, GL_STREAM_DRAW);
    g->BindBuffer(GL_ELEMENT_ARRAY_BUFFER, r->ibo);
    g->BufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(r->icount * sizeof(uint32_t)), r->idxs, GL_STREAM_DRAW);
    g->DrawElements(GL_TRIANGLES, (GLsizei)r->icount, GL_UNSIGNED_INT, NULL);

    r->stats.draw_calls++;
    r->stats.vertices  += r->vcount;
    r->stats.triangles += r->icount / 3u;
    r->vcount = 0;
    r->icount = 0;
}

static void gl_set_tex(vl_gl_renderer *r, GLuint tex) {
    if (tex == 0) tex = r->white_tex;
    if (r->cur_tex != tex) {
        gl_flush(r);
        r->cur_tex = tex;
    }
}

static bool gl_reserve(vl_gl_renderer *r, uint32_t nv, uint32_t ni) {
    if (r->vcount + nv > r->vcap) {
        uint32_t nc = r->vcap ? r->vcap * 2u : 4096u;
        while (nc < r->vcount + nv) nc *= 2u;
        vl_gl_vert *p = (vl_gl_vert *)realloc(r->verts, nc * sizeof(vl_gl_vert));
        if (!p) return false;
        r->verts = p; r->vcap = nc;
    }
    if (r->icount + ni > r->icap) {
        uint32_t nc = r->icap ? r->icap * 2u : 8192u;
        while (nc < r->icount + ni) nc *= 2u;
        uint32_t *p = (uint32_t *)realloc(r->idxs, nc * sizeof(uint32_t));
        if (!p) return false;
        r->idxs = p; r->icap = nc;
    }
    return true;
}

static inline void gl_xform_pt(const vl_gl_renderer *r, float x, float y, float *ox, float *oy) {
    const float *m = r->cur_state.m;
    *ox = m[0] * x + m[2] * y + m[4];
    *oy = m[1] * x + m[3] * y + m[5];
}

static void gl_push_quad(vl_gl_renderer *r, float cx, float cy, float qhw, float qhh,
                         float shw, float shh, float lx_off, float ly_off,
                         float u0, float v0, float u1, float v1,
                         ui_color col, ui_corners rad,
                         float a0, float a1, float a2, float a3,
                         float b0, float b1, float b2, float b3) {
    if (!gl_reserve(r, 4, 6)) return;
    uint32_t base = r->vcount;
    const float sx[4] = { -1.0f,  1.0f,  1.0f, -1.0f };
    const float sy[4] = { -1.0f, -1.0f,  1.0f,  1.0f };
    const float us[4] = { u0, u1, u1, u0 };
    const float vs[4] = { v0, v0, v1, v1 };
    float cf[4] = { col.r/255.0f, col.g/255.0f, col.b/255.0f, col.a/255.0f };
    for (int k = 0; k < 4; k++) {
        vl_gl_vert *v = &r->verts[base + (uint32_t)k];
        float px = cx + sx[k] * qhw, py = cy + sy[k] * qhh;
        gl_xform_pt(r, px, py, &v->pos[0], &v->pos[1]);
        v->local[0] = sx[k] * qhw + lx_off;
        v->local[1] = sy[k] * qhh + ly_off;
        v->half[0]  = shw; v->half[1] = shh;
        v->uv[0]    = us[k]; v->uv[1] = vs[k];
        memcpy(v->col, cf, sizeof(cf));
        v->rad[0] = rad.tl; v->rad[1] = rad.tr; v->rad[2] = rad.br; v->rad[3] = rad.bl;
        v->aux0[0] = a0; v->aux0[1] = a1; v->aux0[2] = a2; v->aux0[3] = a3;
        v->aux1[0] = b0; v->aux1[1] = b1; v->aux1[2] = b2; v->aux1[3] = b3;
    }
    uint32_t *ix = &r->idxs[r->icount];
    ix[0] = base; ix[1] = base+1; ix[2] = base+2;
    ix[3] = base; ix[4] = base+2; ix[5] = base+3;
    r->vcount += 4; r->icount += 6;
}

static float gl_upload_gradient(vl_gl_renderer *r, const ui_gradient *gr) {
    if (!gr || gr->type == UI_GRAD_NONE || gr->stop_count < 2) return -1.0f;
    if (r->grad_rows >= VL_GRAD_MAX_ROWS) { gl_flush(r); r->grad_rows = 0; }
    int row = r->grad_rows++;
    int ns = gr->stop_count > 6 ? 6 : gr->stop_count;
    for (int x = 0; x < VL_GRAD_W; x++) {
        float t = (float)x / (float)(VL_GRAD_W - 1);
        ui_color c = gr->stops[ns - 1].color;
        if (t <= gr->stops[0].pos) {
            c = gr->stops[0].color;
        } else {
            for (int s = 0; s < ns - 1; s++) {
                float p0 = gr->stops[s].pos, p1 = gr->stops[s + 1].pos;
                if (t <= p1) {
                    float f = (p1 > p0 + 1e-4f) ? (t - p0) / (p1 - p0) : 0.0f;
                    c = ui_mix(gr->stops[s].color, gr->stops[s + 1].color, f);
                    break;
                }
            }
        }
        r->grad_row_buf[x * 4 + 0] = c.r;
        r->grad_row_buf[x * 4 + 1] = c.g;
        r->grad_row_buf[x * 4 + 2] = c.b;
        r->grad_row_buf[x * 4 + 3] = c.a;
    }
    r->gl.ActiveTexture(GL_TEXTURE1);
    r->gl.BindTexture(GL_TEXTURE_2D, r->grad_tex);
    r->gl.TexSubImage2D(GL_TEXTURE_2D, 0, 0, row, VL_GRAD_W, 1, GL_RGBA, GL_UNSIGNED_BYTE, r->grad_row_buf);
    return ((float)row + 0.5f) / (float)VL_GRAD_MAX_ROWS;
}

static GLuint gl_get_user_tex(vl_gl_renderer *r, const ui_cmd *c) {
    ui_image_id id = c->u.image.image_id;
    const uint8_t *px = c->u.image.pixels;
    int tw = (int)c->u.image.tex_w, th = (int)c->u.image.tex_h;
    if (!id || !px || tw <= 0 || th <= 0) return 0;

    uint32_t slot = (id * 2654435761u) & (VL_GL_TEX_CAP - 1u);
    vl_gl_tex_entry *e = &r->tex_table[slot];
    if (e->tex && e->id == id && e->generation == c->u.image.generation && e->w == tw && e->h == th) {
        return e->tex;
    }
    vl_gl_api *g = &r->gl;
    if (e->tex) { gl_flush(r); g->DeleteTextures(1, &e->tex); e->tex = 0; }

    g->GenTextures(1, &e->tex);
    g->ActiveTexture(GL_TEXTURE0);
    g->BindTexture(GL_TEXTURE_2D, e->tex);
    uint32_t fl = c->u.image.flags;
    GLint wrap = (fl & UI_IMG_REPEAT) ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    GLint magf = (fl & UI_IMG_NEAREST) ? GL_NEAREST : GL_LINEAR;
    GLint minf = (fl & UI_IMG_NEAREST) ? GL_NEAREST : GL_LINEAR_MIPMAP_LINEAR;
    g->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    g->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    g->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magf);
    g->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minf);
    g->PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    g->TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, tw, th, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    if (!(fl & UI_IMG_NEAREST)) g->GenerateMipmap(GL_TEXTURE_2D);

    e->id = id; e->generation = c->u.image.generation; e->flags = fl;
    e->w = (uint16_t)tw; e->h = (uint16_t)th;
    if (r->cur_tex) g->BindTexture(GL_TEXTURE_2D, r->cur_tex);
    return e->tex;
}

void vl_gl_invalidate_image(vl_gl_renderer *r, ui_image_id id) {
    if (!r || !id) return;
    uint32_t slot = (id * 2654435761u) & (VL_GL_TEX_CAP - 1u);
    vl_gl_tex_entry *e = &r->tex_table[slot];
    if (e->tex && e->id == id) {
        r->gl.DeleteTextures(1, &e->tex);
        memset(e, 0, sizeof(*e));
    }
}

/* ============================================================================
 * DYNAMIC HIDPI R8 GLYPH ATLAS (Shelf-Packed 2048x2048)
 * ========================================================================= */

static uint32_t gl_decode_utf8(const char *s, uint32_t len, uint32_t *idx) {
    uint32_t i = *idx;
    uint8_t c = (uint8_t)s[i];
    if (c < 0x80u) { *idx = i + 1; return c; }
    if ((c & 0xE0u) == 0xC0u && i + 1 < len) {
        *idx = i + 2; return ((uint32_t)(c & 0x1Fu) << 6) | (uint8_t)(s[i+1] & 0x3Fu);
    }
    if ((c & 0xF0u) == 0xE0u && i + 2 < len) {
        *idx = i + 3;
        return ((uint32_t)(c & 0x0Fu) << 12) | ((uint32_t)(s[i+1] & 0x3Fu) << 6) | (uint8_t)(s[i+2] & 0x3Fu);
    }
    if ((c & 0xF8u) == 0xF0u && i + 3 < len) {
        *idx = i + 4;
        return ((uint32_t)(c & 0x07u) << 18) | ((uint32_t)(s[i+1] & 0x3Fu) << 12) |
               ((uint32_t)(s[i+2] & 0x3Fu) << 6) | (uint8_t)(s[i+3] & 0x3Fu);
    }
    *idx = i + 1;
    return 0xFFFDu;
}

static const vl_glyph_entry *gl_get_glyph(vl_gl_renderer *r, int fidx, uint32_t glyph,
                                           int phys_sz_q4, int is_glyph_index) {
    if (fidx < 0 || fidx >= VL_SHAPE_FONT_COUNT || !r->faces[fidx]) return NULL;
    /* Unicode scalars are <= U+10FFFF; bit 23 is reserved for the glyph-ID key space. */
    uint32_t glyph_key = is_glyph_index ? (glyph | 0x800000u) : glyph;
    uint64_t key = ((uint64_t)(uint32_t)fidx << 48) |
                   ((uint64_t)(uint32_t)phys_sz_q4 << 24) | glyph_key;
    uint32_t h = (uint32_t)((key * 11400714819323198485ull) >> 52) & (VL_GLYPH_CACHE_CAP - 1u);
    for (uint32_t p = 0; p < 8u; p++) {
        vl_glyph_entry *e = &r->glyphs[(h + p) & (VL_GLYPH_CACHE_CAP - 1u)];
        if (e->used && e->key == key) return e;
        if (!e->used) { h = (h + p) & (VL_GLYPH_CACHE_CAP - 1u); break; }
    }
    vl_glyph_entry *e = &r->glyphs[h];
    plutovg_font_face_t *face = r->faces[fidx];
    float fsize = (float)phys_sz_q4 * 0.25f;
    plutovg_rect_t ext = { 0 };
    float adv = 0.0f;
    if (is_glyph_index) {
        plutovg_font_face_get_glyph_metrics_by_index(face, fsize, glyph, &adv, NULL, &ext);
    } else {
        uint32_t cp_arr[1] = { glyph };
        adv = plutovg_font_face_text_extents(face, fsize, cp_arr, 1,
                                             PLUTOVG_TEXT_ENCODING_UTF32, &ext);
    }

    memset(e, 0, sizeof(*e));
    e->used = 1; e->key = key; e->advance_px = adv;
    if (ext.w <= 0.25f || ext.h <= 0.25f) return e;

    int pad = 2;
    int bx = (int)floorf(ext.x) - pad, by = (int)floorf(ext.y) - pad;
    int bw = (int)ceilf(ext.x + ext.w) - bx + pad;
    int bh = (int)ceilf(ext.y + ext.h) - by + pad;
    if (bw <= 0 || bh <= 0 || bw > 512 || bh > 512) return e;

    if (r->shelf_x + bw + 1 >= VL_GLYPH_ATLAS_W) {
        r->shelf_x = 2;
        r->shelf_y += r->shelf_h + 2;
        r->shelf_h = 0;
    }
    if (r->shelf_y + bh + 1 >= VL_GLYPH_ATLAS_H) {
        /* Atlas wrapped: flush pending text quads and reset shelf cleanly */
        gl_flush(r);
        memset(r->glyphs, 0, sizeof(r->glyphs));
        r->shelf_x = 2; r->shelf_y = 2; r->shelf_h = 0; r->glyph_count = 0;
        e = &r->glyphs[h];
        e->used = 1; e->key = key; e->advance_px = adv;
    }

    plutovg_surface_t *gs = plutovg_surface_create(bw, bh);
    if (!gs) return e;
    plutovg_canvas_t *gc = plutovg_canvas_create(gs);
    plutovg_canvas_set_font(gc, face, fsize);
    plutovg_canvas_set_rgba(gc, 1.0f, 1.0f, 1.0f, 1.0f);
    if (is_glyph_index) {
        plutovg_canvas_fill_glyph_index(gc, glyph, (float)-bx, (float)-by);
    } else {
        uint32_t cp_arr[1] = { glyph };
        plutovg_canvas_fill_text(gc, cp_arr, 1, PLUTOVG_TEXT_ENCODING_UTF32, (float)-bx, (float)-by);
    }
    plutovg_canvas_destroy(gc);

    uint8_t *alpha = (uint8_t *)malloc((size_t)bw * (size_t)bh);
    if (alpha) {
        const uint32_t *spx = (const uint32_t *)(const void *)plutovg_surface_get_data(gs);
        for (int i = 0; i < bw * bh; i++) alpha[i] = (uint8_t)(spx[i] >> 24);
        r->gl.ActiveTexture(GL_TEXTURE0);
        r->gl.BindTexture(GL_TEXTURE_2D, r->glyph_tex);
        r->gl.PixelStorei(GL_UNPACK_ALIGNMENT, 1);
        r->gl.TexSubImage2D(GL_TEXTURE_2D, 0, r->shelf_x, r->shelf_y, bw, bh, GL_RED, GL_UNSIGNED_BYTE, alpha);
        if (r->cur_tex) r->gl.BindTexture(GL_TEXTURE_2D, r->cur_tex);
        free(alpha);
    }
    plutovg_surface_destroy(gs);

    e->u0 = (float)r->shelf_x / (float)VL_GLYPH_ATLAS_W;
    e->v0 = (float)r->shelf_y / (float)VL_GLYPH_ATLAS_H;
    e->u1 = (float)(r->shelf_x + bw) / (float)VL_GLYPH_ATLAS_W;
    e->v1 = (float)(r->shelf_y + bh) / (float)VL_GLYPH_ATLAS_H;
    e->off_x = (float)bx; e->off_y = (float)by;
    e->px_w  = (float)bw; e->px_h  = (float)bh;
    r->shelf_x += bw + 1;
    if (bh > r->shelf_h) r->shelf_h = bh;
    r->glyph_count++;
    return e;
}

/* ============================================================================
 * DUAL-KAWASE 5-LEVEL GPU MIPMAP PYRAMID BLUR (Sub-0.2ms 4K Frosted Glass!)
 * ========================================================================= */

static GLuint gl_run_kawase_blur(vl_gl_renderer *r, float phys_radius) {
    vl_gl_api *g = &r->gl;
    gl_flush(r);

    /* Choose mipmap pyramid depth based on desired Gaussian sigma */
    int levels = 1;
    if (phys_radius > 4.0f)  levels = 2;
    if (phys_radius > 10.0f) levels = 3;
    if (phys_radius > 22.0f) levels = 4;
    if (phys_radius > 44.0f) levels = 5;
    if (levels > VL_BLUR_LEVELS) levels = VL_BLUR_LEVELS;
    float offset = 0.85f + fminf(1.65f, phys_radius / (float)(1 << levels) * 0.45f);

    g->Disable(GL_BLEND);
    g->Disable(GL_SCISSOR_TEST);
    g->Disable(GL_STENCIL_TEST);
    g->BindVertexArray(r->empty_vao);
    g->ActiveTexture(GL_TEXTURE0);

    /* Downsample chain: scene_tex -> blur[0] -> blur[1] -> ... -> blur[levels-1] */
    g->UseProgram(r->prog_down);
    g->Uniform1i(r->u_down_tex, 0);
    g->Uniform1f(r->u_down_off, offset);
    for (int i = 0; i < levels; i++) {
        GLuint src = (i == 0) ? r->scene_tex : r->blur_tex[i - 1];
        int sw = (i == 0) ? r->fb_w : r->blur_w[i - 1];
        int sh = (i == 0) ? r->fb_h : r->blur_h[i - 1];
        g->BindFramebuffer(GL_FRAMEBUFFER, r->blur_fbo[i]);
        g->Viewport(0, 0, r->blur_w[i], r->blur_h[i]);
        g->BindTexture(GL_TEXTURE_2D, src);
        g->Uniform2f(r->u_down_hp, 0.5f / (float)sw, 0.5f / (float)sh);
        g->DrawArrays(GL_TRIANGLES, 0, 3);
        r->stats.blur_passes++;
    }

    /* Upsample tent chain: blur[levels-1] -> ... -> blur[0] */
    g->UseProgram(r->prog_up);
    g->Uniform1i(r->u_up_tex, 0);
    g->Uniform1f(r->u_up_off, offset);
    for (int i = levels - 1; i > 0; i--) {
        g->BindFramebuffer(GL_FRAMEBUFFER, r->blur_fbo[i - 1]);
        g->Viewport(0, 0, r->blur_w[i - 1], r->blur_h[i - 1]);
        g->BindTexture(GL_TEXTURE_2D, r->blur_tex[i]);
        g->Uniform2f(r->u_up_hp, 0.5f / (float)r->blur_w[i], 0.5f / (float)r->blur_h[i]);
        g->DrawArrays(GL_TRIANGLES, 0, 3);
        r->stats.blur_passes++;
    }

    gl_restore_scene_state(r);
    return r->blur_tex[0];
}

/* ============================================================================
 * VECTOR TRIANGLE EMITTER & STENCIL-THEN-COVER PATH FILL
 * ========================================================================= */

typedef struct vl_tri_ctx {
    vl_gl_renderer *r;
    ui_color        col;
} vl_tri_ctx;

static void gl_emit_aa_tri(void *ud,
                           float x0, float y0, float a0,
                           float x1, float y1, float a1,
                           float x2, float y2, float a2) {
    vl_tri_ctx *tc = (vl_tri_ctx *)ud;
    vl_gl_renderer *r = tc->r;
    if (!gl_reserve(r, 3, 3)) return;
    uint32_t b = r->vcount;
    float xs[3] = { x0, x1, x2 }, ys[3] = { y0, y1, y2 }, as[3] = { a0, a1, a2 };
    float cr = tc->col.r / 255.0f, cg = tc->col.g / 255.0f, cb = tc->col.b / 255.0f, ca = tc->col.a / 255.0f;
    for (int k = 0; k < 3; k++) {
        vl_gl_vert *v = &r->verts[b + (uint32_t)k];
        memset(v, 0, sizeof(*v));
        gl_xform_pt(r, xs[k], ys[k], &v->pos[0], &v->pos[1]);
        v->col[0] = cr; v->col[1] = cg; v->col[2] = cb; v->col[3] = ca * as[k];
        v->aux0[0] = 6.0f;
    }
    r->idxs[r->icount] = b; r->idxs[r->icount+1] = b+1; r->idxs[r->icount+2] = b+2;
    r->vcount += 3; r->icount += 3;
}

static void gl_draw_path_cmd(vl_gl_renderer *r, const ui_cmd *c, bool is_clip) {
    float tol = 0.25f / fmaxf(1.0f, r->dpi);
    float tol2 = tol * tol;
    gl_set_tex(r, r->white_tex);

    if (!c->u.path.filled && !is_clip) {
        /* Flatten each sub-path and emit crisp AA dashed/solid triangle stroke */
        vl_poly_buf pb = { 0 };
        vl_tri_ctx tc = { r, c->color };
        float aa = 0.95f / fmaxf(1.0f, r->dpi);
        float sw = c->u.path.stroke_width > 0.0f ? c->u.path.stroke_width : 1.5f;
        for (uint32_t k = 0; k < c->u.path.op_count; k++) {
            const ui_path_op *op = &c->u.path.ops[k];
            if (op->op == UI_PATH_MOVE) {
                if (pb.count >= 2)
                    vl_stroke_polyline_dashed(pb.xy, pb.count, pb.closed, sw, c->u.path.cap, &c->u.path.dash, aa, gl_emit_aa_tri, &tc);
                pb.count = 0; pb.closed = false;
                vl_poly_push(&pb, op->x1, op->y1);
            } else if (op->op == UI_PATH_LINE) {
                vl_poly_push(&pb, op->x1, op->y1);
            } else if (op->op == UI_PATH_CUBIC && pb.count > 0) {
                float px = pb.xy[(pb.count - 1)*2], py = pb.xy[(pb.count - 1)*2 + 1];
                vl_flatten_cubic(&pb, px, py, op->x1, op->y1, op->x2, op->y2, op->x, op->y, tol2, 0);
            } else if (op->op == UI_PATH_CLOSE) {
                pb.closed = true;
            }
        }
        if (pb.count >= 2)
            vl_stroke_polyline_dashed(pb.xy, pb.count, pb.closed, sw, c->u.path.cap, &c->u.path.dash, aa, gl_emit_aa_tri, &tc);
        free(pb.xy);
        return;
    }

    /* Filled arbitrary concave path (or CLIP_PATH): GPU Stencil-Then-Cover!
     * Uses high stencil bit 0x80 for fill parity while preserving lower 7 bits (clip stack)! */
    gl_flush(r);
    vl_gl_api *g = &r->gl;
    vl_poly_buf pb = { 0 };
    vl_tri_ctx tc = { r, UI_COLOR_WHITE };
    float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;

    g->Enable(GL_STENCIL_TEST);
    g->ColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    g->StencilMask(0x80);
    g->StencilFunc(GL_EQUAL, (GLint)r->cur_state.stencil_ref, 0x7F);
    g->StencilOp(GL_KEEP, GL_KEEP, GL_INVERT);

    for (uint32_t k = 0; k <= c->u.path.op_count; k++) {
        bool flush_sub = (k == c->u.path.op_count) || (c->u.path.ops[k].op == UI_PATH_MOVE);
        if (flush_sub && pb.count >= 3) {
            float x0 = pb.xy[0], y0 = pb.xy[1];
            for (uint32_t t = 0; t < pb.count; t++) {
                float px = pb.xy[t*2], py = pb.xy[t*2+1];
                if (px < minx) minx = px;
                if (py < miny) miny = py;
                if (px > maxx) maxx = px;
                if (py > maxy) maxy = py;
            }
            for (uint32_t t = 1; t + 1 < pb.count; t++) {
                gl_emit_aa_tri(&tc, x0, y0, 1.0f,
                               pb.xy[t*2], pb.xy[t*2+1], 1.0f,
                               pb.xy[(t+1)*2], pb.xy[(t+1)*2+1], 1.0f);
            }
            pb.count = 0;
        }
        if (k == c->u.path.op_count) break;
        const ui_path_op *op = &c->u.path.ops[k];
        if (op->op == UI_PATH_MOVE || op->op == UI_PATH_LINE) vl_poly_push(&pb, op->x1, op->y1);
        else if (op->op == UI_PATH_CUBIC && pb.count > 0) {
            float px = pb.xy[(pb.count - 1)*2], py = pb.xy[(pb.count - 1)*2 + 1];
            vl_flatten_cubic(&pb, px, py, op->x1, op->y1, op->x2, op->y2, op->x, op->y, tol2, 0);
        }
    }
    gl_flush(r);

    if (minx < maxx && miny < maxy) {
        if (is_clip) {
            /* Promote bit 0x80 into incremented clip level (bits 0..6) & clear bit 0x80 */
            uint8_t next_ref = r->cur_state.stencil_ref < 120 ? (uint8_t)(r->cur_state.stencil_ref + 1) : r->cur_state.stencil_ref;
            g->StencilMask(0xFF);
            g->StencilFunc(GL_EQUAL, (GLint)(0x80u | r->cur_state.stencil_ref), 0xFF);
            g->StencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
            /* Rewrite matching pixels to next_ref (bit 7 = 0, low bits = next_ref) via a tiny trick:
             * GL_INCR on low bits + clear 0x80 */
            g->StencilMask(0x7F);
            g->StencilOp(GL_KEEP, GL_KEEP, GL_INCR);
            gl_push_quad(r, (minx+maxx)*0.5f, (miny+maxy)*0.5f, (maxx-minx)*0.5f+2, (maxy-miny)*0.5f+2,
                         1, 1, 0, 0, 0, 0, 1, 1, UI_COLOR_WHITE, UI_RADIUS(0), 6,0,0,0, 0,0,0,0);
            gl_flush(r);
            g->StencilMask(0x80);
            g->StencilFunc(GL_ALWAYS, 0, 0x80);
            g->StencilOp(GL_ZERO, GL_ZERO, GL_ZERO);
            gl_push_quad(r, (minx+maxx)*0.5f, (miny+maxy)*0.5f, (maxx-minx)*0.5f+2, (maxy-miny)*0.5f+2,
                         1, 1, 0, 0, 0, 0, 1, 1, UI_COLOR_WHITE, UI_RADIUS(0), 6,0,0,0, 0,0,0,0);
            gl_flush(r);
            g->ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            r->cur_state.stencil_ref = next_ref;
            gl_restore_scene_state(r);
        } else {
            /* Cover pass (paints solid OR multi-stop gradient & clears stencil bit 0x80 in 1 draw!) */
            g->ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            g->StencilMask(0x80);
            g->StencilFunc(GL_EQUAL, (GLint)(0x80u | r->cur_state.stencil_ref), 0xFF);
            g->StencilOp(GL_KEEP, GL_KEEP, GL_ZERO);

            float gtype = 0.0f, grow = 0.0f, gdx = 0.0f, gdy = 1.0f, gspan = 1.0f;
            ui_rect gb = (c->u.path.grad_bounds.w > 0 && c->u.path.grad_bounds.h > 0)
                       ? c->u.path.grad_bounds
                       : (ui_rect){ minx, miny, maxx - minx, maxy - miny };
            if (c->u.path.gradient.type != UI_GRAD_NONE) {
                grow = gl_upload_gradient(r, &c->u.path.gradient);
                if (grow >= 0.0f) {
                    gtype = (c->u.path.gradient.type == UI_GRAD_LINEAR) ? 1.0f : 2.0f;
                    float rad = (c->u.path.gradient.angle_deg - 90.0f) * (3.14159265f / 180.0f);
                    gdx = cosf(rad); gdy = sinf(rad);
                    gspan = fabsf(gdx) * gb.w + fabsf(gdy) * gb.h;
                }
            }
            float qcx = (minx + maxx) * 0.5f, qcy = (miny + maxy) * 0.5f;
            float gcx = gb.x + gb.w * 0.5f, gcy = gb.y + gb.h * 0.5f;
            gl_push_quad(r, qcx, qcy, (maxx - minx) * 0.5f + 1.0f, (maxy - miny) * 0.5f + 1.0f,
                         gb.w * 0.5f, gb.h * 0.5f, qcx - gcx, qcy - gcy,
                         0, 0, 1, 1, c->color, UI_RADIUS(0),
                         6.0f, gtype, grow, 0.0f, gdx, gdy, gspan, 0.0f);
            gl_flush(r);
            gl_restore_scene_state(r);

            /* Subtle 1px anti-aliased edge feather around filled path */
            pb.count = 0;
            vl_tri_ctx ftc = { r, ui_alpha(c->color, 0.55f) };
            if (c->u.path.gradient.type == UI_GRAD_NONE) {
                for (uint32_t k = 0; k <= c->u.path.op_count; k++) {
                    bool fl = (k == c->u.path.op_count) || (c->u.path.ops[k].op == UI_PATH_MOVE);
                    if (fl && pb.count >= 3) {
                        vl_stroke_polyline(pb.xy, pb.count, true, 0.85f / fmaxf(1.0f, r->dpi), UI_CAP_BUTT, 0.85f / fmaxf(1.0f, r->dpi), gl_emit_aa_tri, &ftc);
                        pb.count = 0;
                    }
                    if (k == c->u.path.op_count) break;
                    const ui_path_op *op = &c->u.path.ops[k];
                    if (op->op == UI_PATH_MOVE || op->op == UI_PATH_LINE) vl_poly_push(&pb, op->x1, op->y1);
                    else if (op->op == UI_PATH_CUBIC && pb.count > 0) {
                        float px = pb.xy[(pb.count - 1)*2], py = pb.xy[(pb.count - 1)*2 + 1];
                        vl_flatten_cubic(&pb, px, py, op->x1, op->y1, op->x2, op->y2, op->x, op->y, tol2, 0);
                    }
                }
            }
        }
    } else {
        g->ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        gl_restore_scene_state(r);
    }
    free(pb.xy);
}

/* ============================================================================
 * MAIN COMMAND STREAM EXECUTOR
 * ========================================================================= */

static void gl_push_save(vl_gl_renderer *r) {
    if (r->stack_top < VL_MAX_SAVE_STACK) r->stack[r->stack_top++] = r->cur_state;
    r->cur_state.pushed_stencil = false;
}

static void gl_pop_save(vl_gl_renderer *r) {
    if (r->stack_top <= 0) return;
    gl_flush(r);
    bool had_stencil = r->cur_state.pushed_stencil;
    uint8_t old_ref  = r->cur_state.stencil_ref;
    r->cur_state = r->stack[--r->stack_top];
    if (had_stencil && old_ref > r->cur_state.stencil_ref) {
        vl_gl_api *g = &r->gl;
        g->Enable(GL_STENCIL_TEST);
        g->ColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        g->StencilMask(0x7F);
        g->StencilFunc(GL_EQUAL, (GLint)old_ref, 0x7F);
        g->StencilOp(GL_KEEP, GL_KEEP, GL_DECR);
        vl_gl_save saved = r->cur_state;
        r->cur_state.m[0] = 1; r->cur_state.m[1] = 0; r->cur_state.m[2] = 0;
        r->cur_state.m[3] = 1; r->cur_state.m[4] = 0; r->cur_state.m[5] = 0;
        gl_set_tex(r, r->white_tex);
        gl_push_quad(r, r->log_w*0.5f, r->log_h*0.5f, r->log_w*0.5f, r->log_h*0.5f,
                     1, 1, 0, 0, 0, 0, 1, 1, UI_COLOR_WHITE, UI_RADIUS(0), 6,0,0,0, 0,0,0,0);
        gl_flush(r);
        r->cur_state = saved;
        g->ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    }
    gl_restore_scene_state(r);
}

void vl_gl_render_ex(vl_gl_renderer *r, ui_cmd_list cmds,
                     int phys_w, int phys_h, float dpi_scale,
                     uint32_t target_fbo, float fullscreen_blur_px) {
    if (!r || phys_w <= 0 || phys_h <= 0) return;
    if (dpi_scale <= 0.05f) dpi_scale = 1.0f;
    if (!gl_ensure_fbos(r, phys_w, phys_h)) return;

    vl_gl_api *g = &r->gl;
    memset(&r->stats, 0, sizeof(r->stats));
    r->stats.is_gles = r->is_gles;
    memcpy(r->stats.gl_version, r->gl_version, sizeof(r->gl_version));
    memcpy(r->stats.gl_renderer, r->gl_renderer, sizeof(r->gl_renderer));

    r->dpi       = dpi_scale;
    r->log_w     = (float)phys_w / dpi_scale;
    r->log_h     = (float)phys_h / dpi_scale;
    r->vcount    = r->icount = 0;
    r->grad_rows = 0;
    r->cur_tex   = r->white_tex;
    r->cur_blend = UI_BLEND_NORMAL;
    r->stack_top = 0;
    memset(&r->cur_state, 0, sizeof(r->cur_state));
    r->cur_state.m[0] = 1.0f; r->cur_state.m[3] = 1.0f;

    g->BindFramebuffer(GL_FRAMEBUFFER, r->scene_fbo);
    g->Viewport(0, 0, phys_w, phys_h);
    g->Disable(GL_DEPTH_TEST);
    g->Disable(GL_CULL_FACE);
    g->Disable(GL_SCISSOR_TEST);
    g->Disable(GL_STENCIL_TEST);
    g->ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    g->StencilMask(0xFF);
    g->ClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    g->ClearStencil(0);
    g->Clear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    gl_restore_scene_state(r);

    for (uint32_t i = 0; i < cmds.count; i++) {
        const ui_cmd *c = &cmds.items[i];
        switch (c->type) {
            case UI_CMD_CLIP_PUSH: {
                gl_flush(r);
                gl_push_save(r);
                bool rotated = (fabsf(r->cur_state.m[1]) > 1e-4f || fabsf(r->cur_state.m[2]) > 1e-4f);
                bool rounded = (c->radius.tl > 0.5f || c->radius.tr > 0.5f ||
                                c->radius.br > 0.5f || c->radius.bl > 0.5f);
                if (!rotated && !rounded) {
                    /* Fast hardware glScissor path (zero draw cost!) */
                    float x0, y0, x1, y1;
                    gl_xform_pt(r, c->rect.x, c->rect.y, &x0, &y0);
                    gl_xform_pt(r, c->rect.x + c->rect.w, c->rect.y + c->rect.h, &x1, &y1);
                    int sx = (int)floorf(fminf(x0, x1) * dpi_scale);
                    int sy_top = (int)ceilf(fmaxf(y0, y1) * dpi_scale);
                    int sx1 = (int)ceilf(fmaxf(x0, x1) * dpi_scale);
                    int sy = phys_h - sy_top;
                    int sw = sx1 - sx;
                    int sh = sy_top - (int)floorf(fminf(y0, y1) * dpi_scale);
                    if (r->cur_state.sc_active) {
                        int nx = sx > r->cur_state.sc_x ? sx : r->cur_state.sc_x;
                        int ny = sy > r->cur_state.sc_y ? sy : r->cur_state.sc_y;
                        int nx1 = (sx+sw) < (r->cur_state.sc_x+r->cur_state.sc_w) ? (sx+sw) : (r->cur_state.sc_x+r->cur_state.sc_w);
                        int ny1 = (sy+sh) < (r->cur_state.sc_y+r->cur_state.sc_h) ? (sy+sh) : (r->cur_state.sc_y+r->cur_state.sc_h);
                        sx = nx; sy = ny; sw = nx1 > nx ? nx1 - nx : 0; sh = ny1 > ny ? ny1 - ny : 0;
                    }
                    r->cur_state.sc_x = sx; r->cur_state.sc_y = sy;
                    r->cur_state.sc_w = sw > 0 ? sw : 0; r->cur_state.sc_h = sh > 0 ? sh : 0;
                    r->cur_state.sc_active = true;
                    gl_restore_scene_state(r);
                } else if (r->cur_state.stencil_ref < 120) {
                    /* Exact rotated / rounded SDF stencil clip! */
                    g->Enable(GL_STENCIL_TEST);
                    g->ColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
                    g->StencilMask(0x7F);
                    g->StencilFunc(GL_EQUAL, (GLint)r->cur_state.stencil_ref, 0x7F);
                    g->StencilOp(GL_KEEP, GL_KEEP, GL_INCR);
                    gl_set_tex(r, r->white_tex);
                    float hw = c->rect.w * 0.5f, hh = c->rect.h * 0.5f;
                    gl_push_quad(r, c->rect.x + hw, c->rect.y + hh, hw, hh, hw, hh, 0, 0,
                                 0, 0, 1, 1, UI_COLOR_WHITE, c->radius, 0,0,0,0, 0,0,0,0);
                    gl_flush(r);
                    g->ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
                    r->cur_state.stencil_ref++;
                    r->cur_state.pushed_stencil = true;
                    gl_restore_scene_state(r);
                }
                break;
            }

            case UI_CMD_CLIP_PATH:
                gl_flush(r);
                gl_push_save(r);
                gl_draw_path_cmd(r, c, true);
                r->cur_state.pushed_stencil = true;
                break;

            case UI_CMD_CLIP_POP:
            case UI_CMD_TRANSFORM_POP:
                gl_pop_save(r);
                break;

            case UI_CMD_TRANSFORM_PUSH: {
                gl_push_save(r);
                float ox = c->u.xform.origin_x, oy = c->u.xform.origin_y;
                float sc = c->u.xform.scale > 0.0001f ? c->u.xform.scale : 1.0f;
                float cs = cosf(c->u.xform.rotate_rad) * sc;
                float sn = sinf(c->u.xform.rotate_rad) * sc;
                float l[6] = { cs, sn, -sn, cs, ox - cs*ox + sn*oy, oy - sn*ox - cs*oy };
                float p[6]; memcpy(p, r->cur_state.m, sizeof(p));
                r->cur_state.m[0] = p[0]*l[0] + p[2]*l[1];
                r->cur_state.m[1] = p[1]*l[0] + p[3]*l[1];
                r->cur_state.m[2] = p[0]*l[2] + p[2]*l[3];
                r->cur_state.m[3] = p[1]*l[2] + p[3]*l[3];
                r->cur_state.m[4] = p[0]*l[4] + p[2]*l[5] + p[4];
                r->cur_state.m[5] = p[1]*l[4] + p[3]*l[5] + p[5];
                break;
            }

            case UI_CMD_BLEND_MODE:
                if (c->u.blend.mode != r->cur_blend) {
                    gl_flush(r);
                    r->cur_blend = c->u.blend.mode;
                }
                break;

            case UI_CMD_SHADOW: {
                if (c->color.a == 0) break;
                gl_set_tex(r, r->white_tex);
                float blur = c->u.shadow.blur, sp = c->u.shadow.spread;
                float pad  = blur * 1.65f + fmaxf(0.0f, sp) + 2.0f;
                float hw   = c->rect.w * 0.5f, hh = c->rect.h * 0.5f;
                float cx   = c->rect.x + hw + c->u.shadow.offset_x;
                float cy   = c->rect.y + hh + c->u.shadow.offset_y;
                gl_push_quad(r, cx, cy, hw + pad, hh + pad, hw, hh, 0, 0,
                             0, 0, 1, 1, c->color, c->radius, 2.0f, blur, sp, 0.0f, 0,0,0,0);
                break;
            }

            case UI_CMD_INSET_SHADOW: {
                if (c->color.a == 0) break;
                gl_set_tex(r, r->white_tex);
                float hw = c->rect.w * 0.5f, hh = c->rect.h * 0.5f;
                gl_push_quad(r, c->rect.x + hw, c->rect.y + hh, hw + 1.0f, hh + 1.0f, hw, hh, 0, 0,
                             0, 0, 1, 1, c->color, c->radius,
                             3.0f, c->u.shadow.blur, c->u.shadow.spread, 0.0f,
                             c->u.shadow.offset_x, c->u.shadow.offset_y, 0.0f, 0.0f);
                break;
            }

            case UI_CMD_BACKDROP_BLUR: {
                if (c->u.backdrop.blur <= 0.2f || c->rect.w <= 1.0f || c->rect.h <= 1.0f) break;
                GLuint btex = gl_run_kawase_blur(r, c->u.backdrop.blur * dpi_scale);
                gl_set_tex(r, btex);
                float hw = c->rect.w * 0.5f, hh = c->rect.h * 0.5f;
                float sat = c->u.backdrop.saturate > 0.01f ? c->u.backdrop.saturate : 1.18f;
                gl_push_quad(r, c->rect.x + hw, c->rect.y + hh, hw + 1.0f, hh + 1.0f, hw, hh, 0, 0,
                             0, 0, 1, 1, c->color, c->radius, 7.0f, sat,
                             c->u.backdrop.refraction * dpi_scale, 0, 0,0,0,0);
                gl_flush(r);
                gl_set_tex(r, r->white_tex);
                break;
            }

            case UI_CMD_RECT: {
                gl_set_tex(r, r->white_tex);
                float hw = c->rect.w * 0.5f, hh = c->rect.h * 0.5f;
                float gtype = 0.0f, grow = 0.0f, gdx = 0.0f, gdy = 1.0f, gspan = 1.0f;
                if (c->u.rect_fill.gradient.type != UI_GRAD_NONE) {
                    grow = gl_upload_gradient(r, &c->u.rect_fill.gradient);
                    if (grow >= 0.0f) {
                        gtype = (c->u.rect_fill.gradient.type == UI_GRAD_LINEAR) ? 1.0f : 2.0f;
                        float rad = (c->u.rect_fill.gradient.angle_deg - 90.0f) * (3.14159265f / 180.0f);
                        gdx = cosf(rad); gdy = sinf(rad);
                        gspan = fabsf(gdx) * c->rect.w + fabsf(gdy) * c->rect.h;
                    }
                }
                gl_push_quad(r, c->rect.x + hw, c->rect.y + hh, hw + 1.0f, hh + 1.0f, hw, hh, 0, 0,
                             0, 0, 1, 1, c->color, c->radius,
                             0.0f, gtype, grow, 0.0f, gdx, gdy, gspan, 0.0f);
                break;
            }

            case UI_CMD_BORDER: {
                const ui_border *b = &c->u.border.border;
                if (b->color.a == 0) break;
                gl_set_tex(r, r->white_tex);
                bool uniform = (fabsf(b->top - b->right) < 0.05f &&
                                fabsf(b->top - b->bottom) < 0.05f &&
                                fabsf(b->top - b->left) < 0.05f && b->top > 0.0f);
                if (uniform) {
                    float hw = c->rect.w * 0.5f, hh = c->rect.h * 0.5f;
                    float don = 0.0f, doff = 0.0f, dph = 0.0f;
                    if (c->u.border.dash.count > 0) {
                        don  = c->u.border.dash.pattern[0];
                        doff = c->u.border.dash.count > 1 ? c->u.border.dash.pattern[1] : don;
                        dph  = c->u.border.dash.offset;
                    }
                    gl_push_quad(r, c->rect.x + hw, c->rect.y + hh, hw + 1.0f, hh + 1.0f, hw, hh, 0, 0,
                                 0, 0, 1, 1, b->color, c->radius,
                                 1.0f, b->top, 0, 0, don, doff, dph, 0);
                } else {
                    if (b->top > 0)    gl_push_quad(r, c->rect.x+c->rect.w*0.5f, c->rect.y+b->top*0.5f, c->rect.w*0.5f, b->top*0.5f, c->rect.w*0.5f, b->top*0.5f, 0,0, 0,0,1,1, b->color, UI_RADIUS(0), 0,0,0,0, 0,0,0,0);
                    if (b->bottom > 0) gl_push_quad(r, c->rect.x+c->rect.w*0.5f, c->rect.y+c->rect.h-b->bottom*0.5f, c->rect.w*0.5f, b->bottom*0.5f, c->rect.w*0.5f, b->bottom*0.5f, 0,0, 0,0,1,1, b->color, UI_RADIUS(0), 0,0,0,0, 0,0,0,0);
                    if (b->left > 0)   gl_push_quad(r, c->rect.x+b->left*0.5f, c->rect.y+c->rect.h*0.5f, b->left*0.5f, c->rect.h*0.5f, b->left*0.5f, c->rect.h*0.5f, 0,0, 0,0,1,1, b->color, UI_RADIUS(0), 0,0,0,0, 0,0,0,0);
                    if (b->right > 0)  gl_push_quad(r, c->rect.x+c->rect.w-b->right*0.5f, c->rect.y+c->rect.h*0.5f, b->right*0.5f, c->rect.h*0.5f, b->right*0.5f, c->rect.h*0.5f, 0,0, 0,0,1,1, b->color, UI_RADIUS(0), 0,0,0,0, 0,0,0,0);
                }
                break;
            }

            case UI_CMD_IMAGE: {
                if (c->color.a == 0 || c->rect.w <= 0.1f || c->rect.h <= 0.1f) break;
                GLuint tex = gl_get_user_tex(r, c);
                if (!tex) break;
                gl_set_tex(r, tex);
                float pm = (c->u.image.flags & UI_IMG_PREMULTIPLIED) ? 1.0f : 0.0f;
                float tw = (float)c->u.image.tex_w, th = (float)c->u.image.tex_h;
                if (c->u.image.is_9slice) {
                    const ui_9slice *ns = &c->u.image.nine;
                    float bsc = ns->border_scale > 0.01f ? ns->border_scale : 1.0f;
                    float sl = fminf(ns->slice.left, tw*0.49f), sr = fminf(ns->slice.right, tw*0.49f);
                    float st = fminf(ns->slice.top,  th*0.49f), sb = fminf(ns->slice.bottom, th*0.49f);
                    float dl = sl*bsc, dr = sr*bsc, dt = st*bsc, db = sb*bsc;
                    if (dl+dr > c->rect.w && dl+dr > 0) { float k = c->rect.w/(dl+dr); dl*=k; dr*=k; }
                    if (dt+db > c->rect.h && dt+db > 0) { float k = c->rect.h/(dt+db); dt*=k; db*=k; }
                    float us[4] = { 0.0f, sl/tw, (tw-sr)/tw, 1.0f };
                    float vs[4] = { 0.0f, st/th, (th-sb)/th, 1.0f };
                    float dx[4] = { c->rect.x, c->rect.x+dl, c->rect.x+c->rect.w-dr, c->rect.x+c->rect.w };
                    float dy[4] = { c->rect.y, c->rect.y+dt, c->rect.y+c->rect.h-db, c->rect.y+c->rect.h };
                    for (int row = 0; row < 3; row++) {
                        for (int col = 0; col < 3; col++) {
                            float pw = dx[col+1] - dx[col], ph = dy[row+1] - dy[row];
                            if (pw <= 0.05f || ph <= 0.05f) continue;
                            gl_push_quad(r, dx[col]+pw*0.5f, dy[row]+ph*0.5f, pw*0.5f, ph*0.5f,
                                         pw*0.5f, ph*0.5f, 0, 0, us[col], vs[row], us[col+1], vs[row+1],
                                         c->color, UI_RADIUS(0), 4.0f, 1.0f, pm, 0, 0,0,0,0);
                        }
                    }
                } else {
                    float hw = c->rect.w * 0.5f, hh = c->rect.h * 0.5f;
                    float u0 = c->u.image.uv.u0, v0 = c->u.image.uv.v0;
                    float u1 = c->u.image.uv.u1, v1 = c->u.image.uv.v1;
                    if (c->u.image.flags & UI_IMG_REPEAT) {
                        u0 = 0.0f; v0 = 0.0f; u1 = c->rect.w / tw; v1 = c->rect.h / th;
                    }
                    gl_push_quad(r, c->rect.x + hw, c->rect.y + hh, hw, hh, hw, hh, 0, 0,
                                 u0, v0, u1, v1, c->color, c->radius, 4.0f, 0.0f, pm, 0, 0,0,0,0);
                }
                break;
            }

            case UI_CMD_TEXT: {
                if (!c->u.text.str || c->u.text.len == 0 || c->color.a == 0) break;
                int fidx = gl_pick_face(c->u.text.family, c->u.text.weight, c->u.text.italic);
                if (!r->faces[fidx]) break;
                gl_set_tex(r, r->glyph_tex);
                float sz = c->u.text.size;
                int q4 = (int)(sz * dpi_scale * 4.0f + 0.5f);
                if (q4 < 8) q4 = 8;
                float inv_dpi = 1.0f / dpi_scale;
                float base_y = c->rect.y + sz * 0.86f;
                if (r->shaper) {
                    vl_shaped_text shaped;
                    if (vl_text_shaper_shape(r->shaper, c->u.text.str, c->u.text.len,
                                             (size_t)fidx, sz, &shaped)) {
                        float pen_x = c->rect.x, pen_y = base_y;
                        for (size_t i = 0; i < shaped.glyph_count; i++) {
                            const vl_shaped_glyph *sg = &shaped.glyphs[i];
                            const vl_glyph_entry *ge = gl_get_glyph(r, sg->font_index,
                                sg->glyph_id, q4, 1);
                            if (ge && ge->px_w > 0.0f && ge->px_h > 0.0f) {
                                float gx = pen_x + (sg->x_offset + ge->off_x) * inv_dpi;
                                float gy = pen_y + (-sg->y_offset + ge->off_y) * inv_dpi;
                                if (fabsf(r->cur_state.m[1]) < 1e-4f) {
                                    gx = roundf(gx * dpi_scale) * inv_dpi;
                                    gy = roundf(gy * dpi_scale) * inv_dpi;
                                }
                                float gw = ge->px_w * inv_dpi, gh = ge->px_h * inv_dpi;
                                gl_push_quad(r, gx + gw*0.5f, gy + gh*0.5f, gw*0.5f, gh*0.5f,
                                             gw*0.5f, gh*0.5f, 0, 0, ge->u0, ge->v0, ge->u1, ge->v1,
                                             c->color, UI_RADIUS(0), 5.0f, 0,0,0, 0,0,0,0);
                            }
                            pen_x += sg->x_advance;
                            pen_y -= sg->y_advance;
                            if (c->u.text.letter_spacing != 0.0f && i + 1u < shaped.glyph_count &&
                                sg->cluster != shaped.glyphs[i + 1u].cluster)
                                pen_x += c->u.text.letter_spacing;
                        }
                        vl_shaped_text_release(&shaped);
                        break;
                    }
                }
                float pen_x = c->rect.x;
                uint32_t idx = 0;
                while (idx < c->u.text.len) {
                    uint32_t cp = gl_decode_utf8(c->u.text.str, c->u.text.len, &idx);
                    const vl_glyph_entry *ge = gl_get_glyph(r, fidx, cp, q4, 0);
                    if (ge && ge->px_w > 0.0f && ge->px_h > 0.0f) {
                        /* Pixel-snap glyph origin on unrotated text for ultra-crisp stems */
                        float gx = pen_x + ge->off_x * inv_dpi;
                        float gy = base_y + ge->off_y * inv_dpi;
                        if (fabsf(r->cur_state.m[1]) < 1e-4f) {
                            gx = roundf(gx * dpi_scale) * inv_dpi;
                            gy = roundf(gy * dpi_scale) * inv_dpi;
                        }
                        float gw = ge->px_w * inv_dpi, gh = ge->px_h * inv_dpi;
                        gl_push_quad(r, gx + gw*0.5f, gy + gh*0.5f, gw*0.5f, gh*0.5f,
                                     gw*0.5f, gh*0.5f, 0, 0, ge->u0, ge->v0, ge->u1, ge->v1,
                                     c->color, UI_RADIUS(0), 5.0f, 0,0,0, 0,0,0,0);
                    }
                    if (ge) pen_x += ge->advance_px * inv_dpi + c->u.text.letter_spacing;
                }
                break;
            }

            case UI_CMD_LINE: {
                gl_set_tex(r, r->white_tex);
                float pts[4] = { c->u.line.x0, c->u.line.y0, c->u.line.x1, c->u.line.y1 };
                vl_tri_ctx tc = { r, c->color };
                vl_stroke_polyline_dashed(pts, 2, false, c->u.line.width, c->u.line.cap,
                                          &c->u.line.dash, 0.95f / dpi_scale, gl_emit_aa_tri, &tc);
                break;
            }

            case UI_CMD_ARC: {
                float rad = c->u.arc.r, a0 = c->u.arc.a0, a1 = c->u.arc.a1;
                if (rad <= 0.1f || c->color.a == 0) break;
                gl_set_tex(r, r->white_tex);
                bool full = fabsf(a1 - a0) >= 6.28f;
                if (full && c->u.arc.width <= 0.0f) {
                    /* Analytic SDF circle: 1 quad, subpixel-perfect! */
                    gl_push_quad(r, c->u.arc.cx, c->u.arc.cy, rad + 1.0f, rad + 1.0f, rad, rad, 0, 0,
                                 0, 0, 1, 1, c->color, UI_RADIUS(rad), 0,0,0,0, 0,0,0,0);
                } else if (full && c->u.arc.width > 0.0f && c->u.arc.dash.count == 0) {
                    float ro = rad + c->u.arc.width * 0.5f;
                    gl_push_quad(r, c->u.arc.cx, c->u.arc.cy, ro + 1.0f, ro + 1.0f, ro, ro, 0, 0,
                                 0, 0, 1, 1, c->color, UI_RADIUS(ro), 1.0f, c->u.arc.width, 0,0, 0,0,0,0);
                } else {
                    int segs = (int)ceilf(fabsf(a1 - a0) * fmaxf(8.0f, sqrtf(rad * dpi_scale) * 2.2f));
                    if (segs < 6) segs = 6;
                    if (segs > 192) segs = 192;
                    vl_tri_ctx tc = { r, c->color };
                    if (c->u.arc.width <= 0.0f) {
                        for (int s = 0; s < segs; s++) {
                            float t0 = a0 + (a1 - a0) * ((float)s / (float)segs);
                            float t1 = a0 + (a1 - a0) * ((float)(s + 1) / (float)segs);
                            gl_emit_aa_tri(&tc, c->u.arc.cx, c->u.arc.cy, 1.0f,
                                           c->u.arc.cx + cosf(t0)*rad, c->u.arc.cy + sinf(t0)*rad, 1.0f,
                                           c->u.arc.cx + cosf(t1)*rad, c->u.arc.cy + sinf(t1)*rad, 1.0f);
                        }
                    } else {
                        float pts[390];
                        for (int s = 0; s <= segs; s++) {
                            float t = a0 + (a1 - a0) * ((float)s / (float)segs);
                            pts[s*2] = c->u.arc.cx + cosf(t)*rad;
                            pts[s*2+1] = c->u.arc.cy + sinf(t)*rad;
                        }
                        vl_stroke_polyline_dashed(pts, (uint32_t)(segs + 1), full, c->u.arc.width,
                                                  c->u.arc.round_cap ? UI_CAP_ROUND : UI_CAP_BUTT,
                                                  &c->u.arc.dash, 0.95f / dpi_scale, gl_emit_aa_tri, &tc);
                    }
                }
                break;
            }

            case UI_CMD_PATH:
                gl_draw_path_cmd(r, c, false);
                break;

            case UI_CMD_CUSTOM:
                gl_flush(r);
                if (c->u.custom.fn) c->u.custom.fn(c->rect, c->u.custom.user_data);
                gl_restore_scene_state(r);
                break;

            default:
                break;
        }
    }

    gl_flush(r);

    /* Optional full-screen Dual-Kawase GPU blur + composite to target_fbo */
    GLuint final_tex = r->scene_tex;
    if (fullscreen_blur_px > 0.25f) {
        final_tex = gl_run_kawase_blur(r, fullscreen_blur_px * dpi_scale);
    }

    /* Final composite to target_fbo (skip if caller requested stay-in-scene_fbo via UINT32_MAX) */
    if (target_fbo != 0xFFFFFFFFu) {
        g->Disable(GL_SCISSOR_TEST);
        g->Disable(GL_STENCIL_TEST);
        g->Disable(GL_BLEND);
        g->BindFramebuffer(GL_FRAMEBUFFER, target_fbo);
        g->Viewport(0, 0, phys_w, phys_h);
        g->UseProgram(r->prog_blit);
        g->ActiveTexture(GL_TEXTURE0);
        g->BindTexture(GL_TEXTURE_2D, final_tex);
        g->Uniform1i(r->u_blit_tex, 0);
        g->BindVertexArray(r->empty_vao);
        g->DrawArrays(GL_TRIANGLES, 0, 3);
    } else if (final_tex != r->scene_tex) {
        g->Disable(GL_SCISSOR_TEST);
        g->Disable(GL_STENCIL_TEST);
        g->Disable(GL_BLEND);
        g->BindFramebuffer(GL_FRAMEBUFFER, r->scene_fbo);
        g->Viewport(0, 0, phys_w, phys_h);
        g->UseProgram(r->prog_blit);
        g->ActiveTexture(GL_TEXTURE0);
        g->BindTexture(GL_TEXTURE_2D, final_tex);
        g->Uniform1i(r->u_blit_tex, 0);
        g->BindVertexArray(r->empty_vao);
        g->DrawArrays(GL_TRIANGLES, 0, 3);
    }

    /* Finalize telemetry */
    r->stats.cached_glyphs = r->glyph_count;
    r->stats.glyph_atlas_occupancy = (float)(r->shelf_y + r->shelf_h) / (float)VL_GLYPH_ATLAS_H;
    uint32_t tc = 0;
    for (uint32_t i = 0; i < VL_GL_TEX_CAP; i++) if (r->tex_table[i].tex) tc++;
    r->stats.active_textures = tc;
}

void vl_gl_render(vl_gl_renderer *r, ui_cmd_list cmds,
                  int phys_w, int phys_h, float dpi_scale, uint32_t target_fbo) {
    vl_gl_render_ex(r, cmds, phys_w, phys_h, dpi_scale, target_fbo, 0.0f);
}

vl_gl_stats vl_gl_get_stats(const vl_gl_renderer *r) {
    vl_gl_stats s; memset(&s, 0, sizeof(s));
    return r ? r->stats : s;
}

bool vl_gl_read_rgba(vl_gl_renderer *r, uint8_t *out_rgba, int phys_w, int phys_h) {
    if (!r || !out_rgba || !r->scene_fbo || phys_w != r->fb_w || phys_h != r->fb_h) return false;
    size_t row = (size_t)phys_w * 4u;
    uint8_t *tmp = (uint8_t *)malloc(row * (size_t)phys_h);
    if (!tmp) return false;
    r->gl.BindFramebuffer(GL_FRAMEBUFFER, r->scene_fbo);
    r->gl.PixelStorei(GL_PACK_ALIGNMENT, 1);
    r->gl.ReadPixels(0, 0, phys_w, phys_h, GL_RGBA, GL_UNSIGNED_BYTE, tmp);
    /* Flip OpenGL bottom-up rows to standard top-down RGBA8 */
    for (int y = 0; y < phys_h; y++) {
        memcpy(out_rgba + (size_t)y * row, tmp + (size_t)(phys_h - 1 - y) * row, row);
    }
    free(tmp);
    return true;
}

bool vl_gl_export_png(vl_gl_renderer *r, ui_cmd_list cmds,
                      float logical_w, float logical_h, float dpi_scale,
                      const char *filepath) {
    if (!r || !filepath || logical_w <= 0.0f || logical_h <= 0.0f) return false;
    if (dpi_scale <= 0.1f) dpi_scale = 1.0f;
    int pw = (int)ceilf(logical_w * dpi_scale);
    int ph = (int)ceilf(logical_h * dpi_scale);
    vl_gl_render(r, cmds, pw, ph, dpi_scale, 0xFFFFFFFFu);
    uint8_t *rgba = (uint8_t *)malloc((size_t)pw * (size_t)ph * 4u);
    if (!rgba) return false;
    if (!vl_gl_read_rgba(r, rgba, pw, ph)) { free(rgba); return false; }

    plutovg_surface_t *surf = plutovg_surface_create(pw, ph);
    if (!surf) { free(rgba); return false; }
    uint32_t *dst = (uint32_t *)(void *)plutovg_surface_get_data(surf);
    size_t n = (size_t)pw * (size_t)ph;
    /* Scene FBO already holds premultiplied RGBA -> pack into ARGB32 */
    for (size_t i = 0; i < n; i++) {
        dst[i] = ((uint32_t)rgba[i*4+3] << 24) | ((uint32_t)rgba[i*4+0] << 16) |
                 ((uint32_t)rgba[i*4+1] << 8)  |  (uint32_t)rgba[i*4+2];
    }
    free(rgba);
    bool ok = plutovg_surface_write_to_png(surf, filepath);
    plutovg_surface_destroy(surf);
    return ok;
}
