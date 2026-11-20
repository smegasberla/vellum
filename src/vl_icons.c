/*
 * vl_icons.c — Crisp Lucide-style 24x24 geometric vector stroke icons
 */

#include "vl_internal.h"

typedef struct vl_icon_pen {
    ui_ctx  *ctx;
    float    ox, oy;
    float    scale;
    float    sw;
    ui_color col;
} vl_icon_pen;

static inline float ix(const vl_icon_pen *p, float x) { return p->ox + x * p->scale; }
static inline float iy(const vl_icon_pen *p, float y) { return p->oy + y * p->scale; }

static void ic_line(const vl_icon_pen *p, float x0, float y0, float x1, float y1) {
    vl_emit_line(p->ctx, ix(p, x0), iy(p, y0), ix(p, x1), iy(p, y1), p->sw, p->col, UI_CAP_ROUND);
}

static void ic_poly(const vl_icon_pen *p, const float *pts, int count, bool closed) {
    if (count < 2 || count > 16) return;
    ui_path_op ops[17];
    uint32_t n = 0;
    ops[n++] = (ui_path_op){ UI_PATH_MOVE, ix(p, pts[0]), iy(p, pts[1]), 0, 0, 0, 0 };
    for (int i = 1; i < count; i++) {
        ops[n++] = (ui_path_op){ UI_PATH_LINE, ix(p, pts[i * 2]), iy(p, pts[i * 2 + 1]), 0, 0, 0, 0 };
    }
    if (closed) {
        ops[n++] = (ui_path_op){ UI_PATH_CLOSE, 0, 0, 0, 0, 0, 0 };
    }
    vl_emit_path(p->ctx, ops, n, p->sw, p->col, false, UI_CAP_ROUND);
}

static void ic_circle(const vl_icon_pen *p, float cx, float cy, float r) {
    vl_emit_arc(p->ctx, ix(p, cx), iy(p, cy), r * p->scale, 0.0f, VL_TAU, p->sw, p->col, true);
}

static void ic_dot(const vl_icon_pen *p, float cx, float cy, float r) {
    vl_emit_arc(p->ctx, ix(p, cx), iy(p, cy), vl_maxf(1.0f, r * p->scale), 0.0f, VL_TAU, 0.0f, p->col, false);
}

static void ic_arc(const vl_icon_pen *p, float cx, float cy, float r, float a0, float a1) {
    vl_emit_arc(p->ctx, ix(p, cx), iy(p, cy), r * p->scale, a0, a1, p->sw, p->col, true);
}

static void ic_rrect(const vl_icon_pen *p, float x, float y, float w, float h, float r) {
    ui_rect rc = { ix(p, x), iy(p, y), w * p->scale, h * p->scale };
    vl_emit_border(p->ctx, rc, UI_RADIUS(r * p->scale), UI_BORDER(p->sw, p->col));
}

