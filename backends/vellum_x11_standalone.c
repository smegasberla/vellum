/*
 * vellum_x11_standalone.c — Zero-Shared-Library Pure X11 / XWayland Client (C99 + POSIX)
 *
 * Speaks the X11R6 wire protocol directly over Unix domain (filesystem + Linux
 * abstract) or TCP sockets — requiring ZERO runtime shared libraries (no libX11,
 * no libxcb, no libSDL2, no libGL). Compiles cleanly with `musl-gcc -static`
 * into a single universal Linux x86_64 executable that runs on every desktop
 * distribution (X11 and Wayland via XWayland).
 *
 * Features:
 *   - $DISPLAY & $XAUTHORITY / ~/.Xauthority (FamilyLocal, FamilyWild for XWayland)
 *   - Zero-copy MIT-SHM framebuffer blitting with automatic striped PutImage fallback
 *   - ICCCM + EWMH (_NET_WM_NAME, WM_CLASS, _NET_WM_ICON, _NET_WM_PING, WM_DELETE_WINDOW)
 *   - Automatic HiDPI detection (Xft.dpi / GDK_SCALE / QT_SCALE_FACTOR / VELLUM_SCALE)
 *     plus live Ctrl+= / Ctrl+- / Ctrl+0 runtime UI zoom
 *   - Live GetKeyboardMapping international layout support (Shift, CapsLock, AltGr, UTF-8)
 *   - Full bidirectional X11 CLIPBOARD (UTF8_STRING copy & paste)
 *   - Dynamic system mouse cursors (arrow, pointer, I-beam, resize, not-allowed)
 */

#define _GNU_SOURCE
#include "vellum_standalone.h"
#include "vellum_platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>

/* ============================================================================
 * LITTLE / BIG ENDIAN HELPERS & FULL SOCKET I/O
 * ========================================================================= */

static inline uint16_t rd_u16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}
static inline int16_t rd_i16(const uint8_t *p) {
    return (int16_t)rd_u16(p);
}
static inline uint32_t rd_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline void wr_u16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}
static inline void wr_u32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}
static inline size_t pad4(size_t n) { return (n + 3u) & ~(size_t)3u; }

static bool x_write_all(int fd, const void *buf, size_t len) {
    const uint8_t *p = (const uint8_t *)buf;
    while (len > 0) {
        ssize_t n = send(fd, p, len, MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (n == 0) return false;
        p += (size_t)n;
        len -= (size_t)n;
    }
    return true;
}

static bool x_read_all(int fd, void *buf, size_t len) {
    uint8_t *p = (uint8_t *)buf;
    while (len > 0) {
        ssize_t n = recv(fd, p, len, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (n == 0) return false;
        p += (size_t)n;
        len -= (size_t)n;
    }
    return true;
}

static double monotonic_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

/* ============================================================================
 * X11 CLIENT STATE
 * ========================================================================= */

#define MAX_PENDING_EVENTS 512

typedef struct x11_conn {
    int       fd;
    uint32_t  rid_base;
    uint32_t  rid_mask;
    uint32_t  rid_shift;
    uint32_t  rid_next;
    uint32_t  max_req_words;

    uint32_t  root;
    uint32_t  root_visual;
    uint8_t   root_depth;
    uint8_t   pixmap_bpp;
    bool      swap_rb;
    uint16_t  screen_w;
    uint16_t  screen_h;
    uint16_t  screen_mm_w;
    uint16_t  screen_mm_h;

    uint8_t   min_keycode;
    uint8_t   max_keycode;
    uint8_t   syms_per_kc;
    uint32_t *keymap;       /* (max_keycode - min_keycode + 1) * syms_per_kc */
    bool      altgr_down;

    uint32_t  win;
    uint32_t  gc;
    uint32_t  cursors[8];
    int       active_cursor;
    vl_pvg_renderer *ren;

    /* MIT-SHM framebuffer */
    bool      has_shm_ext;
    uint8_t   shm_opcode;
    bool      using_shm;
    int       shmid;
    uint32_t  shmseg;
    uint8_t  *fb;
    int       fb_w;
    int       fb_h;

    /* Atoms (ICCCM, EWMH & CLIPBOARD) */
    uint32_t  at_wm_protocols;
    uint32_t  at_wm_delete;
    uint32_t  at_wm_name;
    uint32_t  at_wm_class;
    uint32_t  at_wm_normal_hints;
    uint32_t  at_wm_size_hints;
    uint32_t  at_net_wm_name;
    uint32_t  at_net_wm_pid;
    uint32_t  at_net_wm_icon;
    uint32_t  at_net_wm_wtype;
    uint32_t  at_net_wm_wtype_normal;
    uint32_t  at_net_wm_ping;
    uint32_t  at_utf8_string;
    uint32_t  at_text_utf8;
    uint32_t  at_string;
    uint32_t  at_atom;
    uint32_t  at_cardinal;
    uint32_t  at_targets;
    uint32_t  at_clipboard;
    uint32_t  at_vl_clip_prop;
    uint32_t  at_resource_mgr;

    /* XDND v5 OS File Drag-and-Drop atoms & state */
    uint32_t  at_xdnd_aware, at_xdnd_enter, at_xdnd_position, at_xdnd_status;
    uint32_t  at_xdnd_leave, at_xdnd_drop, at_xdnd_finished, at_xdnd_selection;
    uint32_t  at_xdnd_action_copy, at_uri_list, at_vl_dnd_prop;
    uint32_t  dnd_src_win;
    int16_t   win_root_x, win_root_y;
    float     dnd_local_x, dnd_local_y;

    /* Freedesktop _NET_SYSTEM_TRAY_S0 XEmbed System Tray state */
    uint32_t  at_tray_sel, at_tray_opcode;
    uint32_t  tray_win;
    uint32_t  tray_pixels[24 * 24];
    void    (*tray_cb)(int button, void *ud);
    void     *tray_ud;

    /* Secondary Multi-Window slots (share the same X11 connection & event loop!) */
    struct {
        bool           used, closed;
        uint32_t       xwin;
        int            w, h;
        uint8_t       *fb;
        size_t         fb_cap;
        ui_ctx        *ctx;
        vl_window_desc desc;
    } sub_wins[VL_MAX_WINDOWS];

    /* Clipboard storage */
    char     *clip_owned;
    size_t    clip_owned_len;
    bool      paste_pending;

    /* Queued async events observed while waiting for synchronous replies */
    uint8_t   ev_queue[MAX_PENDING_EVENTS][32];
    int       ev_head;
    int       ev_count;
    bool      last_sync_had_error;
    bool      io_dead;
} x11_conn;

static uint32_t x_alloc_id(x11_conn *x) {
    uint32_t id = (x->rid_next++) << x->rid_shift;
    return x->rid_base | (id & x->rid_mask);
}

static void x_push_event(x11_conn *x, const uint8_t ev[32]) {
    if (x->ev_count >= MAX_PENDING_EVENTS) return;
    int slot = (x->ev_head + x->ev_count) % MAX_PENDING_EVENTS;
    memcpy(x->ev_queue[slot], ev, 32);
    x->ev_count++;
}

static bool x_pop_event(x11_conn *x, uint8_t out[32]) {
    if (x->ev_count <= 0) return false;
    memcpy(out, x->ev_queue[x->ev_head], 32);
    x->ev_head = (x->ev_head + 1) % MAX_PENDING_EVENTS;
    x->ev_count--;
    return true;
}

/* Wait for the next X11 Reply (type == 1), queueing any intervening Events.
 * Returns malloc'd extra body if *out_extra_len > 0 (caller frees). */
static bool x_wait_reply(x11_conn *x, uint8_t hdr[32], uint8_t **out_extra, size_t *out_extra_len) {
    if (out_extra) *out_extra = NULL;
    if (out_extra_len) *out_extra_len = 0;
    x->last_sync_had_error = false;

    for (;;) {
        if (!x_read_all(x->fd, hdr, 32)) {
            x->io_dead = true;
            return false;
        }
        uint8_t type = hdr[0] & 0x7Fu;
        if (type == 0) {
            /* X11 Error packet — record & continue without crashing */
            x->last_sync_had_error = true;
            continue;
        }
        if (type == 1) {
            uint32_t words = rd_u32(hdr + 4);
            size_t bytes = (size_t)words * 4u;
            if (bytes > 0) {
                uint8_t *buf = (uint8_t *)malloc(bytes);
                if (!buf) { x->io_dead = true; return false; }
                if (!x_read_all(x->fd, buf, bytes)) {
                    free(buf);
                    x->io_dead = true;
                    return false;
                }
                if (out_extra) *out_extra = buf;
                else free(buf);
                if (out_extra_len) *out_extra_len = bytes;
            }
            return true;
        }
        /* Async event (2..34) or GenericEvent (35) */
        if (type == 35) {
            uint32_t words = rd_u32(hdr + 4);
            uint8_t scratch[256];
            size_t rem = (size_t)words * 4u;
            while (rem > 0) {
                size_t chunk = rem > sizeof(scratch) ? sizeof(scratch) : rem;
                if (!x_read_all(x->fd, scratch, chunk)) { x->io_dead = true; return false; }
                rem -= chunk;
            }
        } else {
            x_push_event(x, hdr);
        }
    }
}

static bool x_sync(x11_conn *x) {
    uint8_t req[4] = { 43, 0, 1, 0 }; /* GetInputFocus */
    if (!x_write_all(x->fd, req, 4)) { x->io_dead = true; return false; }
    uint8_t rep[32];
    return x_wait_reply(x, rep, NULL, NULL);
}

/* ============================================================================
 * XAUTHORITY PARSER (Supports Xorg AND GNOME/KDE XWayland FamilyWild cookies!)
 * ========================================================================= */

static bool read_be16(FILE *f, uint16_t *out) {
    uint8_t b[2];
    if (fread(b, 1, 2, f) != 2) return false;
    *out = ((uint16_t)b[0] << 8) | (uint16_t)b[1];
    return true;
}

static bool read_xauth_str(FILE *f, char *buf, size_t cap, uint16_t *out_len) {
    uint16_t n = 0;
    if (!read_be16(f, &n)) return false;
    *out_len = n;
    if ((size_t)n < cap) {
        if (n > 0 && fread(buf, 1, n, f) != n) return false;
        buf[n] = '\0';
    } else {
        if (fseek(f, n, SEEK_CUR) != 0) return false;
        if (cap > 0) buf[0] = '\0';
        *out_len = 0;
    }
    return true;
}

static void load_xauthority(int display_num,
                            char *auth_name, uint16_t *auth_name_len,
                            uint8_t *auth_data, uint16_t *auth_data_len) {
    *auth_name_len = 0;
    *auth_data_len = 0;

    char path[1024];
    const char *env = getenv("XAUTHORITY");
    if (env && env[0]) {
        snprintf(path, sizeof(path), "%s", env);
    } else {
        const char *home = getenv("HOME");
        if (!home || !home[0]) return;
        snprintf(path, sizeof(path), "%s/.Xauthority", home);
    }

    FILE *f = fopen(path, "rb");
    if (!f) return;

    char disp_str[32];
    snprintf(disp_str, sizeof(disp_str), "%d", display_num);

    char hostname[256] = {0};
    gethostname(hostname, sizeof(hostname) - 1);

    int best_score = 0;
    for (;;) {
        uint16_t family = 0;
        if (!read_be16(f, &family)) break;
        char addr[256], num[64], name[64], data[128];
        uint16_t alen = 0, nlen = 0, klen = 0, dlen = 0;
        if (!read_xauth_str(f, addr, sizeof(addr), &alen)) break;
        if (!read_xauth_str(f, num,  sizeof(num),  &nlen)) break;
        if (!read_xauth_str(f, name, sizeof(name), &klen)) break;
        if (!read_xauth_str(f, data, sizeof(data), &dlen)) break;

        if (strcmp(name, "MIT-MAGIC-COOKIE-1") != 0 || dlen == 0 || dlen > 64) continue;

        /* Match display number (exact match beats wildcard empty number) */
        int num_score = 0;
        if (nlen == 0) num_score = 1;
        else if (strcmp(num, disp_str) == 0) num_score = 4;
        else continue;

        /* FamilyLocal (256), FamilyWild (65535 - XWayland), FamilyLocalHost (252), FamilyInternet (0) */
        int fam_score = 0;
        if (family == 256) {
            fam_score = (hostname[0] && strcmp(addr, hostname) == 0) ? 4 : 2;
        } else if (family == 65535 || family == 252) {
            fam_score = 3;
        } else if (family == 0) {
            fam_score = 1;
        } else {
            continue;
        }

        int score = num_score * 10 + fam_score;
        if (score > best_score) {
            best_score = score;
            memcpy(auth_name, name, klen);
            *auth_name_len = klen;
            memcpy(auth_data, data, dlen);
            *auth_data_len = dlen;
        }
    }
    fclose(f);
}

/* ============================================================================
 * SOCKET CONNECTION ($DISPLAY: Filesystem Unix, Abstract Unix & TCP)
 * ========================================================================= */

static int connect_unix_x11(int disp_num, const char *explicit_path) {
    char sock_path[108];
    if (explicit_path && explicit_path[0]) {
        snprintf(sock_path, sizeof(sock_path), "%s", explicit_path);
    } else {
        snprintf(sock_path, sizeof(sock_path), "/tmp/.X11-unix/X%d", disp_num);
    }

    /* 1. Standard filesystem Unix socket */
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd >= 0) {
        struct sockaddr_un addr;
        memset(&addr, 0, sizeof(addr));
        addr.sun_family = AF_UNIX;
        size_t sl = strlen(sock_path);
        if (sl >= sizeof(addr.sun_path)) sl = sizeof(addr.sun_path) - 1u;
        memcpy(addr.sun_path, sock_path, sl);
        if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) == 0) {
            fcntl(fd, F_SETFD, FD_CLOEXEC);
            return fd;
        }
        close(fd);
    }

    /* 2. Linux abstract namespace Unix socket (\0/tmp/.X11-unix/X<d>) — used by XWayland! */
    if (!explicit_path) {
        fd = socket(AF_UNIX, SOCK_STREAM, 0);
        if (fd >= 0) {
            struct sockaddr_un addr;
            memset(&addr, 0, sizeof(addr));
            addr.sun_family = AF_UNIX;
            size_t plen = strlen(sock_path);
            addr.sun_path[0] = '\0';
            memcpy(addr.sun_path + 1, sock_path, plen);
            socklen_t slen = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1u + plen);
            if (connect(fd, (struct sockaddr *)&addr, slen) == 0) {
                fcntl(fd, F_SETFD, FD_CLOEXEC);
                return fd;
            }
            close(fd);
        }
    }
    return -1;
}

