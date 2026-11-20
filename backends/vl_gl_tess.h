/*
 * vl_gl_tess.h — Adaptive Bezier Flattener, SVG Dash Chopper & AA Polyline Expander
 */
#ifndef VL_GL_TESS_H
#define VL_GL_TESS_H

#include "vellum.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct vl_poly_buf {
    float   *xy;       /* Interleaved x, y */
    uint32_t count;
    uint32_t cap;
    bool     closed;
} vl_poly_buf;

static inline void vl_poly_push(vl_poly_buf *b, float x, float y) {
    if (b->count > 0) {
        float dx = x - b->xy[(b->count - 1) * 2];
        float dy = y - b->xy[(b->count - 1) * 2 + 1];
        if (dx * dx + dy * dy < 1e-4f) return;
    }
    if (b->count >= b->cap) {
        uint32_t ncap = b->cap ? b->cap * 2u : 256u;
        float *nxy = (float *)realloc(b->xy, (size_t)ncap * 2u * sizeof(float));
        if (!nxy) return;
        b->xy = nxy; b->cap = ncap;
    }
    b->xy[b->count * 2]     = x;
    b->xy[b->count * 2 + 1] = y;
    b->count++;
}

static void vl_flatten_cubic(vl_poly_buf *b, float x0, float y0,
                             float x1, float y1, float x2, float y2,
                             float x3, float y3, float tol2, int depth) {
    float dx = x3 - x0, dy = y3 - y0;
    float d2 = fabsf((x1 - x3) * dy - (y1 - y3) * dx);
    float d3 = fabsf((x2 - x3) * dy - (y2 - y3) * dx);
    if ((d2 + d3) * (d2 + d3) <= tol2 * (dx * dx + dy * dy + 1e-4f) || depth >= 8) {
        vl_poly_push(b, x3, y3);
        return;
    }
    float x01 = (x0+x1)*0.5f, y01 = (y0+y1)*0.5f;
    float x12 = (x1+x2)*0.5f, y12 = (y1+y2)*0.5f;
    float x23 = (x2+x3)*0.5f, y23 = (y2+y3)*0.5f;
    float x012 = (x01+x12)*0.5f, y012 = (y01+y12)*0.5f;
    float x123 = (x12+x23)*0.5f, y123 = (y12+y23)*0.5f;
    float xm = (x012+x123)*0.5f, ym = (y012+y123)*0.5f;
    vl_flatten_cubic(b, x0, y0, x01, y01, x012, y012, xm, ym, tol2, depth + 1);
    vl_flatten_cubic(b, xm, ym, x123, y123, x23, y23, x3, y3, tol2, depth + 1);
}

/* Callback receiving world-space AA triangles with per-vertex straight alpha */
typedef void (*vl_tri_emit_fn)(void *ud,
                               float x0, float y0, float a0,
                               float x1, float y1, float a1,
                               float x2, float y2, float a2);

static void vl_emit_round_cap(vl_tri_emit_fn emit, void *ud,
                              float cx, float cy, float nx, float ny,
                              float hw, float aa, float sign) {
    /* Semicircle fan from -n to +n in direction of tangent = sign * (-ny, nx) */
    float tx = sign * (-ny), ty = sign * nx;
    const int SEGS = 8;
    float r_in = hw > aa * 0.5f ? hw - aa * 0.5f : 0.0f;
    float r_out = hw + aa * 0.5f;
    float a_core = hw < aa ? (hw / aa) : 1.0f;
    for (int i = 0; i < SEGS; i++) {
        float t0 = (float)i / (float)SEGS * 3.14159265f;
        float t1 = (float)(i + 1) / (float)SEGS * 3.14159265f;
        float c0 = -cosf(t0), s0 = sinf(t0);
        float c1 = -cosf(t1), s1 = sinf(t1);
        float d0x = nx * c0 + tx * s0, d0y = ny * c0 + ty * s0;
        float d1x = nx * c1 + tx * s1, d1y = ny * c1 + ty * s1;
        if (r_in > 0.01f) {
            emit(ud, cx, cy, a_core,
                 cx + d0x * r_in, cy + d0y * r_in, a_core,
                 cx + d1x * r_in, cy + d1y * r_in, a_core);
        }
        /* Anti-aliased outer feather ring */
        float ix0 = cx + d0x * r_in,  iy0 = cy + d0y * r_in;
        float ix1 = cx + d1x * r_in,  iy1 = cy + d1y * r_in;
        float ox0 = cx + d0x * r_out, oy0 = cy + d0y * r_out;
        float ox1 = cx + d1x * r_out, oy1 = cy + d1y * r_out;
        emit(ud, ix0, iy0, a_core, ox0, oy0, 0.0f, ox1, oy1, 0.0f);
        emit(ud, ix0, iy0, a_core, ox1, oy1, 0.0f, ix1, iy1, a_core);
    }
}

