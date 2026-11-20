/*
 * vl_core.c — Runtime, arena, context, state map, input, hit-testing & cmd stream
 */

#include "vl_internal.h"
#include "vl_unicode_grapheme.h"

/* Global active context pointer */
static ui_ctx *g_vl_ctx = NULL;

ui_ctx *vl_ctx(void) { return g_vl_ctx; }
void    ui_set_context(ui_ctx *ctx) { g_vl_ctx = ctx; }
ui_ctx *ui_get_context(void) { return g_vl_ctx; }

void ui_set_feedback_callback(ui_ctx *ctx, ui_feedback_fn callback, void *user_data) {
    if (!ctx) return;
    ctx->cfg.feedback = callback;
    ctx->cfg.feedback_user_data = user_data;
}

void ui_feedback_emit(ui_ctx *ctx, ui_feedback_event event, float intensity_01) {
    if (!ctx || !ctx->cfg.feedback || (unsigned)event >= (unsigned)UI_FEEDBACK_EVENT_COUNT) return;
    if (intensity_01 < 0.0f) intensity_01 = 0.0f;
    if (intensity_01 > 1.0f) intensity_01 = 1.0f;
    ctx->cfg.feedback(ctx, event, intensity_01, ctx->cfg.feedback_user_data);
}

/* ============================================================================
 * PORTABLE FREESTANDING RUNTIME (Memory, String, Math, vsnprintf, UTF-8)
 * ========================================================================= */

void *vl_memcpy(void *dst, const void *src, size_t n) {
#ifndef VELLUM_FREESTANDING
    return memcpy(dst, src, n);
#else
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    for (size_t i = 0; i < n; i++) d[i] = s[i];
    return dst;
#endif
}

void *vl_memmove(void *dst, const void *src, size_t n) {
#ifndef VELLUM_FREESTANDING
    return memmove(dst, src, n);
#else
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    if (d < s || d >= s + n) {
        for (size_t i = 0; i < n; i++) d[i] = s[i];
    } else {
        for (size_t i = n; i > 0; i--) d[i - 1] = s[i - 1];
    }
    return dst;
#endif
}

void *vl_memset(void *dst, int c, size_t n) {
#ifndef VELLUM_FREESTANDING
    return memset(dst, c, n);
#else
    unsigned char *d = (unsigned char *)dst;
    unsigned char v = (unsigned char)c;
    for (size_t i = 0; i < n; i++) d[i] = v;
    return dst;
#endif
}

size_t vl_strlen(const char *s) {
    if (!s) return 0;
#ifndef VELLUM_FREESTANDING
    return strlen(s);
#else
    size_t n = 0;
    while (s[n]) n++;
    return n;
#endif
}

int vl_strcmp(const char *a, const char *b) {
    if (a == b) return 0;
    if (!a) return -1;
    if (!b) return 1;
    while (*a && (*a == *b)) { a++; b++; }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

int vl_strncmp(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        unsigned char ca = (unsigned char)a[i];
        unsigned char cb = (unsigned char)b[i];
        if (ca != cb) return (int)ca - (int)cb;
        if (ca == 0) return 0;
    }
    return 0;
}