static int connect_tcp_x11(const char *host, int disp_num) {
    char port_str[16];
    snprintf(port_str, sizeof(port_str), "%d", 6000 + disp_num);
    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, port_str, &hints, &res) != 0 || !res) return -1;

    int fd = -1;
    for (struct addrinfo *ai = res; ai; ai = ai->ai_next) {
        fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd < 0) continue;
        if (connect(fd, ai->ai_addr, ai->ai_addrlen) == 0) {
            int one = 1;
            setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
            fcntl(fd, F_SETFD, FD_CLOEXEC);
            break;
        }
        close(fd);
        fd = -1;
    }
    freeaddrinfo(res);
    return fd;
}

static int open_display_socket(int *out_disp, int *out_screen, bool *out_is_local) {
    *out_disp = 0;
    *out_screen = 0;
    *out_is_local = true;

    const char *d = getenv("DISPLAY");
    if (!d || !d[0]) {
        /* Helpful auto-probe if launched from an environment missing $DISPLAY */
        for (int probe = 0; probe <= 1; probe++) {
            int fd = connect_unix_x11(probe, NULL);
            if (fd >= 0) { *out_disp = probe; return fd; }
        }
        return -1;
    }

    /* Direct socket path e.g. "/tmp/.X11-unix/X0" */
    if (d[0] == '/') {
        int fd = connect_unix_x11(0, d);
        if (fd >= 0) return fd;
    }

    const char *colon = strrchr(d, ':');
    if (!colon) return -1;

    char host[256] = {0};
    size_t hlen = (size_t)(colon - d);
    if (hlen < sizeof(host)) {
        memcpy(host, d, hlen);
        host[hlen] = '\0';
    }

    char *endp = NULL;
    long dnum = strtol(colon + 1, &endp, 10);
    if (dnum < 0 || dnum > 65535) dnum = 0;
    *out_disp = (int)dnum;
    if (endp && *endp == '.') {
        long snum = strtol(endp + 1, NULL, 10);
        if (snum >= 0 && snum < 32) *out_screen = (int)snum;
    }

    if (host[0] == '\0' || strcmp(host, "unix") == 0) {
        return connect_unix_x11(*out_disp, NULL);
    }
    if (strcmp(host, "localhost") == 0 || strcmp(host, "127.0.0.1") == 0) {
        int fd = connect_unix_x11(*out_disp, NULL);
        if (fd >= 0) return fd;
    }
    *out_is_local = false;
    return connect_tcp_x11(host, *out_disp);
}

/* ============================================================================
 * X11 HANDSHAKE, ATOMS, PROPERTIES, KEYBOARD, CURSORS & MIT-SHM
 * ========================================================================= */

static uint32_t x_intern_atom(x11_conn *x, const char *name, bool only_if_exists) {
    size_t n = strlen(name);
    size_t pn = pad4(n);
    uint8_t buf[256];
    if (8u + pn > sizeof(buf)) return 0;
    memset(buf, 0, 8u + pn);
    buf[0] = 16; /* InternAtom */
    buf[1] = only_if_exists ? 1 : 0;
    wr_u16(buf + 2, (uint16_t)((8u + pn) / 4u));
    wr_u16(buf + 4, (uint16_t)n);
    memcpy(buf + 8, name, n);
    if (!x_write_all(x->fd, buf, 8u + pn)) return 0;
    uint8_t rep[32];
    if (!x_wait_reply(x, rep, NULL, NULL)) return 0;
    return rd_u32(rep + 8);
}

static void x_change_prop(x11_conn *x, uint32_t wid, uint32_t prop, uint32_t type,
                          uint8_t fmt_bits, const void *data, uint32_t n_units) {
    if (!prop || !type) return;
    size_t byte_len = (size_t)n_units * (size_t)(fmt_bits / 8u);
    size_t pbytes = pad4(byte_len);
    uint8_t hdr[24];
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 18; /* ChangeProperty */
    hdr[1] = 0;  /* PropModeReplace */
    wr_u16(hdr + 2, (uint16_t)(6u + pbytes / 4u));
    wr_u32(hdr + 4, wid);
    wr_u32(hdr + 8, prop);
    wr_u32(hdr + 12, type);
    hdr[16] = fmt_bits;
    wr_u32(hdr + 20, n_units);
    x_write_all(x->fd, hdr, 24);
    if (byte_len > 0) x_write_all(x->fd, data, byte_len);
    if (pbytes > byte_len) {
        uint8_t zeros[4] = {0};
        x_write_all(x->fd, zeros, pbytes - byte_len);
    }
}

static void x_load_keymap(x11_conn *x) {
    uint8_t count = (uint8_t)(x->max_keycode - x->min_keycode + 1u);
    uint8_t req[8] = { 101, 0, 2, 0, x->min_keycode, count, 0, 0 };
    if (!x_write_all(x->fd, req, 8)) return;
    uint8_t rep[32];
    uint8_t *extra = NULL;
    size_t extra_len = 0;
    if (!x_wait_reply(x, rep, &extra, &extra_len)) return;

    x->syms_per_kc = rep[1];
    free(x->keymap);
    x->keymap = NULL;
    size_t nsyms = extra_len / 4u;
    if (extra && nsyms > 0 && x->syms_per_kc > 0) {
        x->keymap = (uint32_t *)malloc(nsyms * sizeof(uint32_t));
        if (x->keymap) {
            for (size_t i = 0; i < nsyms; i++) {
                x->keymap[i] = rd_u32(extra + i * 4u);
            }
        }
    }
    free(extra);
}

static float x_detect_dpi_scale(x11_conn *x) {
    /* 1. Explicit environment overrides */
    const char *envs[] = { "VELLUM_SCALE", "GDK_DPI_SCALE", "QT_SCALE_FACTOR", "GDK_SCALE" };
    for (int i = 0; i < 4; i++) {
        const char *v = getenv(envs[i]);
        if (v && v[0]) {
            float s = strtof(v, NULL);
            if (s >= 0.75f && s <= 4.0f) return s;
        }
    }

    /* 2. Query root window RESOURCE_MANAGER for "Xft.dpi:\t<num>" */
    if (x->at_resource_mgr) {
        uint8_t req[24];
        memset(req, 0, sizeof(req));
        req[0] = 20; /* GetProperty */
        wr_u16(req + 2, 6);
        wr_u32(req + 4, x->root);
        wr_u32(req + 8, x->at_resource_mgr);
        wr_u32(req + 20, 4096);
        if (x_write_all(x->fd, req, 24)) {
            uint8_t rep[32];
            uint8_t *data = NULL;
            size_t len = 0;
            if (x_wait_reply(x, rep, &data, &len) && data && len > 0) {
                uint32_t slen = rd_u32(rep + 16);
                if (slen <= len) {
                    char *str = (char *)malloc((size_t)slen + 1u);
                    if (str) {
                        memcpy(str, data, slen);
                        str[slen] = '\0';
                        const char *hit = strstr(str, "Xft.dpi:");
                        if (hit) {
                            hit += 8;
                            while (*hit == ' ' || *hit == '\t') hit++;
                            float dpi = strtof(hit, NULL);
                            if (dpi >= 72.0f && dpi <= 384.0f) {
                                free(str);
                                free(data);
                                float s = dpi / 96.0f;
                                /* Snap tiny jitter near 1.0 to crisp 1.0 */
                                if (fabsf(s - 1.0f) < 0.08f) s = 1.0f;
                                return s < 1.0f ? 1.0f : (s > 3.0f ? 3.0f : s);
                            }
                        }
                        free(str);
                    }
                }
            }
            free(data);
        }
    }
    return 1.0f;
}