/* Expand a continuous polyline into an anti-aliased triangle strip (core + 1px AA fringe) */
static void vl_stroke_polyline(const float *xy, uint32_t n, bool closed,
                               float width, ui_line_cap cap, float aa_px,
                               vl_tri_emit_fn emit, void *ud) {
    if (!xy || n < 2 || width <= 0.05f) return;
    uint32_t segs = closed ? n : (n - 1);
    float hw = width * 0.5f;
    float aa = aa_px > 0.2f ? aa_px : 0.9f;
    float r_in  = hw > aa * 0.5f ? (hw - aa * 0.5f) : 0.0f;
    float r_out = hw + aa * 0.5f;
    float a_core = hw < aa ? (hw / aa) : 1.0f;

    float prev_nx = 0.0f, prev_ny = 0.0f;
    bool  has_prev = false;

    for (uint32_t i = 0; i < segs; i++) {
        uint32_t j = (i + 1) % n;
        float x0 = xy[i * 2], y0 = xy[i * 2 + 1];
        float x1 = xy[j * 2], y1 = xy[j * 2 + 1];
        float dx = x1 - x0, dy = y1 - y0;
        float len = sqrtf(dx * dx + dy * dy);
        if (len < 1e-4f) continue;
        float tx = dx / len, ty = dy / len;
        float nx = -ty, ny = tx;

        /* Square cap extension on open endpoints */
        if (!closed && cap == UI_CAP_SQUARE) {
            if (i == 0)        { x0 -= tx * hw; y0 -= ty * hw; }
            if (i + 1 == segs) { x1 += tx * hw; y1 += ty * hw; }
        }

        /* Solid inner core quad */
        if (r_in > 0.01f) {
            float ax = x0 + nx*r_in, ay = y0 + ny*r_in;
            float bx = x0 - nx*r_in, by = y0 - ny*r_in;
            float cx = x1 + nx*r_in, cy = y1 + ny*r_in;
            float ex = x1 - nx*r_in, ey = y1 - ny*r_in;
            emit(ud, ax, ay, a_core, bx, by, a_core, cx, cy, a_core);
            emit(ud, bx, by, a_core, ex, ey, a_core, cx, cy, a_core);
        }
        /* +N anti-aliased fringe */
        emit(ud, x0+nx*r_in, y0+ny*r_in, a_core, x0+nx*r_out, y0+ny*r_out, 0.0f, x1+nx*r_out, y1+ny*r_out, 0.0f);
        emit(ud, x0+nx*r_in, y0+ny*r_in, a_core, x1+nx*r_out, y1+ny*r_out, 0.0f, x1+nx*r_in,  y1+ny*r_in,  a_core);
        /* -N anti-aliased fringe */
        emit(ud, x0-nx*r_in, y0-ny*r_in, a_core, x1-nx*r_in,  y1-ny*r_in,  a_core, x1-nx*r_out, y1-ny*r_out, 0.0f);
        emit(ud, x0-nx*r_in, y0-ny*r_in, a_core, x1-nx*r_out, y1-ny*r_out, 0.0f,   x0-nx*r_out, y0-ny*r_out, 0.0f);

        /* Bevel/round join wedge on sharp corners */
        if (has_prev && width >= 1.4f) {
            float dot = prev_nx * nx + prev_ny * ny;
            if (dot < 0.96f) {
                vl_emit_round_cap(emit, ud, x0, y0, nx, ny, hw, aa, -1.0f);
            }
        }
        if (!closed && cap == UI_CAP_ROUND) {
            if (!has_prev)     vl_emit_round_cap(emit, ud, x0, y0, nx, ny, hw, aa, -1.0f);
            if (i + 1 == segs) vl_emit_round_cap(emit, ud, x1, y1, nx, ny, hw, aa,  1.0f);
        }
        prev_nx = nx; prev_ny = ny; has_prev = true;
    }
}