char *vl_strncpy(char *dst, const char *src, size_t cap) {
    if (!dst || cap == 0) return dst;
    size_t i = 0;
    if (src) {
        while (i + 1 < cap && src[i]) {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = '\0';
    return dst;
}

int vl_tolower(int c) {
    return (c >= 'A' && c <= 'Z') ? (c + ('a' - 'A')) : c;
}

bool vl_str_icontains(const char *haystack, const char *needle) {
    if (!needle || !needle[0]) return true;
    if (!haystack) return false;
    size_t nlen = vl_strlen(needle);
    for (size_t i = 0; haystack[i]; i++) {
        size_t j = 0;
        while (j < nlen && haystack[i + j] &&
               vl_tolower((unsigned char)haystack[i + j]) == vl_tolower((unsigned char)needle[j])) {
            j++;
        }
        if (j == nlen) return true;
    }
    return false;
}

/* Math wrappers — hosted uses libm; freestanding uses exact intrinsics + minimax polynomials */
float vl_fabsf(float x) {
    return x < 0.0f ? -x : x;
}

float vl_floorf(float x) {
#ifndef VELLUM_FREESTANDING
    return floorf(x);
#else
    return __builtin_floorf(x);
#endif
}

float vl_ceilf(float x) {
#ifndef VELLUM_FREESTANDING
    return ceilf(x);
#else
    return __builtin_ceilf(x);
#endif
}

float vl_roundf(float x) {
    return vl_floorf(x + 0.5f);
}

float vl_sqrtf(float x) {
    if (x <= 0.0f) return 0.0f;
#ifndef VELLUM_FREESTANDING
    return sqrtf(x);
#else
    return __builtin_sqrtf(x);
#endif
}

float vl_fmodf(float x, float y) {
    if (y == 0.0f) return 0.0f;
    float q = vl_floorf(x / y);
    return x - q * y;
}

float vl_sinf(float x) {
#ifndef VELLUM_FREESTANDING
    return sinf(x);
#else
    /* Reduce x to [-PI, PI] */
    x = vl_fmodf(x + VL_PI, VL_TAU);
    if (x < 0.0f) x += VL_TAU;
    x -= VL_PI;
    /* Fold into [-PI/2, PI/2] */
    if (x > VL_HALF_PI) x = VL_PI - x;
    else if (x < -VL_HALF_PI) x = -VL_PI - x;
    /* 7th-order Taylor/minimax accurate to ~1e-6 */
    float x2 = x * x;
    return x * (1.0f - x2 * (0.16666667f - x2 * (0.0083333310f - x2 * 0.00019840874f)));
#endif
}

float vl_cosf(float x) {
#ifndef VELLUM_FREESTANDING
    return cosf(x);
#else
    return vl_sinf(x + VL_HALF_PI);
#endif
}

float vl_expf(float x) {
#ifndef VELLUM_FREESTANDING
    return expf(x);
#else
    x = vl_clampf(x, -80.0f, 80.0f);
    /* exp(x) = 2^(x / ln2) = 2^k * exp(r), |r| <= ln2/2 */
    float inv_ln2 = 1.44269504f;
    float ln2 = 0.69314718f;
    float kf = vl_floorf(x * inv_ln2 + 0.5f);
    int k = (int)kf;
    float r = x - kf * ln2;
    float r2 = r * r;
    float er = 1.0f + r + r2 * (0.5f + r * (0.16666667f + r * 0.04166667f));
    /* Multiply by 2^k via IEEE-754 exponent bias */
    union { float f; uint32_t u; } scale;
    scale.u = (uint32_t)((k + 127) << 23);
    return er * scale.f;
#endif
}

float vl_powf(float base, float exp) {
#ifndef VELLUM_FREESTANDING
    return powf(base, exp);
#else
    if (base <= 0.0f) return 0.0f;
    /* Fast log2(base) via exponent + mantissa Padé approximation */
    union { float f; uint32_t u; } v;
    v.f = base;
    int e = (int)((v.u >> 23) & 0xFFu) - 127;
    v.u = (v.u & 0x7FFFFFu) | (127u << 23);
    float m = v.f;
    float t = (m - 1.0f) / (m + 1.0f);
    float t2 = t * t;
    float ln_m = 2.0f * t * (1.0f + t2 * (0.33333333f + t2 * 0.2f));
    float ln_base = (float)e * 0.69314718f + ln_m;
    return vl_expf(exp * ln_base);
#endif
}

float vl_atan2f(float y, float x) {
#ifndef VELLUM_FREESTANDING
    return atan2f(y, x);
#else
    if (x == 0.0f && y == 0.0f) return 0.0f;
    float ax = vl_fabsf(x), ay = vl_fabsf(y);
    float a = vl_minf(ax, ay) / vl_maxf(ax, ay);
    float s = a * a;
    float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
    if (ay > ax) r = VL_HALF_PI - r;
    if (x < 0.0f) r = VL_PI - r;
    if (y < 0.0f) r = -r;
    return r;
#endif
}

/* Clean, self-contained C99 vsnprintf supporting %s %.*s %d %i %u %ld %zu %x %X %c %% %f %.Nf */
static void vl_fmt_putc(char *buf, size_t cap, size_t *pos, char c) {
    if (buf && *pos + 1 < cap) buf[*pos] = c;
    (*pos)++;
}

static void vl_fmt_puts(char *buf, size_t cap, size_t *pos, const char *s, size_t len) {
    for (size_t i = 0; i < len; i++) vl_fmt_putc(buf, cap, pos, s[i]);
}

static void vl_fmt_uint(char *buf, size_t cap, size_t *pos, uint64_t val, unsigned base,
                        bool upper, int width, bool zero_pad, bool left_align, char sign_ch) {
    char tmp[32];
    int n = 0;
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    if (val == 0) {
        tmp[n++] = '0';
    } else {
        while (val > 0 && n < (int)sizeof(tmp)) {
            tmp[n++] = digits[val % base];
            val /= base;
        }
    }
    int total = n + (sign_ch ? 1 : 0);
    int pad = width > total ? width - total : 0;
    if (!left_align && !zero_pad) {
        for (int i = 0; i < pad; i++) vl_fmt_putc(buf, cap, pos, ' ');
    }
    if (sign_ch) vl_fmt_putc(buf, cap, pos, sign_ch);
    if (!left_align && zero_pad) {
        for (int i = 0; i < pad; i++) vl_fmt_putc(buf, cap, pos, '0');
    }
    while (n > 0) vl_fmt_putc(buf, cap, pos, tmp[--n]);
    if (left_align) {
        for (int i = 0; i < pad; i++) vl_fmt_putc(buf, cap, pos, ' ');
    }
}

int vl_vsnprintf(char *buf, size_t cap, const char *fmt, va_list ap) {
    size_t pos = 0;
    if (!fmt) {
        if (buf && cap > 0) buf[0] = '\0';
        return 0;
    }
    for (const char *p = fmt; *p; p++) {
        if (*p != '%') {
            vl_fmt_putc(buf, cap, &pos, *p);
            continue;
        }
        p++;
        if (*p == '%') {
            vl_fmt_putc(buf, cap, &pos, '%');
            continue;
        }
        bool left = false, zero = false, plus = false;
        while (*p == '-' || *p == '0' || *p == '+') {
            if (*p == '-') left = true;
            else if (*p == '0') zero = true;
            else if (*p == '+') plus = true;
            p++;
        }
        int width = 0;
        if (*p == '*') {
            width = va_arg(ap, int);
            if (width < 0) { left = true; width = -width; }
            p++;
        } else {
            while (*p >= '0' && *p <= '9') {
                width = width * 10 + (*p - '0');
                p++;
            }
        }
        int prec = -1;
        if (*p == '.') {
            p++;
            prec = 0;
            if (*p == '*') {
                prec = va_arg(ap, int);
                p++;
            } else {
                while (*p >= '0' && *p <= '9') {
                    prec = prec * 10 + (*p - '0');
                    p++;
                }
            }
        }
        int len_mod = 0; /* 0=int, 1=long, 2=long long, 3=size_t */
        if (*p == 'z') { len_mod = 3; p++; }
        else if (*p == 'l') {
            p++;
            if (*p == 'l') { len_mod = 2; p++; }
            else len_mod = 1;
        }
        char spec = *p;
        if (!spec) break;

        switch (spec) {
            case 'c': {
                char c = (char)va_arg(ap, int);
                vl_fmt_putc(buf, cap, &pos, c);
                break;
            }
            case 's': {
                const char *s = va_arg(ap, const char *);
                if (!s) s = "(null)";
                size_t slen = vl_strlen(s);
                if (prec >= 0 && (size_t)prec < slen) slen = (size_t)prec;
                int pad = width > (int)slen ? width - (int)slen : 0;
                if (!left) for (int i = 0; i < pad; i++) vl_fmt_putc(buf, cap, &pos, ' ');
                vl_fmt_puts(buf, cap, &pos, s, slen);
                if (left) for (int i = 0; i < pad; i++) vl_fmt_putc(buf, cap, &pos, ' ');
                break;
            }
            case 'd':
            case 'i': {
                int64_t v = 0;
                if (len_mod == 2) v = va_arg(ap, long long);
                else if (len_mod == 1) v = va_arg(ap, long);
                else if (len_mod == 3) v = (int64_t)va_arg(ap, size_t);
                else v = va_arg(ap, int);
                char sign = 0;
                uint64_t uv;
                if (v < 0) {
                    sign = '-';
                    uv = (uint64_t)(-(v + 1)) + 1u;
                } else {
                    if (plus) sign = '+';
                    uv = (uint64_t)v;
                }
                vl_fmt_uint(buf, cap, &pos, uv, 10, false, width, zero, left, sign);
                break;
            }
            case 'u':
            case 'x':
            case 'X': {
                uint64_t uv = 0;
                if (len_mod == 2) uv = va_arg(ap, unsigned long long);
                else if (len_mod == 1) uv = va_arg(ap, unsigned long);
                else if (len_mod == 3) uv = va_arg(ap, size_t);
                else uv = va_arg(ap, unsigned int);
                unsigned base = (spec == 'u') ? 10u : 16u;
                vl_fmt_uint(buf, cap, &pos, uv, base, spec == 'X', width, zero, left, 0);
                break;
            }
            case 'f': {
                double d = va_arg(ap, double);
                int decimals = (prec < 0) ? 2 : vl_clampi(prec, 0, 6);
                char sign = 0;
                if (d < 0.0) { sign = '-'; d = -d; }
                else if (plus) { sign = '+'; }
                double scale = 1.0;
                for (int i = 0; i < decimals; i++) scale *= 10.0;
                uint64_t scaled = (uint64_t)(d * scale + 0.5);
                uint64_t iscale = (uint64_t)scale;
                uint64_t ipart = scaled / iscale;
                uint64_t fpart = scaled % iscale;
                /* Format into local buffer to apply width */
                char fbuf[48];
                size_t fpos = 0;
                vl_fmt_uint(fbuf, sizeof(fbuf), &fpos, ipart, 10, false, 0, false, false, sign);
                if (decimals > 0) {
                    vl_fmt_putc(fbuf, sizeof(fbuf), &fpos, '.');
                    vl_fmt_uint(fbuf, sizeof(fbuf), &fpos, fpart, 10, false, decimals, true, false, 0);
                }
                if (fpos >= sizeof(fbuf)) fpos = sizeof(fbuf) - 1;
                int pad = width > (int)fpos ? width - (int)fpos : 0;
                if (!left) for (int i = 0; i < pad; i++) vl_fmt_putc(buf, cap, &pos, ' ');
                vl_fmt_puts(buf, cap, &pos, fbuf, fpos);
                if (left) for (int i = 0; i < pad; i++) vl_fmt_putc(buf, cap, &pos, ' ');
                break;
            }
            default:
                vl_fmt_putc(buf, cap, &pos, spec);
                break;
        }
    }
    if (buf && cap > 0) {
        buf[pos < cap ? pos : cap - 1] = '\0';
    }
    return (int)pos;
}

int vl_snprintf(char *buf, size_t cap, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = vl_vsnprintf(buf, cap, fmt, ap);
    va_end(ap);
    return r;
}

/* UTF-8 helpers */
bool vl_utf8_is_cont(unsigned char c) {
    return (c & 0xC0u) == 0x80u;
}

size_t vl_utf8_prev(const char *s, size_t pos) {
    if (pos == 0) return 0;
    pos--;
    while (pos > 0 && vl_utf8_is_cont((unsigned char)s[pos])) pos--;
    return pos;
}

size_t vl_utf8_next(const char *s, size_t len, size_t pos) {
    if (pos >= len) return len;
    pos++;
    while (pos < len && vl_utf8_is_cont((unsigned char)s[pos])) pos++;
    return pos;
}

static uint32_t vl_utf8_decode_at(const char *s, size_t len, size_t pos) {
    if (!s || pos >= len) return 0;
    const unsigned char *p = (const unsigned char *)s;
    unsigned char b0 = p[pos];
    if (b0 < 0x80u) return b0;
    if (b0 >= 0xC2u && b0 <= 0xDFu && pos + 1u < len && vl_utf8_is_cont(p[pos + 1u]))
        return ((uint32_t)(b0 & 0x1Fu) << 6) | (uint32_t)(p[pos + 1u] & 0x3Fu);
    if (b0 >= 0xE0u && b0 <= 0xEFu && pos + 2u < len &&
        vl_utf8_is_cont(p[pos + 1u]) && vl_utf8_is_cont(p[pos + 2u])) {
        uint32_t cp = ((uint32_t)(b0 & 0x0Fu) << 12) |
                      ((uint32_t)(p[pos + 1u] & 0x3Fu) << 6) |
                      (uint32_t)(p[pos + 2u] & 0x3Fu);
        if (cp >= 0x800u && !(cp >= 0xD800u && cp <= 0xDFFFu)) return cp;
    }
    if (b0 >= 0xF0u && b0 <= 0xF4u && pos + 3u < len &&
        vl_utf8_is_cont(p[pos + 1u]) && vl_utf8_is_cont(p[pos + 2u]) &&
        vl_utf8_is_cont(p[pos + 3u])) {
        uint32_t cp = ((uint32_t)(b0 & 0x07u) << 18) |
                      ((uint32_t)(p[pos + 1u] & 0x3Fu) << 12) |
                      ((uint32_t)(p[pos + 2u] & 0x3Fu) << 6) |
                      (uint32_t)(p[pos + 3u] & 0x3Fu);
        if (cp >= 0x10000u && cp <= 0x10FFFFu) return cp;
    }
    return 0xFFFDu;
}

static bool vl_unicode_has(const vl_unicode_range *ranges, size_t count, uint32_t cp) {
    size_t lo = 0, hi = count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2u;
        if (cp < ranges[mid].first) hi = mid;
        else if (cp > ranges[mid].last) lo = mid + 1u;
        else return true;
    }
    return false;
}

#define VL_RANGE_COUNT(a) (sizeof(a) / sizeof((a)[0]))

typedef enum vl_grapheme_prop {
    VL_GB_OTHER = 0, VL_GB_CR, VL_GB_LF, VL_GB_CONTROL, VL_GB_EXTEND,
    VL_GB_ZWJ, VL_GB_RI, VL_GB_PREPEND, VL_GB_SPACING, VL_GB_L,
    VL_GB_V, VL_GB_T, VL_GB_LV, VL_GB_LVT
} vl_grapheme_prop;

static vl_grapheme_prop vl_grapheme_property(uint32_t cp) {
    if (cp == 0x000Du) return VL_GB_CR;
    if (cp == 0x000Au) return VL_GB_LF;
    if (cp == 0x200Du) return VL_GB_ZWJ;
    if (cp >= 0x1F1E6u && cp <= 0x1F1FFu) return VL_GB_RI;
    if ((cp >= 0x1100u && cp <= 0x115Fu) || (cp >= 0xA960u && cp <= 0xA97Cu)) return VL_GB_L;
    if ((cp >= 0x1160u && cp <= 0x11A7u) || (cp >= 0xD7B0u && cp <= 0xD7C6u)) return VL_GB_V;
    if ((cp >= 0x11A8u && cp <= 0x11FFu) || (cp >= 0xD7CBu && cp <= 0xD7FBu)) return VL_GB_T;
    if (cp >= 0xAC00u && cp <= 0xD7A3u)
        return ((cp - 0xAC00u) % 28u) == 0u ? VL_GB_LV : VL_GB_LVT;
    if (vl_unicode_has(vl_unicode_prepend_ranges, VL_RANGE_COUNT(vl_unicode_prepend_ranges), cp))
        return VL_GB_PREPEND;
    if (vl_unicode_has(vl_unicode_extend_ranges, VL_RANGE_COUNT(vl_unicode_extend_ranges), cp))
        return VL_GB_EXTEND;
    if (vl_unicode_has(vl_unicode_spacing_mark_ranges,
                       VL_RANGE_COUNT(vl_unicode_spacing_mark_ranges), cp))
        return VL_GB_SPACING;
    if (vl_unicode_has(vl_unicode_control_ranges, VL_RANGE_COUNT(vl_unicode_control_ranges), cp))
        return VL_GB_CONTROL;
    return VL_GB_OTHER;
}

static bool vl_is_extended_pictographic(uint32_t cp) {
    return vl_unicode_has(vl_unicode_ep_ranges, VL_RANGE_COUNT(vl_unicode_ep_ranges), cp);
}

static bool vl_has_indic_conjunct_before(const char *s, size_t len, size_t current_pos) {
    bool saw_linker = false;
    size_t pos = current_pos;
    while (pos > 0) {
        size_t prev = vl_utf8_prev(s, pos);
        uint32_t cp = vl_utf8_decode_at(s, len, prev);
        if (vl_unicode_has(vl_unicode_incb_linker_ranges,
                           VL_RANGE_COUNT(vl_unicode_incb_linker_ranges), cp)) {
            saw_linker = true;
            pos = prev;
            continue;
        }
        if (vl_unicode_has(vl_unicode_incb_extend_ranges,
                           VL_RANGE_COUNT(vl_unicode_incb_extend_ranges), cp)) {
            pos = prev;
            continue;
        }
        return saw_linker && vl_unicode_has(vl_unicode_incb_consonant_ranges,
                                             VL_RANGE_COUNT(vl_unicode_incb_consonant_ranges), cp);
    }
    return false;
}

static bool vl_grapheme_break(const char *s, size_t len, size_t prev_pos,
                              uint32_t prev_cp, vl_grapheme_prop prev_prop,
                              size_t cur_pos, uint32_t cur_cp,
                              vl_grapheme_prop cur_prop) {
    if (prev_prop == VL_GB_CR && cur_prop == VL_GB_LF) return false;
    if (prev_prop == VL_GB_CR || prev_prop == VL_GB_LF || prev_prop == VL_GB_CONTROL) return true;
    if (cur_prop == VL_GB_CR || cur_prop == VL_GB_LF || cur_prop == VL_GB_CONTROL) return true;
    if (prev_prop == VL_GB_L && (cur_prop == VL_GB_L || cur_prop == VL_GB_V ||
        cur_prop == VL_GB_LV || cur_prop == VL_GB_LVT)) return false;
    if ((prev_prop == VL_GB_LV || prev_prop == VL_GB_V) &&
        (cur_prop == VL_GB_V || cur_prop == VL_GB_T)) return false;
    if ((prev_prop == VL_GB_LVT || prev_prop == VL_GB_T) && cur_prop == VL_GB_T) return false;
    if (cur_prop == VL_GB_EXTEND || cur_prop == VL_GB_ZWJ || cur_prop == VL_GB_SPACING) return false;
    if (prev_prop == VL_GB_PREPEND) return false;

    /* GB9c: Indic conjuncts. Keep a virama/linker sequence attached to the next letter. */
    if (vl_unicode_has(vl_unicode_incb_consonant_ranges,
                       VL_RANGE_COUNT(vl_unicode_incb_consonant_ranges), cur_cp) &&
        vl_has_indic_conjunct_before(s, len, cur_pos)) return false;

    /* GB11: Extended_Pictographic Extend* ZWJ x Extended_Pictographic. */
    if (vl_is_extended_pictographic(cur_cp) && prev_prop == VL_GB_ZWJ && prev_pos > 0) {
        size_t p = vl_utf8_prev(s, prev_pos);
        for (;;) {
            uint32_t cp = vl_utf8_decode_at(s, len, p);
            if (vl_grapheme_property(cp) != VL_GB_EXTEND) {
                if (vl_is_extended_pictographic(cp)) return false;
                break;
            }
            if (p == 0) break;
            p = vl_utf8_prev(s, p);
        }
    }

    /* GB12/13: pair regional indicators from the start of each flag sequence. */
    if (prev_prop == VL_GB_RI && cur_prop == VL_GB_RI) {
        size_t count = 0, p = cur_pos;
        while (p > 0) {
            size_t q = vl_utf8_prev(s, p);
            if (vl_grapheme_property(vl_utf8_decode_at(s, len, q)) != VL_GB_RI) break;
            count++;
            p = q;
        }
        if ((count & 1u) != 0u) return false;
    }
    (void)prev_cp;
    return true;
}

static size_t vl_utf8_grapheme_next_raw(const char *s, size_t len, size_t pos) {
    if (!s || pos >= len) return len;
    size_t prev_pos = pos;
    uint32_t prev_cp = vl_utf8_decode_at(s, len, prev_pos);
    vl_grapheme_prop prev_prop = vl_grapheme_property(prev_cp);
    size_t cur_pos = vl_utf8_next(s, len, prev_pos);
    while (cur_pos < len) {
        uint32_t cur_cp = vl_utf8_decode_at(s, len, cur_pos);
        vl_grapheme_prop cur_prop = vl_grapheme_property(cur_cp);
        if (vl_grapheme_break(s, len, prev_pos, prev_cp, prev_prop,
                              cur_pos, cur_cp, cur_prop)) return cur_pos;
        prev_pos = cur_pos;
        prev_cp = cur_cp;
        prev_prop = cur_prop;
        cur_pos = vl_utf8_next(s, len, cur_pos);
    }
    return len;
}

size_t vl_utf8_grapheme_floor(const char *s, size_t len, size_t pos) {
    if (!s) return 0;
    if (pos > len) pos = len;
    while (pos > 0 && pos < len && vl_utf8_is_cont((unsigned char)s[pos])) pos--;
    size_t start = 0;
    while (start < pos) {
        size_t next = vl_utf8_grapheme_next_raw(s, len, start);
        if (next >= pos) return next == pos ? pos : start;
        if (next <= start) break;
        start = next;
    }
    return start;
}

size_t vl_utf8_grapheme_next(const char *s, size_t len, size_t pos) {
    if (!s || pos >= len) return len;
    pos = vl_utf8_grapheme_floor(s, len, pos);
    return vl_utf8_grapheme_next_raw(s, len, pos);
}

size_t vl_utf8_grapheme_prev(const char *s, size_t pos) {
    if (!s || pos == 0) return 0;
    size_t len = vl_strlen(s);
    if (pos > len) pos = len;
    pos = vl_utf8_grapheme_floor(s, len, pos);
    if (pos == 0) return 0;
    size_t start = 0, previous = 0;
    while (start < pos) {
        size_t next = vl_utf8_grapheme_next(s, len, start);
        if (next >= pos) return start;
        if (next <= start) break;
        previous = start;
        start = next;
    }
    return previous;
}

bool vl_is_word_char(char c) {
    unsigned char u = (unsigned char)c;
    return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') ||
           (u >= '0' && u <= '9') || u == '_' || u >= 0x80u;
}

/* Rect helpers */
ui_rect vl_rect_intersect(ui_rect a, ui_rect b) {
    float x0 = vl_maxf(a.x, b.x);
    float y0 = vl_maxf(a.y, b.y);
    float x1 = vl_minf(a.x + a.w, b.x + b.w);
    float y1 = vl_minf(a.y + a.h, b.y + b.h);
    return (ui_rect){ x0, y0, vl_maxf(0.0f, x1 - x0), vl_maxf(0.0f, y1 - y0) };
}

bool vl_rect_contains(ui_rect r, float x, float y) {
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

/* 2D affine matrix helpers: column-major [a, b, c, d, tx, ty] -> (a*x+c*y+tx, b*x+d*y+ty) */
void vl_mat2d_identity(float m[6]) {
    m[0] = 1.0f; m[1] = 0.0f;
    m[2] = 0.0f; m[3] = 1.0f;
    m[4] = 0.0f; m[5] = 0.0f;
}

void vl_mat2d_mul(float out[6], const float a[6], const float b[6]) {
    float r[6];
    r[0] = a[0] * b[0] + a[2] * b[1];
    r[1] = a[1] * b[0] + a[3] * b[1];
    r[2] = a[0] * b[2] + a[2] * b[3];
    r[3] = a[1] * b[2] + a[3] * b[3];
    r[4] = a[0] * b[4] + a[2] * b[5] + a[4];
    r[5] = a[1] * b[4] + a[3] * b[5] + a[5];
    for (int i = 0; i < 6; i++) out[i] = r[i];
}

bool vl_mat2d_invert(float out[6], const float m[6]) {
    float det = m[0] * m[3] - m[1] * m[2];
    if (vl_fabsf(det) < 1e-7f) {
        vl_mat2d_identity(out);
        return false;
    }
    float inv = 1.0f / det;
    out[0] =  m[3] * inv;
    out[1] = -m[1] * inv;
    out[2] = -m[2] * inv;
    out[3] =  m[0] * inv;
    out[4] = (m[2] * m[5] - m[3] * m[4]) * inv;
    out[5] = (m[1] * m[4] - m[0] * m[5]) * inv;
    return true;
}

/* Exact per-corner rounded rectangle containment test */
bool vl_rounded_rect_contains(ui_rect r, ui_corners rad, float x, float y) {
    if (x < r.x || x >= r.x + r.w || y < r.y || y >= r.y + r.h) return false;
    float max_r = 0.5f * vl_minf(r.w, r.h);
    if (max_r <= 0.5f) return true;
    float tl = vl_clampf(rad.tl, 0.0f, max_r);
    float tr = vl_clampf(rad.tr, 0.0f, max_r);
    float br = vl_clampf(rad.br, 0.0f, max_r);
    float bl = vl_clampf(rad.bl, 0.0f, max_r);

    if (tl > 0.5f && x < r.x + tl && y < r.y + tl) {
        float dx = x - (r.x + tl), dy = y - (r.y + tl);
        return (dx * dx + dy * dy) <= tl * tl;
    }
    if (tr > 0.5f && x > r.x + r.w - tr && y < r.y + tr) {
        float dx = x - (r.x + r.w - tr), dy = y - (r.y + tr);
        return (dx * dx + dy * dy) <= tr * tr;
    }
    if (br > 0.5f && x > r.x + r.w - br && y > r.y + r.h - br) {
        float dx = x - (r.x + r.w - br), dy = y - (r.y + r.h - br);
        return (dx * dx + dy * dy) <= br * br;
    }
    if (bl > 0.5f && x < r.x + bl && y > r.y + r.h - bl) {
        float dx = x - (r.x + bl), dy = y - (r.y + r.h - bl);
        return (dx * dx + dy * dy) <= bl * bl;
    }
    return true;
}

/* Exact inverse-transformed 2D rotated/scaled rounded-polygon hit-test */
bool vl_hit_widget_state(const vl_widget_state *s, float mx, float my) {
    if (!s || !s->has_rect) return false;
    float lx = mx, ly = my;
    if (s->has_xform) {
        lx = s->inv_m[0] * mx + s->inv_m[2] * my + s->inv_m[4];
        ly = s->inv_m[1] * mx + s->inv_m[3] * my + s->inv_m[5];
    }
    return vl_rounded_rect_contains(s->rect, s->radius, lx, ly);
}

ui_rect vl_rect_inset(ui_rect r, ui_edges e) {
    return (ui_rect){
        r.x + e.left,
        r.y + e.top,
        vl_maxf(0.0f, r.w - e.left - e.right),
        vl_maxf(0.0f, r.h - e.top - e.bottom)
    };
}

ui_rect vl_rect_expand(ui_rect r, float amount) {
    return (ui_rect){
        r.x - amount,
        r.y - amount,
        vl_maxf(0.0f, r.w + amount * 2.0f),
        vl_maxf(0.0f, r.h + amount * 2.0f)
    };
}

/* ============================================================================
 * FRAME ARENA ALLOCATOR
 * ========================================================================= */

static size_t vl_align_up(size_t val, size_t align) {
    if (align < 1) align = 1;
    size_t mask = align - 1;
    return (val + mask) & ~mask;
}

void *vl_arena_alloc(vl_arena *a, size_t size, size_t align) {
    size_t start = vl_align_up(a->offset, align);
    if (start + size > a->cap) return NULL;
    void *ptr = a->base + start;
    a->offset = start + size;
    vl_memset(ptr, 0, size);
    return ptr;
}

char *vl_arena_strdup(vl_arena *a, const char *s, size_t len) {
    char *dst = (char *)vl_arena_alloc(a, len + 1, 1);
    if (!dst) return "";
    if (s && len > 0) vl_memcpy(dst, s, len);
    dst[len] = '\0';
    return dst;
}

const char *vl_arena_vfmt(vl_arena *a, const char *fmt, va_list ap) {
    va_list ap2;
    va_copy(ap2, ap);
    int needed = vl_vsnprintf(NULL, 0, fmt, ap);
    if (needed < 0) { va_end(ap2); return ""; }
    char *dst = (char *)vl_arena_alloc(a, (size_t)needed + 1u, 1);
    if (!dst) { va_end(ap2); return ""; }
    vl_vsnprintf(dst, (size_t)needed + 1u, fmt, ap2);
    va_end(ap2);
    return dst;
}

const char *vl_arena_fmt(vl_arena *a, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const char *res = vl_arena_vfmt(a, fmt, ap);
    va_end(ap);
    return res;
}

const char *ui_vfmt(const char *fmt, va_list ap) {
    ui_ctx *ctx = g_vl_ctx;
    if (!ctx) return "";
    return vl_arena_vfmt(&ctx->arena, fmt, ap);
}

const char *ui_fmt(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const char *s = ui_vfmt(fmt, ap);
    va_end(ap);
    return s;
}

void *ui_frame_alloc(size_t size, size_t align) {
    if (!g_vl_ctx) return NULL;
    return vl_arena_alloc(&g_vl_ctx->arena, size, align);
}

/* ============================================================================
 * CONTEXT LIFECYCLE (Zero-malloc fixed buffer OR hosted malloc)
 * ========================================================================= */

static uint32_t vl_next_pow2(uint32_t v) {
    if (v < 16u) return 16u;
    v--;
    v |= v >> 1; v |= v >> 2; v |= v >> 4; v |= v >> 8; v |= v >> 16;
    return v + 1u;
}

static ui_config vl_resolve_cfg(const ui_config *in) {
    ui_config c;
    vl_memset(&c, 0, sizeof(c));
    if (in) c = *in;
    if (c.frame_arena_size == 0) c.frame_arena_size = VL_DEFAULT_ARENA;
    if (c.max_nodes == 0)        c.max_nodes        = VL_DEFAULT_NODES;
    if (c.max_cmds == 0)         c.max_cmds         = VL_DEFAULT_CMDS;
    if (c.max_widgets == 0)      c.max_widgets      = VL_DEFAULT_WIDGETS;
    if (c.max_images == 0)       c.max_images       = VL_DEFAULT_IMAGES;
    if (c.accessibility.text_scale <= 0.0f) c.accessibility.text_scale = 1.0f;
    c.accessibility.text_scale = vl_clampf(c.accessibility.text_scale, 0.75f, 2.0f);
    /* Keep hash table load factor <= 0.5 by rounding 2*max_widgets to pow2 */
    c.max_widgets = vl_next_pow2(c.max_widgets * 2u);
    return c;
}

static size_t vl_memory_size_resolved(const ui_config *c) {
    size_t total = 0;
    total = vl_align_up(total, 16) + sizeof(ui_ctx);
    total = vl_align_up(total, 16) + sizeof(vl_node) * (size_t)c->max_nodes;
    total = vl_align_up(total, 16) + sizeof(uint32_t) * (size_t)c->max_nodes;
    total = vl_align_up(total, 16) + sizeof(ui_cmd) * (size_t)c->max_cmds;
    total = vl_align_up(total, 16) + sizeof(vl_widget_state) * (size_t)c->max_widgets;
    total = vl_align_up(total, 16) + sizeof(vl_image_slot) * (size_t)c->max_images;
    total = vl_align_up(total, 16) + c->frame_arena_size;
    return total + 64u;
}

size_t ui_memory_size(const ui_config *cfg) {
    ui_config c = vl_resolve_cfg(cfg);
    return vl_memory_size_resolved(&c);
}

ui_ctx *ui_create_in_memory(void *buffer, size_t buffer_size, const ui_config *cfg) {
    if (!buffer) return NULL;
    ui_config c = vl_resolve_cfg(cfg);
    size_t req = vl_memory_size_resolved(&c);
    if (buffer_size < req) return NULL;

    vl_memset(buffer, 0, buffer_size);
    uintptr_t p = (uintptr_t)buffer;
    p = (p + 15u) & ~(uintptr_t)15u;

    ui_ctx *ctx = (ui_ctx *)p;
    p += sizeof(ui_ctx);
    p = (p + 15u) & ~(uintptr_t)15u;

    ctx->nodes = (vl_node *)p;
    ctx->node_cap = c.max_nodes;
    p += sizeof(vl_node) * (size_t)c.max_nodes;
    p = (p + 15u) & ~(uintptr_t)15u;

    ctx->accessibility_raw_nodes = (uint32_t *)p;
    p += sizeof(uint32_t) * (size_t)c.max_nodes;
    p = (p + 15u) & ~(uintptr_t)15u;

    ctx->cmds = (ui_cmd *)p;
    ctx->cmd_cap = c.max_cmds;
    p += sizeof(ui_cmd) * (size_t)c.max_cmds;
    p = (p + 15u) & ~(uintptr_t)15u;

    ctx->widgets = (vl_widget_state *)p;
    ctx->widget_cap = c.max_widgets;
    p += sizeof(vl_widget_state) * (size_t)c.max_widgets;
    p = (p + 15u) & ~(uintptr_t)15u;

    ctx->images = (vl_image_slot *)p;
    ctx->image_cap = c.max_images;
    ctx->image_gen_counter = 1u;
    p += sizeof(vl_image_slot) * (size_t)c.max_images;
    p = (p + 15u) & ~(uintptr_t)15u;

    ctx->arena.base = (uint8_t *)p;
    ctx->arena.cap  = c.frame_arena_size;
    ctx->arena.offset = 0;

    ctx->cfg = c;
    ctx->base_theme = ui_theme_make(c.theme);
    ctx->theme = ctx->base_theme;
    ctx->accessibility = c.accessibility;
    vl_apply_accessibility_theme(ctx);
    ctx->mouse = (ui_vec2){ -10000.0f, -10000.0f };
    ctx->prev_mouse = ctx->mouse;
    ctx->active_canvas_node = -1;
    ctx->last_node = -1;
    ctx->inspected_node = -1;

    g_vl_ctx = ctx;
    return ctx;
}

#ifndef VELLUM_FREESTANDING
ui_ctx *ui_create(const ui_config *cfg) {
    size_t sz = ui_memory_size(cfg);
    void *mem = malloc(sz);
    if (!mem) return NULL;
    ui_ctx *ctx = ui_create_in_memory(mem, sz, cfg);
    if (!ctx) {
        free(mem);
        return NULL;
    }
    ctx->owns_memory = true;
    return ctx;
}

void ui_destroy(ui_ctx *ctx) {
    if (!ctx) return;
    /* Free any owned image pixel buffers */
    for (uint32_t i = 0; i < ctx->image_cap; i++) {
        if (ctx->images[i].used && ctx->images[i].owns_pixels && ctx->images[i].pixels) {
            free(ctx->images[i].pixels);
            ctx->images[i].pixels = NULL;
        }
    }
    if (g_vl_ctx == ctx) g_vl_ctx = NULL;
    if (ctx->owns_memory) {
        free(ctx);
    }
}
#endif

/* ============================================================================
 * ID HASHING (64-bit FNV-1a) & ID STACK
 * ========================================================================= */

#define VL_FNV_OFFSET 14695981039346656037ull
#define VL_FNV_PRIME  1099511628211ull

ui_id vl_hash_bytes(ui_id seed, const void *data, size_t len) {
    ui_id h = seed ? seed : VL_FNV_OFFSET;
    const unsigned char *p = (const unsigned char *)data;
    for (size_t i = 0; i < len; i++) {
        h ^= (ui_id)p[i];
        h *= VL_FNV_PRIME;
    }
    return h ? h : 1ull;
}

ui_id vl_hash_str(ui_id seed, const char *str) {
    if (!str) return seed ? seed : 1ull;
    ui_id h = seed ? seed : VL_FNV_OFFSET;
    /* Mix separator byte so push("ab")+id("c") != push("a")+id("bc") */
    h ^= 0xFFull;
    h *= VL_FNV_PRIME;
    while (*str) {
        h ^= (ui_id)(unsigned char)(*str++);
        h *= VL_FNV_PRIME;
    }
    return h ? h : 1ull;
}

ui_id vl_id(const char *str) {
    if (!str || !str[0]) return 0;
    /* Support Dear ImGui-style "##suffix" seamlessly (hashes full string) */
    ui_ctx *ctx = g_vl_ctx;
    ui_id seed = (ctx && ctx->id_top > 0) ? ctx->id_stack[ctx->id_top - 1] : VL_FNV_OFFSET;
    return vl_hash_str(seed, str);
}

ui_id ui_hash_id(const char *str) {
    return vl_id(str);
}

void ui_push_id(const char *str) {
    ui_ctx *ctx = g_vl_ctx;
    if (!ctx || ctx->id_top >= VL_MAX_ID_STACK) return;
    ui_id seed = (ctx->id_top > 0) ? ctx->id_stack[ctx->id_top - 1] : VL_FNV_OFFSET;
    ctx->id_stack[ctx->id_top++] = vl_hash_str(seed, str ? str : "");
}

void ui_push_id_int(int index) {
    ui_ctx *ctx = g_vl_ctx;
    if (!ctx || ctx->id_top >= VL_MAX_ID_STACK) return;
    ui_id seed = (ctx->id_top > 0) ? ctx->id_stack[ctx->id_top - 1] : VL_FNV_OFFSET;
    seed ^= 0xFEull;
    seed *= VL_FNV_PRIME;
    ctx->id_stack[ctx->id_top++] = vl_hash_bytes(seed, &index, sizeof(index));
}

void ui_pop_id(void) {
    ui_ctx *ctx = g_vl_ctx;
    if (ctx && ctx->id_top > 0) ctx->id_top--;
}

/* ============================================================================
 * RETAINED WIDGET STATE HASH MAP
 * ========================================================================= */

vl_widget_state *vl_state_find(const ui_ctx *ctx, ui_id id) {
    if (!ctx || id == 0) return NULL;
    uint32_t mask = ctx->widget_cap - 1u;
    uint32_t idx = (uint32_t)(id ^ (id >> 32)) & mask;
    for (uint32_t probe = 0; probe < ctx->widget_cap; probe++) {
        vl_widget_state *s = &ctx->widgets[(idx + probe) & mask];
        if (s->id == id) return s;
        if (s->id == 0) return NULL;
    }
    return NULL;
}

vl_widget_state *vl_state_get(ui_ctx *ctx, ui_id id, bool create) {
    if (!ctx || id == 0) return NULL;
    uint32_t mask = ctx->widget_cap - 1u;
    uint32_t idx = (uint32_t)(id ^ (id >> 32)) & mask;
    vl_widget_state *stale = NULL;

    for (uint32_t probe = 0; probe < ctx->widget_cap; probe++) {
        vl_widget_state *s = &ctx->widgets[(idx + probe) & mask];
        if (s->id == id) {
            s->last_frame = ctx->frame;
            return s;
        }
        if (s->id == 0) {
            if (!create) return NULL;
            vl_memset(s, 0, sizeof(*s));
            s->id = id;
            s->last_frame = ctx->frame;
            ctx->widget_used++;
            return s;
        }
        /* Remember an old unused entry (>120 frames stale) in case table fills */
        if (!stale && ctx->frame > s->last_frame + 120u && s->id != ctx->focused_id) {
            stale = s;
        }
    }
    if (create && stale) {
        vl_memset(stale, 0, sizeof(*stale));
        stale->id = id;
        stale->last_frame = ctx->frame;
        return stale;
    }
    return NULL;
}

ui_rect ui_lookup_rect(ui_id id) {
    vl_widget_state *s = vl_state_find(g_vl_ctx, id);
    return (s && s->has_rect) ? s->rect : (ui_rect){ 0, 0, 0, 0 };
}

ui_rect ui_lookup_rect_str(const char *id) {
    return ui_lookup_rect(vl_id(id));
}

/* ============================================================================
 * INPUT FEEDING & CLIPBOARD
 * ========================================================================= */

void ui_input_mouse_move(ui_ctx *ctx, float x, float y) {
    if (!ctx) return;
    ctx->mouse.x = x;
    ctx->mouse.y = y;
}

void ui_input_mouse_button(ui_ctx *ctx, ui_mouse_button btn, bool down) {
    if (!ctx || btn < 0 || btn >= UI_MOUSE_COUNT) return;
    if (down && !ctx->mouse_down[btn]) ctx->in_mouse_pressed[btn] = true;
    if (!down && ctx->mouse_down[btn]) ctx->in_mouse_released[btn] = true;
    ctx->mouse_down[btn] = down;
}

void ui_input_scroll(ui_ctx *ctx, float dx, float dy) {
    if (!ctx) return;
    ctx->in_scroll_dx += dx;
    ctx->in_scroll_dy += dy;
}

void ui_input_key(ui_ctx *ctx, ui_key key, bool down, uint32_t mods) {
    if (!ctx || key <= UI_KEY_NONE || key >= UI_KEY_COUNT) return;
    ctx->mods = mods;
    if (down) ctx->in_key_pressed[key] = true; /* Also fires on OS key-repeat! */
    ctx->key_down[key] = down;
}

void ui_input_modifiers(ui_ctx *ctx, uint32_t mods) {
    if (ctx) ctx->mods = mods;
}

static size_t vl_copy_utf8_bounded(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0) return 0;
    size_t out = 0;
    size_t len = src ? vl_strlen(src) : 0;
    for (size_t i = 0; i < len;) {
        size_t next = vl_utf8_next(src, len, i);
        if (next <= i || next > len) next = i + 1u;
        size_t n = next - i;
        if (n >= cap - out) break;
        vl_memcpy(dst + out, src + i, n);
        out += n;
        i = next;
    }
    dst[out] = '\0';
    return out;
}

static size_t vl_utf8_floor_boundary(const char *s, size_t len, size_t pos) {
    if (pos > len) pos = len;
    while (pos > 0 && pos < len && vl_utf8_is_cont((unsigned char)s[pos])) pos--;
    return pos;
}

void ui_input_text(ui_ctx *ctx, const char *utf8) {
    if (!ctx || !utf8) return;
    size_t len = vl_strlen(utf8);
    for (size_t i = 0; i < len;) {
        unsigned char c = (unsigned char)utf8[i];
        size_t next = vl_utf8_next(utf8, len, i);
        if (next <= i || next > len) next = i + 1u;
        size_t n = next - i;
        if (c >= 0x80u || c >= 0x20u || c == '\t') {
            if (n >= VL_MAX_TEXT_INPUT - ctx->in_text_len) break;
            vl_memcpy(ctx->in_text + ctx->in_text_len, utf8 + i, n);
            ctx->in_text_len += n;
        }
        i = next;
    }
    ctx->in_text[ctx->in_text_len] = '\0';
}

void ui_input_ime_preedit(ui_ctx *ctx, const char *utf8,
                          size_t cursor_byte, size_t selection_len_bytes) {
    if (!ctx) return;
    size_t len = vl_copy_utf8_bounded(ctx->in_ime_preedit,
                                      sizeof(ctx->in_ime_preedit), utf8 ? utf8 : "");
    ctx->in_ime_preedit_len = len;
    ctx->in_ime_cursor = vl_utf8_floor_boundary(ctx->in_ime_preedit, len, cursor_byte);
    if (selection_len_bytes > len - ctx->in_ime_cursor)
        selection_len_bytes = len - ctx->in_ime_cursor;
    ctx->in_ime_selection = selection_len_bytes;
    ctx->in_ime_preedit_pending = true;
    ctx->in_ime_cancel_pending = false;
}

void ui_input_ime_commit(ui_ctx *ctx, const char *utf8) {
    if (!ctx) return;
    ctx->in_ime_commit_len = vl_copy_utf8_bounded(ctx->in_ime_commit,
                                                   sizeof(ctx->in_ime_commit), utf8 ? utf8 : "");
    ctx->in_ime_commit_pending = true;
    ctx->in_ime_cancel_pending = false;
}

void ui_input_ime_cancel(ui_ctx *ctx) {
    if (!ctx) return;
    ctx->in_ime_cancel_pending = true;
    ctx->in_ime_preedit_pending = false;
    ctx->in_ime_commit_pending = false;
}

bool ui_text_input_caret_rect(const ui_ctx *ctx, ui_rect *out_rect) {
    if (!ctx || !out_rect || !ctx->text_caret_rect_valid) return false;
    *out_rect = ctx->text_caret_rect;
    return true;
}

void ui_input_touch(ui_ctx *ctx, int64_t touch_id, ui_touch_phase phase, float x, float y) {
    if (!ctx) return;
    if (ctx->in_touch_count < (int)(sizeof(ctx->in_touches) / sizeof(ctx->in_touches[0]))) {
        ctx->in_touches[ctx->in_touch_count++] = (vl_touch_event){ touch_id, phase, x, y };
    }
}

void ui_input_pinch(ui_ctx *ctx, float cx, float cy, float scale_delta, float rotate_delta_rad) {
    if (!ctx) return;
    if (!ctx->in_has_pinch) {
        ctx->in_has_pinch = true;
        ctx->in_pinch_center = (ui_vec2){ cx, cy };
        ctx->in_pinch_scale_delta = scale_delta > 0.01f ? scale_delta : 1.0f;
        ctx->in_pinch_rot_delta = rotate_delta_rad;
    } else {
        ctx->in_pinch_center = (ui_vec2){ cx, cy };
        if (scale_delta > 0.01f) ctx->in_pinch_scale_delta *= scale_delta;
        ctx->in_pinch_rot_delta += rotate_delta_rad;
    }
}

void ui_input_drag_hover(ui_ctx *ctx, bool active, float x, float y) {
    if (!ctx) return;
    ctx->drag_hovering = active;
    ctx->drag_pos = (ui_vec2){ x, y };
    if (active) {
        ctx->mouse = (ui_vec2){ x, y };
    }
}

void ui_input_drop_file(ui_ctx *ctx, const char *path, float x, float y) {
    if (!ctx || !path || !path[0]) return;
    if (ctx->in_drop_count < UI_MAX_DROPPED_FILES) {
        vl_drop_item *it = &ctx->in_drops[ctx->in_drop_count++];
        vl_strncpy(it->path, path, sizeof(it->path));
        it->pos = (ui_vec2){ x, y };
    }
    ctx->drag_hovering = false;
}

void ui_set_clipboard(const char *text) {
    ui_ctx *ctx = g_vl_ctx;
    if (!ctx) return;
    vl_strncpy(ctx->internal_clipboard, text ? text : "", sizeof(ctx->internal_clipboard));
    if (ctx->cfg.clipboard_set) {
        ctx->cfg.clipboard_set(ctx->internal_clipboard, ctx->cfg.user_data);
    }
}

const char *ui_get_clipboard(void) {
    ui_ctx *ctx = g_vl_ctx;
    if (!ctx) return "";
    if (ctx->cfg.clipboard_get) {
        const char *ext = ctx->cfg.clipboard_get(ctx->cfg.user_data);
        if (ext) return ext;
    }
    return ctx->internal_clipboard;
}

/* ============================================================================
 * TEXT MEASUREMENT (Backend callback + accurate proportional fallback)
 * ========================================================================= */

static float vl_fallback_char_width(unsigned char c, ui_font_family fam, ui_font_weight weight) {
    if (fam == UI_FONT_MONO) return 0.60f;
    float w = 0.54f;
    switch (c) {
        case ' ':  w = 0.27f; break;
        case 'i': case 'l': case 'I': case '!': case '|': case '.':
        case ',': case ':': case ';': case '\'': w = 0.25f; break;
        case 'j': case 'f': case 't': case 'r': case '(': case ')':
        case '[': case ']': case '{': case '}': case '/': case '\\': w = 0.34f; break;
        case 's': case 'c': case 'z': case 'v': case 'x': case 'y':
        case 'k': case 'J': case '-': case '"': case '*': w = 0.48f; break;
        case 'm': case 'w': w = 0.82f; break;
        case 'M': case 'W': w = 0.90f; break;
        case '@': case '%': case '&': w = 0.85f; break;
        default:
            if (c >= 'A' && c <= 'Z') w = 0.66f;
            else if (c >= '0' && c <= '9') w = 0.56f;
            else w = 0.54f;
            break;
    }
    if (weight >= UI_WEIGHT_BOLD) w *= 1.055f;
    else if (weight >= UI_WEIGHT_SEMIBOLD) w *= 1.035f;
    else if (weight >= UI_WEIGHT_MEDIUM) w *= 1.015f;
    return w;
}

ui_vec2 vl_measure_text(ui_ctx *ctx, const char *s, size_t len,
                        ui_font_family fam, float size, ui_font_weight weight) {
    if (size <= 0.0f) size = ctx ? ctx->theme.font_size_base : 13.5f;
    if (weight == UI_WEIGHT_DEFAULT) weight = UI_WEIGHT_REGULAR;
    if (!s || len == 0) return (ui_vec2){ 0.0f, size };

    if (ctx && ctx->cfg.measure_text) {
        ui_vec2 m = ctx->cfg.measure_text(s, len, fam, size, weight, ctx->cfg.user_data);
        if (m.y <= 0.0f) m.y = size;
        return m;
    }

    float w = 0.0f;
    for (size_t i = 0; i < len; ) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80u) {
            w += vl_fallback_char_width(c, fam, weight) * size;
            i++;
        } else {
            /* Multi-byte UTF-8 codepoint */
            w += 0.62f * size;
            i = vl_utf8_next(s, len, i);
        }
    }
    return (ui_vec2){ w, size };
}

