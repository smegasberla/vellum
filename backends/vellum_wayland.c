/*
 * vellum_wayland.c — Zero-Dependency Native Linux Wayland Backend (Pure C99 + Wire Protocol)
 *
 * Connects directly to $XDG_RUNTIME_DIR/$WAYLAND_DISPLAY via POSIX Unix domain socket and
 * speaks the binary Wayland protocol with ZERO libwayland-client, ZERO libxkbcommon, and
 * ZERO XWayland! Links statically into a single self-contained musl ELF executable.
 *
 * Supports:
 *  - xdg-shell (xdg_wm_base / xdg_surface / xdg_toplevel) + zxdg-decoration-v1 (SSD + CSD)
 *  - Double-buffered zero-copy wl_shm ARGB8888 pools (anonymous /dev/shm or /tmp fd)
 *  - Multi-window (up to VL_MAX_WINDOWS simultaneous top-level Wayland windows)
 *  - HiDPI integer wl_output scale + crisp PlutoVG vector rendering
 *  - wl_pointer (hover, clicks, smooth scroll), wl_keyboard (evdev + UTF-8), wl_touch (multi-touch!)
 *  - wl_data_device OS File Drag-and-Drop (text/uri-list) + Wayland clipboard read
 */

#if defined(__linux__)

#define _POSIX_C_SOURCE 200809L
#include "vellum_platform.h"
#include "vellum_standalone.h"

#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

/* ============================================================================
 * 1. WAYLAND WIRE PROTOCOL ENCODER / DECODER + SCM_RIGHTS FD PASSING
 * ========================================================================= */

typedef enum vl_wl_kind {
    WLK_NONE = 0, WLK_DISPLAY, WLK_REGISTRY, WLK_SYNC_CB, WLK_FRAME_CB,
    WLK_COMPOSITOR, WLK_SHM, WLK_SHM_POOL, WLK_BUFFER, WLK_SURFACE,
    WLK_OUTPUT, WLK_XDG_BASE, WLK_XDG_SURF, WLK_XDG_TOP,
    WLK_DECO_MGR, WLK_DECO, WLK_SEAT, WLK_POINTER, WLK_KEYBOARD, WLK_TOUCH,
    WLK_DDM, WLK_DATA_DEV, WLK_DATA_OFFER
} vl_wl_kind;

#define WL_MAX_OBJS 512

typedef struct vl_wl_shm_buf {
    uint32_t obj_id, pool_id;
    int      fd, w, h, stride;
    size_t   bytes;
    uint8_t *data;
    bool     busy;
} vl_wl_shm_buf;

typedef struct vl_wl_win {
    bool           used, configured, closed, maximized, use_csd, dirty, frame_pending;
    vl_window_id   id;
    vl_window_desc desc;
    char           title[128];
    int            log_w, log_h, pend_w, pend_h, scale;
    uint32_t       wl_surf, xdg_surf, xdg_top, deco_id;
    vl_wl_shm_buf  bufs[2];
    ui_ctx        *ctx;
    float          mx, my;
} vl_wl_win;

typedef struct vl_wl_state {
    int            fd;
    bool           running, sync_done;
    uint32_t       next_id;
    vl_wl_kind     obj_kind[WL_MAX_OBJS];
    int            obj_aux[WL_MAX_OBJS];   /* window index or buffer index */

    /* Outbound & inbound wire buffers */
    uint8_t        tx[16384];
    size_t         tx_len;
    int            tx_fds[8];
    int            tx_nfd;

    uint8_t        rx[32768];
    size_t         rx_len;
    int            rx_fds[32];
    int            rx_nfd, rx_fpos;

    /* Bound compositor globals */
    uint32_t       reg_id, comp_id, comp_ver, shm_id, xdg_id, deco_mgr_id;
    uint32_t       seat_id, seat_ver, ptr_id, kbd_id, touch_id;
    uint32_t       ddm_id, ddm_ver, ddev_id;
    int            output_scale;

    /* Input, DnD & clipboard state */
    int            ptr_win, kbd_win, touch_win, dnd_win;
    uint32_t       last_serial, dnd_offer, sel_offer;
    float          dnd_x, dnd_y;
    bool           offer_has_uri, offer_has_text;
    uint32_t       kbd_mods;
    char           clip_buf[8192];

    vl_pvg_renderer *pvg;
    float            dpi_override;
    int              target_fps;
    vl_wl_win        wins[VL_MAX_WINDOWS];
} vl_wl_state;

static vl_wl_state *g_wl = NULL;

static uint32_t wl_alloc_id(vl_wl_state *w, vl_wl_kind kind, int aux) {
    for (uint32_t id = 2; id < WL_MAX_OBJS; id++) {
        if (w->obj_kind[id] == WLK_NONE) {
            w->obj_kind[id] = kind;
            w->obj_aux[id]  = aux;
            if (id >= w->next_id) w->next_id = id + 1;
            return id;
        }
    }
    return 0;
}

static bool wl_flush(vl_wl_state *w) {
    if (w->tx_len == 0 && w->tx_nfd == 0) return true;
    struct iovec iov = { .iov_base = w->tx, .iov_len = w->tx_len };
    struct msghdr msg;
    memset(&msg, 0, sizeof(msg));
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;

    union { char buf[CMSG_SPACE(sizeof(int) * 8)]; struct cmsghdr align; } cmsg_u;
    if (w->tx_nfd > 0) {
        size_t fdsz = (size_t)w->tx_nfd * sizeof(int);
        memset(&cmsg_u, 0, sizeof(cmsg_u));
        msg.msg_control = cmsg_u.buf;
        msg.msg_controllen = CMSG_SPACE(fdsz);
        struct cmsghdr *cm = CMSG_FIRSTHDR(&msg);
        cm->cmsg_level = SOL_SOCKET;
        cm->cmsg_type  = SCM_RIGHTS;
        cm->cmsg_len   = CMSG_LEN(fdsz);
        memcpy(CMSG_DATA(cm), w->tx_fds, fdsz);
    }

    ssize_t sent = sendmsg(w->fd, &msg, MSG_NOSIGNAL);
    if (sent < 0) return false;
    if ((size_t)sent < w->tx_len) {
        memmove(w->tx, w->tx + sent, w->tx_len - (size_t)sent);
        w->tx_len -= (size_t)sent;
    } else {
        w->tx_len = 0;
    }
    w->tx_nfd = 0;
    return true;
}