void vl_draw_icon(ui_ctx *ctx, ui_icon_id icon, ui_rect r, ui_color color, float stroke_w) {
    if (!ctx || icon <= UI_ICON_NONE || icon >= UI_ICON_COUNT || color.a == 0) return;
    float s = vl_minf(r.w, r.h);
    if (s <= 2.0f) return;

    vl_icon_pen p;
    p.ctx = ctx;
    p.scale = s / 24.0f;
    p.ox = r.x + (r.w - s) * 0.5f;
    p.oy = r.y + (r.h - s) * 0.5f;
    p.sw = stroke_w > 0.0f ? stroke_w : vl_clampf(s * 0.105f, 1.35f, 2.0f);
    p.col = color;

    switch (icon) {
        case UI_ICON_HOME: {
            const float roof[] = { 3,10.5f, 12,3, 21,10.5f };
            const float body[] = { 5,9.5f, 5,20, 19,20, 19,9.5f };
            const float door[] = { 9.5f,20, 9.5f,13.5f, 14.5f,13.5f, 14.5f,20 };
            ic_poly(&p, roof, 3, false);
            ic_poly(&p, body, 4, false);
            ic_poly(&p, door, 4, false);
            break;
        }
        case UI_ICON_LAYERS: {
            const float top[] = { 12,2.5f, 21,7.5f, 12,12.5f, 3,7.5f };
            const float mid[] = { 3,12.2f, 12,17.2f, 21,12.2f };
            const float bot[] = { 3,16.8f, 12,21.5f, 21,16.8f };
            ic_poly(&p, top, 4, true);
            ic_poly(&p, mid, 3, false);
            ic_poly(&p, bot, 3, false);
            break;
        }
        case UI_ICON_SLIDERS:
            ic_line(&p, 4, 6, 10, 6);   ic_line(&p, 14, 6, 20, 6);   ic_circle(&p, 12, 6, 2.2f);
            ic_line(&p, 4, 12, 6, 12);  ic_line(&p, 10, 12, 20, 12); ic_circle(&p, 8, 12, 2.2f);
            ic_line(&p, 4, 18, 14, 18); ic_line(&p, 18, 18, 20, 18); ic_circle(&p, 16, 18, 2.2f);
            break;
        case UI_ICON_CHART:
            ic_line(&p, 3, 20, 21, 20);
            ic_line(&p, 6, 20, 6, 13);
            ic_line(&p, 10.5f, 20, 10.5f, 8);
            ic_line(&p, 15, 20, 15, 11);
            ic_line(&p, 19.5f, 20, 19.5f, 5);
            break;
        case UI_ICON_TABLE:
            ic_rrect(&p, 3, 4, 18, 16, 2.5f);
            ic_line(&p, 3, 9.5f, 21, 9.5f);
            ic_line(&p, 3, 14.8f, 21, 14.8f);
            ic_line(&p, 9.5f, 9.5f, 9.5f, 20);
            break;
        case UI_ICON_PALETTE:
            ic_circle(&p, 12, 12, 9);
            ic_dot(&p, 8.5f, 10.5f, 1.3f);
            ic_dot(&p, 11.5f, 7.5f, 1.3f);
            ic_dot(&p, 15.5f, 9.5f, 1.3f);
            ic_dot(&p, 15.0f, 14.5f, 1.6f);
            break;
        case UI_ICON_LAYOUT:
            ic_rrect(&p, 3, 3.5f, 18, 17, 2.5f);
            ic_line(&p, 3, 9, 21, 9);
            ic_line(&p, 9.5f, 9, 9.5f, 20.5f);
            break;
        case UI_ICON_SETTINGS:
            ic_circle(&p, 12, 12, 3.2f);
            ic_circle(&p, 12, 12, 7.5f);
            ic_line(&p, 12, 2.2f, 12, 4.5f);
            ic_line(&p, 12, 19.5f, 12, 21.8f);
            ic_line(&p, 2.2f, 12, 4.5f, 12);
            ic_line(&p, 19.5f, 12, 21.8f, 12);
            ic_line(&p, 5.1f, 5.1f, 6.7f, 6.7f);
            ic_line(&p, 17.3f, 17.3f, 18.9f, 18.9f);
            ic_line(&p, 18.9f, 5.1f, 17.3f, 6.7f);
            ic_line(&p, 6.7f, 17.3f, 5.1f, 18.9f);
            break;
        case UI_ICON_SEARCH:
            ic_circle(&p, 10.8f, 10.8f, 6.8f);
            ic_line(&p, 15.8f, 15.8f, 20.5f, 20.5f);
            break;
        case UI_ICON_PLUS:
            ic_line(&p, 12, 5, 12, 19);
            ic_line(&p, 5, 12, 19, 12);
            break;
        case UI_ICON_MINUS:
            ic_line(&p, 5, 12, 19, 12);
            break;
        case UI_ICON_CHECK: {
            const float pts[] = { 4.5f,12.5f, 9.5f,17.5f, 19.5f,6.8f };
            ic_poly(&p, pts, 3, false);
            break;
        }
        case UI_ICON_X:
            ic_line(&p, 6, 6, 18, 18);
            ic_line(&p, 18, 6, 6, 18);
            break;
        case UI_ICON_CHEVRON_DOWN: {
            const float pts[] = { 6,9, 12,15, 18,9 };
            ic_poly(&p, pts, 3, false);
            break;
        }
        case UI_ICON_CHEVRON_UP: {
            const float pts[] = { 6,15, 12,9, 18,15 };
            ic_poly(&p, pts, 3, false);
            break;
        }
        case UI_ICON_CHEVRON_LEFT: {
            const float pts[] = { 15,6, 9,12, 15,18 };
            ic_poly(&p, pts, 3, false);
            break;
        }
        case UI_ICON_CHEVRON_RIGHT: {
            const float pts[] = { 9,6, 15,12, 9,18 };
            ic_poly(&p, pts, 3, false);
            break;
        }
        case UI_ICON_ARROW_UP_RIGHT: {
            const float head[] = { 8,7, 17,7, 17,16 };
            ic_line(&p, 7, 17, 17, 7);
            ic_poly(&p, head, 3, false);
            break;
        }
        case UI_ICON_ARROW_DOWN_RIGHT: {
            const float head[] = { 17,8, 17,17, 8,17 };
            ic_line(&p, 7, 7, 17, 17);
            ic_poly(&p, head, 3, false);
            break;
        }
        case UI_ICON_SUN:
            ic_circle(&p, 12, 12, 4.2f);
            ic_line(&p, 12, 2.5f, 12, 5.0f);
            ic_line(&p, 12, 19.0f, 12, 21.5f);
            ic_line(&p, 2.5f, 12, 5.0f, 12);
            ic_line(&p, 19.0f, 12, 21.5f, 12);
            ic_line(&p, 5.3f, 5.3f, 7.1f, 7.1f);
            ic_line(&p, 16.9f, 16.9f, 18.7f, 18.7f);
            ic_line(&p, 18.7f, 5.3f, 16.9f, 7.1f);
            ic_line(&p, 7.1f, 16.9f, 5.3f, 18.7f);
            break;
        case UI_ICON_MOON:
            ic_arc(&p, 11.5f, 12.5f, 7.5f, 0.35f, 4.35f);
            ic_arc(&p, 15.5f, 9.0f, 6.0f, 1.35f, 3.65f);
            break;
        case UI_ICON_BELL: {
            ic_arc(&p, 12, 10, 6, VL_PI, VL_TAU);
            ic_line(&p, 6, 10, 4.5f, 16.8f);
            ic_line(&p, 18, 10, 19.5f, 16.8f);
            ic_line(&p, 4.5f, 16.8f, 19.5f, 16.8f);
            ic_arc(&p, 12, 17.5f, 2.3f, 0.2f, VL_PI - 0.2f);
            break;
        }
        case UI_ICON_STAR: {
            const float pts[] = {
                12,2.8f, 14.8f,8.6f, 21.2f,9.5f, 16.6f,14.0f, 17.7f,20.4f,
                12,17.4f, 6.3f,20.4f, 7.4f,14.0f, 2.8f,9.5f, 9.2f,8.6f
            };
            ic_poly(&p, pts, 10, true);
            break;
        }
        case UI_ICON_HEART: {
            ic_arc(&p, 8.5f, 8.8f, 4.2f, VL_PI * 0.75f, VL_TAU - 0.15f);
            ic_arc(&p, 15.5f, 8.8f, 4.2f, VL_PI + 0.15f, VL_TAU + VL_PI * 0.25f);
            const float bot[] = { 5.4f,11.7f, 12,19.5f, 18.6f,11.7f };
            ic_poly(&p, bot, 3, false);
            break;
        }
        case UI_ICON_TRASH:
            ic_line(&p, 4, 6.5f, 20, 6.5f);
            ic_rrect(&p, 6.2f, 6.5f, 11.6f, 14.0f, 2.0f);
            ic_line(&p, 9, 4, 15, 4);
            ic_line(&p, 10, 10.5f, 10, 16.5f);
            ic_line(&p, 14, 10.5f, 14, 16.5f);
            break;
        case UI_ICON_EDIT: {
            const float pts[] = { 16.5f,3.5f, 20.5f,7.5f, 8,20, 3.5f,20.5f, 4,16 };
            ic_poly(&p, pts, 5, true);
            break;
        }
        case UI_ICON_COPY:
            ic_rrect(&p, 8.5f, 8.5f, 12, 12, 2.2f);
            ic_line(&p, 5.5f, 15.5f, 4.5f, 15.5f);
            ic_line(&p, 4.0f, 15.0f, 4.0f, 5.0f);
            ic_line(&p, 5.0f, 4.0f, 15.0f, 4.0f);
            break;
        case UI_ICON_DOWNLOAD: {
            const float arr[] = { 7.5f,11.5f, 12,16, 16.5f,11.5f };
            const float tray[] = { 4,16.5f, 4,20, 20,20, 20,16.5f };
            ic_line(&p, 12, 4, 12, 16);
            ic_poly(&p, arr, 3, false);
            ic_poly(&p, tray, 4, false);
            break;
        }
        case UI_ICON_UPLOAD: {
            const float arr[] = { 7.5f,8.5f, 12,4, 16.5f,8.5f };
            const float tray[] = { 4,16.5f, 4,20, 20,20, 20,16.5f };
            ic_line(&p, 12, 4, 12, 16);
            ic_poly(&p, arr, 3, false);
            ic_poly(&p, tray, 4, false);
            break;
        }
        case UI_ICON_FOLDER: {
            const float pts[] = { 3,6, 9.5f,6, 11.8f,8.5f, 21,8.5f, 21,19, 3,19 };
            ic_poly(&p, pts, 6, true);
            break;
        }
        case UI_ICON_FILE: {
            const float pts[] = { 5.5f,3.5f, 14,3.5f, 18.5f,8, 18.5f,20.5f, 5.5f,20.5f };
            const float fold[] = { 14,3.5f, 14,8, 18.5f,8 };
            ic_poly(&p, pts, 5, true);
            ic_poly(&p, fold, 3, false);
            break;
        }
        case UI_ICON_CODE: {
            const float l[] = { 8.5f,7, 3.5f,12, 8.5f,17 };
            const float rr[] = { 15.5f,7, 20.5f,12, 15.5f,17 };
            ic_poly(&p, l, 3, false);
            ic_poly(&p, rr, 3, false);
            ic_line(&p, 13.5f, 5.5f, 10.5f, 18.5f);
            break;
        }
        case UI_ICON_TERMINAL: {
            const float c[] = { 4.5f,7, 10,12, 4.5f,17 };
            ic_poly(&p, c, 3, false);
            ic_line(&p, 12.5f, 17.5f, 19.5f, 17.5f);
            break;
        }
        case UI_ICON_ZAP: {
            const float pts[] = { 13,2.5f, 4.5f,13.5f, 11.5f,13.5f, 11,21.5f, 19.5f,10.5f, 12.5f,10.5f };
            ic_poly(&p, pts, 6, true);
            break;
        }
        case UI_ICON_ROCKET: {
            const float body[] = { 12,3, 16.5f,8, 16,15, 12,17.5f, 8,15, 7.5f,8 };
            ic_poly(&p, body, 6, true);
            ic_circle(&p, 12, 10, 1.8f);
            ic_line(&p, 7.8f, 13, 4.5f, 16.5f);
            ic_line(&p, 16.2f, 13, 19.5f, 16.5f);
            ic_line(&p, 10, 20.5f, 14, 20.5f);
            break;
        }
        case UI_ICON_SHIELD: {
            const float pts[] = { 12,2.8f, 19.5f,6, 19.5f,12.2f, 16.5f,17.5f, 12,21.2f, 7.5f,17.5f, 4.5f,12.2f, 4.5f,6 };
            ic_poly(&p, pts, 8, true);
            break;
        }
        case UI_ICON_EYE:
            ic_arc(&p, 12, 16.5f, 9.5f, VL_PI + 0.52f, VL_TAU - 0.52f);
            ic_arc(&p, 12, 7.5f,  9.5f, 0.52f, VL_PI - 0.52f);
            ic_circle(&p, 12, 12, 2.7f);
            break;
        case UI_ICON_EYE_OFF:
            ic_arc(&p, 12, 16.5f, 9.5f, VL_PI + 0.52f, VL_TAU - 0.52f);
            ic_arc(&p, 12, 7.5f,  9.5f, 0.52f, VL_PI - 0.52f);
            ic_line(&p, 4, 4, 20, 20);
            break;
        case UI_ICON_INFO:
            ic_circle(&p, 12, 12, 9);
            ic_line(&p, 12, 11.2f, 12, 16.5f);
            ic_dot(&p, 12, 7.8f, 1.1f);
            break;
        case UI_ICON_ALERT: {
            const float tri[] = { 12,3.5f, 21,19.5f, 3,19.5f };
            ic_poly(&p, tri, 3, true);
            ic_line(&p, 12, 9.5f, 12, 14.0f);
            ic_dot(&p, 12, 16.8f, 1.1f);
            break;
        }
        case UI_ICON_CHECK_CIRCLE: {
            const float chk[] = { 8.2f,12.3f, 11,15.2f, 16.2f,9.5f };
            ic_circle(&p, 12, 12, 9);
            ic_poly(&p, chk, 3, false);
            break;
        }
        case UI_ICON_X_CIRCLE:
            ic_circle(&p, 12, 12, 9);
            ic_line(&p, 9, 9, 15, 15);
            ic_line(&p, 15, 9, 9, 15);
            break;
        case UI_ICON_SPARKLES: {
            const float s1[] = { 12,3, 13.8f,9.2f, 20,11, 13.8f,12.8f, 12,19, 10.2f,12.8f, 4,11, 10.2f,9.2f };
            ic_poly(&p, s1, 8, true);
            ic_line(&p, 19, 3.5f, 19, 6.5f);
            ic_line(&p, 17.5f, 5, 20.5f, 5);
            break;
        }
        case UI_ICON_REFRESH: {
            const float arr[] = { 20,4.5f, 20,9.5f, 15,9.5f };
            ic_arc(&p, 12, 12, 7.8f, 0.45f, VL_TAU - 0.45f);
            ic_poly(&p, arr, 3, false);
            break;
        }
        case UI_ICON_USERS:
            ic_circle(&p, 9.5f, 8, 3.5f);
            ic_arc(&p, 9.5f, 19.5f, 6.0f, VL_PI + 0.25f, VL_TAU - 0.25f);
            ic_circle(&p, 16.5f, 8.8f, 2.7f);
            ic_arc(&p, 16.8f, 19.5f, 4.5f, VL_PI + 0.5f, VL_TAU - 0.2f);
            break;
        case UI_ICON_MAIL: {
            const float flap[] = { 3.5f,6.5f, 12,13, 20.5f,6.5f };
            ic_rrect(&p, 3, 5.5f, 18, 13, 2.2f);
            ic_poly(&p, flap, 3, false);
            break;
        }
        case UI_ICON_LOCK:
            ic_rrect(&p, 5, 10.5f, 14, 10, 2.2f);
            ic_arc(&p, 12, 8.5f, 4.2f, VL_PI, VL_TAU);
            ic_line(&p, 7.8f, 8.5f, 7.8f, 10.5f);
            ic_line(&p, 16.2f, 8.5f, 16.2f, 10.5f);
            break;
        case UI_ICON_GLOBE:
            ic_circle(&p, 12, 12, 9);
            ic_line(&p, 3.2f, 12, 20.8f, 12);
            ic_line(&p, 12, 3.2f, 12, 20.8f);
            ic_arc(&p, 7.5f, 12, 9.5f, -0.85f, 0.85f);
            ic_arc(&p, 16.5f, 12, 9.5f, VL_PI - 0.85f, VL_PI + 0.85f);
            break;
        case UI_ICON_INSPECT: {
            ic_rrect(&p, 3.5f, 3.5f, 13, 13, 2.2f);
            const float ptr[] = { 12.5f,12.5f, 20.5f,15.5f, 16.8f,16.8f, 15.5f,20.5f };
            ic_poly(&p, ptr, 4, true);
            break;
        }
        case UI_ICON_FILTER: {
            const float pts[] = { 3.5f,5, 20.5f,5, 14,12.5f, 14,19.5f, 10,17.5f, 10,12.5f };
            ic_poly(&p, pts, 6, true);
            break;
        }
        case UI_ICON_COMMAND:
            ic_rrect(&p, 8.5f, 8.5f, 7, 7, 0.5f);
            ic_circle(&p, 6.2f, 6.2f, 2.3f);
            ic_circle(&p, 17.8f, 6.2f, 2.3f);
            ic_circle(&p, 6.2f, 17.8f, 2.3f);
            ic_circle(&p, 17.8f, 17.8f, 2.3f);
            break;
        default:
            break;
    }
}