/* ============================================================================
 * TREE NODE & INTERACTION MANAGEMENT
 * ========================================================================= */

static const char *vl_accessibility_copy_string(ui_ctx *ctx, const char *text) {
    if (!ctx || !text || !text[0]) return NULL;
    return vl_arena_strdup(&ctx->arena, text, vl_strlen(text));
}

void vl_node_set_accessibility(ui_ctx *ctx, vl_node *node,
                               const ui_accessible_semantics *semantics) {
    if (!ctx || !node || !semantics) return;
    node->accessible_role = semantics->role;
    node->accessible_name = vl_accessibility_copy_string(ctx, semantics->name);
    node->accessible_description = vl_accessibility_copy_string(ctx, semantics->description);
    node->accessible_value = vl_accessibility_copy_string(ctx, semantics->value);
    node->accessible_state = semantics->state;
    node->accessible_value_min = semantics->value_min;
    node->accessible_value_max = semantics->value_max;
    node->accessible_value_now = semantics->value_now;
}

bool vl_accessibility_take_action(ui_ctx *ctx, ui_id id,
                                 ui_accessible_action *action, float *value) {
    if (!ctx || !ctx->accessibility_action_pending || ctx->accessibility_action_id != id) return false;
    if (action) *action = ctx->accessibility_action;
    if (value) *value = ctx->accessibility_action_value;
    ctx->accessibility_action_pending = false;
    ctx->accessibility_action_id = 0;
    return true;
}