static size_t wl_msg_begin(vl_wl_state *w, uint32_t obj, uint16_t opcode) {
    if (w->tx_len + 1024 > sizeof(w->tx) || w->tx_nfd >= 6) wl_flush(w);
    size_t off = w->tx_len;
    uint32_t hdr[2] = { obj, opcode };
    memcpy(w->tx + w->tx_len, hdr, 8);
    w->tx_len += 8;
    return off;
}

static void wl_put_u32(vl_wl_state *w, uint32_t v) {
    memcpy(w->tx + w->tx_len, &v, 4);
    w->tx_len += 4;
}

static void wl_put_i32(vl_wl_state *w, int32_t v) { wl_put_u32(w, (uint32_t)v); }

static void wl_put_str(vl_wl_state *w, const char *s) {
    if (!s) { wl_put_u32(w, 0); return; }
    uint32_t len = (uint32_t)strlen(s) + 1u;
    uint32_t pad = (len + 3u) & ~3u;
    wl_put_u32(w, len);
    memset(w->tx + w->tx_len, 0, pad);
    memcpy(w->tx + w->tx_len, s, len);
    w->tx_len += pad;
}

static void wl_put_fd(vl_wl_state *w, int fd) {
    if (w->tx_nfd >= 8) wl_flush(w);
    w->tx_fds[w->tx_nfd++] = fd;
}

static void wl_msg_end(vl_wl_state *w, size_t off) {
    uint32_t sz = (uint32_t)(w->tx_len - off);
    uint32_t op = 0;
    memcpy(&op, w->tx + off + 4, 4);
    op = (sz << 16) | (op & 0xFFFFu);
    memcpy(w->tx + off + 4, &op, 4);
}

static uint32_t wl_bind_global(vl_wl_state *w, uint32_t name, const char *iface,
                               uint32_t ver, vl_wl_kind kind) {
    uint32_t id = wl_alloc_id(w, kind, 0);
    size_t m = wl_msg_begin(w, w->reg_id, 0);
    wl_put_u32(w, name);
    wl_put_str(w, iface);
    wl_put_u32(w, ver);
    wl_put_u32(w, id);
    wl_msg_end(w, m);
    return id;
}

static void wl_sync_roundtrip(vl_wl_state *w);

/* ============================================================================
 * 2. ANONYMOUS SHM BUFFER POOL, KEYMAP & RFC-2396 URI DECODER
 * ========================================================================= */

static int wl_create_anon_fd(size_t size) {
    char tmpl[128];
    const char *rt = getenv("XDG_RUNTIME_DIR");
    snprintf(tmpl, sizeof(tmpl), "%s/vellum-wl-XXXXXX", (rt && rt[0]) ? rt : "/tmp");
    int fd = mkstemp(tmpl);
    if (fd < 0) return -1;
    unlink(tmpl);
    int fl = fcntl(fd, F_GETFD);
    if (fl >= 0) fcntl(fd, F_SETFD, fl | FD_CLOEXEC);
    if (ftruncate(fd, (off_t)size) != 0) { close(fd); return -1; }
    return fd;
}

static void wl_free_shm_buf(vl_wl_state *w, vl_wl_shm_buf *b) {
    if (b->obj_id) {
        size_t m = wl_msg_begin(w, b->obj_id, 0); wl_msg_end(w, m);
        if (b->obj_id < WL_MAX_OBJS) w->obj_kind[b->obj_id] = WLK_NONE;
    }
    if (b->pool_id) {
        size_t m = wl_msg_begin(w, b->pool_id, 1); wl_msg_end(w, m);
        if (b->pool_id < WL_MAX_OBJS) w->obj_kind[b->pool_id] = WLK_NONE;
    }
    if (b->data && b->data != MAP_FAILED) munmap(b->data, b->bytes);
    if (b->fd >= 0) close(b->fd);
    memset(b, 0, sizeof(*b));
    b->fd = -1;
}