static void x_init_cursors(x11_conn *x) {
    /* Open built-in X11 "cursor" glyph font */
    uint32_t fid = x_alloc_id(x);
    uint8_t ofreq[20];
    memset(ofreq, 0, sizeof(ofreq));
    ofreq[0] = 45; /* OpenFont */
    wr_u16(ofreq + 2, 5);
    wr_u32(ofreq + 4, fid);
    wr_u16(ofreq + 8, 6);
    memcpy(ofreq + 12, "cursor", 6);
    x_write_all(x->fd, ofreq, 20);
    if (!x_sync(x) || x->last_sync_had_error) return;

    /* Standard X11 cursorfont.h indices mapped to ui_cursor */
    uint16_t glyphs[8] = { 68, 68, 68, 68, 68, 68, 68, 68 };
    glyphs[UI_CURSOR_DEFAULT]     = 68;  /* XC_left_ptr */
    glyphs[UI_CURSOR_POINTER]     = 60;  /* XC_hand2 */
    glyphs[UI_CURSOR_TEXT]        = 152; /* XC_xterm */
    glyphs[UI_CURSOR_EW_RESIZE]   = 108; /* XC_sb_h_double_arrow */
    glyphs[UI_CURSOR_NS_RESIZE]   = 116; /* XC_sb_v_double_arrow */
    glyphs[UI_CURSOR_GRAB]        = 60;  /* XC_hand2 */
    glyphs[UI_CURSOR_NOT_ALLOWED] = 0;   /* XC_X_cursor */

    for (int i = 0; i < 8; i++) {
        uint32_t cid = x_alloc_id(x);
        uint8_t creq[32];
        memset(creq, 0, sizeof(creq));
        creq[0] = 94; /* CreateGlyphCursor */
        wr_u16(creq + 2, 8);
        wr_u32(creq + 4, cid);
        wr_u32(creq + 8, fid);
        wr_u32(creq + 12, fid);
        wr_u16(creq + 16, glyphs[i]);
        wr_u16(creq + 18, (uint16_t)(glyphs[i] + 1u));
        /* Black foreground (0,0,0), white halo background (65535,65535,65535) */
        wr_u16(creq + 26, 65535);
        wr_u16(creq + 28, 65535);
        wr_u16(creq + 30, 65535);
        x_write_all(x->fd, creq, 32);
        x->cursors[i] = cid;
    }
    x->active_cursor = -1;
}

static void x_set_cursor(x11_conn *x, ui_cursor cur) {
    int idx = (int)cur;
    if (idx < 0 || idx >= 8) idx = 0;
    if (idx == x->active_cursor || x->cursors[idx] == 0) return;
    x->active_cursor = idx;
    uint8_t req[16];
    memset(req, 0, sizeof(req));
    req[0] = 2; /* ChangeWindowAttributes */
    wr_u16(req + 2, 4);
    wr_u32(req + 4, x->win);
    wr_u32(req + 8, 1u << 14); /* CWCursor */
    wr_u32(req + 12, x->cursors[idx]);
    x_write_all(x->fd, req, 16);
}

/* ============================================================================
 * FRAMEBUFFER MANAGEMENT (Zero-Copy MIT-SHM + Striped PutImage Fallback)
 * ========================================================================= */

static void x_free_fb(x11_conn *x) {
    if (x->using_shm) {
        if (x->shmseg) {
            uint8_t req[8] = { x->shm_opcode, 2, 2, 0, 0, 0, 0, 0 }; /* ShmDetach */
            wr_u32(req + 4, x->shmseg);
            x_write_all(x->fd, req, 8);
            x_sync(x);
            x->shmseg = 0;
        }
        if (x->fb) { shmdt(x->fb); x->fb = NULL; }
        if (x->shmid >= 0) { shmctl(x->shmid, IPC_RMID, NULL); x->shmid = -1; }
        x->using_shm = false;
    } else {
        free(x->fb);
        x->fb = NULL;
    }
    x->fb_w = 0;
    x->fb_h = 0;
}

static bool x_resize_fb(x11_conn *x, int w, int h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (w == x->fb_w && h == x->fb_h && x->fb) return true;
    x_free_fb(x);

    size_t bytes = (size_t)w * (size_t)h * 4u;
    if (x->has_shm_ext) {
        int id = shmget(IPC_PRIVATE, bytes, IPC_CREAT | 0600);
        if (id >= 0) {
            void *addr = shmat(id, NULL, 0);
            if (addr != (void *)-1) {
                uint32_t seg = x_alloc_id(x);
                uint8_t req[16];
                memset(req, 0, sizeof(req));
                req[0] = x->shm_opcode;
                req[1] = 1; /* X_ShmAttach */
                wr_u16(req + 2, 4);
                wr_u32(req + 4, seg);
                wr_u32(req + 8, (uint32_t)id);
                req[12] = 0; /* read/write */
                x_write_all(x->fd, req, 16);
                if (x_sync(x) && !x->last_sync_had_error) {
                    /* Mark IPC_RMID immediately after server attaches so kernel auto-cleans even on SIGKILL! */
                    shmctl(id, IPC_RMID, NULL);
                    x->shmid = -1;
                    x->shmseg = seg;
                    x->fb = (uint8_t *)addr;
                    x->fb_w = w;
                    x->fb_h = h;
                    x->using_shm = true;
                    return true;
                }
                /* Different IPC namespace -> disable SHM cleanly and fall back to PutImage */
                shmdt(addr);
                shmctl(id, IPC_RMID, NULL);
                x->has_shm_ext = false;
            } else {
                shmctl(id, IPC_RMID, NULL);
            }
        }
    }

    x->fb = (uint8_t *)malloc(bytes);
    if (!x->fb) return false;
    x->fb_w = w;
    x->fb_h = h;
    x->using_shm = false;
    return true;
}

static void x_present_fb(x11_conn *x) {
    if (!x->fb || x->fb_w <= 0 || x->fb_h <= 0 || x->io_dead) return;

    if (x->swap_rb) {
        uint32_t *px = (uint32_t *)x->fb;
        size_t n = (size_t)x->fb_w * (size_t)x->fb_h;
        for (size_t i = 0; i < n; i++) {
            uint32_t v = px[i];
            px[i] = (v & 0xFF00FF00u) | ((v & 0x00FF0000u) >> 16) | ((v & 0x000000FFu) << 16);
        }
    }

    if (x->using_shm) {
        uint8_t req[40];
        memset(req, 0, sizeof(req));
        req[0] = x->shm_opcode;
        req[1] = 3; /* X_ShmPutImage */
        wr_u16(req + 2, 10);
        wr_u32(req + 4, x->win);
        wr_u32(req + 8, x->gc);
        wr_u16(req + 12, (uint16_t)x->fb_w);
        wr_u16(req + 14, (uint16_t)x->fb_h);
        wr_u16(req + 20, (uint16_t)x->fb_w);
        wr_u16(req + 22, (uint16_t)x->fb_h);
        req[28] = x->root_depth;
        req[29] = 2; /* ZPixmap */
        req[30] = 0; /* send_event = false */
        wr_u32(req + 32, x->shmseg);
        wr_u32(req + 36, 0);
        x_write_all(x->fd, req, 40);
        /* Fence so server finishes reading SHM before next frame renders */
        x_sync(x);
        return;
    }

    /* Striped PutImage fallback (stays strictly within standard 16-bit max_request_length!) */
    size_t row_bytes = (size_t)x->fb_w * 4u;
    size_t max_payload = ((size_t)(x->max_req_words > 64 ? x->max_req_words - 16 : 16300)) * 4u;
    if (max_payload > 240000u) max_payload = 240000u;
    int rows_per_strip = (int)(max_payload / row_bytes);
    if (rows_per_strip < 1) rows_per_strip = 1;

    for (int y = 0; y < x->fb_h; y += rows_per_strip) {
        int sh = (y + rows_per_strip <= x->fb_h) ? rows_per_strip : (x->fb_h - y);
        size_t chunk = (size_t)sh * row_bytes;
        uint8_t hdr[24];
        memset(hdr, 0, sizeof(hdr));
        hdr[0] = 72; /* PutImage */
        hdr[1] = 2;  /* ZPixmap */
        wr_u16(hdr + 2, (uint16_t)(6u + chunk / 4u));
        wr_u32(hdr + 4, x->win);
        wr_u32(hdr + 8, x->gc);
        wr_u16(hdr + 12, (uint16_t)x->fb_w);
        wr_u16(hdr + 14, (uint16_t)sh);
        wr_u16(hdr + 16, 0);
        wr_u16(hdr + 18, (uint16_t)y);
        hdr[20] = 0;
        hdr[21] = x->root_depth;
        if (!x_write_all(x->fd, hdr, 24) ||
            !x_write_all(x->fd, x->fb + (size_t)y * row_bytes, chunk)) {
            x->io_dead = true;
            return;
        }
    }
    x_sync(x);
}

/* ============================================================================
 * X11 KEYSYM -> VELLUM KEY + INTERNATIONAL UTF-8 DECODING
 * ========================================================================= */

static uint32_t x_lookup_keysym(const x11_conn *x, uint8_t keycode, uint16_t state) {
    if (!x->keymap || keycode < x->min_keycode || keycode > x->max_keycode || x->syms_per_kc == 0) {
        return 0;
    }
    const uint32_t *row = x->keymap + (size_t)(keycode - x->min_keycode) * (size_t)x->syms_per_kc;
    bool shift = (state & 0x01u) != 0;
    bool lock  = (state & 0x02u) != 0;
    /* AltGr: either Mod5 (0x80) or explicit ISO_Level3_Shift/Mode_switch held */
    bool altgr = x->altgr_down || ((state & 0x80u) != 0);

    /* X11 ISO_Level3 group commonly sits at columns 4..5 (XKB) or 2..3 (core) */
    int col = shift ? 1 : 0;
    if (altgr) {
        if (x->syms_per_kc > (shift ? 5 : 4) && row[shift ? 5 : 4] != 0) {
            col = shift ? 5 : 4;
        } else if (x->syms_per_kc > (shift ? 3 : 2) && row[shift ? 3 : 2] != 0) {
            col = shift ? 3 : 2;
        }
    }

    uint32_t sym = (col < x->syms_per_kc) ? row[col] : 0;
    if (sym == 0 && shift && row[0] != 0) sym = row[0];
    if (sym == 0 && altgr && row[0] != 0) sym = row[0];

    /* Apply CapsLock to ASCII & Latin-1 lowercase letters */
    if (lock && !shift) {
        if (sym >= 'a' && sym <= 'z') sym -= 32u;
        else if (sym >= 0xE0u && sym <= 0xFEu && sym != 0xF7u) sym -= 32u;
    }
    return sym;
}

static ui_key keysym_to_vl_key(uint32_t ks) {
    switch (ks) {
        case 0xFF09: case 0xFE20: return UI_KEY_TAB;
        case 0xFF0D: case 0xFF8D: return UI_KEY_ENTER;
        case 0xFF1B:              return UI_KEY_ESCAPE;
        case 0x0020:              return UI_KEY_SPACE;
        case 0xFF08:              return UI_KEY_BACKSPACE;
        case 0xFFFF: case 0xFF9F: return UI_KEY_DELETE;
        case 0xFF51: case 0xFF96: return UI_KEY_LEFT;
        case 0xFF53: case 0xFF98: return UI_KEY_RIGHT;
        case 0xFF52: case 0xFF97: return UI_KEY_UP;
        case 0xFF54: case 0xFF99: return UI_KEY_DOWN;
        case 0xFF50: case 0xFF95: return UI_KEY_HOME;
        case 0xFF57: case 0xFF9C: return UI_KEY_END;
        case 0xFF55: case 0xFF9A: return UI_KEY_PAGE_UP;
        case 0xFF56: case 0xFF9B: return UI_KEY_PAGE_DOWN;
        case 0xFFC9:              return UI_KEY_F12;
        case 'a': case 'A':       return UI_KEY_A;
        case 'c': case 'C':       return UI_KEY_C;
        case 'k': case 'K':       return UI_KEY_K;
        case 'v': case 'V':       return UI_KEY_V;
        case 'x': case 'X':       return UI_KEY_X;
        case 'y': case 'Y':       return UI_KEY_Y;
        case 'z': case 'Z':       return UI_KEY_Z;
        default:                  return UI_KEY_NONE;
    }
}