const char *vl_accessibility_take_text(ui_ctx *ctx, ui_id id) {
    if (!ctx || !ctx->accessibility_text_pending || ctx->accessibility_text_id != id)
        return NULL;
    ctx->accessibility_text_pending = false;
    ctx->accessibility_text_id = 0;
    return ctx->accessibility_text;
}

int32_t vl_node_push(ui_ctx *ctx, vl_node_kind kind) {
    if (!ctx || ctx->node_count >= ctx->node_cap) return -1;
    int32_t idx = (int32_t)ctx->node_count++;
    vl_node *n = &ctx->nodes[idx];
    vl_memset(n, 0, sizeof(*n));
    n->kind = kind;
    n->parent = -1;
    n->first_child = -1;
    n->last_child = -1;
    n->next_sibling = -1;
    if (kind == VL_NODE_TEXT) n->accessible_role = UI_A11Y_ROLE_TEXT;

    if (ctx->parent_top > 0) {
        int32_t pidx = ctx->parent_stack[ctx->parent_top - 1];
        vl_node *parent = &ctx->nodes[pidx];
        n->parent = pidx;
        if (parent->last_child < 0) {
            parent->first_child = idx;
            parent->last_child = idx;
        } else {
            ctx->nodes[parent->last_child].next_sibling = idx;
            parent->last_child = idx;
        }
        parent->child_count++;
    }
    ctx->last_node = idx;
    return idx;
}

void vl_parent_push(ui_ctx *ctx, int32_t node_idx) {
    if (ctx && node_idx >= 0 && ctx->parent_top < VL_MAX_PARENT_STACK) {
        ctx->parent_stack[ctx->parent_top++] = node_idx;
    }
}

void vl_parent_pop(ui_ctx *ctx) {
    if (ctx && ctx->parent_top > 0) {
        ctx->last_node = ctx->parent_stack[--ctx->parent_top];
    }
}

static void vl_register_focusable(ui_ctx *ctx, ui_id id, int16_t z) {
    if (!ctx || id == 0) return;
    /* When a modal/palette is open, trap Tab focus within that top overlay */
    if (ctx->top_overlay_z > 0 && z < ctx->top_overlay_z) return;

    if (ctx->first_focusable == 0) ctx->first_focusable = id;

    if (ctx->focus_advance_prev && id == ctx->focused_id && ctx->last_focusable != 0) {
        ctx->next_focus_candidate = ctx->last_focusable;
    }
    if (ctx->focus_advance_next && ctx->seen_focused && ctx->next_focus_candidate == 0) {
        ctx->next_focus_candidate = id;
    }
    if (id == ctx->focused_id) {
        ctx->seen_focused = true;
    }
    ctx->last_focusable = id;
}

ui_response vl_interact(ui_ctx *ctx, ui_id id, bool focusable, bool disabled, float trans_sec) {
    ui_response res;
    vl_memset(&res, 0, sizeof(res));
    res.id = id;
    if (!ctx || id == 0) return res;

    vl_widget_state *s = vl_state_get(ctx, id, true);
    if (!s) return res;
    s->focusable = focusable && !disabled;

    res.rect = s->rect;
    ctx->last_widget_id = id;

    if (disabled) {
        if (ctx->active_id == id) ctx->active_id = 0;
        if (ctx->focused_id == id) ctx->focused_id = 0;
        float off_dur = ctx->accessibility.reduced_motion ? 0.0f : 0.12f;
        s->hover_t  = vl_step_towards(s->hover_t, 0.0f, ctx->dt, off_dur);
        s->active_t = vl_step_towards(s->active_t, 0.0f, ctx->dt, off_dur);
        s->focus_t  = vl_step_towards(s->focus_t, 0.0f, ctx->dt, off_dur);
        res.hover_t = s->hover_t;
        return res;
    }

    if (focusable) {
        vl_register_focusable(ctx, id, s->z_layer);
    }

    if (ctx->accessibility_action_pending && ctx->accessibility_action_id == id &&
        ctx->accessibility_action == UI_A11Y_ACTION_ACTIVATE) {
        (void)vl_accessibility_take_action(ctx, id, NULL, NULL);
        if (focusable) ctx->focused_id = id;
        res.clicked = true;
    }

    bool hovered = (ctx->hovered_id == id) &&
                   (ctx->active_id == 0 || ctx->active_id == id);

    if (hovered && ctx->mouse_pressed[UI_MOUSE_LEFT]) {
        ctx->active_id = id;
        if (focusable) ctx->focused_id = id;
        res.pressed = true;
        if (ctx->mouse_double_clicked) res.double_clicked = true;
        ui_feedback_emit(ctx, UI_FEEDBACK_PRESS, 0.45f);
    }

    if (hovered && ctx->mouse_pressed[UI_MOUSE_RIGHT]) {
        res.right_clicked = true;
    }

    bool held = (ctx->active_id == id);
    if (held && ctx->mouse_released[UI_MOUSE_LEFT]) {
        if (ctx->hovered_id == id) {
            res.clicked = true;
        }
        ctx->active_id = 0;
        held = false;
    }

    bool focused = (ctx->focused_id == id);
    /* Accessible keyboard activation with Enter / Space when focused (except text inputs) */
    if (focused && focusable && ctx->textedit.active_id != id) {
        if (ctx->key_pressed[UI_KEY_ENTER] || ctx->key_pressed[UI_KEY_SPACE]) {
            res.clicked = true;
        }
    }
    if (res.clicked) ui_feedback_emit(ctx, UI_FEEDBACK_ACTIVATE, 0.75f);

    float dur = ctx->accessibility.reduced_motion ? 0.0f :
                (trans_sec > 0.001f ? trans_sec : 0.15f);
    s->hover_t  = vl_step_towards(s->hover_t, hovered ? 1.0f : 0.0f, ctx->dt, dur);
    s->active_t = vl_step_towards(s->active_t, held ? 1.0f : 0.0f, ctx->dt, dur * 0.65f);
    s->focus_t  = vl_step_towards(s->focus_t, focused ? 1.0f : 0.0f, ctx->dt,
                                  ctx->accessibility.reduced_motion ? 0.0f : 0.14f);

    if (hovered) {
        s->hover_timer += ctx->dt;
    } else {
        s->hover_timer = 0.0f;
    }

    res.hovered  = hovered;
    res.held     = held;
    res.focused  = focused;
    res.hover_t  = ui_ease_eval(UI_EASE_OUT_CUBIC, s->hover_t);
    res.active_t = ui_ease_eval(UI_EASE_OUT_CUBIC, s->active_t);
    res.focus_t  = ui_ease_eval(UI_EASE_OUT_CUBIC, s->focus_t);
    return res;
}

/* ============================================================================
 * FRAME LIFECYCLE (begin_frame hit-test & input latch; end_frame layout/emit)
 * ========================================================================= */