static bool wl_ensure_shm_buf(vl_wl_state *w, int win_idx, int slot, int pw, int ph) {
    vl_wl_shm_buf *b = &w->wins[win_idx].bufs[slot];
    if (b->data && b->w == pw && b->h == ph) return true;
    wl_free_shm_buf(w, b);
    int stride = pw * 4;
    size_t sz = (size_t)stride * (size_t)ph;
    int fd = wl_create_anon_fd(sz);
    if (fd < 0) return false;
    uint8_t *mem = (uint8_t *)mmap(NULL, sz, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (mem == MAP_FAILED) { close(fd); return false; }

    uint32_t pool = wl_alloc_id(w, WLK_SHM_POOL, win_idx);
    size_t m = wl_msg_begin(w, w->shm_id, 0);
    wl_put_u32(w, pool);
    wl_put_fd(w, fd);
    wl_put_i32(w, (int32_t)sz);
    wl_msg_end(w, m);
    wl_flush(w); /* Ensure fd is dispatched immediately before close/reuse */

    uint32_t buf = wl_alloc_id(w, WLK_BUFFER, (win_idx << 1) | slot);
    m = wl_msg_begin(w, pool, 0);
    wl_put_u32(w, buf);
    wl_put_i32(w, 0);
    wl_put_i32(w, pw);
    wl_put_i32(w, ph);
    wl_put_i32(w, stride);
    wl_put_u32(w, 0u); /* WL_SHM_FORMAT_ARGB8888 (premultiplied ARGB32 — native PlutoVG format!) */
    wl_msg_end(w, m);

    b->obj_id = buf; b->pool_id = pool; b->fd = fd;
    b->w = pw; b->h = ph; b->stride = stride; b->bytes = sz;
    b->data = mem; b->busy = false;
    return true;
}

/* Linux input-event-codes (evdev) -> ui_key + ASCII character */
static ui_key wl_evdev_to_key(uint32_t ev, bool shift, char *out_ch) {
    *out_ch = 0;
    static const char lo[58] =
        "\0\0" "1234567890-=\0\0qwertyuiop[]\0\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ";
    static const char hi[58] =
        "\0\0" "!@#$%^&*()_+\0\0QWERTYUIOP{}\0\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
    if (ev < 58 && lo[ev]) *out_ch = shift ? hi[ev] : lo[ev];
    switch (ev) {
        case 1: return UI_KEY_ESCAPE; case 14: return UI_KEY_BACKSPACE;
        case 15: return UI_KEY_TAB;   case 28: case 96: return UI_KEY_ENTER;
        case 57: return UI_KEY_SPACE; case 88: return UI_KEY_F12;
        case 102: return UI_KEY_HOME; case 103: return UI_KEY_UP;
        case 104: return UI_KEY_PAGE_UP; case 105: return UI_KEY_LEFT;
        case 106: return UI_KEY_RIGHT;   case 107: return UI_KEY_END;
        case 108: return UI_KEY_DOWN;    case 109: return UI_KEY_PAGE_DOWN;
        case 111: return UI_KEY_DELETE;
        case 30: return UI_KEY_A; case 46: return UI_KEY_C; case 47: return UI_KEY_V;
        case 45: return UI_KEY_X; case 21: return UI_KEY_Y; case 44: return UI_KEY_Z;
        case 37: return UI_KEY_K;
        default: return UI_KEY_NONE;
    }
}

static int wl_hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static void wl_deliver_uri_list(ui_ctx *ctx, char *buf, float x, float y) {
    char *line = buf;
    while (line && *line) {
        char *nl = strpbrk(line, "\r\n");
        if (nl) { *nl = '\0'; }
        if (strncmp(line, "file://", 7) == 0) {
            const char *s = line + 7;
            if (strncmp(s, "localhost/", 10) == 0) s += 9;
            char dec[1024]; size_t di = 0;
            while (*s && di + 1 < sizeof(dec)) {
                if (s[0] == '%' && s[1] && s[2]) {
                    int h1 = wl_hex_val(s[1]), h2 = wl_hex_val(s[2]);
                    if (h1 >= 0 && h2 >= 0) { dec[di++] = (char)((h1 << 4) | h2); s += 3; continue; }
                }
                dec[di++] = *s++;
            }
            dec[di] = '\0';
            if (di > 0) ui_input_drop_file(ctx, dec, x, y);
        }
        if (!nl) break;
        line = nl + 1;
        while (*line == '\r' || *line == '\n') line++;
    }
}

static size_t wl_read_offer_pipe(vl_wl_state *w, uint32_t offer, const char *mime, char *out, size_t cap) {
    if (!offer || !out || cap < 2) return 0;
    out[0] = '\0';
    int pfd[2];
    if (pipe(pfd) != 0) return 0;
    size_t m = wl_msg_begin(w, offer, 1); /* wl_data_offer.receive */
    wl_put_str(w, mime);
    wl_put_fd(w, pfd[1]);
    wl_msg_end(w, m);
    wl_flush(w);
    close(pfd[1]);

    struct pollfd pf = { .fd = pfd[0], .events = POLLIN };
    size_t tot = 0;
    while (tot + 1 < cap && poll(&pf, 1, 80) > 0 && (pf.revents & (POLLIN | POLLHUP))) {
        ssize_t n = read(pfd[0], out + tot, cap - 1 - tot);
        if (n <= 0) break;
        tot += (size_t)n;
    }
    close(pfd[0]);
    out[tot] = '\0';
    return tot;
}

static const char *wl_clip_get(void *ud) {
    vl_wl_state *w = (vl_wl_state *)ud;
    if (w && w->sel_offer && w->offer_has_text) {
        wl_read_offer_pipe(w, w->sel_offer, "text/plain;charset=utf-8", w->clip_buf, sizeof(w->clip_buf));
    }
    return w ? w->clip_buf : "";
}

static void wl_clip_set(const char *txt, void *ud) {
    vl_wl_state *w = (vl_wl_state *)ud;
    if (!w) return;
    strncpy(w->clip_buf, txt ? txt : "", sizeof(w->clip_buf) - 1);
    w->clip_buf[sizeof(w->clip_buf) - 1] = '\0';
}

/* ============================================================================
 * 3. MULTI-WINDOW CREATION & CLIENT-SIDE DECORATION (CSD) BAR
 * ========================================================================= */

#define WL_CSD_H 34.0f

static int wl_find_win_by_surf(vl_wl_state *w, uint32_t surf_id) {
    for (int i = 0; i < VL_MAX_WINDOWS; i++)
        if (w->wins[i].used && w->wins[i].wl_surf == surf_id) return i;
    return -1;
}

static vl_window_id wl_spawn_window(vl_wl_state *w, const vl_window_desc *d) {
    if (!w || !d || !d->on_frame) return 0;
    int slot = -1;
    for (int i = 0; i < VL_MAX_WINDOWS; i++) if (!w->wins[i].used) { slot = i; break; }
    if (slot < 0) return 0;

    vl_wl_win *wn = &w->wins[slot];
    memset(wn, 0, sizeof(*wn));
    wn->bufs[0].fd = wn->bufs[1].fd = -1;
    wn->used = true;
    wn->id   = slot + 1;
    wn->desc = *d;
    wn->log_w = d->width > 0 ? d->width : 1280;
    wn->log_h = d->height > 0 ? d->height : 820;
    wn->scale = w->output_scale > 0 ? w->output_scale : 1;
    wn->use_csd = (w->deco_mgr_id == 0);
    wn->dirty = true;
    strncpy(wn->title, d->title ? d->title : "Vellum UI", sizeof(wn->title) - 1);

    /* Create wl_surface + xdg_surface + xdg_toplevel */
    wn->wl_surf = wl_alloc_id(w, WLK_SURFACE, slot);
    size_t m = wl_msg_begin(w, w->comp_id, 0); wl_put_u32(w, wn->wl_surf); wl_msg_end(w, m);

    wn->xdg_surf = wl_alloc_id(w, WLK_XDG_SURF, slot);
    m = wl_msg_begin(w, w->xdg_id, 2); wl_put_u32(w, wn->xdg_surf); wl_put_u32(w, wn->wl_surf); wl_msg_end(w, m);

    wn->xdg_top = wl_alloc_id(w, WLK_XDG_TOP, slot);
    m = wl_msg_begin(w, wn->xdg_surf, 1); wl_put_u32(w, wn->xdg_top); wl_msg_end(w, m);

    m = wl_msg_begin(w, wn->xdg_top, 2); wl_put_str(w, wn->title); wl_msg_end(w, m);
    m = wl_msg_begin(w, wn->xdg_top, 3); wl_put_str(w, d->app_id ? d->app_id : "dev.vellum.app"); wl_msg_end(w, m);
    if (d->min_width > 0 || d->min_height > 0) {
        m = wl_msg_begin(w, wn->xdg_top, 8);
        wl_put_i32(w, d->min_width); wl_put_i32(w, d->min_height);
        wl_msg_end(w, m);
    }

    if (w->deco_mgr_id) {
        wn->deco_id = wl_alloc_id(w, WLK_DECO, slot);
        m = wl_msg_begin(w, w->deco_mgr_id, 1);
        wl_put_u32(w, wn->deco_id); wl_put_u32(w, wn->xdg_top);
        wl_msg_end(w, m);
        m = wl_msg_begin(w, wn->deco_id, 1); wl_put_u32(w, 2u); /* SERVER_SIDE */ wl_msg_end(w, m);
    }

    /* Initial empty commit triggers compositor's xdg_surface.configure! */
    m = wl_msg_begin(w, wn->wl_surf, 6); wl_msg_end(w, m);
    wl_flush(w);

    ui_config ucfg = {
        .measure_text  = vl_pvg_measure_text,
        .user_data     = w->pvg,
        .clipboard_get = wl_clip_get,
        .clipboard_set = wl_clip_set,
        .theme         = d->theme
    };
    wn->ctx = ui_create(&ucfg);
    if (d->on_init) d->on_init(wn->ctx, wn->id, d->user_data);
    return wn->id;
}

static void wl_destroy_window(vl_wl_state *w, int slot) {
    vl_wl_win *wn = &w->wins[slot];
    if (!wn->used) return;
    if (wn->desc.on_close && wn->ctx) wn->desc.on_close(wn->ctx, wn->id, wn->desc.user_data);
    if (wn->ctx) ui_destroy(wn->ctx);
    if (wn->deco_id)  { size_t m = wl_msg_begin(w, wn->deco_id, 0);  wl_msg_end(w, m); w->obj_kind[wn->deco_id] = WLK_NONE; }
    if (wn->xdg_top)  { size_t m = wl_msg_begin(w, wn->xdg_top, 0);  wl_msg_end(w, m); w->obj_kind[wn->xdg_top] = WLK_NONE; }
    if (wn->xdg_surf) { size_t m = wl_msg_begin(w, wn->xdg_surf, 0); wl_msg_end(w, m); w->obj_kind[wn->xdg_surf] = WLK_NONE; }
    if (wn->wl_surf)  { size_t m = wl_msg_begin(w, wn->wl_surf, 0);  wl_msg_end(w, m); w->obj_kind[wn->wl_surf] = WLK_NONE; }
    wl_free_shm_buf(w, &wn->bufs[0]);
    wl_free_shm_buf(w, &wn->bufs[1]);
    wl_flush(w);
    memset(wn, 0, sizeof(*wn));
    if (w->ptr_win == slot) w->ptr_win = -1;
    if (w->kbd_win == slot) w->kbd_win = -1;
}

static void wl_render_window(vl_wl_state *w, int slot, float dt) {
    vl_wl_win *wn = &w->wins[slot];
    if (!wn->used || !wn->configured || !wn->ctx) return;

    int bidx = !wn->bufs[0].busy ? 0 : (!wn->bufs[1].busy ? 1 : 0);
    float dpi = w->dpi_override > 0.25f ? w->dpi_override : (float)(wn->scale > 0 ? wn->scale : 1);
    int pw = (int)ceilf((float)wn->log_w * dpi);
    int ph = (int)ceilf((float)wn->log_h * dpi);
    if (pw < 16) pw = 16;
    if (ph < 16) ph = 16;
    if (!wl_ensure_shm_buf(w, slot, bidx, pw, ph)) return;

    ui_begin_frame(wn->ctx, (float)wn->log_w, (float)wn->log_h, dt);
    if (wn->use_csd) {
        /* Sleek native Client-Side Decoration bar for GNOME / Weston compositors */
        const ui_theme *t = ui_get_theme();
        ui_col_begin(&(ui_box_desc){ .width = UI_FILL, .height = UI_FILL });
        {
            ui_response tb = ui_row_begin(&(ui_box_desc){
                .id = "vl_wl_csd", .width = UI_FILL, .height = UI_PX(WL_CSD_H),
                .padding = UI_PAD(0.0f, 12.0f), .gap = 8.0f, .align = UI_ALIGN_CENTER,
                .bg = t->bg_surface, .border = UI_BORDER_BOTTOM(1.0f, t->border),
                .interactive = true
            });
            ui_text_ex(wn->title, .size = 12.5f, .weight = UI_WEIGHT_SEMIBOLD, .color = t->text_secondary);
            ui_spacer();
            if (ui_icon_button("vl_csd_min", UI_ICON_MINUS, UI_BTN_GHOST, "Minimize")) {
                size_t m = wl_msg_begin(w, wn->xdg_top, 13); wl_msg_end(w, m);
            }
            if (ui_icon_button("vl_csd_max", UI_ICON_LAYERS, UI_BTN_GHOST, "Maximize")) {
                size_t m = wl_msg_begin(w, wn->xdg_top, wn->maximized ? 10 : 9); wl_msg_end(w, m);
                wn->maximized = !wn->maximized;
            }
            if (ui_icon_button("vl_csd_cls", UI_ICON_X, UI_BTN_GHOST, "Close")) {
                wn->closed = true;
            }
            ui_box_end();
            if (tb.pressed && w->seat_id && wn->mx < (float)wn->log_w - 110.0f) {
                size_t m = wl_msg_begin(w, wn->xdg_top, 5);
                wl_put_u32(w, w->seat_id); wl_put_u32(w, w->last_serial);
                wl_msg_end(w, m);
            }
            ui_col_begin(&(ui_box_desc){ .width = UI_FILL, .height = UI_FILL, .clip = true });
            wn->desc.on_frame(wn->ctx, wn->id, wn->desc.user_data);
            ui_box_end();
        }
        ui_box_end();
    } else {
        wn->desc.on_frame(wn->ctx, wn->id, wn->desc.user_data);
    }
    ui_cmd_list cmds = ui_end_frame(wn->ctx);

    vl_wl_shm_buf *b = &wn->bufs[bidx];
    memset(b->data, 0, b->bytes);
    vl_pvg_render_buffer(w->pvg, cmds, b->data, pw, ph, b->stride, dpi);
    b->busy = true;

    /* Set HiDPI scale (v3+), attach buffer, full surface damage, request frame cb, commit */
    size_t m;
    if (w->comp_ver >= 3 && wn->scale > 1 && w->dpi_override <= 0.0f) {
        m = wl_msg_begin(w, wn->wl_surf, 8); wl_put_i32(w, wn->scale); wl_msg_end(w, m);
    }
    m = wl_msg_begin(w, wn->wl_surf, 1);
    wl_put_u32(w, b->obj_id); wl_put_i32(w, 0); wl_put_i32(w, 0);
    wl_msg_end(w, m);

    m = wl_msg_begin(w, wn->wl_surf, 2);
    wl_put_i32(w, 0); wl_put_i32(w, 0); wl_put_i32(w, wn->log_w); wl_put_i32(w, wn->log_h);
    wl_msg_end(w, m);

    if (!wn->frame_pending) {
        uint32_t fcb = wl_alloc_id(w, WLK_FRAME_CB, slot);
        if (fcb) {
            m = wl_msg_begin(w, wn->wl_surf, 3); wl_put_u32(w, fcb); wl_msg_end(w, m);
            wn->frame_pending = true;
        }
    }
    m = wl_msg_begin(w, wn->wl_surf, 6); wl_msg_end(w, m);
    wl_flush(w);
}

/* ============================================================================
 * 4. WAYLAND INBOUND EVENT DISPATCHER
 * ========================================================================= */

static uint32_t rd_u32(const uint8_t *p, size_t *o) { uint32_t v; memcpy(&v, p + *o, 4); *o += 4; return v; }
static int32_t  rd_i32(const uint8_t *p, size_t *o) { return (int32_t)rd_u32(p, o); }
static float    rd_fix(const uint8_t *p, size_t *o) { return (float)rd_i32(p, o) * (1.0f / 256.0f); }
static const char *rd_str(const uint8_t *p, size_t *o, size_t end) {
    if (*o + 4 > end) return "";
    uint32_t len = rd_u32(p, o);
    if (len == 0) return "";
    uint32_t pad = (len + 3u) & ~3u;
    if (*o + pad > end) { *o = end; return ""; }
    const char *s = (const char *)(p + *o);
    *o += pad;
    return s;
}
static int pop_rx_fd(vl_wl_state *w) {
    return (w->rx_fpos < w->rx_nfd) ? w->rx_fds[w->rx_fpos++] : -1;
}

static void wl_handle_event(vl_wl_state *w, uint32_t oid, uint16_t op, const uint8_t *pl, size_t len) {
    if (oid >= WL_MAX_OBJS) return;
    vl_wl_kind kind = w->obj_kind[oid];
    int aux = w->obj_aux[oid];
    size_t o = 0;

    switch (kind) {
        case WLK_DISPLAY:
            if (op == 0) { /* error */
                uint32_t eobj = rd_u32(pl, &o), code = rd_u32(pl, &o);
                const char *msg = rd_str(pl, &o, len);
                fprintf(stderr, "[vellum_wayland] protocol error obj=%u code=%u: %s\n", eobj, code, msg);
                w->running = false;
            } else if (op == 1) { /* delete_id */
                uint32_t did = rd_u32(pl, &o);
                if (did < WL_MAX_OBJS) w->obj_kind[did] = WLK_NONE;
            }
            break;

        case WLK_REGISTRY:
            if (op == 0) { /* global */
                uint32_t name = rd_u32(pl, &o);
                const char *iface = rd_str(pl, &o, len);
                uint32_t ver = rd_u32(pl, &o);
                if (strcmp(iface, "wl_compositor") == 0 && !w->comp_id) {
                    w->comp_ver = ver < 4 ? ver : 4;
                    w->comp_id  = wl_bind_global(w, name, iface, w->comp_ver, WLK_COMPOSITOR);
                } else if (strcmp(iface, "wl_shm") == 0 && !w->shm_id) {
                    w->shm_id = wl_bind_global(w, name, iface, 1, WLK_SHM);
                } else if (strcmp(iface, "xdg_wm_base") == 0 && !w->xdg_id) {
                    w->xdg_id = wl_bind_global(w, name, iface, ver < 2 ? ver : 2, WLK_XDG_BASE);
                } else if (strcmp(iface, "zxdg_decoration_manager_v1") == 0 && !w->deco_mgr_id) {
                    w->deco_mgr_id = wl_bind_global(w, name, iface, 1, WLK_DECO_MGR);
                } else if (strcmp(iface, "wl_output") == 0 && ver >= 2) {
                    wl_bind_global(w, name, iface, 2, WLK_OUTPUT);
                } else if (strcmp(iface, "wl_seat") == 0 && !w->seat_id) {
                    w->seat_ver = ver < 5 ? ver : 5;
                    w->seat_id  = wl_bind_global(w, name, iface, w->seat_ver, WLK_SEAT);
                } else if (strcmp(iface, "wl_data_device_manager") == 0 && !w->ddm_id) {
                    w->ddm_ver = ver < 3 ? ver : 3;
                    w->ddm_id  = wl_bind_global(w, name, iface, w->ddm_ver, WLK_DDM);
                }
            }
            break;

        case WLK_SYNC_CB:
            if (op == 0) { w->sync_done = true; w->obj_kind[oid] = WLK_NONE; }
            break;

        case WLK_FRAME_CB:
            if (op == 0) {
                if (aux >= 0 && aux < VL_MAX_WINDOWS) w->wins[aux].frame_pending = false;
                w->obj_kind[oid] = WLK_NONE;
            }
            break;

        case WLK_BUFFER:
            if (op == 0) { /* release */
                int wi = aux >> 1, bi = aux & 1;
                if (wi >= 0 && wi < VL_MAX_WINDOWS) w->wins[wi].bufs[bi].busy = false;
            }
            break;

        case WLK_OUTPUT:
            if (op == 3) { /* scale */
                int32_t sc = rd_i32(pl, &o);
                if (sc > w->output_scale && sc <= 4) w->output_scale = sc;
            }
            break;

        case WLK_XDG_BASE:
            if (op == 0) { /* ping -> pong! */
                uint32_t ser = rd_u32(pl, &o);
                size_t m = wl_msg_begin(w, oid, 3); wl_put_u32(w, ser); wl_msg_end(w, m);
                wl_flush(w);
            }
            break;

        case WLK_XDG_SURF:
            if (op == 0 && aux >= 0 && aux < VL_MAX_WINDOWS) { /* configure */
                uint32_t ser = rd_u32(pl, &o);
                size_t m = wl_msg_begin(w, oid, 4); wl_put_u32(w, ser); wl_msg_end(w, m);
                vl_wl_win *wn = &w->wins[aux];
                if (wn->pend_w > 0 && wn->pend_h > 0) {
                    wn->log_w = wn->pend_w; wn->log_h = wn->pend_h;
                    wn->pend_w = wn->pend_h = 0;
                }
                wn->configured = true;
                wn->dirty = true;
                wl_flush(w);
            }
            break;

        case WLK_XDG_TOP:
            if (aux >= 0 && aux < VL_MAX_WINDOWS) {
                if (op == 0) { /* configure(w, h, states) */
                    w->wins[aux].pend_w = rd_i32(pl, &o);
                    w->wins[aux].pend_h = rd_i32(pl, &o);
                } else if (op == 1) { /* close */
                    w->wins[aux].closed = true;
                }
            }
            break;

        case WLK_DECO:
            if (op == 0 && aux >= 0 && aux < VL_MAX_WINDOWS) {
                uint32_t mode = rd_u32(pl, &o);
                w->wins[aux].use_csd = (mode != 2u);
            }
            break;

        case WLK_SEAT:
            if (op == 0) { /* capabilities */
                uint32_t caps = rd_u32(pl, &o);
                if ((caps & 1u) && !w->ptr_id) {
                    w->ptr_id = wl_alloc_id(w, WLK_POINTER, 0);
                    size_t m = wl_msg_begin(w, oid, 0); wl_put_u32(w, w->ptr_id); wl_msg_end(w, m);
                }
                if ((caps & 2u) && !w->kbd_id) {
                    w->kbd_id = wl_alloc_id(w, WLK_KEYBOARD, 0);
                    size_t m = wl_msg_begin(w, oid, 1); wl_put_u32(w, w->kbd_id); wl_msg_end(w, m);
                }
                if ((caps & 4u) && !w->touch_id) {
                    w->touch_id = wl_alloc_id(w, WLK_TOUCH, 0);
                    size_t m = wl_msg_begin(w, oid, 2); wl_put_u32(w, w->touch_id); wl_msg_end(w, m);
                }
                if (w->ddm_id && !w->ddev_id) {
                    w->ddev_id = wl_alloc_id(w, WLK_DATA_DEV, 0);
                    size_t m = wl_msg_begin(w, w->ddm_id, 1);
                    wl_put_u32(w, w->ddev_id); wl_put_u32(w, oid);
                    wl_msg_end(w, m);
                }
                wl_flush(w);
            }
            break;

        case WLK_POINTER:
            if (op == 0) { /* enter */
                w->last_serial = rd_u32(pl, &o);
                uint32_t sf = rd_u32(pl, &o);
                float sx = rd_fix(pl, &o), sy = rd_fix(pl, &o);
                w->ptr_win = wl_find_win_by_surf(w, sf);
                if (w->ptr_win >= 0) {
                    w->wins[w->ptr_win].mx = sx; w->wins[w->ptr_win].my = sy;
                    ui_input_mouse_move(w->wins[w->ptr_win].ctx, sx, sy);
                }
            } else if (op == 1) {
                w->ptr_win = -1;
            } else if (op == 2 && w->ptr_win >= 0) { /* motion */
                (void)rd_u32(pl, &o);
                float sx = rd_fix(pl, &o), sy = rd_fix(pl, &o);
                w->wins[w->ptr_win].mx = sx; w->wins[w->ptr_win].my = sy;
                ui_input_mouse_move(w->wins[w->ptr_win].ctx, sx, sy);
            } else if (op == 3 && w->ptr_win >= 0) { /* button */
                w->last_serial = rd_u32(pl, &o);
                (void)rd_u32(pl, &o);
                uint32_t btn = rd_u32(pl, &o), st = rd_u32(pl, &o);
                ui_mouse_button mb = (btn == 0x111) ? UI_MOUSE_RIGHT : (btn == 0x112 ? UI_MOUSE_MIDDLE : UI_MOUSE_LEFT);
                ui_input_mouse_button(w->wins[w->ptr_win].ctx, mb, st == 1u);
            } else if (op == 4 && w->ptr_win >= 0) { /* axis */
                (void)rd_u32(pl, &o);
                uint32_t axis = rd_u32(pl, &o);
                float val = rd_fix(pl, &o) * 0.1f;
                ui_input_scroll(w->wins[w->ptr_win].ctx, axis == 1 ? val : 0.0f, axis == 0 ? val : 0.0f);
            }
            break;

        case WLK_KEYBOARD:
            if (op == 0) { /* keymap (close received fd cleanly) */
                int kfd = pop_rx_fd(w);
                if (kfd >= 0) close(kfd);
            } else if (op == 1) {
                w->last_serial = rd_u32(pl, &o);
                w->kbd_win = wl_find_win_by_surf(w, rd_u32(pl, &o));
            } else if (op == 2) {
                w->kbd_win = -1;
            } else if (op == 3 && w->kbd_win >= 0) { /* key */
                w->last_serial = rd_u32(pl, &o);
                (void)rd_u32(pl, &o);
                uint32_t ev = rd_u32(pl, &o), st = rd_u32(pl, &o);
                char ch = 0;
                ui_key uk = wl_evdev_to_key(ev, (w->kbd_mods & UI_MOD_SHIFT) != 0, &ch);
                if (uk) ui_input_key(w->wins[w->kbd_win].ctx, uk, st == 1u, w->kbd_mods);
                if (st == 1u && ch >= 32 && !(w->kbd_mods & (UI_MOD_CTRL | UI_MOD_ALT | UI_MOD_SUPER))) {
                    char s[2] = { ch, '\0' };
                    ui_input_text(w->wins[w->kbd_win].ctx, s);
                }
            } else if (op == 4) { /* modifiers */
                (void)rd_u32(pl, &o);
                uint32_t dep = rd_u32(pl, &o);
                w->kbd_mods = 0;
                if (dep & 1u)  w->kbd_mods |= UI_MOD_SHIFT;
                if (dep & 4u)  w->kbd_mods |= UI_MOD_CTRL;
                if (dep & 8u)  w->kbd_mods |= UI_MOD_ALT;
                if (dep & 64u) w->kbd_mods |= UI_MOD_SUPER;
            }
            break;

        case WLK_TOUCH:
            if (op == 0) { /* down */
                w->last_serial = rd_u32(pl, &o); (void)rd_u32(pl, &o);
                uint32_t sf = rd_u32(pl, &o);
                int32_t tid = rd_i32(pl, &o);
                float tx = rd_fix(pl, &o), ty = rd_fix(pl, &o);
                w->touch_win = wl_find_win_by_surf(w, sf);
                if (w->touch_win >= 0)
                    ui_input_touch(w->wins[w->touch_win].ctx, tid, UI_TOUCH_DOWN, tx, ty);
            } else if (op == 1 && w->touch_win >= 0) { /* up */
                (void)rd_u32(pl, &o); (void)rd_u32(pl, &o);
                int32_t tid = rd_i32(pl, &o);
                ui_input_touch(w->wins[w->touch_win].ctx, tid, UI_TOUCH_UP, 0, 0);
            } else if (op == 2 && w->touch_win >= 0) { /* motion */
                (void)rd_u32(pl, &o);
                int32_t tid = rd_i32(pl, &o);
                float tx = rd_fix(pl, &o), ty = rd_fix(pl, &o);
                ui_input_touch(w->wins[w->touch_win].ctx, tid, UI_TOUCH_MOVE, tx, ty);
            } else if (op == 4 && w->touch_win >= 0) { /* cancel */
                ui_input_touch(w->wins[w->touch_win].ctx, 0, UI_TOUCH_CANCEL, 0, 0);
            }
            break;

        case WLK_DATA_DEV:
            if (op == 0) { /* data_offer(new_id) */
                uint32_t noid = rd_u32(pl, &o);
                if (noid < WL_MAX_OBJS) w->obj_kind[noid] = WLK_DATA_OFFER;
                w->offer_has_uri = w->offer_has_text = false;
            } else if (op == 1) { /* enter (OS file drag entered window!) */
                uint32_t ser = rd_u32(pl, &o), sf = rd_u32(pl, &o);
                w->dnd_x = rd_fix(pl, &o); w->dnd_y = rd_fix(pl, &o);
                w->dnd_offer = rd_u32(pl, &o);
                w->dnd_win = wl_find_win_by_surf(w, sf);
                if (w->dnd_offer && w->offer_has_uri) {
                    size_t m = wl_msg_begin(w, w->dnd_offer, 0);
                    wl_put_u32(w, ser); wl_put_str(w, "text/uri-list");
                    wl_msg_end(w, m);
                    if (w->ddm_ver >= 3) {
                        m = wl_msg_begin(w, w->dnd_offer, 4);
                        wl_put_u32(w, 1u); wl_put_u32(w, 1u); /* COPY */
                        wl_msg_end(w, m);
                    }
                    wl_flush(w);
                }
                if (w->dnd_win >= 0)
                    ui_input_drag_hover(w->wins[w->dnd_win].ctx, true, w->dnd_x, w->dnd_y);
            } else if (op == 2) { /* leave */
                if (w->dnd_win >= 0)
                    ui_input_drag_hover(w->wins[w->dnd_win].ctx, false, 0.0f, 0.0f);
                w->dnd_win = -1; w->dnd_offer = 0;
            } else if (op == 3 && w->dnd_win >= 0) { /* motion */
                (void)rd_u32(pl, &o);
                w->dnd_x = rd_fix(pl, &o); w->dnd_y = rd_fix(pl, &o);
                ui_input_drag_hover(w->wins[w->dnd_win].ctx, true, w->dnd_x, w->dnd_y);
            } else if (op == 4 && w->dnd_win >= 0 && w->dnd_offer) { /* drop! */
                char uris[8192];
                if (wl_read_offer_pipe(w, w->dnd_offer, "text/uri-list", uris, sizeof(uris)) > 0) {
                    wl_deliver_uri_list(w->wins[w->dnd_win].ctx, uris, w->dnd_x, w->dnd_y);
                }
                ui_input_drag_hover(w->wins[w->dnd_win].ctx, false, 0.0f, 0.0f);
                if (w->ddm_ver >= 3) { size_t m = wl_msg_begin(w, w->dnd_offer, 3); wl_msg_end(w, m); }
                size_t m = wl_msg_begin(w, w->dnd_offer, 2); wl_msg_end(w, m);
                wl_flush(w);
                w->dnd_offer = 0;
            } else if (op == 5) { /* selection */
                w->sel_offer = rd_u32(pl, &o);
            }
            break;

        case WLK_DATA_OFFER:
            if (op == 0) {
                const char *mime = rd_str(pl, &o, len);
                if (strcmp(mime, "text/uri-list") == 0) w->offer_has_uri = true;
                if (strncmp(mime, "text/plain", 10) == 0) w->offer_has_text = true;
            }
            break;

        default:
            break;
    }
}

static bool wl_pump_socket(vl_wl_state *w, int timeout_ms) {
    wl_flush(w);
    struct pollfd pf = { .fd = w->fd, .events = POLLIN };
    int pr = poll(&pf, 1, timeout_ms);
    if (pr < 0) return (errno == EINTR);
    if (pr == 0) return true;
    if (pf.revents & (POLLERR | POLLHUP | POLLNVAL)) return false;

    struct iovec iov = { .iov_base = w->rx + w->rx_len, .iov_len = sizeof(w->rx) - w->rx_len };
    union { char buf[CMSG_SPACE(sizeof(int) * 16)]; struct cmsghdr align; } cmsg_u;
    struct msghdr msg;
    memset(&msg, 0, sizeof(msg));
    msg.msg_iov = &iov; msg.msg_iovlen = 1;
    msg.msg_control = cmsg_u.buf; msg.msg_controllen = sizeof(cmsg_u.buf);

    ssize_t n = recvmsg(w->fd, &msg, MSG_DONTWAIT);
    if (n <= 0) return (n < 0 && (errno == EAGAIN || errno == EINTR));
    w->rx_len += (size_t)n;

    w->rx_nfd = w->rx_fpos = 0;
    for (struct cmsghdr *cm = CMSG_FIRSTHDR(&msg); cm; cm = CMSG_NXTHDR(&msg, cm)) {
        if (cm->cmsg_level == SOL_SOCKET && cm->cmsg_type == SCM_RIGHTS) {
            int cnt = (int)((cm->cmsg_len - CMSG_LEN(0)) / sizeof(int));
            int fds[16];
            if (cnt > 16) cnt = 16;
            memcpy(fds, CMSG_DATA(cm), (size_t)cnt * sizeof(int));
            for (int i = 0; i < cnt && w->rx_nfd < 32; i++) w->rx_fds[w->rx_nfd++] = fds[i];
        }
    }

    size_t pos = 0;
    while (pos + 8 <= w->rx_len) {
        uint32_t oid, sz_op;
        memcpy(&oid, w->rx + pos, 4);
        memcpy(&sz_op, w->rx + pos + 4, 4);
        uint32_t msz = sz_op >> 16;
        uint16_t op  = (uint16_t)(sz_op & 0xFFFFu);
        if (msz < 8 || pos + msz > w->rx_len) break;
        wl_handle_event(w, oid, op, w->rx + pos + 8, msz - 8);
        pos += msz;
    }
    if (pos > 0) {
        memmove(w->rx, w->rx + pos, w->rx_len - pos);
        w->rx_len -= pos;
    }
    while (w->rx_fpos < w->rx_nfd) close(w->rx_fds[w->rx_fpos++]);
    return true;
}

static void wl_sync_roundtrip(vl_wl_state *w) {
    w->sync_done = false;
    uint32_t cb = wl_alloc_id(w, WLK_SYNC_CB, 0);
    size_t m = wl_msg_begin(w, 1u, 0); wl_put_u32(w, cb); wl_msg_end(w, m);
    while (w->running && !w->sync_done) {
        if (!wl_pump_socket(w, 500)) { w->running = false; break; }
    }
}

/* ============================================================================
 * 5. PUBLIC WAYLAND ENTRY POINT & CONNECTION PROBE
 * ========================================================================= */

static int wl_connect_socket(void) {
    const char *wd = getenv("WAYLAND_DISPLAY");
    const char *rt = getenv("XDG_RUNTIME_DIR");
    if (!wd || !wd[0]) wd = "wayland-0";

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    if (wd[0] == '/') {
        if (strlen(wd) >= sizeof(addr.sun_path)) return -1;
        strcpy(addr.sun_path, wd);
    } else {
        if (!rt || !rt[0]) return -1;
        if (snprintf(addr.sun_path, sizeof(addr.sun_path), "%s/%s", rt, wd) >= (int)sizeof(addr.sun_path))
            return -1;
    }

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int fl = fcntl(fd, F_GETFD);
    if (fl >= 0) fcntl(fd, F_SETFD, fl | FD_CLOEXEC);
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

bool vl_wayland_available(void) {
    const char *wd = getenv("WAYLAND_DISPLAY");
    if (!wd || !wd[0]) return false;
    int fd = wl_connect_socket();
    if (fd < 0) return false;
    close(fd);
    return true;
}

/* Package-internal Wayland multi-window hooks called by vellum_platform */
vl_window_id vl_wl_open_secondary(const vl_window_desc *d) { return g_wl ? wl_spawn_window(g_wl, d) : 0; }
void vl_wl_close_win(vl_window_id id) {
    if (g_wl && id >= 1 && id <= VL_MAX_WINDOWS && g_wl->wins[id-1].used)
        g_wl->wins[id-1].closed = true;
}
void vl_wl_title_win(vl_window_id id, const char *title) {
    if (!g_wl || !title || id < 1 || id > VL_MAX_WINDOWS || !g_wl->wins[id-1].used) return;
    vl_wl_win *wn = &g_wl->wins[id - 1];
    strncpy(wn->title, title, sizeof(wn->title) - 1);
    size_t m = wl_msg_begin(g_wl, wn->xdg_top, 2); wl_put_str(g_wl, wn->title); wl_msg_end(g_wl, m);
    wl_flush(g_wl);
}
void vl_wl_quit(void) { if (g_wl) g_wl->running = false; }
int  vl_wl_count(void) {
    if (!g_wl) return 0;
    int c = 0;
    for (int i = 0; i < VL_MAX_WINDOWS; i++) if (g_wl->wins[i].used) c++;
    return c;
}

static double wl_now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

int vl_wayland_run(const vl_app_desc *desc) {
    if (!desc || !desc->main_window.on_frame) return 1;
    int fd = wl_connect_socket();
    if (fd < 0) return 1;

    vl_wl_state *w = (vl_wl_state *)calloc(1, sizeof(*w));
    if (!w) { close(fd); return 1; }
    w->fd = fd;
    w->running = true;
    w->obj_kind[1] = WLK_DISPLAY;
    w->output_scale = 1;
    w->ptr_win = w->kbd_win = w->touch_win = w->dnd_win = -1;
    w->dpi_override = desc->dpi_override;
    w->target_fps = desc->target_fps > 0 ? desc->target_fps : 60;

    /* Enumerate compositor globals + wait for wl_output scale / seat capabilities */
    w->reg_id = wl_alloc_id(w, WLK_REGISTRY, 0);
    size_t m = wl_msg_begin(w, 1u, 1); wl_put_u32(w, w->reg_id); wl_msg_end(w, m);
    wl_sync_roundtrip(w);
    wl_sync_roundtrip(w);

    if (!w->comp_id || !w->shm_id || !w->xdg_id) {
        fprintf(stderr, "[vellum_wayland] compositor missing wl_compositor/wl_shm/xdg_wm_base\n");
        close(w->fd); free(w);
        return 1;
    }

    w->pvg = vl_pvg_create();
    if (!w->pvg) { close(w->fd); free(w); return 1; }

    g_wl = w;
    if (!wl_spawn_window(w, &desc->main_window)) {
        g_wl = NULL; vl_pvg_destroy(w->pvg); close(w->fd); free(w); return 1;
    }
    wl_sync_roundtrip(w);

    /* Optional diagnostic auto-exit (VL_MAX_FRAMES=N) for CI/Weston verification */
    const char *mf_env = getenv("VL_MAX_FRAMES");
    int max_frames = (mf_env && mf_env[0]) ? atoi(mf_env) : 0;
    int frames = 0;

    double prev = wl_now_sec();
    int frame_ms = 1000 / w->target_fps;

    while (w->running) {
        if (!wl_pump_socket(w, frame_ms)) break;
        while (wl_pump_socket(w, 0) && w->rx_len > 0) {}

        double now = wl_now_sec();
        float dt = (float)(now - prev);
        if (dt < 0.001f) dt = 0.001f;
        if (dt > 0.05f)  dt = 0.05f;
        prev = now;

        int alive = 0;
        for (int i = 0; i < VL_MAX_WINDOWS; i++) {
            if (!w->wins[i].used) continue;
            if (w->wins[i].closed) {
                bool was_main = (i == 0);
                wl_destroy_window(w, i);
                if (was_main) { w->running = false; break; }
                continue;
            }
            alive++;
            wl_render_window(w, i, dt);
        }
        if (alive == 0) break;
        if (max_frames > 0 && ++frames >= max_frames) {
            wl_sync_roundtrip(w);
            break;
        }
    }

    for (int i = 0; i < VL_MAX_WINDOWS; i++) wl_destroy_window(w, i);
    g_wl = NULL;
    vl_pvg_destroy(w->pvg);
    close(w->fd);
    free(w);
    return 0;
}

#endif /* __linux__ */