static uint32_t keysym_to_codepoint(uint32_t ks) {
    /* Printable ASCII & Latin-1 (U+0020..U+00FF) */
    if ((ks >= 0x0020u && ks <= 0x007Eu) || (ks >= 0x00A0u && ks <= 0x00FFu)) return ks;
    /* Standard Unicode keysyms (0x01000100..0x0110FFFF) */
    if (ks >= 0x01000100u && ks <= 0x0110FFFFu) return ks - 0x01000000u;
    /* EuroSign legacy keysym */
    if (ks == 0x20ACu) return 0x20ACu;
    /* Keypad ASCII characters */
    if (ks >= 0xFFB0u && ks <= 0xFFB9u) return '0' + (ks - 0xFFB0u);
    if (ks == 0xFFAAu) return '*';
    if (ks == 0xFFABu) return '+';
    if (ks == 0xFFADu) return '-';
    if (ks == 0xFFAEu) return '.';
    if (ks == 0xFFAFu) return '/';
    return 0;
}

static int encode_utf8(uint32_t cp, char out[5]) {
    if (cp < 0x80u) {
        out[0] = (char)cp; out[1] = '\0'; return 1;
    } else if (cp < 0x800u) {
        out[0] = (char)(0xC0u | (cp >> 6));
        out[1] = (char)(0x80u | (cp & 0x3Fu));
        out[2] = '\0'; return 2;
    } else if (cp < 0x10000u) {
        out[0] = (char)(0xE0u | (cp >> 12));
        out[1] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        out[2] = (char)(0x80u | (cp & 0x3Fu));
        out[3] = '\0'; return 3;
    } else if (cp <= 0x10FFFFu) {
        out[0] = (char)(0xF0u | (cp >> 18));
        out[1] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
        out[2] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        out[3] = (char)(0x80u | (cp & 0x3Fu));
        out[4] = '\0'; return 4;
    }
    return 0;
}

/* ============================================================================
 * BIDIRECTIONAL X11 CLIPBOARD
 * ========================================================================= */

static ui_vec2 x_measure_cb(const char *utf8, size_t len, ui_font_family fam,
                            float size_px, ui_font_weight wt, void *ud) {
    x11_conn *x = (x11_conn *)ud;
    return vl_pvg_measure_text(utf8, len, fam, size_px, wt, x->ren);
}

static void x_clip_set(const char *utf8, void *ud) {
    x11_conn *x = (x11_conn *)ud;
    if (!x || !utf8) return;
    free(x->clip_owned);
    x->clip_owned_len = strlen(utf8);
    x->clip_owned = (char *)malloc(x->clip_owned_len + 1u);
    if (!x->clip_owned) { x->clip_owned_len = 0; return; }
    memcpy(x->clip_owned, utf8, x->clip_owned_len + 1u);

    if (x->at_clipboard) {
        uint8_t req[16];
        memset(req, 0, sizeof(req));
        req[0] = 22; /* SetSelectionOwner */
        wr_u16(req + 2, 4);
        wr_u32(req + 4, x->win);
        wr_u32(req + 8, x->at_clipboard);
        wr_u32(req + 12, 0); /* CurrentTime */
        x_write_all(x->fd, req, 16);
    }
}

static const char *x_clip_get(void *ud) {
    x11_conn *x = (x11_conn *)ud;
    return (x && x->clip_owned) ? x->clip_owned : "";
}

static void x_handle_selection_request(x11_conn *x, const uint8_t ev[32]) {
    uint32_t time_v    = rd_u32(ev + 4);
    uint32_t requestor = rd_u32(ev + 12);
    uint32_t selection = rd_u32(ev + 16);
    uint32_t target    = rd_u32(ev + 20);
    uint32_t property  = rd_u32(ev + 24);
    if (property == 0) property = target;

    uint32_t out_prop = 0;
    if (x->clip_owned && selection == x->at_clipboard) {
        if (target == x->at_targets) {
            uint32_t tgts[4] = { x->at_targets, x->at_utf8_string, x->at_text_utf8, x->at_string };
            x_change_prop(x, requestor, property, x->at_atom, 32, tgts, 4);
            out_prop = property;
        } else if (target == x->at_utf8_string || target == x->at_text_utf8 || target == x->at_string) {
            /* Clamp single-shot transfer safely below 200 KB */
            uint32_t n = x->clip_owned_len > 200000u ? 200000u : (uint32_t)x->clip_owned_len;
            x_change_prop(x, requestor, property, target, 8, x->clip_owned, n);
            out_prop = property;
        }
    }

    /* Send SelectionNotify (event 31) back to requestor */
    uint8_t send[44];
    memset(send, 0, sizeof(send));
    send[0] = 25; /* SendEvent */
    wr_u16(send + 2, 11);
    wr_u32(send + 4, requestor);
    send[12] = 31; /* SelectionNotify */
    wr_u32(send + 16, time_v);
    wr_u32(send + 20, requestor);
    wr_u32(send + 24, selection);
    wr_u32(send + 28, target);
    wr_u32(send + 32, out_prop);
    x_write_all(x->fd, send, 44);
}

static void x_request_paste(x11_conn *x) {
    if (!x->at_clipboard || !x->at_utf8_string || !x->at_vl_clip_prop) return;
    uint8_t req[24];
    memset(req, 0, sizeof(req));
    req[0] = 24; /* ConvertSelection */
    wr_u16(req + 2, 6);
    wr_u32(req + 4, x->win);
    wr_u32(req + 8, x->at_clipboard);
    wr_u32(req + 12, x->at_utf8_string);
    wr_u32(req + 16, x->at_vl_clip_prop);
    wr_u32(req + 20, 0);
    x_write_all(x->fd, req, 24);
    x->paste_pending = true;
}

static void x_handle_selection_notify(x11_conn *x, ui_ctx *ctx, const uint8_t ev[32]) {
    uint32_t prop = rd_u32(ev + 20);
    if (!x->paste_pending) return;
    x->paste_pending = false;

    if (prop == 0) {
        /* Fallback to our own clipboard buffer if we own it */
        if (x->clip_owned && x->clip_owned[0]) {
            ui_input_text(ctx, x->clip_owned);
        }
        return;
    }

    uint8_t req[24];
    memset(req, 0, sizeof(req));
    req[0] = 20; /* GetProperty */
    req[1] = 1;  /* delete = true */
    wr_u16(req + 2, 6);
    wr_u32(req + 4, x->win);
    wr_u32(req + 8, prop);
    wr_u32(req + 20, 16384);
    if (!x_write_all(x->fd, req, 24)) return;

    uint8_t rep[32];
    uint8_t *data = NULL;
    size_t len = 0;
    if (x_wait_reply(x, rep, &data, &len) && data && rep[1] == 8) {
        uint32_t slen = rd_u32(rep + 16);
        if (slen > 0 && slen <= len) {
            char *txt = (char *)malloc((size_t)slen + 1u);
            if (txt) {
                memcpy(txt, data, slen);
                txt[slen] = '\0';
                free(x->clip_owned);
                x->clip_owned = txt;
                x->clip_owned_len = slen;
                ui_input_key(ctx, UI_KEY_V, true, UI_MOD_CTRL);
            }
        }
    }
    free(data);
}

/* ============================================================================
 * FULL X11 CONNECTION & MAIN LOOP
 * ========================================================================= */