static void vl_perform_hit_test(ui_ctx *ctx) {
    ctx->hovered_id = 0;
    ctx->hovered_z = -32768;
    ctx->scroll_target_id = 0;
    ctx->top_overlay_z = 0;

    uint32_t best_order = 0;
    int16_t  best_z = -32768;

    int16_t  best_scroll_z = -32768;
    uint32_t best_scroll_order = 0;

    float mx = ctx->mouse.x;
    float my = ctx->mouse.y;
    uint64_t prev_frame = ctx->frame - 1u;

    for (uint32_t i = 0; i < ctx->widget_cap; i++) {
        vl_widget_state *s = &ctx->widgets[i];
        if (s->id == 0 || s->last_frame != prev_frame || !s->has_rect) continue;

        if (s->z_layer >= VL_Z_MODAL && s->z_layer > ctx->top_overlay_z &&
            s->z_layer < VL_Z_TOAST) {
            ctx->top_overlay_z = s->z_layer;
        }

        if (!vl_rect_contains(s->clip, mx, my)) continue;
        if (!vl_hit_widget_state(s, mx, my)) continue;

        if (s->interactive) {
            if (s->z_layer > best_z || (s->z_layer == best_z && s->draw_order >= best_order)) {
                best_z = s->z_layer;
                best_order = s->draw_order;
                ctx->hovered_id = s->id;
                ctx->hovered_z = s->z_layer;
            }
        }

        if (s->scrollable_y || s->scrollable_x) {
            bool can_scroll = (s->scrollable_y && s->content_h > s->rect.h + 0.5f) ||
                              (s->scrollable_x && s->content_w > s->rect.w + 0.5f);
            if (can_scroll && (s->z_layer > best_scroll_z ||
                (s->z_layer == best_scroll_z && s->draw_order >= best_scroll_order))) {
                best_scroll_z = s->z_layer;
                best_scroll_order = s->draw_order;
                ctx->scroll_target_id = s->id;
            }
        }
    }

    /* Route mouse wheel to deepest hovered scrollable container (unless blocked by higher overlay) */
    if (ctx->scroll_target_id != 0 && best_scroll_z >= best_z - 50 &&
        (vl_fabsf(ctx->scroll_dy) > 0.001f || vl_fabsf(ctx->scroll_dx) > 0.001f)) {
        vl_widget_state *sc = vl_state_find(ctx, ctx->scroll_target_id);
        if (sc) {
            if (sc->scrollable_y) {
                float max_sy = vl_maxf(0.0f, sc->content_h - sc->rect.h);
                sc->scroll_target_y = vl_clampf(sc->scroll_target_y + ctx->scroll_dy, 0.0f, max_sy);
                sc->flick_vy = 0.0f;
            }
            if (sc->scrollable_x) {
                float max_sx = vl_maxf(0.0f, sc->content_w - sc->rect.w);
                sc->scroll_target_x = vl_clampf(sc->scroll_target_x + ctx->scroll_dx, 0.0f, max_sx);
                sc->flick_vx = 0.0f;
            }
            sc->scrollbar_alpha = 1.0f;
        }
    }

    /* Advance kinetic inertial touch-flick scroll physics across active scroll views */
    float decay = vl_expf(-ctx->dt * 5.2f);
    for (uint32_t i = 0; i < ctx->widget_cap; i++) {
        vl_widget_state *sc = &ctx->widgets[i];
        if (sc->id == 0 || sc->last_frame != prev_frame) continue;
        if (vl_fabsf(sc->flick_vy) > 4.0f && sc->scrollable_y) {
            float max_sy = vl_maxf(0.0f, sc->content_h - sc->rect.h);
            sc->scroll_target_y = vl_clampf(sc->scroll_target_y + sc->flick_vy * ctx->dt, 0.0f, max_sy);
            sc->flick_vy *= decay;
            if (sc->scroll_target_y <= 0.0f || sc->scroll_target_y >= max_sy) sc->flick_vy = 0.0f;
            sc->scrollbar_alpha = 1.0f;
        } else {
            sc->flick_vy = 0.0f;
        }
        if (vl_fabsf(sc->flick_vx) > 4.0f && sc->scrollable_x) {
            float max_sx = vl_maxf(0.0f, sc->content_w - sc->rect.w);
            sc->scroll_target_x = vl_clampf(sc->scroll_target_x + sc->flick_vx * ctx->dt, 0.0f, max_sx);
            sc->flick_vx *= decay;
            if (sc->scroll_target_x <= 0.0f || sc->scroll_target_x >= max_sx) sc->flick_vx = 0.0f;
            sc->scrollbar_alpha = 1.0f;
        } else {
            sc->flick_vx = 0.0f;
        }
    }
}

/* Multi-touch state machine: synthesizes taps, long-press, scroll pan, kinetic flick & 2-finger pinch/twist */
static void vl_process_touches_and_drops(ui_ctx *ctx) {
    /* Latch OS dropped files for this frame */
    ctx->drop_count = ctx->in_drop_count;
    for (int i = 0; i < ctx->drop_count; i++) {
        ctx->drops[i] = ctx->in_drops[i];
        ctx->drop_ptrs[i] = ctx->drops[i].path;
    }
    ctx->in_drop_count = 0;

    /* Reset single-frame gesture pulses while preserving pinch_scale while pinching */
    float prev_scale = ctx->pinch_tracking ? ctx->gesture.pinch_scale : 1.0f;
    vl_memset(&ctx->gesture, 0, sizeof(ctx->gesture));
    ctx->gesture.pinch_scale = prev_scale;
    ctx->gesture.pinch_delta = 1.0f;

    /* Save previous finger positions before applying new events */
    for (int i = 0; i < UI_MAX_TOUCH_POINTS; i++) {
        if (ctx->touches[i].active) ctx->touches[i].prev_pos = ctx->touches[i].pos;
    }

    int prev_active = 0;
    for (int i = 0; i < UI_MAX_TOUCH_POINTS; i++) if (ctx->touches[i].active) prev_active++;

    for (int e = 0; e < ctx->in_touch_count; e++) {
        vl_touch_event ev = ctx->in_touches[e];
        int slot = -1, free_slot = -1;
        for (int i = 0; i < UI_MAX_TOUCH_POINTS; i++) {
            if (ctx->touches[i].active && ctx->touches[i].id == ev.id) { slot = i; break; }
            if (!ctx->touches[i].active && free_slot < 0) free_slot = i;
        }

        if (ev.phase == UI_TOUCH_DOWN) {
            int s = slot >= 0 ? slot : free_slot;
            if (s >= 0) {
                ctx->touches[s] = (vl_touch_point){
                    .active = true, .id = ev.id,
                    .start_pos = { ev.x, ev.y }, .pos = { ev.x, ev.y }, .prev_pos = { ev.x, ev.y },
                    .start_time = ctx->time, .moved = false, .long_fired = false
                };
                if (prev_active == 0) {
                    ctx->touch_vel = (ui_vec2){ 0.0f, 0.0f };
                    ctx->mouse = (ui_vec2){ ev.x, ev.y };
                    /* Stop any ongoing kinetic flick immediately on touch-down */
                    for (uint32_t w = 0; w < ctx->widget_cap; w++) {
                        if (ctx->widgets[w].id != 0 &&
                            vl_rect_contains(ctx->widgets[w].rect, ev.x, ev.y)) {
                            ctx->widgets[w].flick_vx = 0.0f;
                            ctx->widgets[w].flick_vy = 0.0f;
                        }
                    }
                }
                prev_active++;
            }
        } else if (ev.phase == UI_TOUCH_MOVE && slot >= 0) {
            ctx->touches[slot].pos = (ui_vec2){ ev.x, ev.y };
            float dx = ev.x - ctx->touches[slot].start_pos.x;
            float dy = ev.y - ctx->touches[slot].start_pos.y;
            if (dx * dx + dy * dy > 64.0f) ctx->touches[slot].moved = true;
        } else if ((ev.phase == UI_TOUCH_UP || ev.phase == UI_TOUCH_CANCEL) && slot >= 0) {
            vl_touch_point tp = ctx->touches[slot];
            tp.pos = (ui_vec2){ ev.x, ev.y };
            ctx->touches[slot].active = false;
            prev_active--;

            if (ev.phase == UI_TOUCH_UP && prev_active == 0 && !ctx->pinch_tracking) {
                float held_dt = ctx->time - tp.start_time;
                if (!tp.moved && !tp.long_fired && held_dt < 0.45f) {
                    /* Synthesize crisp single-finger tap -> pointer click */
                    ctx->gesture.tapped = true;
                    ctx->gesture.center = tp.pos;
                    ctx->mouse = tp.pos;
                    ctx->mouse_pressed[UI_MOUSE_LEFT]  = true;
                    ctx->mouse_released[UI_MOUSE_LEFT] = true;
                } else if (tp.moved) {
                    /* Trigger kinetic inertial scroll flick if release speed >= 90 px/s */
                    float spd2 = ctx->touch_vel.x * ctx->touch_vel.x + ctx->touch_vel.y * ctx->touch_vel.y;
                    if (spd2 > 8100.0f) {
                        ctx->gesture.flicked = true;
                        ctx->gesture.velocity = ctx->touch_vel;
                        ctx->gesture.center = tp.pos;
                        if (ctx->touch_scroll_id != 0) {
                            vl_widget_state *sc = vl_state_find(ctx, ctx->touch_scroll_id);
                            if (sc) {
                                /* Finger moving up (-vy) scrolls content down (+scroll_y) */
                                sc->flick_vx = -ctx->touch_vel.x;
                                sc->flick_vy = -ctx->touch_vel.y;
                            }
                        }
                    }
                }
                ctx->touch_scroll_id = 0;
            }
        }
    }
    ctx->in_touch_count = 0;

    /* Gather active touch pointers */
    vl_touch_point *act[UI_MAX_TOUCH_POINTS];
    int n_act = 0;
    ui_vec2 sum = { 0.0f, 0.0f }, prev_sum = { 0.0f, 0.0f };
    for (int i = 0; i < UI_MAX_TOUCH_POINTS; i++) {
        if (ctx->touches[i].active) {
            act[n_act++] = &ctx->touches[i];
            sum.x += ctx->touches[i].pos.x;      sum.y += ctx->touches[i].pos.y;
            prev_sum.x += ctx->touches[i].prev_pos.x; prev_sum.y += ctx->touches[i].prev_pos.y;
        }
    }
    ctx->gesture.active_touches = n_act;

    if (n_act == 1) {
        ctx->pinch_tracking = false;
        ctx->gesture.pinch_scale = 1.0f;
        vl_touch_point *t0 = act[0];
        ctx->gesture.center = t0->pos;
        float dx = t0->pos.x - t0->prev_pos.x;
        float dy = t0->pos.y - t0->prev_pos.y;
        ctx->gesture.pan_delta = (ui_vec2){ dx, dy };
        /* Exponential moving average finger velocity */
        float inst_vx = dx / ctx->dt;
        float inst_vy = dy / ctx->dt;
        ctx->touch_vel.x = vl_lerpf(ctx->touch_vel.x, inst_vx, 0.55f);
        ctx->touch_vel.y = vl_lerpf(ctx->touch_vel.y, inst_vy, 0.55f);
        ctx->gesture.velocity = ctx->touch_vel;

        if (!t0->moved && !t0->long_fired && (ctx->time - t0->start_time) >= 0.48f) {
            t0->long_fired = true;
            ctx->gesture.long_pressed = true;
            ctx->mouse = t0->pos;
            ctx->mouse_pressed[UI_MOUSE_RIGHT] = true; /* Long-press also activates context action */
        } else if (t0->moved && (vl_fabsf(dx) > 0.01f || vl_fabsf(dy) > 0.01f)) {
            ctx->gesture.panning = true;
            ctx->mouse = t0->pos;
            /* Direct 1:1 finger drag scrolling on scrollable containers */
            ctx->scroll_dx -= dx;
            ctx->scroll_dy -= dy;
        }
    } else if (n_act >= 2) {
        float inv = 1.0f / (float)n_act;
        ctx->gesture.center = (ui_vec2){ sum.x * inv, sum.y * inv };
        ctx->gesture.pan_delta = (ui_vec2){ (sum.x - prev_sum.x) * inv, (sum.y - prev_sum.y) * inv };
        ctx->gesture.panning = true;
        ctx->gesture.pinching = true;

        float vx = act[1]->pos.x - act[0]->pos.x;
        float vy = act[1]->pos.y - act[0]->pos.y;
        float dist = vl_maxf(4.0f, vl_sqrtf(vx * vx + vy * vy));
        float ang  = vl_atan2f(vy, vx);

        if (!ctx->pinch_tracking) {
            ctx->pinch_tracking   = true;
            ctx->pinch_init_dist  = dist;
            ctx->pinch_prev_dist  = dist;
            ctx->pinch_prev_angle = ang;
            ctx->gesture.pinch_scale  = 1.0f;
            ctx->gesture.pinch_delta  = 1.0f;
            ctx->gesture.rotate_delta = 0.0f;
        } else {
            ctx->gesture.pinch_scale = dist / ctx->pinch_init_dist;
            ctx->gesture.pinch_delta = dist / vl_maxf(4.0f, ctx->pinch_prev_dist);
            float da = ang - ctx->pinch_prev_angle;
            while (da >  VL_PI) da -= VL_TAU;
            while (da < -VL_PI) da += VL_TAU;
            ctx->gesture.rotate_delta = da;
            ctx->pinch_prev_dist  = dist;
            ctx->pinch_prev_angle = ang;
        }
    } else if (n_act == 0) {
        ctx->pinch_tracking = false;
        ctx->gesture.pinch_scale = 1.0f;
    }

    /* Fold in native OS trackpad pinch/rotate gestures (macOS Cocoa / Wayland / Win32) */
    if (ctx->in_has_pinch) {
        ctx->gesture.pinching      = true;
        ctx->gesture.center        = ctx->in_pinch_center;
        ctx->gesture.pinch_delta  *= ctx->in_pinch_scale_delta;
        ctx->gesture.pinch_scale  *= ctx->in_pinch_scale_delta;
        ctx->gesture.rotate_delta += ctx->in_pinch_rot_delta;
        ctx->in_has_pinch          = false;
    }
}