/* SVG stroke-dasharray + stroke-dashoffset arc-length polyline slicer */
static void vl_stroke_polyline_dashed(const float *xy, uint32_t n, bool closed,
                                      float width, ui_line_cap cap, const ui_dash *dash,
                                      float aa_px, vl_tri_emit_fn emit, void *ud) {
    if (!dash || dash->count == 0) {
        vl_stroke_polyline(xy, n, closed, width, cap, aa_px, emit, ud);
        return;
    }
    /* Normalize dash pattern (SVG spec: odd count repeats twice) */
    float pat[12];
    int pcnt = 0;
    float period = 0.0f;
    int raw = dash->count > 6 ? 6 : (int)dash->count;
    for (int i = 0; i < raw; i++) {
        pat[pcnt] = dash->pattern[i] > 0.0f ? dash->pattern[i] : 0.0f;
        period += pat[pcnt++];
    }
    if (pcnt & 1) {
        for (int i = 0; i < raw; i++) { pat[pcnt] = pat[i]; period += pat[pcnt++]; }
    }
    if (period < 0.25f) {
        vl_stroke_polyline(xy, n, closed, width, cap, aa_px, emit, ud);
        return;
    }

    /* Advance into pattern by SVG stroke-dashoffset */
    float off = fmodf(dash->offset, period);
    if (off < 0.0f) off += period;
    int pidx = 0;
    float rem = pat[0];
    while (off > rem && off > 1e-4f) {
        off -= rem;
        pidx = (pidx + 1) % pcnt;
        rem = pat[pidx];
    }
    rem -= off;
    bool draw_on = ((pidx & 1) == 0);

    vl_poly_buf sub = { 0 };
    uint32_t segs = closed ? n : (n - 1);
    for (uint32_t i = 0; i < segs; i++) {
        uint32_t j = (i + 1) % n;
        float ax = xy[i * 2], ay = xy[i * 2 + 1];
        float bx = xy[j * 2], by = xy[j * 2 + 1];
        float dx = bx - ax, dy = by - ay;
        float slen = sqrtf(dx * dx + dy * dy);
        if (slen < 1e-4f) continue;
        float ux = dx / slen, uy = dy / slen;
        float pos = 0.0f;
        if (draw_on && sub.count == 0) vl_poly_push(&sub, ax, ay);

        while (pos < slen - 1e-4f) {
            float step = (rem < slen - pos) ? rem : (slen - pos);
            pos += step;
            rem -= step;
            float px = ax + ux * pos, py = ay + uy * pos;
            if (draw_on) vl_poly_push(&sub, px, py);
            if (rem <= 1e-4f) {
                if (draw_on && sub.count >= 2) {
                    vl_stroke_polyline(sub.xy, sub.count, false, width, cap, aa_px, emit, ud);
                }
                sub.count = 0;
                pidx = (pidx + 1) % pcnt;
                rem = pat[pidx];
                draw_on = ((pidx & 1) == 0);
                if (draw_on && pos < slen - 1e-4f) vl_poly_push(&sub, px, py);
            }
        }
    }
    if (draw_on && sub.count >= 2) {
        vl_stroke_polyline(sub.xy, sub.count, false, width, cap, aa_px, emit, ud);
    }
    free(sub.xy);
}

#endif /* VL_GL_TESS_H */