static bool x_connect_and_setup(x11_conn *x) {
    memset(x, 0, sizeof(*x));
    x->fd = -1;
    x->shmid = -1;
    x->active_cursor = -1;

    int disp_num = 0, screen_num = 0;
    bool is_local = true;
    x->fd = open_display_socket(&disp_num, &screen_num, &is_local);
    if (x->fd < 0) {
        const char *d = getenv("DISPLAY");
        const char *wd = getenv("WAYLAND_DISPLAY");
        fprintf(stderr,
            "Vellum Studio: Could not connect to an X11 display server (DISPLAY=%s).\n",
            (d && d[0]) ? d : "<unset>");
        if (wd && wd[0]) {
            fprintf(stderr,
                "Hint: Wayland session detected (%s). Enable XWayland (e.g. install `xwayland`)\n"
                "      or run with `DISPLAY=:0 ./VellumStudio-linux-x86_64`.\n", wd);
        } else {
            fprintf(stderr,
                "Hint: Run this executable inside a graphical Linux desktop session (X11 or Wayland/XWayland),\n"
                "      or render a headless screenshot with `./VellumStudio-linux-x86_64 --screenshot demo.png`.\n");
        }
        return false;
    }

    /* Send X11 connection setup with Xauthority cookie if available */
    char auth_name[64];
    uint8_t auth_data[64];
    uint16_t nlen = 0, dlen = 0;
    load_xauthority(disp_num, auth_name, &nlen, auth_data, &dlen);

    uint8_t setup[256];
    size_t pn = pad4(nlen), pd = pad4(dlen);
    memset(setup, 0, 12u + pn + pd);
    setup[0] = 'l'; /* LSB first */
    wr_u16(setup + 2, 11);
    wr_u16(setup + 4, 0);
    wr_u16(setup + 6, nlen);
    wr_u16(setup + 8, dlen);
    if (nlen > 0) memcpy(setup + 12, auth_name, nlen);
    if (dlen > 0) memcpy(setup + 12u + pn, auth_data, dlen);
    if (!x_write_all(x->fd, setup, 12u + pn + pd)) return false;

    uint8_t shdr[8];
    if (!x_read_all(x->fd, shdr, 8)) return false;
    size_t body_len = (size_t)rd_u16(shdr + 6) * 4u;
    uint8_t *body = (uint8_t *)malloc(body_len + 1u);
    if (!body) return false;
    if (body_len > 0 && !x_read_all(x->fd, body, body_len)) {
        free(body);
        return false;
    }
    body[body_len] = '\0';

    if (shdr[0] != 1) {
        uint8_t rlen = shdr[1];
        fprintf(stderr, "Vellum Studio: X11 server refused connection: %.*s\n",
                (int)(rlen < body_len ? rlen : body_len), (const char *)body);
        free(body);
        return false;
    }

    x->rid_base      = rd_u32(body + 4);
    x->rid_mask      = rd_u32(body + 8);
    x->max_req_words = rd_u16(body + 18);
    uint8_t nscreens = body[20];
    uint8_t nformats = body[21];
    x->min_keycode   = body[26];
    x->max_keycode   = body[27];
    uint16_t vlen    = rd_u16(body + 16);

    x->rid_shift = 0;
    if (x->rid_mask) {
        uint32_t m = x->rid_mask;
        while ((m & 1u) == 0u) { x->rid_shift++; m >>= 1; }
    }

    size_t off = 32u + pad4(vlen);
    const uint8_t *fmts = body + off;
    off += (size_t)nformats * 8u;

    if (screen_num >= (int)nscreens) screen_num = 0;
    bool found_screen = false;
    for (int s = 0; s < (int)nscreens && off + 40u <= body_len; s++) {
        const uint8_t *sc = body + off;
        uint8_t ndepths = sc[39];
        off += 40u;

        if (s == screen_num) {
            x->root        = rd_u32(sc + 0);
            x->screen_w    = rd_u16(sc + 20);
            x->screen_h    = rd_u16(sc + 22);
            x->screen_mm_w = rd_u16(sc + 24);
            x->screen_mm_h = rd_u16(sc + 26);
            x->root_visual = rd_u32(sc + 32);
            x->root_depth  = sc[38];
            found_screen   = true;
        }

        for (int d = 0; d < (int)ndepths && off + 8u <= body_len; d++) {
            uint16_t nvis = rd_u16(body + off + 2);
            off += 8u;
            for (int v = 0; v < (int)nvis && off + 24u <= body_len; v++) {
                const uint8_t *vp = body + off;
                if (s == screen_num && rd_u32(vp) == x->root_visual) {
                    uint32_t rmask = rd_u32(vp + 8);
                    uint32_t bmask = rd_u32(vp + 16);
                    x->swap_rb = (rmask == 0x000000FFu && bmask == 0x00FF0000u);
                }
                off += 24u;
            }
        }
    }

    x->pixmap_bpp = 32;
    for (int f = 0; f < (int)nformats; f++) {
        if (fmts[f * 8] == x->root_depth) {
            x->pixmap_bpp = fmts[f * 8 + 1];
            break;
        }
    }
    free(body);

    if (!found_screen || x->pixmap_bpp != 32) {
        fprintf(stderr, "Vellum Studio: Unsupported X11 screen depth (%u / %u bpp).\n",
                x->root_depth, x->pixmap_bpp);
        return false;
    }

    /* Check MIT-SHM extension availability for zero-copy local rendering */
    if (is_local) {
        uint8_t qreq[16];
        memset(qreq, 0, sizeof(qreq));
        qreq[0] = 98; /* QueryExtension */
        wr_u16(qreq + 2, 4);
        wr_u16(qreq + 4, 7);
        memcpy(qreq + 8, "MIT-SHM", 7);
        if (x_write_all(x->fd, qreq, 16)) {
            uint8_t rep[32];
            if (x_wait_reply(x, rep, NULL, NULL) && rep[8] == 1) {
                x->has_shm_ext = true;
                x->shm_opcode  = rep[9];
            }
        }
    }

    /* Intern standard ICCCM, EWMH & clipboard atoms */
    x->at_wm_protocols        = x_intern_atom(x, "WM_PROTOCOLS", false);
    x->at_wm_delete           = x_intern_atom(x, "WM_DELETE_WINDOW", false);
    x->at_wm_name             = 39; /* XA_WM_NAME */
    x->at_wm_class            = 67; /* XA_WM_CLASS */
    x->at_wm_normal_hints     = 40; /* XA_WM_NORMAL_HINTS */
    x->at_wm_size_hints       = 41; /* XA_WM_SIZE_HINTS */
    x->at_string              = 31; /* XA_STRING */
    x->at_atom                = 4;  /* XA_ATOM */
    x->at_cardinal            = 6;  /* XA_CARDINAL */
    x->at_resource_mgr        = 23; /* XA_RESOURCE_MANAGER */
    x->at_net_wm_name         = x_intern_atom(x, "_NET_WM_NAME", false);
    x->at_net_wm_pid          = x_intern_atom(x, "_NET_WM_PID", false);
    x->at_net_wm_icon         = x_intern_atom(x, "_NET_WM_ICON", false);
    x->at_net_wm_wtype        = x_intern_atom(x, "_NET_WM_WINDOW_TYPE", false);
    x->at_net_wm_wtype_normal = x_intern_atom(x, "_NET_WM_WINDOW_TYPE_NORMAL", false);
    x->at_net_wm_ping         = x_intern_atom(x, "_NET_WM_PING", false);
    x->at_utf8_string         = x_intern_atom(x, "UTF8_STRING", false);
    x->at_text_utf8           = x_intern_atom(x, "text/plain;charset=utf-8", false);
    x->at_targets             = x_intern_atom(x, "TARGETS", false);
    x->at_clipboard           = x_intern_atom(x, "CLIPBOARD", false);
    x->at_vl_clip_prop        = x_intern_atom(x, "_VELLUM_CLIP", false);

    /* Intern XDND v5 (OS File Manager Drag-and-Drop) + _NET_SYSTEM_TRAY_S0 atoms */
    x->at_xdnd_aware          = x_intern_atom(x, "XdndAware", false);
    x->at_xdnd_enter          = x_intern_atom(x, "XdndEnter", false);
    x->at_xdnd_position       = x_intern_atom(x, "XdndPosition", false);
    x->at_xdnd_status         = x_intern_atom(x, "XdndStatus", false);
    x->at_xdnd_leave          = x_intern_atom(x, "XdndLeave", false);
    x->at_xdnd_drop           = x_intern_atom(x, "XdndDrop", false);
    x->at_xdnd_finished       = x_intern_atom(x, "XdndFinished", false);
    x->at_xdnd_selection      = x_intern_atom(x, "XdndSelection", false);
    x->at_xdnd_action_copy    = x_intern_atom(x, "XdndActionCopy", false);
    x->at_uri_list            = x_intern_atom(x, "text/uri-list", false);
    x->at_vl_dnd_prop         = x_intern_atom(x, "_VELLUM_DND", false);
    x->at_tray_sel            = x_intern_atom(x, "_NET_SYSTEM_TRAY_S0", false);
    x->at_tray_opcode         = x_intern_atom(x, "_NET_SYSTEM_TRAY_OPCODE", false);

    x_load_keymap(x);
    return true;
}

/* Send X11 ClientMessage (format=32) to target window */
static void x_send_client_msg(x11_conn *x, uint32_t dest, uint32_t mask, uint32_t win,
                              uint32_t msg_type, const uint32_t data[5]) {
    uint8_t pkt[44];
    memset(pkt, 0, sizeof(pkt));
    pkt[0] = 25; /* SendEvent */
    wr_u16(pkt + 2, 11);
    wr_u32(pkt + 4, dest);
    wr_u32(pkt + 8, mask);
    pkt[12] = 33; /* ClientMessage */
    pkt[13] = 32; /* format = 32 */
    wr_u32(pkt + 16, win);
    wr_u32(pkt + 20, msg_type);
    for (int i = 0; i < 5; i++) wr_u32(pkt + 24 + i * 4, data[i]);
    x_write_all(x->fd, pkt, 44);
}

/* Decode RFC-2396 file:///path%20name.png list from XDND SelectionNotify */
static void x_handle_xdnd_drop_data(x11_conn *x, ui_ctx *ctx) {
    uint8_t gp[24]; memset(gp, 0, sizeof(gp));
    gp[0] = 20; /* GetProperty */ gp[1] = 1; /* delete=true */ wr_u16(gp + 2, 6);
    wr_u32(gp + 4, x->win); wr_u32(gp + 8, x->at_vl_dnd_prop); wr_u32(gp + 20, 16384);
    uint8_t rep[32]; uint8_t *raw = NULL; size_t body_len = 0;
    if (x_write_all(x->fd, gp, 24) && x_wait_reply(x, rep, &raw, &body_len) && raw) {
        uint32_t nbytes = rd_u32(rep + 16);
        if (nbytes > body_len) nbytes = (uint32_t)body_len;
        if (nbytes > 0) {
        char *buf = (char *)malloc((size_t)nbytes + 1u);
        if (buf) {
            memcpy(buf, raw, nbytes);
            buf[nbytes] = '\0';
            char *ln = buf;
            while (ln && *ln) {
                char *nl = strpbrk(ln, "\r\n");
                if (nl) *nl = '\0';
                if (strncmp(ln, "file://", 7) == 0) {
                    const char *s = ln + 7;
                    if (strncmp(s, "localhost/", 10) == 0) s += 9;
                    char dec[1024]; size_t di = 0;
                    while (*s && di + 1 < sizeof(dec)) {
                        if (s[0] == '%' && s[1] && s[2]) {
                            char hx[3] = { s[1], s[2], 0 };
                            char *ep = NULL;
                            long v = strtol(hx, &ep, 16);
                            if (ep == hx + 2) { dec[di++] = (char)v; s += 3; continue; }
                        }
                        dec[di++] = *s++;
                    }
                    dec[di] = '\0';
                    if (di > 0) ui_input_drop_file(ctx, dec, x->dnd_local_x, x->dnd_local_y);
                }
                if (!nl) break;
                ln = nl + 1;
                while (*ln == '\r' || *ln == '\n') ln++;
            }
            free(buf);
        }
        }
    }
    free(raw);
    ui_input_drag_hover(ctx, false, 0.0f, 0.0f);
    if (x->dnd_src_win) {
        uint32_t fin[5] = { x->win, 1u, x->at_xdnd_action_copy, 0, 0 };
        x_send_client_msg(x, x->dnd_src_win, 0, x->dnd_src_win, x->at_xdnd_finished, fin);
        x->dnd_src_win = 0;
    }
}

/* Create & dock a 24x24 Freedesktop _NET_SYSTEM_TRAY_S0 XEmbed system tray icon */
static void x_init_system_tray(x11_conn *x, const vl_tray_desc *td) {
    if (!td || !td->enable || !x->at_tray_sel) return;
    uint8_t gso[8] = { 23, 0, 2, 0, 0, 0, 0, 0 }; /* GetSelectionOwner */
    wr_u32(gso + 4, x->at_tray_sel);
    if (!x_write_all(x->fd, gso, 8)) return;
    uint8_t rep[32];
    if (!x_wait_reply(x, rep, NULL, NULL)) return;
    uint32_t mgr = rd_u32(rep + 8);
    if (!mgr) return; /* No system tray panel running — degrade silently */

    vl_pvg_render_app_icon(x->tray_pixels, 24);
    if (td->icon_rgba && td->icon_size >= 24) {
        for (int i = 0; i < 24 * 24; i++) {
            const uint8_t *p = td->icon_rgba + i * 4;
            x->tray_pixels[i] = ((uint32_t)p[3]<<24)|((uint32_t)p[0]<<16)|((uint32_t)p[1]<<8)|p[2];
        }
    }
    x->tray_win = x_alloc_id(x);
    x->tray_cb  = td->on_click;
    x->tray_ud  = td->user_data;
    uint8_t cw[40];
    memset(cw, 0, sizeof(cw));
    cw[0] = 1; cw[1] = x->root_depth; wr_u16(cw + 2, 10);
    wr_u32(cw + 4, x->tray_win); wr_u32(cw + 8, x->root);
    wr_u16(cw + 16, 24); wr_u16(cw + 18, 24); wr_u16(cw + 22, 1);
    wr_u32(cw + 24, x->root_visual);
    wr_u32(cw + 28, (1u << 1) | (1u << 11)); /* CWBackPixel | CWEventMask */
    wr_u32(cw + 32, 0xFF111827u);
    wr_u32(cw + 36, (1u << 2) | (1u << 15)); /* ButtonPress | Expose */
    x_write_all(x->fd, cw, 40);
    if (td->tooltip)
        x_change_prop(x, x->tray_win, x->at_net_wm_name, x->at_utf8_string, 8, td->tooltip, (uint32_t)strlen(td->tooltip));
    /* SYSTEM_TRAY_REQUEST_DOCK = 0 */
    uint32_t dock[5] = { 0u /* CurrentTime */, 0u, x->tray_win, 0, 0 };
    x_send_client_msg(x, mgr, 0, mgr, x->at_tray_opcode, dock);
}

static void x_paint_tray(x11_conn *x) {
    if (!x->tray_win) return;
    uint8_t hdr[24];
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 72; hdr[1] = 2; wr_u16(hdr + 2, 6 + 24 * 24);
    wr_u32(hdr + 4, x->tray_win); wr_u32(hdr + 8, x->gc);
    wr_u16(hdr + 12, 24); wr_u16(hdr + 14, 24); hdr[21] = x->root_depth;
    x_write_all(x->fd, hdr, 24);
    x_write_all(x->fd, x->tray_pixels, sizeof(x->tray_pixels));
}