void ui_begin_frame(ui_ctx *ctx, float viewport_w, float viewport_h, float dt) {
    if (!ctx) return;
    g_vl_ctx = ctx;

    ctx->viewport_w = vl_maxf(1.0f, viewport_w);
    ctx->viewport_h = vl_maxf(1.0f, viewport_h);
    ctx->dt = vl_clampf(dt, 0.0001f, 0.1f);
    ctx->time += ctx->dt;
    ctx->frame++;

    /* Reset per-frame allocations & stacks (zero malloc!) */
    ctx->arena.offset = 0;
    ctx->node_count = 0;
    ctx->accessibility_node_count = 0;
    ctx->accessibility_snapshot_ready = false;
    ctx->cmd_count = 0;
    ctx->id_top = 0;
    ctx->parent_top = 0;
    ctx->clip_top = 0;
    ctx->last_node = -1;
    ctx->last_widget_id = 0;
    ctx->active_canvas_node = -1;
    ctx->cursor = UI_CURSOR_DEFAULT;
    ctx->text_caret_rect_valid = false;
    ctx->tooltip_text = NULL;
    ctx->table.active = false;
    ctx->modal_open_this_frame = false;
    ctx->inspected_node = -1;

    /* Latch input accumulated since last frame */
    vl_memcpy(ctx->mouse_pressed, ctx->in_mouse_pressed, sizeof(ctx->mouse_pressed));
    vl_memcpy(ctx->mouse_released, ctx->in_mouse_released, sizeof(ctx->mouse_released));
    vl_memset(ctx->in_mouse_pressed, 0, sizeof(ctx->in_mouse_pressed));
    vl_memset(ctx->in_mouse_released, 0, sizeof(ctx->in_mouse_released));

    ctx->scroll_dx = ctx->in_scroll_dx;
    ctx->scroll_dy = ctx->in_scroll_dy;
    ctx->in_scroll_dx = 0.0f;
    ctx->in_scroll_dy = 0.0f;

    vl_memcpy(ctx->key_pressed, ctx->in_key_pressed, sizeof(ctx->key_pressed));
    vl_memset(ctx->in_key_pressed, 0, sizeof(ctx->in_key_pressed));

    vl_memcpy(ctx->text_input, ctx->in_text, ctx->in_text_len + 1u);
    ctx->text_input_len = ctx->in_text_len;
    ctx->in_text_len = 0;
    ctx->in_text[0] = '\0';

    /* Latch IME transactions. The preedit string itself remains live across frames until
       another preedit update, commit, or cancellation arrives. */
    ctx->ime_preedit_event = ctx->in_ime_preedit_pending;
    ctx->ime_commit_event = ctx->in_ime_commit_pending;
    ctx->ime_cancel_event = ctx->in_ime_cancel_pending;
    if (ctx->ime_preedit_event) {
        ctx->ime_preedit_len = ctx->in_ime_preedit_len;
        vl_memcpy(ctx->ime_preedit, ctx->in_ime_preedit, ctx->ime_preedit_len + 1u);
        ctx->ime_cursor = ctx->in_ime_cursor;
        ctx->ime_selection = ctx->in_ime_selection;
        ctx->ime_active = ctx->ime_preedit_len > 0;
        if (!ctx->ime_active && !ctx->ime_commit_event) ctx->ime_cancel_event = true;
    }
    if (ctx->ime_commit_event) {
        ctx->ime_commit_len = ctx->in_ime_commit_len;
        vl_memcpy(ctx->ime_commit, ctx->in_ime_commit, ctx->ime_commit_len + 1u);
        ctx->ime_active = false;
    }
    if (ctx->ime_cancel_event) {
        ctx->ime_active = false;
        ctx->ime_preedit_len = 0;
        ctx->ime_preedit[0] = '\0';
    }
    ctx->in_ime_preedit_pending = false;
    ctx->in_ime_commit_pending = false;
    ctx->in_ime_cancel_pending = false;

    /* Double-click detection */
    ctx->mouse_double_clicked = false;
    if (ctx->mouse_pressed[UI_MOUSE_LEFT]) {
        float dx = ctx->mouse.x - ctx->last_click_pos.x;
        float dy = ctx->mouse.y - ctx->last_click_pos.y;
        if ((ctx->time - ctx->last_click_time) < 0.36f && (dx * dx + dy * dy) < 36.0f) {
            ctx->mouse_double_clicked = true;
        }
        ctx->last_click_time = ctx->time;
        ctx->last_click_pos = ctx->mouse;
    }

    /* F12 toggles DevTools Box-Model Inspector */
    if (ctx->key_pressed[UI_KEY_F12]) {
        ctx->inspector = !ctx->inspector;
    }

    /* Process multi-touch gestures (tap/long-press/pan/pinch/flick) & OS file drops */
    vl_process_touches_and_drops(ctx);

    /* Run clip-aware, z-ordered, inverse-transformed hit testing against previous frame's layout */
    if (ctx->frame > 1u) {
        vl_perform_hit_test(ctx);
        if (ctx->hovered_id != ctx->feedback_hover_id) {
            if (ctx->hovered_id != 0) ui_feedback_emit(ctx, UI_FEEDBACK_HOVER, 0.18f);
            ctx->feedback_hover_id = ctx->hovered_id;
        }
        if (ctx->gesture.active_touches == 1 && ctx->scroll_target_id != 0) {
            ctx->touch_scroll_id = ctx->scroll_target_id;
        }
    }

    /* Clicking empty space clears focus */
    if (ctx->mouse_pressed[UI_MOUSE_LEFT] && ctx->hovered_id == 0) {
        ctx->focused_id = 0;
        ctx->textedit.active_id = 0;
    }

    /* Clear active_id if mouse button isn't held anymore */
    if (!ctx->mouse_down[UI_MOUSE_LEFT] && !ctx->mouse_released[UI_MOUSE_LEFT]) {
        ctx->active_id = 0;
    }

    /* Setup Tab / Shift+Tab keyboard focus navigation */
    ctx->first_focusable = 0;
    ctx->last_focusable = 0;
    ctx->next_focus_candidate = 0;
    ctx->seen_focused = false;
    ctx->focus_advance_next = false;
    ctx->focus_advance_prev = false;
    ctx->arrow_key_consumed = false;
    if (ctx->key_pressed[UI_KEY_TAB]) {
        if (ctx->mods & UI_MOD_SHIFT) ctx->focus_advance_prev = true;
        else ctx->focus_advance_next = true;
    }

    ctx->wants_keyboard = (ctx->textedit.active_id != 0);

    /* Push implicit root viewport container */
    int32_t root = vl_node_push(ctx, VL_NODE_BOX);
    if (root >= 0) {
        vl_node *rn = &ctx->nodes[root];
        rn->debug_id = "viewport";
        rn->style.dir = UI_DIR_COL;
        rn->style.width = UI_PX(ctx->viewport_w);
        rn->style.height = UI_PX(ctx->viewport_h);
        rn->style.bg = ctx->theme.bg_canvas;
        vl_node_set_accessibility(ctx, rn, &(ui_accessible_semantics){
            .role = UI_A11Y_ROLE_GROUP, .name = "Application"
        });
        vl_parent_push(ctx, root);
    }
}

static void vl_move_focus_directional(ui_ctx *ctx, ui_key key) {
    if (!ctx || ctx->textedit.active_id || ctx->open_popup_id != 0) return;
    if (key < UI_KEY_LEFT || key > UI_KEY_DOWN) return;

    if (ctx->focused_id == 0) {
        if (ctx->first_focusable != 0) {
            ctx->focused_id = ctx->first_focusable;
            ui_feedback_emit(ctx, UI_FEEDBACK_FOCUS, 0.35f);
        }
        return;
    }

    vl_widget_state *cur = vl_state_find(ctx, ctx->focused_id);
    if (!cur || !cur->has_rect) return;
    float cx = cur->rect.x + cur->rect.w * 0.5f;
    float cy = cur->rect.y + cur->rect.h * 0.5f;
    float best_score = 1.0e30f;
    ui_id best_id = 0;

    for (uint32_t i = 0; i < ctx->widget_cap; i++) {
        vl_widget_state *s = &ctx->widgets[i];
        if (!s->id || s->id == ctx->focused_id || !s->focusable || !s->has_rect ||
            s->last_frame != ctx->frame) continue;
        if (ctx->top_overlay_z > 0 && s->z_layer < ctx->top_overlay_z) continue;
        ui_rect visible = vl_rect_intersect(s->rect, s->clip);
        if (visible.w <= 1.0f || visible.h <= 1.0f) continue;

        float dx = (s->rect.x + s->rect.w * 0.5f) - cx;
        float dy = (s->rect.y + s->rect.h * 0.5f) - cy;
        float primary, secondary;
        if (key == UI_KEY_LEFT)      { primary = -dx; secondary = vl_fabsf(dy); }
        else if (key == UI_KEY_RIGHT){ primary =  dx; secondary = vl_fabsf(dy); }
        else if (key == UI_KEY_UP)   { primary = -dy; secondary = vl_fabsf(dx); }
        else                         { primary =  dy; secondary = vl_fabsf(dx); }
        if (primary <= 0.5f) continue;

        /* Prefer controls in the requested direction and penalize lateral drift. */
        float score = primary * primary + 4.0f * secondary * secondary;
        if (score < best_score) {
            best_score = score;
            best_id = s->id;
        }
    }

    if (best_id != 0 && best_id != ctx->focused_id) {
        ctx->focused_id = best_id;
        ui_feedback_emit(ctx, UI_FEEDBACK_FOCUS, 0.35f);
    }
}

ui_cmd_list ui_end_frame(ui_ctx *ctx) {
    ui_cmd_list empty = { NULL, 0 };
    if (!ctx) return empty;

    /* Emit built-in overlays (toasts, floating tooltips) into the node tree */
    vl_overlays_emit(ctx);

    /* Close root container (and defensively unwind any unclosed boxes) */
    while (ctx->parent_top > 0) {
        vl_parent_pop(ctx);
    }

    /* Spatial arrow navigation is the default for non-editing controls; widgets such as sliders
       and open menus may consume the arrow key before focus traversal runs. */
    if (!ctx->focus_advance_next && !ctx->focus_advance_prev && !ctx->arrow_key_consumed) {
        ui_key direction = ctx->key_pressed[UI_KEY_LEFT] ? UI_KEY_LEFT :
                           ctx->key_pressed[UI_KEY_RIGHT] ? UI_KEY_RIGHT :
                           ctx->key_pressed[UI_KEY_UP] ? UI_KEY_UP :
                           ctx->key_pressed[UI_KEY_DOWN] ? UI_KEY_DOWN : UI_KEY_NONE;
        if (direction != UI_KEY_NONE) vl_move_focus_directional(ctx, direction);
    }

    /* Complete Tab focus wrap-around */
    if (ctx->focus_advance_next) {
        if (ctx->next_focus_candidate != 0) ctx->focused_id = ctx->next_focus_candidate;
        else if (ctx->first_focusable != 0) ctx->focused_id = ctx->first_focusable;
    } else if (ctx->focus_advance_prev) {
        if (ctx->next_focus_candidate != 0) ctx->focused_id = ctx->next_focus_candidate;
        else if (ctx->last_focusable != 0) ctx->focused_id = ctx->last_focusable;
    }

    /* Execute full CSS Flexbox layout + z-ordered render command generation */
    vl_layout_and_render(ctx);

    /* Freeze a compact raw-index list for O(1) stable accessibility snapshot queries. */
    ctx->accessibility_node_count = 0;
    for (uint32_t i = 0; i < ctx->node_count; i++) {
        if (ctx->nodes[i].accessible_role != UI_A11Y_ROLE_NONE)
            ctx->accessibility_raw_nodes[ctx->accessibility_node_count++] = i;
    }
    ctx->accessibility_snapshot_ready = true;

    ctx->prev_mouse = ctx->mouse;
    ctx->wants_keyboard = (ctx->textedit.active_id != 0);

    /* Accessibility requests are one-shot; do not replay them if a widget vanished. */
    ctx->accessibility_action_pending = false;
    ctx->accessibility_action_id = 0;
    ctx->accessibility_text_pending = false;
    ctx->accessibility_text_id = 0;
    ctx->accessibility_text[0] = '\0';
    ctx->ime_preedit_event = false;
    ctx->ime_commit_event = false;
    ctx->ime_cancel_event = false;
    ctx->ime_commit_len = 0;
    ctx->ime_commit[0] = '\0';

    return (ui_cmd_list){ ctx->cmds, ctx->cmd_count };
}

/* ============================================================================
 * PUBLIC CONTEXT QUERIES & INSPECTOR CONTROLS
 * ========================================================================= */

ui_cursor ui_get_cursor(const ui_ctx *ctx) {
    return ctx ? ctx->cursor : UI_CURSOR_DEFAULT;
}

ui_stats ui_get_stats(const ui_ctx *ctx) {
    ui_stats st;
    vl_memset(&st, 0, sizeof(st));
    if (!ctx) return st;
    st.node_count = ctx->node_count;
    st.cmd_count = ctx->cmd_count;
    st.widget_state_count = ctx->widget_used;
    st.arena_used = ctx->arena.offset;
    st.arena_capacity = ctx->arena.cap;
    st.viewport_w = ctx->viewport_w;
    st.viewport_h = ctx->viewport_h;
    st.dt = ctx->dt;
    st.frame_index = ctx->frame;
    return st;
}

bool ui_wants_keyboard(const ui_ctx *ctx) {
    return ctx ? ctx->wants_keyboard : false;
}

static bool vl_accessibility_make_node(const ui_ctx *ctx, uint32_t raw_index,
                                       ui_accessible_node *out_node) {
    if (!ctx || raw_index >= ctx->node_count || !out_node) return false;
    const vl_node *n = &ctx->nodes[raw_index];
    if (n->accessible_role == UI_A11Y_ROLE_NONE) return false;

    uint32_t parent_index = UINT32_MAX;
    int32_t parent = n->parent;
    while (parent >= 0 && (uint32_t)parent < ctx->node_count) {
        if (ctx->nodes[parent].accessible_role != UI_A11Y_ROLE_NONE) {
            parent_index = (uint32_t)parent;
            break;
        }
        parent = ctx->nodes[parent].parent;
    }

    uint32_t state = n->accessible_state;
    if (n->focusable && !n->disabled) state |= UI_A11Y_STATE_FOCUSABLE;
    if (n->disabled) state |= UI_A11Y_STATE_DISABLED;
    if (n->id != 0 && ctx->focused_id == n->id) state |= UI_A11Y_STATE_FOCUSED;
    if (n->id != 0 && ctx->active_id == n->id) state |= UI_A11Y_STATE_PRESSED;
    ui_rect visible = vl_rect_intersect(n->rect, n->clip_rect);
    if (visible.w <= 0.5f || visible.h <= 0.5f ||
        (ctx->modal_open_this_frame && n->eff_z < VL_Z_MODAL)) {
        state |= UI_A11Y_STATE_HIDDEN;
    }

    out_node->id = n->id;
    out_node->node_index = raw_index;
    out_node->parent_node_index = parent_index;
    out_node->role = n->accessible_role;
    out_node->state = state;
    out_node->rect = n->rect;
    out_node->name = n->accessible_name;
    out_node->description = n->accessible_description;
    out_node->value = n->accessible_value;
    out_node->value_min = n->accessible_value_min;
    out_node->value_max = n->accessible_value_max;
    out_node->value_now = n->accessible_value_now;
    return true;
}

uint32_t ui_accessibility_node_count(const ui_ctx *ctx) {
    if (!ctx) return 0;
    if (ctx->accessibility_snapshot_ready) return ctx->accessibility_node_count;
    uint32_t count = 0;
    for (uint32_t i = 0; i < ctx->node_count; i++) {
        if (ctx->nodes[i].accessible_role != UI_A11Y_ROLE_NONE) count++;
    }
    return count;
}

bool ui_accessibility_node_at(const ui_ctx *ctx, uint32_t accessible_index,
                              ui_accessible_node *out_node) {
    if (!ctx || !out_node) return false;
    if (ctx->accessibility_snapshot_ready) {
        if (accessible_index >= ctx->accessibility_node_count) return false;
        return vl_accessibility_make_node(ctx,
            ctx->accessibility_raw_nodes[accessible_index], out_node);
    }
    uint32_t seen = 0;
    for (uint32_t i = 0; i < ctx->node_count; i++) {
        if (ctx->nodes[i].accessible_role == UI_A11Y_ROLE_NONE) continue;
        if (seen++ == accessible_index) return vl_accessibility_make_node(ctx, i, out_node);
    }
    return false;
}

static int32_t vl_accessibility_raw_index(const ui_ctx *ctx, ui_id id) {
    if (!ctx || id == 0) return -1;
    for (uint32_t i = ctx->node_count; i > 0; i--) {
        const vl_node *n = &ctx->nodes[i - 1u];
        if (n->id == id && n->accessible_role != UI_A11Y_ROLE_NONE) return (int32_t)(i - 1u);
    }
    return -1;
}

bool ui_accessibility_find(const ui_ctx *ctx, ui_id id, ui_accessible_node *out_node) {
    if (!ctx || !out_node) return false;
    int32_t raw = vl_accessibility_raw_index(ctx, id);
    return raw >= 0 && vl_accessibility_make_node(ctx, (uint32_t)raw, out_node);
}

void ui_accessibility_set_last(ui_accessible_semantics semantics) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || ctx->last_node < 0 || (uint32_t)ctx->last_node >= ctx->node_count) return;
    vl_node_set_accessibility(ctx, &ctx->nodes[ctx->last_node], &semantics);
}

void ui_accessibility_set(ui_ctx *ctx, ui_id id, ui_accessible_semantics semantics) {
    int32_t raw = vl_accessibility_raw_index(ctx, id);
    if (raw >= 0) vl_node_set_accessibility(ctx, &ctx->nodes[raw], &semantics);
}

bool ui_accessibility_focus(ui_ctx *ctx, ui_id id) {
    if (!ctx || id == 0) return false;
    vl_widget_state *state = vl_state_find(ctx, id);
    if (!state || !state->focusable || !state->has_rect) return false;
    if (ctx->top_overlay_z > 0 && state->z_layer < ctx->top_overlay_z) return false;
    int32_t raw = vl_accessibility_raw_index(ctx, id);
    if (raw >= 0 && ctx->modal_open_this_frame && ctx->nodes[raw].eff_z < VL_Z_MODAL) return false;
    if (ctx->focused_id != id) {
        ctx->focused_id = id;
        ui_feedback_emit(ctx, UI_FEEDBACK_FOCUS, 0.35f);
    }
    return true;
}

