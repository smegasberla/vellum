/*
 * vl_gl_loader.h — Zero-Dependency OpenGL 3.3 Core / GLES 3.0 Loader & Shaders
 */
#ifndef VL_GL_LOADER_H
#define VL_GL_LOADER_H

#include "vellum_gpu.h"
#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32) && !defined(APIENTRY)
#define VL_GLAPI __stdcall
#else
#define VL_GLAPI
#endif

typedef unsigned int   GLenum;
typedef unsigned int   GLbitfield;
typedef unsigned int   GLuint;
typedef int            GLint;
typedef int            GLsizei;
typedef unsigned char  GLboolean;
typedef char           GLchar;
typedef unsigned char  GLubyte;
typedef float          GLfloat;
typedef ptrdiff_t      GLsizeiptr;
typedef ptrdiff_t      GLintptr;

#define GL_FALSE                     0
#define GL_TRUE                      1
#define GL_TRIANGLES                 0x0004
#define GL_TRIANGLE_FAN              0x0006
#define GL_COLOR_BUFFER_BIT          0x4000
#define GL_STENCIL_BUFFER_BIT        0x0400
#define GL_BLEND                     0x0BE2
#define GL_SCISSOR_TEST              0x0C11
#define GL_STENCIL_TEST              0x0B90
#define GL_DEPTH_TEST                0x0B71
#define GL_CULL_FACE                 0x0B44
#define GL_ZERO                      0
#define GL_ONE                       1
#define GL_SRC_COLOR                 0x0300
#define GL_ONE_MINUS_SRC_COLOR       0x0301
#define GL_SRC_ALPHA                 0x0302
#define GL_ONE_MINUS_SRC_ALPHA       0x0303
#define GL_DST_ALPHA                 0x0304
#define GL_ONE_MINUS_DST_ALPHA       0x0305
#define GL_DST_COLOR                 0x0306
#define GL_ONE_MINUS_DST_COLOR       0x0307
#define GL_FUNC_ADD                  0x8006
#define GL_MIN                       0x8007
#define GL_MAX                       0x8008
#define GL_TEXTURE_2D                0x0DE1
#define GL_TEXTURE0                  0x84C0
#define GL_TEXTURE1                  0x84C1
#define GL_TEXTURE2                  0x84C2
#define GL_TEXTURE_MIN_FILTER        0x2801
#define GL_TEXTURE_MAG_FILTER        0x2800
#define GL_TEXTURE_WRAP_S            0x2802
#define GL_TEXTURE_WRAP_T            0x2803
#define GL_NEAREST                   0x2600
#define GL_LINEAR                    0x2601
#define GL_LINEAR_MIPMAP_LINEAR      0x2703
#define GL_REPEAT                    0x2901
#define GL_CLAMP_TO_EDGE             0x812F
#define GL_UNSIGNED_BYTE             0x1401
#define GL_UNSIGNED_INT              0x1405
#define GL_FLOAT                     0x1406
#define GL_RGBA                      0x1908
#define GL_RGBA8                     0x8058
#define GL_RED                       0x1903
#define GL_R8                        0x8229
#define GL_UNPACK_ALIGNMENT          0x0CF5
#define GL_PACK_ALIGNMENT            0x0D05
#define GL_ARRAY_BUFFER              0x8892
#define GL_ELEMENT_ARRAY_BUFFER      0x8893
#define GL_STREAM_DRAW               0x88E0
#define GL_FRAGMENT_SHADER           0x8B30
#define GL_VERTEX_SHADER             0x8B31
#define GL_COMPILE_STATUS            0x8B81
#define GL_LINK_STATUS               0x8B82
#define GL_VERSION                   0x1F02
#define GL_RENDERER                  0x1F01
#define GL_FRAMEBUFFER               0x8D40
#define GL_READ_FRAMEBUFFER          0x8CA8
#define GL_DRAW_FRAMEBUFFER          0x8CA9
#define GL_RENDERBUFFER              0x8D41
#define GL_COLOR_ATTACHMENT0         0x8CE0
#define GL_STENCIL_ATTACHMENT        0x8D20
#define GL_STENCIL_INDEX8            0x8D48
#define GL_FRAMEBUFFER_COMPLETE      0x8CD5
#define GL_KEEP                      0x1E00
#define GL_REPLACE                   0x1E01
#define GL_INCR                      0x1E02
#define GL_DECR                      0x1E03
#define GL_INVERT                    0x150A
#define GL_INCR_WRAP                 0x8507
#define GL_DECR_WRAP                 0x8508
#define GL_ALWAYS                    0x0207
#define GL_EQUAL                     0x0202
#define GL_NOTEQUAL                  0x0205