static x11_conn   *g_active_x11 = NULL;
static vl_tray_desc g_pending_tray = { 0 };
static const char  *g_active_backend_name = "x11";

static vl_window_id x_open_sub_window(x11_conn *x, const vl_window_desc *d) {
    if (!x || !d || !d->on_frame) return 0;
    int sl = -1;
    for (int i = 1; i < VL_MAX_WINDOWS; i++) if (!x->sub_wins[i].used) { sl = i; break; }
    if (sl < 0) return 0;
    int w = d->width > 0 ? d->width : 640, h = d->height > 0 ? d->height : 480;
    uint32_t wid = x_alloc_id(x);
    uint8_t cw[40]; memset(cw, 0, sizeof(cw));
    cw[0] = 1; cw[1] = x->root_depth; wr_u16(cw + 2, 10);
    wr_u32(cw + 4, wid); wr_u32(cw + 8, x->root);
    wr_u16(cw + 12, 120); wr_u16(cw + 14, 120);
    wr_u16(cw + 16, (uint16_t)w); wr_u16(cw + 18, (uint16_t)h); wr_u16(cw + 22, 1);
    wr_u32(cw + 24, x->root_visual);
    wr_u32(cw + 28, (1u << 1) | (1u << 11));
    wr_u32(cw + 32, 0xFF0F1117u);
    wr_u32(cw + 36, (1u<<0)|(1u<<1)|(1u<<2)|(1u<<3)|(1u<<6)|(1u<<15)|(1u<<17));
    x_write_all(x->fd, cw, 40);
    const char *ttl = d->title ? d->title : "Vellum Window";
    x_change_prop(x, wid, x->at_wm_name, x->at_string, 8, ttl, (uint32_t)strlen(ttl));
    x_change_prop(x, wid, x->at_net_wm_name, x->at_utf8_string, 8, ttl, (uint32_t)strlen(ttl));
    uint32_t prots[1] = { x->at_wm_delete };
    x_change_prop(x, wid, x->at_wm_protocols, x->at_atom, 32, prots, 1);
    uint32_t dndv = 5;
    x_change_prop(x, wid, x->at_xdnd_aware, x->at_atom, 32, &dndv, 1);
    uint8_t mp[8] = { 8, 0, 2, 0, 0, 0, 0, 0 }; wr_u32(mp + 4, wid); x_write_all(x->fd, mp, 8);

    x->sub_wins[sl].used = true; x->sub_wins[sl].closed = false;
    x->sub_wins[sl].xwin = wid;  x->sub_wins[sl].w = w; x->sub_wins[sl].h = h;
    x->sub_wins[sl].desc = *d;
    x->sub_wins[sl].ctx = ui_create(&(ui_config){
        .measure_text = vl_pvg_measure_text, .user_data = x->ren, .theme = d->theme
    });
    if (d->on_init && x->sub_wins[sl].ctx) d->on_init(x->sub_wins[sl].ctx, sl + 1, d->user_data);
    return sl + 1;
}

static void x_render_sub_windows(x11_conn *x, float scale, float dt) {
    for (int i = 1; i < VL_MAX_WINDOWS; i++) {
        if (!x->sub_wins[i].used) continue;
        if (x->sub_wins[i].closed) {
            if (x->sub_wins[i].desc.on_close)
                x->sub_wins[i].desc.on_close(x->sub_wins[i].ctx, i + 1, x->sub_wins[i].desc.user_data);
            ui_destroy(x->sub_wins[i].ctx);
            free(x->sub_wins[i].fb);
            uint8_t dw[8] = { 4, 0, 2, 0, 0, 0, 0, 0 }; wr_u32(dw + 4, x->sub_wins[i].xwin);
            x_write_all(x->fd, dw, 8);
            memset(&x->sub_wins[i], 0, sizeof(x->sub_wins[i]));
            continue;
        }
        int w = x->sub_wins[i].w, h = x->sub_wins[i].h;
        size_t need = (size_t)w * (size_t)h * 4u;
        if (need > x->sub_wins[i].fb_cap) {
            free(x->sub_wins[i].fb);
            x->sub_wins[i].fb = (uint8_t *)malloc(need);
            x->sub_wins[i].fb_cap = need;
        }
        if (!x->sub_wins[i].fb) continue;
        ui_begin_frame(x->sub_wins[i].ctx, (float)w / scale, (float)h / scale, dt);
        x->sub_wins[i].desc.on_frame(x->sub_wins[i].ctx, i + 1, x->sub_wins[i].desc.user_data);
        ui_cmd_list cmds = ui_end_frame(x->sub_wins[i].ctx);
        vl_pvg_render_buffer(x->ren, cmds, x->sub_wins[i].fb, w, h, w * 4, scale);
        /* Present via striped PutImage */
        uint32_t saved_w = x->win; uint8_t *saved_fb = x->fb;
        int sw = x->fb_w, sh = x->fb_h; bool sshm = x->using_shm;
        x->win = x->sub_wins[i].xwin; x->fb = x->sub_wins[i].fb;
        x->fb_w = w; x->fb_h = h; x->using_shm = false;
        x_present_fb(x);
        x->win = saved_w; x->fb = saved_fb; x->fb_w = sw; x->fb_h = sh; x->using_shm = sshm;
    }
}

static void x_disconnect(x11_conn *x) {
    x_free_fb(x);
    free(x->keymap);
    free(x->clip_owned);
    if (x->fd >= 0) close(x->fd);
    memset(x, 0, sizeof(*x));
    x->fd = -1;
}