bool ui_accessibility_perform_action(ui_ctx *ctx, ui_id id,
                                     ui_accessible_action action, float value) {
    if (!ctx || id == 0 || action < UI_A11Y_ACTION_FOCUS || action > UI_A11Y_ACTION_SET_VALUE)
        return false;
    if (action == UI_A11Y_ACTION_FOCUS) return ui_accessibility_focus(ctx, id);
    if (ctx->accessibility_action_pending || ctx->accessibility_text_pending) return false;

    vl_widget_state *state = vl_state_find(ctx, id);
    int32_t raw = vl_accessibility_raw_index(ctx, id);
    if (!state || !state->interactive || raw < 0) return false;
    ui_accessible_node node;
    if (!vl_accessibility_make_node(ctx, (uint32_t)raw, &node) ||
        (node.state & UI_A11Y_STATE_DISABLED) != 0) return false;
    if (ctx->top_overlay_z > 0 && state->z_layer < ctx->top_overlay_z) return false;
    if (ctx->modal_open_this_frame && ctx->nodes[raw].eff_z < VL_Z_MODAL) return false;
    if (action != UI_A11Y_ACTION_ACTIVATE &&
        node.role != UI_A11Y_ROLE_SLIDER && node.role != UI_A11Y_ROLE_SPIN_BUTTON)
        return false;

    ctx->accessibility_action_id = id;
    ctx->accessibility_action = action;
    ctx->accessibility_action_value = value;
    ctx->accessibility_action_pending = true;
    if (state->focusable) ctx->focused_id = id;
    return true;
}

bool ui_accessibility_set_text(ui_ctx *ctx, ui_id id, const char *utf8) {
    if (!ctx || id == 0 || !utf8 || ctx->accessibility_action_pending ||
        ctx->accessibility_text_pending) return false;
    size_t len = vl_strlen(utf8);
    if (len >= sizeof(ctx->accessibility_text)) return false;
    vl_widget_state *state = vl_state_find(ctx, id);
    int32_t raw = vl_accessibility_raw_index(ctx, id);
    if (!state || !state->interactive || !state->focusable || raw < 0) return false;
    ui_accessible_node node;
    if (!vl_accessibility_make_node(ctx, (uint32_t)raw, &node) ||
        (node.state & (UI_A11Y_STATE_DISABLED | UI_A11Y_STATE_READONLY)) != 0 ||
        (node.role != UI_A11Y_ROLE_TEXTBOX && node.role != UI_A11Y_ROLE_SEARCHBOX &&
         node.role != UI_A11Y_ROLE_DATE_EDITOR && node.role != UI_A11Y_ROLE_TIME_EDITOR))
        return false;
    if (ctx->top_overlay_z > 0 && state->z_layer < ctx->top_overlay_z) return false;
    if (ctx->modal_open_this_frame && ctx->nodes[raw].eff_z < VL_Z_MODAL) return false;
    if (!ui_accessibility_focus(ctx, id)) return false;

    vl_memcpy(ctx->accessibility_text, utf8, len);
    ctx->accessibility_text[len] = '\0';
    ctx->accessibility_text_id = id;
    ctx->accessibility_text_pending = true;
    return true;
}

ui_vec2 ui_mouse_pos(void) {
    return g_vl_ctx ? g_vl_ctx->mouse : (ui_vec2){ 0, 0 };
}

bool ui_key_pressed(ui_key key) {
    if (!g_vl_ctx || key <= UI_KEY_NONE || key >= UI_KEY_COUNT) return false;
    return g_vl_ctx->key_pressed[key];
}

uint32_t ui_modifiers(void) {
    return g_vl_ctx ? g_vl_ctx->mods : 0;
}

float ui_time(void) {
    return g_vl_ctx ? g_vl_ctx->time : 0.0f;
}

void ui_set_inspector(ui_ctx *ctx, bool enabled) {
    if (ctx) ctx->inspector = enabled;
}

bool ui_get_inspector(const ui_ctx *ctx) {
    return ctx ? ctx->inspector : false;
}

void ui_toggle_inspector(ui_ctx *ctx) {
    if (ctx) ctx->inspector = !ctx->inspector;
}

/* ============================================================================
 * COMMAND BUFFER EMITTERS
 * ========================================================================= */

ui_cmd *vl_cmd_push(ui_ctx *ctx, ui_cmd_type type) {
    if (!ctx || ctx->cmd_count >= ctx->cmd_cap) return NULL;
    ui_cmd *c = &ctx->cmds[ctx->cmd_count++];
    vl_memset(c, 0, sizeof(*c));
    c->type = type;
    return c;
}

static ui_corners vl_clamp_corners(ui_corners r, float w, float h) {
    float max_r = vl_maxf(0.0f, vl_minf(w, h) * 0.5f);
    return (ui_corners){
        vl_clampf(r.tl, 0.0f, max_r),
        vl_clampf(r.tr, 0.0f, max_r),
        vl_clampf(r.br, 0.0f, max_r),
        vl_clampf(r.bl, 0.0f, max_r)
    };
}

void vl_emit_clip_push(ui_ctx *ctx, ui_rect r, ui_corners rad) {
    ui_cmd *c = vl_cmd_push(ctx, UI_CMD_CLIP_PUSH);
    if (!c) return;
    c->rect = r;
    c->radius = vl_clamp_corners(rad, r.w, r.h);
}

void vl_emit_clip_pop(ui_ctx *ctx) {
    vl_cmd_push(ctx, UI_CMD_CLIP_POP);
}

void vl_emit_shadow(ui_ctx *ctx, ui_rect r, ui_corners rad, ui_shadow sh, float alpha_scale) {
    if (r.w <= 0.0f || r.h <= 0.0f || alpha_scale <= 0.001f) return;
    ui_corners cr = vl_clamp_corners(rad, r.w, r.h);
    /* Secondary ambient layer first */
    if (sh.color2.a > 0 && (sh.blur2 > 0.0f || sh.offset_y2 != 0.0f)) {
        ui_cmd *c = vl_cmd_push(ctx, UI_CMD_SHADOW);
        if (c) {
            c->rect = r;
            c->radius = cr;
            c->color = ui_alpha(sh.color2, alpha_scale);
            c->u.shadow.offset_x = 0.0f;
            c->u.shadow.offset_y = sh.offset_y2;
            c->u.shadow.blur = sh.blur2;
            c->u.shadow.spread = 0.0f;
        }
    }
    /* Primary key shadow / focus ring halo */
    if (sh.color.a > 0 && (sh.blur > 0.0f || sh.spread != 0.0f || sh.offset_x != 0.0f || sh.offset_y != 0.0f)) {
        ui_cmd *c = vl_cmd_push(ctx, UI_CMD_SHADOW);
        if (c) {
            c->rect = r;
            c->radius = cr;
            c->color = ui_alpha(sh.color, alpha_scale);
            c->u.shadow.offset_x = sh.offset_x;
            c->u.shadow.offset_y = sh.offset_y;
            c->u.shadow.blur = sh.blur;
            c->u.shadow.spread = sh.spread;
        }
    }
}

void vl_emit_rect(ui_ctx *ctx, ui_rect r, ui_corners rad, ui_color col, const ui_gradient *grad) {
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    bool has_grad = (grad && grad->type != UI_GRAD_NONE && grad->stop_count >= 2);
    if (!has_grad && col.a == 0) return;
    ui_cmd *c = vl_cmd_push(ctx, UI_CMD_RECT);
    if (!c) return;
    c->rect = r;
    c->radius = vl_clamp_corners(rad, r.w, r.h);
    c->color = col;
    if (has_grad) c->u.rect_fill.gradient = *grad;
}

void vl_emit_border_dashed(ui_ctx *ctx, ui_rect r, ui_corners rad, ui_border border, ui_dash dash) {
    if (r.w <= 0.0f || r.h <= 0.0f || border.color.a == 0) return;
    if (border.top <= 0.0f && border.right <= 0.0f && border.bottom <= 0.0f && border.left <= 0.0f) return;
    ui_cmd *c = vl_cmd_push(ctx, UI_CMD_BORDER);
    if (!c) return;
    c->rect = r;
    c->radius = vl_clamp_corners(rad, r.w, r.h);
    c->color = border.color;
    c->u.border.border = border;
    c->u.border.dash   = dash;
}

void vl_emit_border(ui_ctx *ctx, ui_rect r, ui_corners rad, ui_border border) {
    vl_emit_border_dashed(ctx, r, rad, border, UI_DASH_NONE);
}

void vl_emit_inset_shadow(ui_ctx *ctx, ui_rect r, ui_corners rad, ui_inset_shadow sh, float alpha_scale) {
    if (r.w <= 0.0f || r.h <= 0.0f || sh.color.a == 0) return;
    if (sh.blur <= 0.0f && sh.spread == 0.0f && sh.offset_x == 0.0f && sh.offset_y == 0.0f) return;
    ui_cmd *c = vl_cmd_push(ctx, UI_CMD_INSET_SHADOW);
    if (!c) return;
    c->rect = r;
    c->radius = vl_clamp_corners(rad, r.w, r.h);
    c->color = ui_alpha(sh.color, alpha_scale);
    c->u.shadow.offset_x = sh.offset_x;
    c->u.shadow.offset_y = sh.offset_y;
    c->u.shadow.blur     = sh.blur;
    c->u.shadow.spread   = sh.spread;
}

void vl_emit_backdrop_blur(ui_ctx *ctx, ui_rect r, ui_corners rad,
                           float blur, float saturate, float refraction,
                           ui_color tint, float alpha_scale) {
    if (r.w <= 0.0f || r.h <= 0.0f || blur <= 0.1f) return;
    ui_cmd *c = vl_cmd_push(ctx, UI_CMD_BACKDROP_BLUR);
    if (!c) return;
    c->rect = r;
    c->radius = vl_clamp_corners(rad, r.w, r.h);
    c->color = ui_alpha(tint, alpha_scale);
    c->u.backdrop.blur = blur;
    c->u.backdrop.saturate = saturate > 0.01f ? saturate : 1.18f;
    c->u.backdrop.refraction = refraction > 0.0f ? refraction : 0.0f;
    if (c->u.backdrop.refraction > 32.0f) c->u.backdrop.refraction = 32.0f;
}

void vl_emit_blend_mode(ui_ctx *ctx, ui_blend_mode mode) {
    ui_cmd *c = vl_cmd_push(ctx, UI_CMD_BLEND_MODE);
    if (!c) return;
    c->u.blend.mode = mode;
}

void vl_emit_image(ui_ctx *ctx, ui_image_id id, ui_rect r, ui_uv_rect uv,
                   ui_corners rad, ui_color tint, const ui_9slice *nine) {
    if (!ctx || id == 0 || id > ctx->image_cap || r.w <= 0.0f || r.h <= 0.0f) return;
    const vl_image_slot *sl = &ctx->images[id - 1u];
    if (!sl->used || !sl->const_pixels || sl->width == 0 || sl->height == 0) return;
    if (tint.a == 0) return;
    ui_cmd *c = vl_cmd_push(ctx, UI_CMD_IMAGE);
    if (!c) return;
    c->rect   = r;
    c->radius = vl_clamp_corners(rad, r.w, r.h);
    c->color  = tint;
    c->u.image.image_id   = id;
    c->u.image.pixels     = sl->const_pixels;
    c->u.image.tex_w      = sl->width;
    c->u.image.tex_h      = sl->height;
    c->u.image.generation = sl->generation;
    c->u.image.flags      = sl->flags;
    if (uv.u1 <= uv.u0 && uv.v1 <= uv.v0) uv = UI_UV_FULL;
    c->u.image.uv         = uv;
    if (nine) {
        c->u.image.nine      = *nine;
        c->u.image.is_9slice = true;
    }
}

/* ============================================================================
 * GESTURE, DRAG-DROP, TRANSFORM HIT-TEST, IMAGE REGISTRY & SPRITE ATLAS API
 * ========================================================================= */

ui_gesture ui_get_gesture(void) {
    ui_ctx *ctx = g_vl_ctx;
    if (!ctx) {
        ui_gesture g; vl_memset(&g, 0, sizeof(g));
        g.pinch_scale = 1.0f; g.pinch_delta = 1.0f;
        return g;
    }
    return ctx->gesture;
}

ui_gesture ui_gesture_in_rect(ui_rect rect) {
    ui_gesture g = ui_get_gesture();
    if (!vl_rect_contains(rect, g.center.x, g.center.y)) {
        vl_memset(&g, 0, sizeof(g));
        g.pinch_scale = 1.0f;
        g.pinch_delta = 1.0f;
    }
    return g;
}

bool ui_is_drag_hovering(void) {
    return g_vl_ctx ? g_vl_ctx->drag_hovering : false;
}

ui_vec2 ui_drag_hover_pos(void) {
    return g_vl_ctx ? g_vl_ctx->drag_pos : (ui_vec2){ -10000.0f, -10000.0f };
}

const char *const *ui_dropped_files(int *out_count) {
    ui_ctx *ctx = g_vl_ctx;
    if (!ctx || ctx->drop_count == 0) {
        if (out_count) *out_count = 0;
        return NULL;
    }
    if (out_count) *out_count = ctx->drop_count;
    return ctx->drop_ptrs;
}

const char *const *ui_dropped_files_in_rect(ui_rect rect, int *out_count) {
    ui_ctx *ctx = g_vl_ctx;
    int n = 0;
    if (ctx && rect.w > 0.0f && rect.h > 0.0f) {
        for (int i = 0; i < ctx->drop_count; i++) {
            if (vl_rect_contains(rect, ctx->drops[i].pos.x, ctx->drops[i].pos.y)) {
                ctx->drop_filtered[n++] = ctx->drops[i].path;
            }
        }
    }
    if (out_count) *out_count = n;
    return n > 0 ? ctx->drop_filtered : NULL;
}

bool ui_point_in_node(ui_id id, float x, float y) {
    ui_ctx *ctx = g_vl_ctx;
    if (!ctx || id == 0) return false;
    const vl_widget_state *s = vl_state_find(ctx, id);
    return s ? vl_hit_widget_state(s, x, y) : false;
}

bool ui_point_in_node_str(const char *id, float x, float y) {
    return ui_point_in_node(vl_id(id), x, y);
}

ui_image_id ui_image_register(ui_ctx *ctx, const uint8_t *rgba8, uint16_t w, uint16_t h,
                              uint32_t flags, bool borrow_pixels) {
    if (!ctx || !rgba8 || w == 0 || h == 0) return 0;
    for (uint32_t i = 0; i < ctx->image_cap; i++) {
        vl_image_slot *sl = &ctx->images[i];
        if (!sl->used) {
            vl_memset(sl, 0, sizeof(*sl));
            size_t nbytes = (size_t)w * (size_t)h * 4u;
#ifdef VELLUM_FREESTANDING
            (void)borrow_pixels; (void)nbytes;
            sl->owns_pixels  = false;
            sl->pixels       = NULL;
            sl->const_pixels = rgba8;
#else
            if (borrow_pixels) {
                sl->owns_pixels  = false;
                sl->pixels       = NULL;
                sl->const_pixels = rgba8;
            } else {
                uint8_t *copy = (uint8_t *)malloc(nbytes);
                if (!copy) return 0;
                memcpy(copy, rgba8, nbytes);
                sl->owns_pixels  = true;
                sl->pixels       = copy;
                sl->const_pixels = copy;
            }
#endif
            sl->used       = true;
            sl->width      = w;
            sl->height     = h;
            sl->flags      = flags;
            sl->generation = ++ctx->image_gen_counter;
            return i + 1u;
        }
    }
    return 0;
}