typedef struct vl_gl_api {
    const GLubyte *(VL_GLAPI *GetString)(GLenum);
    void (VL_GLAPI *Viewport)(GLint, GLint, GLsizei, GLsizei);
    void (VL_GLAPI *Scissor)(GLint, GLint, GLsizei, GLsizei);
    void (VL_GLAPI *Enable)(GLenum);
    void (VL_GLAPI *Disable)(GLenum);
    void (VL_GLAPI *ClearColor)(GLfloat, GLfloat, GLfloat, GLfloat);
    void (VL_GLAPI *ClearStencil)(GLint);
    void (VL_GLAPI *Clear)(GLbitfield);
    void (VL_GLAPI *BlendFuncSeparate)(GLenum, GLenum, GLenum, GLenum);
    void (VL_GLAPI *BlendEquationSeparate)(GLenum, GLenum);
    void (VL_GLAPI *ColorMask)(GLboolean, GLboolean, GLboolean, GLboolean);
    void (VL_GLAPI *StencilMask)(GLuint);
    void (VL_GLAPI *StencilFunc)(GLenum, GLint, GLuint);
    void (VL_GLAPI *StencilOp)(GLenum, GLenum, GLenum);
    void (VL_GLAPI *StencilOpSeparate)(GLenum, GLenum, GLenum, GLenum);
    void (VL_GLAPI *PixelStorei)(GLenum, GLint);
    void (VL_GLAPI *GenTextures)(GLsizei, GLuint *);
    void (VL_GLAPI *DeleteTextures)(GLsizei, const GLuint *);
    void (VL_GLAPI *BindTexture)(GLenum, GLuint);
    void (VL_GLAPI *ActiveTexture)(GLenum);
    void (VL_GLAPI *TexParameteri)(GLenum, GLenum, GLint);
    void (VL_GLAPI *TexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *);
    void (VL_GLAPI *TexSubImage2D)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *);
    void (VL_GLAPI *GenerateMipmap)(GLenum);
    void (VL_GLAPI *ReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);
    void (VL_GLAPI *GenBuffers)(GLsizei, GLuint *);
    void (VL_GLAPI *DeleteBuffers)(GLsizei, const GLuint *);
    void (VL_GLAPI *BindBuffer)(GLenum, GLuint);
    void (VL_GLAPI *BufferData)(GLenum, GLsizeiptr, const void *, GLenum);
    void (VL_GLAPI *GenVertexArrays)(GLsizei, GLuint *);
    void (VL_GLAPI *DeleteVertexArrays)(GLsizei, const GLuint *);
    void (VL_GLAPI *BindVertexArray)(GLuint);
    void (VL_GLAPI *EnableVertexAttribArray)(GLuint);
    void (VL_GLAPI *VertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void *);
    void (VL_GLAPI *DrawElements)(GLenum, GLsizei, GLenum, const void *);
    void (VL_GLAPI *DrawArrays)(GLenum, GLint, GLsizei);
    GLuint (VL_GLAPI *CreateShader)(GLenum);
    void (VL_GLAPI *DeleteShader)(GLuint);
    void (VL_GLAPI *ShaderSource)(GLuint, GLsizei, const GLchar *const *, const GLint *);
    void (VL_GLAPI *CompileShader)(GLuint);
    void (VL_GLAPI *GetShaderiv)(GLuint, GLenum, GLint *);
    void (VL_GLAPI *GetShaderInfoLog)(GLuint, GLsizei, GLsizei *, GLchar *);
    GLuint (VL_GLAPI *CreateProgram)(void);
    void (VL_GLAPI *DeleteProgram)(GLuint);
    void (VL_GLAPI *AttachShader)(GLuint, GLuint);
    void (VL_GLAPI *LinkProgram)(GLuint);
    void (VL_GLAPI *GetProgramiv)(GLuint, GLenum, GLint *);
    void (VL_GLAPI *GetProgramInfoLog)(GLuint, GLsizei, GLsizei *, GLchar *);
    void (VL_GLAPI *UseProgram)(GLuint);
    GLint (VL_GLAPI *GetUniformLocation)(GLuint, const GLchar *);
    void (VL_GLAPI *Uniform1i)(GLint, GLint);
    void (VL_GLAPI *Uniform1f)(GLint, GLfloat);
    void (VL_GLAPI *Uniform2f)(GLint, GLfloat, GLfloat);
    void (VL_GLAPI *Uniform4f)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
    void (VL_GLAPI *GenFramebuffers)(GLsizei, GLuint *);
    void (VL_GLAPI *DeleteFramebuffers)(GLsizei, const GLuint *);
    void (VL_GLAPI *BindFramebuffer)(GLenum, GLuint);
    void (VL_GLAPI *FramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint);
    void (VL_GLAPI *FramebufferRenderbuffer)(GLenum, GLenum, GLenum, GLuint);
    GLenum (VL_GLAPI *CheckFramebufferStatus)(GLenum);
    void (VL_GLAPI *BlitFramebuffer)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
    void (VL_GLAPI *GenRenderbuffers)(GLsizei, GLuint *);
    void (VL_GLAPI *DeleteRenderbuffers)(GLsizei, const GLuint *);
    void (VL_GLAPI *BindRenderbuffer)(GLenum, GLuint);
    void (VL_GLAPI *RenderbufferStorage)(GLenum, GLenum, GLsizei, GLsizei);
} vl_gl_api;