int vl_x11_standalone_run(const vl_standalone_app_desc *desc) {
    if (!desc || !desc->on_frame) return 1;
    signal(SIGPIPE, SIG_IGN);

    vl_pvg_renderer *ren = vl_pvg_create();
    if (!ren) {
        fprintf(stderr, "Vellum Studio: Failed to initialize embedded font/vector engine.\n");
        return 1;
    }

    x11_conn x;
    if (!x_connect_and_setup(&x)) {
        vl_pvg_destroy(ren);
        return 1;
    }

    float scale = (desc->scale > 0.25f) ? desc->scale : x_detect_dpi_scale(&x);
    int log_w = desc->width  > 0 ? desc->width  : 1320;
    int log_h = desc->height > 0 ? desc->height : 840;
    int min_w = desc->min_width  > 0 ? desc->min_width  : 680;
    int min_h = desc->min_height > 0 ? desc->min_height : 480;

    int win_w = (int)lroundf((float)log_w * scale);
    int win_h = (int)lroundf((float)log_h * scale);
    /* Fit comfortably inside smaller laptop screens (e.g. 1366x768 or 1920x1080) */
    if (x.screen_w > 400 && win_w > (int)x.screen_w - 64) win_w = (int)x.screen_w - 64;
    if (x.screen_h > 300 && win_h > (int)x.screen_h - 80) win_h = (int)x.screen_h - 80;
    if (win_w < min_w) win_w = min_w;
    if (win_h < min_h) win_h = min_h;

    int win_x = (x.screen_w > win_w) ? ((int)x.screen_w - win_w) / 2 : 0;
    int win_y = (x.screen_h > win_h) ? ((int)x.screen_h - win_h) / 2 : 0;

    ui_theme init_theme = ui_theme_make(desc->theme);
    ui_color wc = (desc->bg_color.a > 0) ? desc->bg_color : init_theme.bg_canvas;
    uint32_t bg_px = ((uint32_t)wc.r << 16) | ((uint32_t)wc.g << 8) | (uint32_t)wc.b;

    /* Create top-level InputOutput window */
    x.win = x_alloc_id(&x);
    uint32_t cw_mask = (1u << 1) | (1u << 4) | (1u << 11); /* BackPixel | BitGravity | EventMask */
    uint32_t ev_mask = (1u << 0)  | /* KeyPress */
                       (1u << 1)  | /* KeyRelease */
                       (1u << 2)  | /* ButtonPress */
                       (1u << 3)  | /* ButtonRelease */
                       (1u << 6)  | /* PointerMotion */
                       (1u << 15) | /* Exposure */
                       (1u << 17) | /* StructureNotify */
                       (1u << 21);  /* FocusChange */
    uint8_t cw[44];
    memset(cw, 0, sizeof(cw));
    cw[0] = 1; /* CreateWindow */
    cw[1] = x.root_depth;
    wr_u16(cw + 2, 11);
    wr_u32(cw + 4, x.win);
    wr_u32(cw + 8, x.root);
    wr_u16(cw + 12, (uint16_t)win_x);
    wr_u16(cw + 14, (uint16_t)win_y);
    wr_u16(cw + 16, (uint16_t)win_w);
    wr_u16(cw + 18, (uint16_t)win_h);
    wr_u16(cw + 20, 0);
    wr_u16(cw + 22, 1); /* InputOutput */
    wr_u32(cw + 24, x.root_visual);
    wr_u32(cw + 28, cw_mask);
    wr_u32(cw + 32, bg_px);   /* CWBackPixel */
    wr_u32(cw + 36, 1);       /* NorthWestGravity */
    wr_u32(cw + 40, ev_mask); /* CWEventMask */
    x_write_all(x.fd, cw, 44);

    /* Create Graphics Context (GraphicsExposures = False) */
    x.gc = x_alloc_id(&x);
    uint8_t gc_req[20];
    memset(gc_req, 0, sizeof(gc_req));
    gc_req[0] = 55; /* CreateGC */
    wr_u16(gc_req + 2, 5);
    wr_u32(gc_req + 4, x.gc);
    wr_u32(gc_req + 8, x.win);
    wr_u32(gc_req + 12, 1u << 16); /* GCGraphicsExposures */
    wr_u32(gc_req + 16, 0);
    x_write_all(x.fd, gc_req, 20);

    /* Set window title, WM_CLASS, min-size hints, protocols, PID & 48x48 vector app icon */
    const char *title = desc->title ? desc->title : "Vellum UI Studio";
    x_change_prop(&x, x.win, x.at_wm_name, x.at_string, 8, title, (uint32_t)strlen(title));
    x_change_prop(&x, x.win, x.at_net_wm_name, x.at_utf8_string, 8, title, (uint32_t)strlen(title));

    const char *ic_name  = desc->wm_class_name  ? desc->wm_class_name  : "vellum-studio";
    const char *ic_title = desc->wm_class_title ? desc->wm_class_title : "Vellum Studio";
    char wm_class[160];
    size_t l1 = strlen(ic_name), l2 = strlen(ic_title);
    if (l1 + l2 + 2u < sizeof(wm_class)) {
        memcpy(wm_class, ic_name, l1 + 1u);
        memcpy(wm_class + l1 + 1u, ic_title, l2 + 1u);
        x_change_prop(&x, x.win, x.at_wm_class, x.at_string, 8, wm_class, (uint32_t)(l1 + l2 + 2u));
    }

    uint32_t pid = (uint32_t)getpid();
    x_change_prop(&x, x.win, x.at_net_wm_pid, x.at_cardinal, 32, &pid, 1);
    x_change_prop(&x, x.win, x.at_net_wm_wtype, x.at_atom, 32, &x.at_net_wm_wtype_normal, 1);

    uint32_t protos[2] = { x.at_wm_delete, x.at_net_wm_ping };
    x_change_prop(&x, x.win, x.at_wm_protocols, x.at_atom, 32, protos, x.at_net_wm_ping ? 2 : 1);

    uint32_t shints[18];
    memset(shints, 0, sizeof(shints));
    shints[0] = (1u << 4); /* PMinSize */
    shints[5] = (uint32_t)min_w;
    shints[6] = (uint32_t)min_h;
    x_change_prop(&x, x.win, x.at_wm_normal_hints, x.at_wm_size_hints, 32, shints, 18);

    /* _NET_WM_ICON format: [width, height, width*height ARGB32 pixels] */
    uint32_t icon_prop[2 + 48 * 48];
    icon_prop[0] = 48;
    icon_prop[1] = 48;
    if (desc->icon_fn) desc->icon_fn(icon_prop + 2, 48);
    else               vl_pvg_render_app_icon(icon_prop + 2, 48);
    x_change_prop(&x, x.win, x.at_net_wm_icon, x.at_cardinal, 32, icon_prop, 2 + 48 * 48);

    x_init_cursors(&x);
    x_set_cursor(&x, UI_CURSOR_DEFAULT);
    x.ren = ren;
    g_active_x11 = &x;

    /* Advertise XDND v5 support (OS File Manager Drag-and-Drop) + optional System Tray */
    uint32_t xdnd_ver = 5u;
    x_change_prop(&x, x.win, x.at_xdnd_aware, x.at_atom, 32, &xdnd_ver, 1);
    if (g_pending_tray.enable) x_init_system_tray(&x, &g_pending_tray);

    /* Map (show) window */
    uint8_t map_req[8] = { 8, 0, 2, 0, 0, 0, 0, 0 };
    wr_u32(map_req + 4, x.win);
    x_write_all(x.fd, map_req, 8);
    x_resize_fb(&x, win_w, win_h);

    /* Initialize Vellum UI context */
    ui_ctx *ctx = ui_create(&(ui_config){
        .frame_arena_size = 2u * 1024u * 1024u,
        .max_nodes        = 4096u,
        .max_cmds         = 16384u,
        .max_widgets      = 2048u,
        .measure_text     = x_measure_cb,
        .clipboard_get    = x_clip_get,
        .clipboard_set    = x_clip_set,
        .user_data        = &x,
        .theme            = desc->theme
    });
    if (!ctx) {
        x_disconnect(&x);
        vl_pvg_destroy(ren);
        return 1;
    }

    /* Prime layout on frame 0 so hit boxes are live immediately */
    ui_begin_frame(ctx, (float)win_w / scale, (float)win_h / scale, 1.0f / 60.0f);
    desc->on_frame(ctx, desc->user_data);
    ui_end_frame(ctx);

    bool running = true;
    double prev_t = monotonic_sec();
    int active_frames = 30; /* Keep smooth 60fps for ~0.5s after any input/animation */
    int total_frames = 0;

    while (running && !x.io_dead) {
        double now = monotonic_sec();
        float dt = (float)(now - prev_t);
        prev_t = now;
        if (dt < 0.001f) dt = 0.001f;
        if (dt > 0.05f)  dt = 0.05f;

        /* Render Vellum frame into MIT-SHM / backbuffer & present to X11 window */
        if (x_resize_fb(&x, win_w, win_h)) {
            ui_begin_frame(ctx, (float)win_w / scale, (float)win_h / scale, dt);
            desc->on_frame(ctx, desc->user_data);
            ui_cmd_list cmds = ui_end_frame(ctx);

            vl_pvg_render_buffer(ren, cmds, x.fb, x.fb_w, x.fb_h, x.fb_w * 4, scale);
            x_present_fb(&x);
            x_set_cursor(&x, ui_get_cursor(ctx));
        }
        x_render_sub_windows(&x, scale, dt);

        total_frames++;
        if (desc->max_frames > 0 && total_frames >= desc->max_frames) {
            if (desc->exit_png && desc->exit_png[0]) {
                ui_begin_frame(ctx, (float)win_w / scale, (float)win_h / scale, 0.016f);
                desc->on_frame(ctx, desc->user_data);
                ui_cmd_list cmds = ui_end_frame(ctx);
                vl_pvg_export_png(ren, cmds, (float)win_w / scale, (float)win_h / scale,
                                  scale, desc->exit_png);
            }
            break;
        }

        /* Frame pacing: locked ~60 FPS while active/motion, gentle idle otherwise */
        double elapsed_ms = (monotonic_sec() - now) * 1000.0;
        int target_ms = (desc->continuous_anim || active_frames > 0) ? 16 : 48;
        int wait_ms = (int)(target_ms - elapsed_ms);
        if (wait_ms < 0) wait_ms = 0;
        if (active_frames > 0) active_frames--;

        if (x.ev_count == 0) {
            struct pollfd pfd = { .fd = x.fd, .events = POLLIN };
            poll(&pfd, 1, wait_ms);
        }

        /* Drain all available socket packets into event queue */
        for (;;) {
            uint8_t ev[32];
            if (!x_pop_event(&x, ev)) {
                struct pollfd pfd = { .fd = x.fd, .events = POLLIN };
                if (poll(&pfd, 1, 0) <= 0) break;
                if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
                    running = false;
                    break;
                }
                if (!(pfd.revents & POLLIN)) break;
                if (!x_read_all(x.fd, ev, 32)) { running = false; break; }
                uint8_t rt = ev[0] & 0x7Fu;
                if (rt == 0) continue; /* Ignore async error */
                if (rt == 35) {
                    uint32_t words = rd_u32(ev + 4);
                    uint8_t tmp[256];
                    size_t rem = (size_t)words * 4u;
                    while (rem > 0) {
                        size_t c = rem > sizeof(tmp) ? sizeof(tmp) : rem;
                        if (!x_read_all(x.fd, tmp, c)) { running = false; break; }
                        rem -= c;
                    }
                    continue;
                }
            }

            uint8_t type = ev[0] & 0x7Fu;
            /* Route input events addressed to System Tray icon or secondary multi-windows */
            ui_ctx *ev_ctx = ctx;
            uint32_t ev_wid = (type == 2 || type == 3 || type == 4 || type == 5 || type == 6)
                            ? rd_u32(ev + 12) : rd_u32(ev + 4);
            if (x.tray_win && ev_wid == x.tray_win) {
                if (type == 12) x_paint_tray(&x);
                else if (type == 4 && x.tray_cb) x.tray_cb(ev[1] == 3 ? 1 : 0, x.tray_ud);
                continue;
            }
            int sub_idx = -1;
            for (int si = 1; si < VL_MAX_WINDOWS; si++) {
                if (x.sub_wins[si].used && x.sub_wins[si].xwin == ev_wid) {
                    sub_idx = si; ev_ctx = x.sub_wins[si].ctx; break;
                }
            }
            switch (type) {
                case 6: { /* MotionNotify */
                    int16_t mx = rd_i16(ev + 24);
                    int16_t my = rd_i16(ev + 26);
                    ui_input_mouse_move(ev_ctx, (float)mx / scale, (float)my / scale);
                    active_frames = 24;
                    break;
                }
                case 4:   /* ButtonPress */
                case 5: { /* ButtonRelease */
                    bool down = (type == 4);
                    uint8_t btn = ev[1];
                    int16_t mx = rd_i16(ev + 24);
                    int16_t my = rd_i16(ev + 26);
                    ui_input_mouse_move(ev_ctx, (float)mx / scale, (float)my / scale);
                    if (btn == 1)      ui_input_mouse_button(ev_ctx, UI_MOUSE_LEFT, down);
                    else if (btn == 2) ui_input_mouse_button(ev_ctx, UI_MOUSE_MIDDLE, down);
                    else if (btn == 3) ui_input_mouse_button(ev_ctx, UI_MOUSE_RIGHT, down);
                    else if (down && btn == 4) ui_input_scroll(ev_ctx, 0.0f, -48.0f);
                    else if (down && btn == 5) ui_input_scroll(ev_ctx, 0.0f,  48.0f);
                    else if (down && btn == 6) ui_input_scroll(ev_ctx, -48.0f, 0.0f);
                    else if (down && btn == 7) ui_input_scroll(ev_ctx,  48.0f, 0.0f);
                    active_frames = 45;
                    break;
                }
                case 2:   /* KeyPress */
                case 3: { /* KeyRelease */
                    bool down = (type == 2);
                    uint8_t kc = ev[1];
                    uint16_t st = rd_u16(ev + 28);
                    uint32_t ks = x_lookup_keysym(&x, kc, st);

                    /* Track AltGr (ISO_Level3_Shift / Mode_switch) */
                    if (ks == 0xFE03u || ks == 0xFF7Eu) {
                        x.altgr_down = down;
                        break;
                    }

                    uint32_t mods = UI_MOD_NONE;
                    if (st & 0x01u) mods |= UI_MOD_SHIFT;
                    if (st & 0x04u) mods |= UI_MOD_CTRL;
                    if (st & 0x08u) mods |= UI_MOD_ALT;
                    if (st & 0x40u) mods |= UI_MOD_SUPER;

                    /* Live UI scale zoom: Ctrl+= / Ctrl++ / Ctrl+- / Ctrl+0 */
                    if (down && (mods & UI_MOD_CTRL)) {
                        if (ks == '+' || ks == '=' || ks == 0xFFABu) {
                            scale = fminf(3.0f, scale + 0.125f);
                            active_frames = 45;
                            break;
                        } else if (ks == '-' || ks == '_' || ks == 0xFFADu) {
                            scale = fmaxf(0.75f, scale - 0.125f);
                            active_frames = 45;
                            break;
                        } else if (ks == '0') {
                            scale = (desc->scale > 0.25f) ? desc->scale : 1.0f;
                            active_frames = 45;
                            break;
                        } else if (ks == 'v' || ks == 'V') {
                            x_request_paste(&x);
                            active_frames = 45;
                            break;
                        }
                    }

                    /* F12 toggles built-in Vellum Box-Model Inspector */
                    ui_key vk = keysym_to_vl_key(ks);
                    if (down && vk == UI_KEY_F12) {
                        ui_set_inspector(ctx, !ui_get_inspector(ctx));
                    }
                    if (vk != UI_KEY_NONE) {
                        ui_input_key(ctx, vk, down, mods);
                    }

                    /* Forward printable UTF-8 text on KeyPress when Ctrl/Super aren't held */
                    if (down && !(mods & (UI_MOD_CTRL | UI_MOD_SUPER))) {
                        uint32_t cp = keysym_to_codepoint(ks);
                        if (cp >= 0x20u) {
                            char utf8[5];
                            if (encode_utf8(cp, utf8) > 0) {
                                ui_input_text(ctx, utf8);
                            }
                        }
                    }
                    active_frames = 45;
                    break;
                }
                case 12: /* Expose */
                    active_frames = 12;
                    break;
                case 22: { /* ConfigureNotify (resize / move) */
                    int16_t rx = rd_i16(ev + 12), ry = rd_i16(ev + 14);
                    uint16_t nw = rd_u16(ev + 16), nh = rd_u16(ev + 18);
                    if (sub_idx >= 1) {
                        if (nw >= 64 && nh >= 64) { x.sub_wins[sub_idx].w = nw; x.sub_wins[sub_idx].h = nh; }
                    } else {
                        x.win_root_x = rx; x.win_root_y = ry;
                        if (nw >= 64 && nh >= 64 && ((int)nw != win_w || (int)nh != win_h)) {
                            win_w = (int)nw; win_h = (int)nh; active_frames = 24;
                        }
                    }
                    break;
                }
                case 30: /* SelectionRequest (another app pasting from us) */
                    x_handle_selection_request(&x, ev);
                    break;
                case 31: { /* SelectionNotify (Ctrl+V paste OR XDND file drop!) */
                    uint32_t sel_atom = rd_u32(ev + 12);
                    if (x.at_xdnd_selection && sel_atom == x.at_xdnd_selection) {
                        x_handle_xdnd_drop_data(&x, ctx);
                    } else {
                        x_handle_selection_notify(&x, ctx, ev);
                    }
                    active_frames = 30;
                    break;
                }
                case 34: /* MappingNotify (user switched keyboard layout) */
                    if (ev[1] == 1) x_load_keymap(&x);
                    break;
                case 33: { /* ClientMessage (WM_DELETE_WINDOW, _NET_WM_PING & XDND v5) */
                    uint32_t msg_type = rd_u32(ev + 8);
                    uint32_t atom0    = rd_u32(ev + 12);
                    if (msg_type == x.at_wm_protocols) {
                        if (atom0 == x.at_wm_delete) {
                            if (sub_idx >= 1) x.sub_wins[sub_idx].closed = true;
                            else running = false;
                        } else if (x.at_net_wm_ping && atom0 == x.at_net_wm_ping) {
                            uint8_t pong[44];
                            memset(pong, 0, sizeof(pong));
                            pong[0] = 25; wr_u16(pong + 2, 11);
                            wr_u32(pong + 4, x.root);
                            wr_u32(pong + 8, (1u << 19) | (1u << 20));
                            memcpy(pong + 12, ev, 32);
                            wr_u32(pong + 12 + 4, x.root);
                            x_write_all(x.fd, pong, 44);
                        }
                    } else if (msg_type == x.at_xdnd_enter) {
                        x.dnd_src_win = atom0;
                    } else if (msg_type == x.at_xdnd_position) {
                        x.dnd_src_win = atom0;
                        uint32_t xy = rd_u32(ev + 20);
                        int rx = (int)(int16_t)(xy >> 16), ry = (int)(int16_t)(xy & 0xFFFFu);
                        x.dnd_local_x = (float)(rx - x.win_root_x) / scale;
                        x.dnd_local_y = (float)(ry - x.win_root_y) / scale;
                        ui_input_drag_hover(ev_ctx, true, x.dnd_local_x, x.dnd_local_y);
                        uint32_t st[5] = { ev_wid, 3u /* accept + want motion */, 0, 0, x.at_xdnd_action_copy };
                        x_send_client_msg(&x, x.dnd_src_win, 0, x.dnd_src_win, x.at_xdnd_status, st);
                        active_frames = 30;
                    } else if (msg_type == x.at_xdnd_leave) {
                        ui_input_drag_hover(ev_ctx, false, 0.0f, 0.0f);
                        x.dnd_src_win = 0;
                        active_frames = 20;
                    } else if (msg_type == x.at_xdnd_drop) {
                        x.dnd_src_win = atom0;
                        uint32_t ts = rd_u32(ev + 20);
                        uint8_t cs[24]; memset(cs, 0, sizeof(cs));
                        cs[0] = 24; /* ConvertSelection */ wr_u16(cs + 2, 6);
                        wr_u32(cs + 4, x.win);
                        wr_u32(cs + 8, x.at_xdnd_selection);
                        wr_u32(cs + 12, x.at_uri_list);
                        wr_u32(cs + 16, x.at_vl_dnd_prop);
                        wr_u32(cs + 20, ts);
                        x_write_all(x.fd, cs, 24);
                        active_frames = 30;
                    }
                    break;
                }
                default:
                    break;
            }
        }
    }

    for (int si = 1; si < VL_MAX_WINDOWS; si++) {
        if (x.sub_wins[si].used) {
            ui_destroy(x.sub_wins[si].ctx);
            free(x.sub_wins[si].fb);
        }
    }
    g_active_x11 = NULL;
    ui_destroy(ctx);
    x_disconnect(&x);
    vl_pvg_destroy(ren);
    return 0;
}