bool ui_image_update(ui_ctx *ctx, ui_image_id id, const uint8_t *rgba8, uint16_t w, uint16_t h) {
    if (!ctx || !rgba8 || id == 0 || id > ctx->image_cap || w == 0 || h == 0) return false;
    vl_image_slot *sl = &ctx->images[id - 1u];
    if (!sl->used) return false;
#ifdef VELLUM_FREESTANDING
    sl->const_pixels = rgba8;
#else
    if (sl->owns_pixels) {
        size_t nbytes = (size_t)w * (size_t)h * 4u;
        if (sl->width != w || sl->height != h) {
            uint8_t *nb = (uint8_t *)realloc(sl->pixels, nbytes);
            if (!nb) return false;
            sl->pixels = nb;
        }
        memcpy(sl->pixels, rgba8, nbytes);
        sl->const_pixels = sl->pixels;
    } else {
        sl->const_pixels = rgba8;
    }
#endif
    sl->width      = w;
    sl->height     = h;
    sl->generation = ++ctx->image_gen_counter;
    return true;
}

void ui_image_unregister(ui_ctx *ctx, ui_image_id id) {
    if (!ctx || id == 0 || id > ctx->image_cap) return;
    vl_image_slot *sl = &ctx->images[id - 1u];
    if (!sl->used) return;
#ifndef VELLUM_FREESTANDING
    if (sl->owns_pixels && sl->pixels) free(sl->pixels);
#endif
    vl_memset(sl, 0, sizeof(*sl));
}

bool ui_image_info(const ui_ctx *ctx, ui_image_id id, ui_image_info_t *out_info) {
    if (!ctx || id == 0 || id > ctx->image_cap) return false;
    const vl_image_slot *sl = &ctx->images[id - 1u];
    if (!sl->used) return false;
    if (out_info) {
        out_info->width      = sl->width;
        out_info->height     = sl->height;
        out_info->flags      = sl->flags;
        out_info->generation = sl->generation;
        out_info->pixels     = sl->const_pixels;
    }
    return true;
}

#ifndef VELLUM_FREESTANDING
/* Skyline Bottom-Left Bin-Packing Sprite Atlas (1px extruded gutter prevents UV bleeding!) */
typedef struct vl_sky_node { uint16_t x, y, w; } vl_sky_node;
typedef struct vl_sprite_entry { uint16_t x, y, w, h; } vl_sprite_entry;

struct ui_atlas {
    ui_ctx          *ctx;
    ui_image_id      img_id;
    uint16_t         w, h;
    uint32_t         used_area;
    uint8_t         *pixels;
    vl_sky_node     *sky;
    int              sky_count, sky_cap;
    vl_sprite_entry *sprites;
    int              sprite_count, sprite_cap;
};

ui_atlas *ui_atlas_create(ui_ctx *ctx, uint16_t width, uint16_t height, uint32_t flags) {
    if (!ctx || width < 16 || height < 16) return NULL;
    ui_atlas *a = (ui_atlas *)calloc(1, sizeof(ui_atlas));
    if (!a) return NULL;
    a->pixels = (uint8_t *)calloc((size_t)width * (size_t)height, 4u);
    a->sky_cap = 128;
    a->sky = (vl_sky_node *)calloc((size_t)a->sky_cap, sizeof(vl_sky_node));
    a->sprite_cap = 128;
    a->sprites = (vl_sprite_entry *)calloc((size_t)a->sprite_cap, sizeof(vl_sprite_entry));
    if (!a->pixels || !a->sky || !a->sprites) {
        free(a->pixels); free(a->sky); free(a->sprites); free(a);
        return NULL;
    }
    a->ctx = ctx; a->w = width; a->h = height;
    a->sky[0] = (vl_sky_node){ 1, 1, (uint16_t)(width - 2) };
    a->sky_count = 1;
    a->img_id = ui_image_register(ctx, a->pixels, width, height, flags, true);
    if (!a->img_id) {
        free(a->pixels); free(a->sky); free(a->sprites); free(a);
        return NULL;
    }
    return a;
}

void ui_atlas_destroy(ui_atlas *a) {
    if (!a) return;
    if (a->ctx && a->img_id) ui_image_unregister(a->ctx, a->img_id);
    free(a->pixels);
    free(a->sky);
    free(a->sprites);
    free(a);
}

static int vl_sky_fit(const ui_atlas *a, int idx, int rw, int rh) {
    int x = a->sky[idx].x;
    if (x + rw > (int)a->w - 1) return -1;
    int width_left = rw, i = idx, y = a->sky[idx].y;
    while (width_left > 0) {
        if (i >= a->sky_count) return -1;
        if (a->sky[i].y > y) y = a->sky[i].y;
        if (y + rh > (int)a->h - 1) return -1;
        width_left -= a->sky[i].w;
        i++;
    }
    return y;
}

ui_sprite_id ui_atlas_add_rgba(ui_atlas *a, const uint8_t *rgba8, uint16_t w, uint16_t h) {
    if (!a || !rgba8 || w == 0 || h == 0) return -1;
    int rw = (int)w + 2, rh = (int)h + 2; /* 1px extruded pad on all 4 sides */
    int best_idx = -1, best_x = 0, best_y = 0x7FFFFFFF, best_w = 0x7FFFFFFF;
    for (int i = 0; i < a->sky_count; i++) {
        int y = vl_sky_fit(a, i, rw, rh);
        if (y >= 0 && (y + rh < best_y || (y + rh == best_y && a->sky[i].w < best_w))) {
            best_idx = i; best_x = a->sky[i].x; best_y = y + rh; best_w = a->sky[i].w;
        }
    }
    if (best_idx < 0) return -1;
    int py = best_y - rh;

    /* Insert new skyline span */
    if (a->sky_count + 1 >= a->sky_cap) {
        int ncap = a->sky_cap * 2;
        vl_sky_node *ns = (vl_sky_node *)realloc(a->sky, (size_t)ncap * sizeof(vl_sky_node));
        if (!ns) return -1;
        a->sky = ns; a->sky_cap = ncap;
    }
    memmove(&a->sky[best_idx + 1], &a->sky[best_idx],
            (size_t)(a->sky_count - best_idx) * sizeof(vl_sky_node));
    a->sky[best_idx] = (vl_sky_node){ (uint16_t)best_x, (uint16_t)(py + rh), (uint16_t)rw };
    a->sky_count++;

    /* Trim overlapping spans */
    for (int i = best_idx + 1; i < a->sky_count; i++) {
        int prev_end = (int)a->sky[i - 1].x + (int)a->sky[i - 1].w;
        if ((int)a->sky[i].x < prev_end) {
            int shrink = prev_end - (int)a->sky[i].x;
            if ((int)a->sky[i].w <= shrink) {
                memmove(&a->sky[i], &a->sky[i + 1], (size_t)(a->sky_count - i - 1) * sizeof(vl_sky_node));
                a->sky_count--; i--;
            } else {
                a->sky[i].x = (uint16_t)((int)a->sky[i].x + shrink);
                a->sky[i].w = (uint16_t)((int)a->sky[i].w - shrink);
                break;
            }
        } else break;
    }
    /* Merge adjacent equal-Y spans */
    for (int i = 0; i + 1 < a->sky_count; i++) {
        if (a->sky[i].y == a->sky[i + 1].y) {
            a->sky[i].w = (uint16_t)(a->sky[i].w + a->sky[i + 1].w);
            memmove(&a->sky[i + 1], &a->sky[i + 2], (size_t)(a->sky_count - i - 2) * sizeof(vl_sky_node));
            a->sky_count--; i--;
        }
    }

    /* Blit sprite with 1px clamped edge extrusion to eliminate bilinear seam bleed */
    int dx = best_x + 1, dy = py + 1;
    for (int y = -1; y <= (int)h; y++) {
        int sy = vl_clampi(y, 0, (int)h - 1);
        uint8_t *dst_row = a->pixels + ((size_t)(dy + y) * (size_t)a->w + (size_t)dx) * 4u;
        const uint8_t *src_row = rgba8 + ((size_t)sy * (size_t)w) * 4u;
        memcpy(dst_row - 4, src_row, 4u);
        memcpy(dst_row, src_row, (size_t)w * 4u);
        memcpy(dst_row + (size_t)w * 4u, src_row + (size_t)(w - 1) * 4u, 4u);
    }

    if (a->sprite_count >= a->sprite_cap) {
        int ncap = a->sprite_cap * 2;
        vl_sprite_entry *ne = (vl_sprite_entry *)realloc(a->sprites, (size_t)ncap * sizeof(vl_sprite_entry));
        if (!ne) return -1;
        a->sprites = ne; a->sprite_cap = ncap;
    }
    ui_sprite_id sid = (ui_sprite_id)a->sprite_count++;
    a->sprites[sid] = (vl_sprite_entry){ (uint16_t)dx, (uint16_t)dy, w, h };
    a->used_area += (uint32_t)rw * (uint32_t)rh;
    ui_image_update(a->ctx, a->img_id, a->pixels, a->w, a->h);
    return sid;
}

ui_image_id ui_atlas_image(const ui_atlas *a) { return a ? a->img_id : 0; }
int ui_atlas_sprite_count(const ui_atlas *a) { return a ? a->sprite_count : 0; }
float ui_atlas_occupancy(const ui_atlas *a) {
    if (!a || a->w == 0 || a->h == 0) return 0.0f;
    return (float)a->used_area / (float)((uint32_t)a->w * (uint32_t)a->h);
}
ui_uv_rect ui_atlas_uv(const ui_atlas *a, ui_sprite_id s) {
    if (!a || s < 0 || s >= a->sprite_count) return UI_UV_FULL;
    vl_sprite_entry e = a->sprites[s];
    float iw = 1.0f / (float)a->w, ih = 1.0f / (float)a->h;
    return (ui_uv_rect){ (float)e.x * iw, (float)e.y * ih,
                         (float)(e.x + e.w) * iw, (float)(e.y + e.h) * ih };
}
ui_vec2 ui_atlas_sprite_size(const ui_atlas *a, ui_sprite_id s) {
    if (!a || s < 0 || s >= a->sprite_count) return (ui_vec2){ 0.0f, 0.0f };
    return (ui_vec2){ (float)a->sprites[s].w, (float)a->sprites[s].h };
}
#endif /* !VELLUM_FREESTANDING */

void vl_emit_text_ls(ui_ctx *ctx, float x, float y, const char *s, uint32_t len,
                     ui_font_family fam, float size, ui_font_weight weight,
                     float letter_spacing, bool italic, ui_color col) {
    if (!s || len == 0 || col.a == 0 || size <= 0.0f) return;
    ui_cmd *c = vl_cmd_push(ctx, UI_CMD_TEXT);
    if (!c) return;
    c->rect = (ui_rect){ x, y, 0.0f, size };
    c->color = col;
    /* Ensure NUL-terminated copy in arena so backends can accept str or (str, len) */
    c->u.text.str = vl_arena_strdup(&ctx->arena, s, len);
    c->u.text.len = len;
    c->u.text.family = fam;
    c->u.text.size = size;
    c->u.text.weight = weight ? weight : UI_WEIGHT_REGULAR;
    c->u.text.letter_spacing = letter_spacing;
    c->u.text.italic = italic;
}

void vl_emit_text(ui_ctx *ctx, float x, float y, const char *s, uint32_t len,
                  ui_font_family fam, float size, ui_font_weight weight, bool italic, ui_color col) {
    vl_emit_text_ls(ctx, x, y, s, len, fam, size, weight, 0.0f, italic, col);
}

void vl_emit_transform_push(ui_ctx *ctx, float ox, float oy, float scale, float rotate_rad) {
    ui_cmd *c = vl_cmd_push(ctx, UI_CMD_TRANSFORM_PUSH);
    if (!c) return;
    c->u.xform.origin_x   = ox;
    c->u.xform.origin_y   = oy;
    c->u.xform.scale      = scale > 0.001f ? scale : 1.0f;
    c->u.xform.rotate_rad = rotate_rad;
}

void vl_emit_transform_pop(ui_ctx *ctx) {
    vl_cmd_push(ctx, UI_CMD_TRANSFORM_POP);
}

ui_vec2 vl_measure_text_ls(ui_ctx *ctx, const char *s, size_t len,
                           ui_font_family fam, float size, ui_font_weight weight, float ls) {
    ui_vec2 m = vl_measure_text(ctx, s, len, fam, size, weight);
    if (ls != 0.0f && s && len > 0) {
        /* Count UTF-8 codepoints (non-continuation bytes) */
        int cps = 0;
        for (size_t i = 0; i < len; i++) {
            if (((uint8_t)s[i] & 0xC0u) != 0x80u) cps++;
        }
        if (cps > 1) m.x += ls * (float)(cps - 1);
        if (m.x < 0.0f) m.x = 0.0f;
    }
    return m;
}

ui_vec2 ui_measure_text_ex(const char *text, ui_font_family family, float size,
                           ui_font_weight weight, float letter_spacing) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !text || !text[0]) return (ui_vec2){ 0.0f, size };
    float scale = ctx->accessibility.text_scale > 0.0f ? ctx->accessibility.text_scale : 1.0f;
    return vl_measure_text_ls(ctx, text, vl_strlen(text), family, size * scale, weight, letter_spacing);
}

void vl_emit_line(ui_ctx *ctx, float x0, float y0, float x1, float y1,
                  float w, ui_color col, ui_line_cap cap) {
    if (w <= 0.0f || col.a == 0) return;
    ui_cmd *c = vl_cmd_push(ctx, UI_CMD_LINE);
    if (!c) return;
    c->color = col;
    c->u.line.x0 = x0;
    c->u.line.y0 = y0;
    c->u.line.x1 = x1;
    c->u.line.y1 = y1;
    c->u.line.width = w;
    c->u.line.cap = cap;
}

void vl_emit_arc(ui_ctx *ctx, float cx, float cy, float r, float a0, float a1,
                 float w, ui_color col, bool round_cap) {
    if (r <= 0.0f || col.a == 0) return;
    ui_cmd *c = vl_cmd_push(ctx, UI_CMD_ARC);
    if (!c) return;
    c->color = col;
    c->u.arc.cx = cx;
    c->u.arc.cy = cy;
    c->u.arc.r = r;
    c->u.arc.a0 = a0;
    c->u.arc.a1 = a1;
    c->u.arc.width = w;
    c->u.arc.round_cap = round_cap;
}

void vl_emit_path(ui_ctx *ctx, const ui_path_op *ops, uint32_t count,
                  float stroke_w, ui_color col, bool filled, ui_line_cap cap) {
    if (!ops || count == 0 || col.a == 0) return;
    ui_path_op *copy = (ui_path_op *)vl_arena_alloc(&ctx->arena, sizeof(ui_path_op) * count, 4);
    if (!copy) return;
    vl_memcpy(copy, ops, sizeof(ui_path_op) * count);
    ui_cmd *c = vl_cmd_push(ctx, UI_CMD_PATH);
    if (!c) return;
    c->color = col;
    c->u.path.ops = copy;
    c->u.path.op_count = count;
    c->u.path.stroke_width = stroke_w;
    c->u.path.filled = filled;
    c->u.path.cap = cap;
}

void vl_emit_path_grad(ui_ctx *ctx, const ui_path_op *ops, uint32_t count,
                       ui_gradient grad, ui_rect bounds) {
    if (!ops || count == 0 || grad.type == UI_GRAD_NONE) return;
    ui_path_op *copy = (ui_path_op *)vl_arena_alloc(&ctx->arena, sizeof(ui_path_op) * count, 4);
    if (!copy) return;
    vl_memcpy(copy, ops, sizeof(ui_path_op) * count);
    ui_cmd *c = vl_cmd_push(ctx, UI_CMD_PATH);
    if (!c) return;
    c->color = grad.stops[0].color;
    c->u.path.ops = copy;
    c->u.path.op_count = count;
    c->u.path.filled = true;
    c->u.path.gradient = grad;
    c->u.path.grad_bounds = bounds;
}