static inline bool vl_gl_load_api(vl_gl_api *g, vl_gl_load_fn fn) {
    if (!g || !fn) return false;
#define VL_LD(sym) do { \
    void *p_ = fn("gl" #sym); \
    if (!p_) return false; \
    *(void **)(void *)&g->sym = p_; \
} while (0)
    VL_LD(GetString); VL_LD(Viewport); VL_LD(Scissor); VL_LD(Enable); VL_LD(Disable);
    VL_LD(ClearColor); VL_LD(ClearStencil); VL_LD(Clear);
    VL_LD(BlendFuncSeparate); VL_LD(BlendEquationSeparate);
    VL_LD(ColorMask); VL_LD(StencilMask); VL_LD(StencilFunc); VL_LD(StencilOp);
    VL_LD(PixelStorei); VL_LD(GenTextures); VL_LD(DeleteTextures); VL_LD(BindTexture);
    VL_LD(ActiveTexture); VL_LD(TexParameteri); VL_LD(TexImage2D); VL_LD(TexSubImage2D);
    VL_LD(GenerateMipmap); VL_LD(ReadPixels);
    VL_LD(GenBuffers); VL_LD(DeleteBuffers); VL_LD(BindBuffer); VL_LD(BufferData);
    VL_LD(GenVertexArrays); VL_LD(DeleteVertexArrays); VL_LD(BindVertexArray);
    VL_LD(EnableVertexAttribArray); VL_LD(VertexAttribPointer);
    VL_LD(DrawElements); VL_LD(DrawArrays);
    VL_LD(CreateShader); VL_LD(DeleteShader); VL_LD(ShaderSource); VL_LD(CompileShader);
    VL_LD(GetShaderiv); VL_LD(GetShaderInfoLog);
    VL_LD(CreateProgram); VL_LD(DeleteProgram); VL_LD(AttachShader); VL_LD(LinkProgram);
    VL_LD(GetProgramiv); VL_LD(GetProgramInfoLog); VL_LD(UseProgram);
    VL_LD(GetUniformLocation); VL_LD(Uniform1i); VL_LD(Uniform1f);
    VL_LD(Uniform2f); VL_LD(Uniform4f);
    VL_LD(GenFramebuffers); VL_LD(DeleteFramebuffers); VL_LD(BindFramebuffer);
    VL_LD(FramebufferTexture2D); VL_LD(FramebufferRenderbuffer);
    VL_LD(CheckFramebufferStatus); VL_LD(BlitFramebuffer);
    VL_LD(GenRenderbuffers); VL_LD(DeleteRenderbuffers);
    VL_LD(BindRenderbuffer); VL_LD(RenderbufferStorage);
#undef VL_LD
    *(void **)(void *)&g->StencilOpSeparate = fn("glStencilOpSeparate");
    return true;
}

#endif /* VL_GL_LOADER_H */