/* ============================================================================
 * UNIFIED LINUX PLATFORM DISPATCHER (Auto Wayland -> Raw X11 + Multi-Window)
 * ========================================================================= */

#ifndef VL_NO_WAYLAND
extern vl_window_id vl_wl_open_secondary(const vl_window_desc *d);
extern void         vl_wl_close_win(vl_window_id id);
extern void         vl_wl_title_win(vl_window_id id, const char *title);
extern void         vl_wl_quit(void);
extern int          vl_wl_count(void);
#endif

typedef struct vl_sa_bridge {
    const vl_standalone_app_desc *sa;
} vl_sa_bridge;

static void vl_sa_frame_thunk(ui_ctx *ctx, vl_window_id win, void *ud) {
    (void)win;
    const vl_sa_bridge *b = (const vl_sa_bridge *)ud;
    b->sa->on_frame(ctx, b->sa->user_data);
}

typedef struct vl_plat_bridge {
    const vl_app_desc *ad;
    bool               inited;
} vl_plat_bridge;

static void vl_plat_frame_thunk(ui_ctx *ctx, void *ud) {
    vl_plat_bridge *b = (vl_plat_bridge *)ud;
    if (!b->inited) {
        b->inited = true;
        if (b->ad->main_window.on_init)
            b->ad->main_window.on_init(ctx, 1, b->ad->main_window.user_data);
    }
    b->ad->main_window.on_frame(ctx, 1, b->ad->main_window.user_data);
}

int vl_platform_run(const vl_app_desc *desc) {
    if (!desc || !desc->main_window.on_frame) return 1;
    vl_display_backend want = desc->display;
    const char *env_b = getenv("VL_BACKEND");
    if (env_b && strcmp(env_b, "wayland") == 0) want = VL_DISPLAY_WAYLAND;
    else if (env_b && strcmp(env_b, "x11") == 0) want = VL_DISPLAY_X11;

#ifndef VL_NO_WAYLAND
    if (want == VL_DISPLAY_WAYLAND || (want == VL_DISPLAY_AUTO && vl_wayland_available())) {
        g_active_backend_name = "wayland";
        int rc = vl_wayland_run(desc);
        if (rc == 0 || want == VL_DISPLAY_WAYLAND) return rc;
    }
#endif
    g_active_backend_name = "x11";
    g_pending_tray = desc->tray;
    vl_plat_bridge pb = { desc, false };
    vl_standalone_app_desc sa = {
        .title           = desc->main_window.title,
        .wm_class_name   = desc->main_window.app_id ? desc->main_window.app_id : "vellum-app",
        .wm_class_title  = desc->main_window.title  ? desc->main_window.title  : "Vellum App",
        .width           = desc->main_window.width,
        .height          = desc->main_window.height,
        .min_width       = desc->main_window.min_width,
        .min_height      = desc->main_window.min_height,
        .scale           = desc->dpi_override,
        .theme           = desc->main_window.theme,
        .continuous_anim = true,
        .on_frame        = vl_plat_frame_thunk,
        .user_data       = &pb
    };
    int rc = vl_x11_standalone_run(&sa);
    memset(&g_pending_tray, 0, sizeof(g_pending_tray));
    return rc;
}

/* Also allow existing vl_standalone_run apps (VellumStudio & PulseLab!) to run natively
 * on pure Wayland compositors with zero XWayland! */
int vl_linux_auto_run(const vl_standalone_app_desc *desc) {
    if (!desc || !desc->on_frame) return 1;
#ifndef VL_NO_WAYLAND
    const char *env_b = getenv("VL_BACKEND");
    bool force_wl  = env_b && strcmp(env_b, "wayland") == 0;
    bool force_x11 = env_b && strcmp(env_b, "x11") == 0;
    const char *x_dpy = getenv("DISPLAY");
    /* Prefer native Wayland whenever forced OR when running on a pure Wayland session */
    if (!force_x11 && !desc->exit_png && (force_wl || (!x_dpy || !x_dpy[0])) && vl_wayland_available()) {
        g_active_backend_name = "wayland";
        vl_sa_bridge br = { desc };
        vl_app_desc ad; memset(&ad, 0, sizeof(ad));
        ad.display = VL_DISPLAY_WAYLAND;
        ad.dpi_override = desc->scale;
        ad.main_window.title      = desc->title;
        ad.main_window.app_id     = desc->wm_class_name;
        ad.main_window.width      = desc->width;
        ad.main_window.height     = desc->height;
        ad.main_window.min_width  = desc->min_width;
        ad.main_window.min_height = desc->min_height;
        ad.main_window.theme      = desc->theme;
        ad.main_window.on_frame   = vl_sa_frame_thunk;
        ad.main_window.user_data  = &br;
        return vl_wayland_run(&ad);
    }
#endif
    g_active_backend_name = "x11";
    return vl_x11_standalone_run(desc);
}

vl_window_id vl_window_open(const vl_window_desc *desc) {
#ifndef VL_NO_WAYLAND
    if (strcmp(g_active_backend_name, "wayland") == 0) return vl_wl_open_secondary(desc);
#endif
    return g_active_x11 ? x_open_sub_window(g_active_x11, desc) : 0;
}

void vl_window_close(vl_window_id win) {
#ifndef VL_NO_WAYLAND
    if (strcmp(g_active_backend_name, "wayland") == 0) { vl_wl_close_win(win); return; }
#endif
    if (g_active_x11 && win >= 2 && win <= VL_MAX_WINDOWS && g_active_x11->sub_wins[win-1].used)
        g_active_x11->sub_wins[win-1].closed = true;
}

void vl_window_set_title(vl_window_id win, const char *title) {
    if (!title) return;
#ifndef VL_NO_WAYLAND
    if (strcmp(g_active_backend_name, "wayland") == 0) { vl_wl_title_win(win, title); return; }
#endif
    if (!g_active_x11) return;
    uint32_t wid = (win == 1) ? g_active_x11->win
                 : ((win >= 2 && win <= VL_MAX_WINDOWS && g_active_x11->sub_wins[win-1].used)
                    ? g_active_x11->sub_wins[win-1].xwin : 0);
    if (wid) {
        x_change_prop(g_active_x11, wid, g_active_x11->at_wm_name, g_active_x11->at_string, 8, title, (uint32_t)strlen(title));
        x_change_prop(g_active_x11, wid, g_active_x11->at_net_wm_name, g_active_x11->at_utf8_string, 8, title, (uint32_t)strlen(title));
    }
}

void vl_window_request_quit(void) {
#ifndef VL_NO_WAYLAND
    if (strcmp(g_active_backend_name, "wayland") == 0) { vl_wl_quit(); return; }
#endif
    if (g_active_x11) g_active_x11->io_dead = true;
}

int vl_window_active_count(void) {
#ifndef VL_NO_WAYLAND
    if (strcmp(g_active_backend_name, "wayland") == 0) return vl_wl_count();
#endif
    if (!g_active_x11) return 0;
    int c = 1;
    for (int i = 1; i < VL_MAX_WINDOWS; i++) if (g_active_x11->sub_wins[i].used) c++;
    return c;
}

const char *vl_platform_active_backend(void) { return g_active_backend_name; }

void vl_tray_set_tooltip(const char *tooltip) {
    if (g_active_x11 && g_active_x11->tray_win && tooltip)
        x_change_prop(g_active_x11, g_active_x11->tray_win, g_active_x11->at_net_wm_name,
                      g_active_x11->at_utf8_string, 8, tooltip, (uint32_t)strlen(tooltip));
}

void vl_tray_set_visible(bool visible) {
    if (!g_active_x11 || !g_active_x11->tray_win) return;
    uint8_t rq[8] = { (uint8_t)(visible ? 8 : 10), 0, 2, 0, 0, 0, 0, 0 };
    wr_u32(rq + 4, g_active_x11->tray_win);
    x_write_all(g_active_x11->fd, rq, 8);
}
