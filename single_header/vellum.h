/* ==========================================================================
 * single_header/vellum.h — Single-Header Distribution of Vellum UI v1.0.0
 *
 * In EXACTLY ONE .c file, define VELLUM_IMPLEMENTATION before including:
 *     #define VELLUM_IMPLEMENTATION
 *     #include "vellum.h"
 *
 * Optional flags:
 *     #define VELLUM_FREESTANDING   // Zero libc (<stdlib>/<string>/<math>)
 * ======================================================================= */

/*
 * Vellum UI — Portable Hybrid Declarative UI Framework in C99
 *
 * Architecture:
 *   - Zero-dependency ISO C99 core (hosted or freestanding / WebAssembly)
 *   - Declarative per-frame builder macros with CSS Flexbox layout engine
 *   - Retained widget state, critically-damped springs & cubic-bezier transitions
 *   - Design-system themes, shadows, gradients, pseudo-states (:hover/:active/:focus)
 *   - Z-layered backend-agnostic 2D render command stream (Cairo, SDL2, Canvas2D, GPU)
 *
 * License: MIT
 */

#ifndef VELLUM_H
#define VELLUM_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdarg.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VELLUM_VERSION_MAJOR 1
#define VELLUM_VERSION_MINOR 1
#define VELLUM_VERSION_PATCH 0
#define VELLUM_VERSION_STRING "1.1.0"

/* Macro token-pasting helpers for shadow-free nested scopes */
#define UI_CAT_(a, b) a##b
#define UI_CAT(a, b)  UI_CAT_(a, b)

/* Forward declaration of opaque UI context */
typedef struct ui_ctx ui_ctx;
typedef uint64_t ui_id;

/* ============================================================================
 * 1. GEOMETRY, COLOR, GRADIENTS & SHADOWS
 * ========================================================================= */

typedef struct ui_vec2 {
    float x, y;
} ui_vec2;

typedef struct ui_rect {
    float x, y, w, h;
} ui_rect;

typedef enum ui_accessible_role {
    UI_A11Y_ROLE_NONE = 0,
    UI_A11Y_ROLE_GROUP,
    UI_A11Y_ROLE_TEXT,
    UI_A11Y_ROLE_HEADING,
    UI_A11Y_ROLE_BUTTON,
    UI_A11Y_ROLE_LINK,
    UI_A11Y_ROLE_CHECKBOX,
    UI_A11Y_ROLE_SWITCH,
    UI_A11Y_ROLE_RADIO,
    UI_A11Y_ROLE_SLIDER,
    UI_A11Y_ROLE_TEXTBOX,
    UI_A11Y_ROLE_SEARCHBOX,
    UI_A11Y_ROLE_COMBOBOX,
    UI_A11Y_ROLE_OPTION,
    UI_A11Y_ROLE_TAB,
    UI_A11Y_ROLE_TAB_LIST,
    UI_A11Y_ROLE_MENU,
    UI_A11Y_ROLE_MENU_ITEM,
    UI_A11Y_ROLE_SEPARATOR,
    UI_A11Y_ROLE_DIALOG,
    UI_A11Y_ROLE_LIST,
    UI_A11Y_ROLE_LIST_ITEM,
    UI_A11Y_ROLE_TABLE,
    UI_A11Y_ROLE_ROW,
    UI_A11Y_ROLE_CELL,
    UI_A11Y_ROLE_IMAGE,
    UI_A11Y_ROLE_STATUS,
    UI_A11Y_ROLE_PROGRESS,
    UI_A11Y_ROLE_TREE,
    UI_A11Y_ROLE_TREE_ITEM,
    UI_A11Y_ROLE_SPIN_BUTTON,
    UI_A11Y_ROLE_MENU_BAR,
    UI_A11Y_ROLE_COLOR_WELL,
    UI_A11Y_ROLE_DATE_EDITOR,
    UI_A11Y_ROLE_TIME_EDITOR,
    UI_A11Y_ROLE_COLUMN_HEADER
} ui_accessible_role;

enum {
    UI_A11Y_STATE_FOCUSABLE      = 1u << 0,
    UI_A11Y_STATE_FOCUSED        = 1u << 1,
    UI_A11Y_STATE_DISABLED       = 1u << 2,
    UI_A11Y_STATE_CHECKED        = 1u << 3,
    UI_A11Y_STATE_SELECTED       = 1u << 4,
    UI_A11Y_STATE_EXPANDED       = 1u << 5,
    UI_A11Y_STATE_REQUIRED       = 1u << 6,
    UI_A11Y_STATE_READONLY       = 1u << 7,
    UI_A11Y_STATE_INVALID        = 1u << 8,
    UI_A11Y_STATE_BUSY           = 1u << 9,
    UI_A11Y_STATE_HIDDEN         = 1u << 10,
    UI_A11Y_STATE_PRESSED        = 1u << 11,
    UI_A11Y_STATE_MULTISELECTABLE= 1u << 12,
    UI_A11Y_STATE_PROTECTED      = 1u << 13,
    UI_A11Y_STATE_MULTI_LINE     = 1u << 14
};

typedef struct ui_accessible_node {
    ui_id               id;       /* 0 when the widget has no explicit retained ID */
    uint32_t            node_index;        /* Ephemeral index, valid until the next frame */
    uint32_t            parent_node_index; /* UINT32_MAX when there is no accessible ancestor */
    ui_accessible_role  role;
    uint32_t            state;
    ui_rect             rect;
    const char         *name;
    const char         *description;
    const char         *value;
    float               value_min, value_max, value_now;
} ui_accessible_node;

typedef struct ui_accessible_semantics {
    ui_accessible_role role;
    const char        *name;
    const char        *description;
    const char        *value;
    uint32_t           state; /* UI_A11Y_STATE_*; dynamic focus/disabled/pressed are added automatically */
    float              value_min, value_max, value_now;
} ui_accessible_semantics;

typedef enum ui_accessible_action {
    UI_A11Y_ACTION_FOCUS = 0,
    UI_A11Y_ACTION_ACTIVATE,
    UI_A11Y_ACTION_INCREMENT,
    UI_A11Y_ACTION_DECREMENT,
    UI_A11Y_ACTION_SET_VALUE
} ui_accessible_action;

typedef struct ui_edges {
    float top, right, bottom, left;
} ui_edges;

typedef struct ui_corners {
    float tl, tr, br, bl;
} ui_corners;

typedef struct ui_color {
    uint8_t r, g, b, a;
} ui_color;

#define UI_RGBA(r_, g_, b_, a_) ((ui_color){ (uint8_t)(r_), (uint8_t)(g_), (uint8_t)(b_), (uint8_t)(a_) })
#define UI_RGB(r_, g_, b_)      ((ui_color){ (uint8_t)(r_), (uint8_t)(g_), (uint8_t)(b_), 255 })
#define UI_COLOR_NONE           ((ui_color){ 0, 0, 0, 0 })
#define UI_COLOR_WHITE          ((ui_color){ 255, 255, 255, 255 })
#define UI_COLOR_BLACK          ((ui_color){ 0, 0, 0, 255 })

/* Padding / Margin shorthand helpers (mirrors CSS margin/padding) */
#define UI_PAD_ALL(v)           ((ui_edges){ (v), (v), (v), (v) })
#define UI_PAD(vert, horiz)     ((ui_edges){ (vert), (horiz), (vert), (horiz) })
#define UI_PAD4(t, r, b, l)     ((ui_edges){ (t), (r), (b), (l) })
#define UI_PAD_X(h)             ((ui_edges){ 0.0f, (h), 0.0f, (h) })
#define UI_PAD_Y(v)             ((ui_edges){ (v), 0.0f, (v), 0.0f })
#define UI_PAD_TOP(t)           ((ui_edges){ (t), 0.0f, 0.0f, 0.0f })
#define UI_PAD_BOTTOM(b)        ((ui_edges){ 0.0f, 0.0f, (b), 0.0f })
#define UI_PAD_LEFT(l)          ((ui_edges){ 0.0f, 0.0f, 0.0f, (l) })
#define UI_PAD_RIGHT(r)         ((ui_edges){ 0.0f, (r), 0.0f, 0.0f })

#define UI_MARGIN_ALL(v)        UI_PAD_ALL(v)
#define UI_MARGIN(v, h)         UI_PAD(v, h)
#define UI_MARGIN4(t, r, b, l)  UI_PAD4(t, r, b, l)

/* Border radius helpers */
#define UI_RADIUS(r)            ((ui_corners){ (r), (r), (r), (r) })
#define UI_RADIUS4(tl,tr,br,bl) ((ui_corners){ (tl), (tr), (br), (bl) })
#define UI_RADIUS_TOP(r)        ((ui_corners){ (r), (r), 0.0f, 0.0f })
#define UI_RADIUS_BOTTOM(r)     ((ui_corners){ 0.0f, 0.0f, (r), (r) })
#define UI_RADIUS_FULL          ((ui_corners){ 9999.0f, 9999.0f, 9999.0f, 9999.0f })

/* Color manipulation utilities */
ui_color ui_hex(uint32_t rgb);
ui_color ui_hexa(uint32_t rgba);
ui_color ui_hsl(float h_deg, float s_01, float l_01, float a_01);
ui_color ui_alpha(ui_color c, float alpha_01);
ui_color ui_mix(ui_color a, ui_color b, float t);
ui_color ui_lighten(ui_color c, float amount_01);
ui_color ui_darken(ui_color c, float amount_01);
ui_color ui_contrast_text(ui_color bg);
bool     ui_color_eq(ui_color a, ui_color b);

/* CSS-style linear & radial gradients */
typedef enum ui_gradient_type {
    UI_GRAD_NONE = 0,
    UI_GRAD_LINEAR,
    UI_GRAD_RADIAL
} ui_gradient_type;

typedef struct ui_gradient_stop {
    float    pos;   /* 0.0 .. 1.0 */
    ui_color color;
} ui_gradient_stop;

typedef struct ui_gradient {
    ui_gradient_type type;
    float            angle_deg; /* CSS convention: 0=to top, 90=to right, 135=SE, 180=to bottom */
    int              stop_count;
    ui_gradient_stop stops[4];
} ui_gradient;

ui_gradient ui_linear_gradient(float angle_deg, ui_color from, ui_color to);
ui_gradient ui_linear_gradient3(float angle_deg, ui_color c0, float mid_pos, ui_color c1, ui_color c2);
ui_gradient ui_radial_gradient(ui_color inner, ui_color outer);

/* CSS Border (supports uniform or per-side widths) */
typedef struct ui_border {
    float    top, right, bottom, left;
    ui_color color;
} ui_border;

#define UI_BORDER(w, col)        ((ui_border){ (w), (w), (w), (w), (col) })
#define UI_BORDER_TOP(w, col)    ((ui_border){ (w), 0.0f, 0.0f, 0.0f, (col) })
#define UI_BORDER_RIGHT(w, col)  ((ui_border){ 0.0f, (w), 0.0f, 0.0f, (col) })
#define UI_BORDER_BOTTOM(w, col) ((ui_border){ 0.0f, 0.0f, (w), 0.0f, (col) })
#define UI_BORDER_LEFT(w, col)   ((ui_border){ 0.0f, 0.0f, 0.0f, (w), (col) })

/* Dual-layer CSS box-shadow (ambient + key shadow for realistic depth) */
typedef struct ui_shadow {
    float    offset_x;
    float    offset_y;
    float    blur;
    float    spread;
    ui_color color;
    /* Optional secondary ambient layer */
    float    offset_y2;
    float    blur2;
    ui_color color2;
} ui_shadow;

ui_shadow ui_shadow_make(float ox, float oy, float blur, float spread, ui_color color);
ui_shadow ui_shadow_glow(ui_color color, float blur, float spread);

/* CSS Inset Shadow (box-shadow: inset ox oy blur spread color) */
typedef struct ui_inset_shadow {
    float    offset_x;
    float    offset_y;
    float    blur;
    float    spread;
    ui_color color;
} ui_inset_shadow;

ui_inset_shadow ui_shadow_inset(float ox, float oy, float blur, float spread, ui_color color);

/* SVG / CSS Dashed & Dotted Stroke Pattern (stroke-dasharray + stroke-dashoffset) */
typedef struct ui_dash {
    float   pattern[4]; /* Alternating on/off lengths in logical px */
    float   offset;     /* Animated phase shift (CSS stroke-dashoffset) */
    uint8_t count;      /* 0 = solid stroke, 2 or 4 = dashed pattern */
} ui_dash;

#define UI_DASH_NONE                  ((ui_dash){ { 0.0f, 0.0f, 0.0f, 0.0f }, 0.0f, 0 })
#define UI_DASH(on_px, off_px, phase) ((ui_dash){ { (on_px), (off_px), 0.0f, 0.0f }, (phase), 2 })
#define UI_DOTTED(dot_px, gap_px, ph) ((ui_dash){ { (dot_px), (gap_px), 0.0f, 0.0f }, (ph), 2 })
#define UI_DASH4(a, b, c, d, phase)   ((ui_dash){ { (a), (b), (c), (d) }, (phase), 4 })

/* CSS / Porter-Duff Compositing Blend Modes (mix-blend-mode) */
typedef enum ui_blend_mode {
    UI_BLEND_NORMAL = 0,   /* Standard source-over alpha blending */
    UI_BLEND_ADD,          /* Linear dodge / additive neon glow (src + dst) */
    UI_BLEND_SCREEN,       /* Soft luminous screen (1 - (1-s)*(1-d)) */
    UI_BLEND_MULTIPLY,     /* Shadow/tint multiply (s * d) */
    UI_BLEND_OVERLAY,      /* High-contrast overlay combine */
    UI_BLEND_LIGHTEN,      /* Per-channel max(s, d) */
    UI_BLEND_DARKEN        /* Per-channel min(s, d) */
} ui_blend_mode;

/* ============================================================================
 * 2. TYPOGRAPHY, SIZING & CSS FLEXBOX LAYOUT
 * ========================================================================= */

typedef enum ui_font_family {
    UI_FONT_SANS = 0,
    UI_FONT_MONO = 1,
    UI_FONT_DISPLAY = 2
} ui_font_family;

typedef enum ui_font_weight {
    UI_WEIGHT_DEFAULT  = 0,
    UI_WEIGHT_REGULAR  = 400,
    UI_WEIGHT_MEDIUM   = 500,
    UI_WEIGHT_SEMIBOLD = 600,
    UI_WEIGHT_BOLD     = 700
} ui_font_weight;

typedef enum ui_text_align {
    UI_TEXT_LEFT = 0,
    UI_TEXT_CENTER,
    UI_TEXT_RIGHT
} ui_text_align;

typedef enum ui_text_wrap {
    UI_WRAP_WORDS = 0,     /* Wrap cleanly on word boundaries (CSS white-space: normal) */
    UI_WRAP_NONE,          /* Single line (CSS white-space: nowrap) */
    UI_WRAP_ELLIPSIS       /* Single line with '...' truncation (CSS text-overflow: ellipsis) */
} ui_text_wrap;

typedef enum ui_size_kind {
    UI_SIZE_FIT = 0,       /* Shrink-wrap intrinsic content (default) */
    UI_SIZE_PX,            /* Fixed logical pixels */
    UI_SIZE_GROW,          /* Flex grow weight (main axis) or 100% fill (cross axis) */
    UI_SIZE_PERCENT        /* Percentage (0..100) of parent inner content size */
} ui_size_kind;

typedef struct ui_size {
    ui_size_kind kind;
    float        value;
} ui_size;

#define UI_FIT        ((ui_size){ UI_SIZE_FIT, 0.0f })
#define UI_PX(px)     ((ui_size){ UI_SIZE_PX, (float)(px) })
#define UI_GROW(w)    ((ui_size){ UI_SIZE_GROW, (float)(w) })
#define UI_FILL       ((ui_size){ UI_SIZE_GROW, 1.0f })
#define UI_PCT(pct)   ((ui_size){ UI_SIZE_PERCENT, (float)(pct) })

typedef enum ui_dir {
    UI_DIR_COL  = 0,
    UI_DIR_ROW  = 1,
    UI_DIR_GRID = 2        /* CSS 2D Grid container (grid-template-columns / rows / spans) */
} ui_dir;

/* CSS 2D Grid Track Sizing (px, fr, auto, minmax(px, fr)) */
#define UI_MAX_GRID_COLS 12

typedef enum ui_grid_track_kind {
    UI_TRACK_FR = 0,       /* Flexible fraction unit (e.g. 1fr, 2fr) */
    UI_TRACK_PX,           /* Fixed logical pixels */
    UI_TRACK_AUTO,         /* Fit widest/tallest non-spanning item in track */
    UI_TRACK_MINMAX        /* CSS minmax(min_px, max_fr) */
} ui_grid_track_kind;

typedef struct ui_grid_track {
    ui_grid_track_kind kind;
    float              value;   /* fr weight (default 1) or px width */
    float              max_fr;  /* Used by UI_TRACK_MINMAX */
} ui_grid_track;

#define UI_FR(w)                ((ui_grid_track){ UI_TRACK_FR,     (float)(w), 0.0f })
#define UI_GRID_PX(px)          ((ui_grid_track){ UI_TRACK_PX,     (float)(px), 0.0f })
#define UI_GRID_AUTO            ((ui_grid_track){ UI_TRACK_AUTO,   0.0f, 0.0f })
#define UI_GRID_MINMAX(mn, mfr) ((ui_grid_track){ UI_TRACK_MINMAX, (float)(mn), (float)(mfr) })

typedef enum ui_justify {
    UI_JUSTIFY_START = 0,
    UI_JUSTIFY_CENTER,
    UI_JUSTIFY_END,
    UI_JUSTIFY_BETWEEN,
    UI_JUSTIFY_AROUND,
    UI_JUSTIFY_EVENLY
} ui_justify;

typedef enum ui_align {
    UI_ALIGN_AUTO = 0,     /* Default: START for containers, inherit for align_self */
    UI_ALIGN_START,
    UI_ALIGN_CENTER,
    UI_ALIGN_END,
    UI_ALIGN_STRETCH
} ui_align;

typedef enum ui_position {
    UI_POS_RELATIVE = 0,   /* Normal flexbox flow */
    UI_POS_ABSOLUTE,       /* Positioned relative to parent box */
    UI_POS_FIXED           /* Positioned relative to viewport */
} ui_position;

typedef enum ui_overflow {
    UI_OVERFLOW_VISIBLE = 0,
    UI_OVERFLOW_HIDDEN,
    UI_OVERFLOW_SCROLL,
    UI_OVERFLOW_AUTO
} ui_overflow;

typedef enum ui_cursor {
    UI_CURSOR_AUTO = 0,
    UI_CURSOR_DEFAULT,
    UI_CURSOR_POINTER,
    UI_CURSOR_TEXT,
    UI_CURSOR_EW_RESIZE,
    UI_CURSOR_NS_RESIZE,
    UI_CURSOR_GRAB,
    UI_CURSOR_NOT_ALLOWED
} ui_cursor;

/* Pseudo-state visual override (:hover, :active, :focus) */
typedef struct ui_state_style {
    ui_color  bg;
    ui_color  border_color;
    ui_color  text_color;
    ui_shadow shadow;
    float     translate_y;
    bool      has_shadow;
    bool      has_translate_y;
} ui_state_style;

/* Reusable CSS-class-like style structure */
typedef struct ui_style {
    ui_dir      dir;
    bool        wrap;
    ui_justify  justify;
    ui_align    align;
    ui_align    align_self;

    ui_size         width;
    ui_size         height;
    float           min_w, max_w;
    float           min_h, max_h;
    float           aspect_ratio;      /* CSS aspect-ratio (w / h); >0 resolves FIT axis from known axis */
    float           flex_shrink;       /* CSS flex-shrink factor (used when has_flex_shrink=true) */
    bool            has_flex_shrink;
    bool            no_shrink;         /* Shorthand for flex-shrink: 0 */

    /* CSS 2D Grid container & child cell placement */
    uint8_t         grid_col_count;    /* Number of columns (1..UI_MAX_GRID_COLS) when dir==UI_DIR_GRID */
    ui_grid_track   grid_cols[UI_MAX_GRID_COLS];
    float           grid_row_height;   /* >0 = fixed row height in px; 0 = auto-size to tallest cell */
    uint8_t         grid_col;          /* Child 1-based column start (0 = CSS auto-placement) */
    uint8_t         grid_row;          /* Child 1-based row start    (0 = CSS auto-placement) */
    uint8_t         col_span;          /* Child column span (0/1 = 1 column) */
    uint8_t         row_span;          /* Child row span    (0/1 = 1 row) */

    ui_edges        padding;
    ui_edges        margin;
    float           gap;               /* Main-axis gap (or column-gap in UI_DIR_GRID) */
    float           row_gap;           /* Wrap cross-axis gap (or row-gap in UI_DIR_GRID; 0 = use gap) */

    ui_position     position;
    float           left, top, right, bottom;
    bool            has_right, has_bottom;
    int16_t         z_index;

    ui_overflow     overflow_x;
    ui_overflow     overflow_y;
    bool            clip;              /* Explicit scissor clip */

    ui_color        bg;
    ui_gradient     gradient;
    ui_border       border;
    ui_dash         border_dash;       /* Optional dashed/dotted border + animated offset */
    ui_corners      radius;
    ui_shadow       shadow;
    ui_inset_shadow inset_shadow;      /* CSS box-shadow: inset ... */
    float           backdrop_blur;     /* CSS backdrop-filter: blur(px) frosted glass (>0 enables) */
    float           backdrop_saturate; /* Backdrop saturation boost (0 = default 1.2f when blurred) */
    float           backdrop_refraction; /* Edge lens displacement in logical pixels (0 = none) */
    ui_color        backdrop_tint;     /* Optional frosted-glass tint overlay */
    ui_blend_mode   blend_mode;        /* CSS mix-blend-mode (ADD, SCREEN, MULTIPLY, OVERLAY, ...) */
    float           translate_x;
    float           translate_y;
    float           scale;             /* 0 = default (1.0); CSS transform: scale(s) */
    float           rotate_deg;        /* Clockwise degrees around box center; CSS transform: rotate() */
    float           opacity;           /* 0 = default (1.0); set has_opacity=true for explicit alpha */
    bool            has_opacity;
} ui_style;

/* Declarative container descriptor (supports reusable .cls + inline CSS properties) */
typedef struct ui_box_desc {
    const char      *id;
    const ui_style  *cls;              /* Optional reusable base class style */

    /* Layout properties */
    ui_dir           dir;
    bool             has_dir;
    bool             wrap;
    ui_justify       justify;
    ui_align         align;
    ui_align         align_self;

    ui_size          width;
    ui_size          height;
    float            min_w, max_w;
    float            min_h, max_h;
    float            aspect_ratio;     /* CSS aspect-ratio (width / height) */
    float            flex_shrink;      /* CSS flex-shrink weight */
    bool             has_flex_shrink;
    bool             no_shrink;

    /* CSS 2D Grid properties */
    uint8_t          grid_col_count;
    ui_grid_track    grid_cols[UI_MAX_GRID_COLS];
    float            grid_row_height;
    uint8_t          grid_col;         /* 1-based column index (0 = auto) */
    uint8_t          grid_row;         /* 1-based row index    (0 = auto) */
    uint8_t          col_span;         /* Column span (default 1) */
    uint8_t          row_span;         /* Row span    (default 1) */

    ui_edges         padding;
    ui_edges         margin;
    float            gap;
    float            row_gap;

    ui_position      position;
    float            left, top, right, bottom;
    bool             has_right, has_bottom;
    int16_t          z_index;

    ui_overflow      overflow_x;
    ui_overflow      overflow_y;
    bool             clip;

    /* Visual properties */
    ui_color         bg;
    ui_gradient      gradient;
    ui_border        border;
    ui_dash          border_dash;      /* Dashed/dotted border + animated dashoffset */
    ui_corners       radius;
    ui_shadow        shadow;
    ui_inset_shadow  inset_shadow;     /* CSS inset box-shadow */
    float            backdrop_blur;     /* CSS backdrop-filter: blur(px) */
    float            backdrop_saturate;/* Vibrancy saturation multiplier (0 = default 1.2) */
    float            backdrop_refraction;/* Edge lens displacement in logical pixels (0 = none) */
    ui_color         backdrop_tint;    /* Optional frosted-glass color wash */
    ui_blend_mode    blend_mode;       /* CSS mix-blend-mode */
    float            translate_x;
    float            translate_y;
    float            scale;            /* CSS transform: scale(s), 0 = 1.0 */
    float            rotate_deg;       /* CSS transform: rotate(deg) around center */
    float            opacity;
    bool             has_opacity;

    /* Interactivity & CSS transitions */
    bool             interactive;  /* Capture pointer hit-testing */
    bool             focusable;    /* Participate in Tab focus navigation */
    bool             disabled;
    ui_cursor        cursor;
    float            transition;   /* Transition duration in seconds (e.g. 0.16f) */
    ui_state_style   hover;
    ui_state_style   active;
    ui_state_style   focus;

    /* Screen-reader semantics. Empty role defaults to BUTTON for interactive boxes,
       GROUP for named boxes, and NONE for purely decorative layout containers. */
    ui_accessible_role accessible_role;
    const char      *accessible_name;
    const char      *accessible_description;
    const char      *accessible_value;
    uint32_t         accessible_state;
    float            accessible_value_min;
    float            accessible_value_max;
    float            accessible_value_now;
} ui_box_desc;

/* Interaction response returned for interactive containers & widgets */
typedef struct ui_response {
    ui_id   id;
    ui_rect rect;          /* Resolved rect from previous frame (valid for input/canvas) */
    bool    hovered;
    bool    held;
    bool    pressed;       /* Mouse went down this frame on widget */
    bool    clicked;       /* Activated via click or Enter/Space while focused */
    bool    right_clicked;
    bool    double_clicked;
    bool    focused;
    bool    changed;       /* Value was modified this frame */
    float   hover_t;       /* Smooth animated 0..1 hover factor */
    float   active_t;      /* Smooth animated 0..1 press factor */
    float   focus_t;       /* Smooth animated 0..1 focus factor */
} ui_response;

/* ============================================================================
 * 3. BUILT-IN VECTOR ICON SET (Lucide-inspired crisp stroke icons)
 * ========================================================================= */

typedef enum ui_icon_id {
    UI_ICON_NONE = 0,
    UI_ICON_HOME,
    UI_ICON_LAYERS,
    UI_ICON_SLIDERS,
    UI_ICON_CHART,
    UI_ICON_TABLE,
    UI_ICON_PALETTE,
    UI_ICON_LAYOUT,
    UI_ICON_SETTINGS,
    UI_ICON_SEARCH,
    UI_ICON_PLUS,
    UI_ICON_MINUS,
    UI_ICON_CHECK,
    UI_ICON_X,
    UI_ICON_CHEVRON_DOWN,
    UI_ICON_CHEVRON_UP,
    UI_ICON_CHEVRON_LEFT,
    UI_ICON_CHEVRON_RIGHT,
    UI_ICON_ARROW_UP_RIGHT,
    UI_ICON_ARROW_DOWN_RIGHT,
    UI_ICON_SUN,
    UI_ICON_MOON,
    UI_ICON_BELL,
    UI_ICON_STAR,
    UI_ICON_HEART,
    UI_ICON_TRASH,
    UI_ICON_EDIT,
    UI_ICON_COPY,
    UI_ICON_DOWNLOAD,
    UI_ICON_UPLOAD,
    UI_ICON_FOLDER,
    UI_ICON_FILE,
    UI_ICON_CODE,
    UI_ICON_TERMINAL,
    UI_ICON_ZAP,
    UI_ICON_ROCKET,
    UI_ICON_SHIELD,
    UI_ICON_EYE,
    UI_ICON_EYE_OFF,
    UI_ICON_INFO,
    UI_ICON_ALERT,
    UI_ICON_CHECK_CIRCLE,
    UI_ICON_X_CIRCLE,
    UI_ICON_SPARKLES,
    UI_ICON_REFRESH,
    UI_ICON_USERS,
    UI_ICON_MAIL,
    UI_ICON_LOCK,
    UI_ICON_GLOBE,
    UI_ICON_INSPECT,
    UI_ICON_FILTER,
    UI_ICON_COMMAND,
    UI_ICON_COUNT
} ui_icon_id;

/* ============================================================================
 * 4. DESIGN SYSTEM & THEMING
 * ========================================================================= */

typedef enum ui_theme_preset {
    UI_THEME_LIGHT = 0,    /* Daylight — crisp architectural warm-white & indigo */
    UI_THEME_DARK,         /* Obsidian — deep studio charcoal & luminous indigo */
    UI_THEME_PAPER,        /* Atelier Paper — editorial warm linen & terracotta */
    UI_THEME_NORDIC,       /* Fjord — serene slate-navy & frost sky */
    UI_THEME_FOREST,       /* Botanical — deep moss-charcoal & emerald */
    UI_THEME_COUNT
} ui_theme_preset;

typedef struct ui_theme {
    const char *name;
    bool        is_dark;

    /* Surface elevation hierarchy */
    ui_color    bg_canvas;         /* Root app background */
    ui_color    bg_sidebar;        /* Navigation sidebar background */
    ui_color    bg_surface;        /* Card / panel surface */
    ui_color    bg_elevated;       /* Popover / dropdown / modal surface */
    ui_color    bg_subtle;         /* Muted well / secondary surface / zebra row */
    ui_color    bg_hover;          /* Subtle interactive hover fill */
    ui_color    bg_active;         /* Subtle interactive pressed fill */
    ui_color    bg_input;          /* Text field / control fill */

    /* Borders & dividers */
    ui_color    border;            /* Default hairline border */
    ui_color    border_subtle;     /* Ultra-soft divider */
    ui_color    border_strong;     /* Hover / emphasized border */

    /* Typography colors */
    ui_color    text_primary;      /* High-contrast primary text */
    ui_color    text_secondary;    /* Supporting body text */
    ui_color    text_muted;        /* Captions, placeholders, hints */
    ui_color    text_on_accent;    /* Foreground on primary accent buttons */

    /* Brand accent */
    ui_color    accent;
    ui_color    accent_hover;
    ui_color    accent_active;
    ui_color    accent_soft;       /* Translucent tinted fill */
    ui_color    accent_border;     /* Tinted subtle border */
    ui_color    focus_ring;        /* Accessible keyboard/input focus halo */
    ui_color    selection;         /* Text selection highlight */

    /* Semantic feedback colors */
    ui_color    success;
    ui_color    success_soft;
    ui_color    warning;
    ui_color    warning_soft;
    ui_color    danger;
    ui_color    danger_soft;
    ui_color    info;
    ui_color    info_soft;

    /* Chart palette (6 harmonious series colors) */
    ui_color    chart[6];

    /* Overlays & scrollbars */
    ui_color    overlay;
    ui_color    scrollbar;
    ui_color    scrollbar_hover;
    ui_color    tooltip_bg;
    ui_color    tooltip_text;

    /* Radius tokens (automatically scaled by radius_scale) */
    float       radius_scale;      /* 1.0 = default, 0.0 = sharp, 1.5 = soft/pill */
    float       radius_xs;         /* 4px */
    float       radius_sm;         /* 6px */
    float       radius_md;         /* 8px */
    float       radius_lg;         /* 12px */
    float       radius_xl;         /* 16px */

    /* Typography scale */
    float       font_size_xs;      /* 11px */
    float       font_size_sm;      /* 12.5px */
    float       font_size_base;    /* 13.5px */
    float       font_size_md;      /* 15px */
    float       font_size_lg;      /* 18px */
    float       font_size_xl;      /* 22px */
    float       font_size_2xl;     /* 28px */

    /* Elevation shadow scale */
    ui_shadow   shadow_xs;
    ui_shadow   shadow_sm;
    ui_shadow   shadow_md;
    ui_shadow   shadow_lg;
    ui_shadow   shadow_xl;
} ui_theme;

typedef struct ui_accessibility_options {
    bool  high_contrast;
    bool  reduced_motion;
    float text_scale; /* 1.0 = theme size; values outside 0.75..2.0 are clamped */
} ui_accessibility_options;

ui_theme        ui_theme_make(ui_theme_preset preset);
void            ui_theme_apply_accent(ui_theme *theme, ui_color accent);
void            ui_theme_apply_radius(ui_theme *theme, float radius_scale);
const ui_theme *ui_get_theme(void);
ui_theme       *ui_get_theme_mut(void);
void            ui_set_theme(ui_theme theme);
void            ui_set_theme_preset(ui_theme_preset preset);
void            ui_set_accessibility_options(ui_ctx *ctx, ui_accessibility_options options);
ui_accessibility_options ui_get_accessibility_options(const ui_ctx *ctx);
float           ui_r(float base_radius); /* Scale radius by active theme's radius_scale */

/* ============================================================================
 * 5. INPUT EVENTS & PLATFORM CALLBACKS
 * ========================================================================= */

typedef enum ui_mouse_button {
    UI_MOUSE_LEFT = 0,
    UI_MOUSE_RIGHT = 1,
    UI_MOUSE_MIDDLE = 2,
    UI_MOUSE_COUNT = 3
} ui_mouse_button;

typedef enum ui_key {
    UI_KEY_NONE = 0,
    UI_KEY_TAB,
    UI_KEY_ENTER,
    UI_KEY_ESCAPE,
    UI_KEY_SPACE,
    UI_KEY_BACKSPACE,
    UI_KEY_DELETE,
    UI_KEY_LEFT,
    UI_KEY_RIGHT,
    UI_KEY_UP,
    UI_KEY_DOWN,
    UI_KEY_HOME,
    UI_KEY_END,
    UI_KEY_PAGE_UP,
    UI_KEY_PAGE_DOWN,
    UI_KEY_A,
    UI_KEY_C,
    UI_KEY_K,
    UI_KEY_V,
    UI_KEY_X,
    UI_KEY_Y,
    UI_KEY_Z,
    UI_KEY_F12,
    UI_KEY_COUNT
} ui_key;

typedef enum ui_mod {
    UI_MOD_NONE  = 0,
    UI_MOD_SHIFT = 1 << 0,
    UI_MOD_CTRL  = 1 << 1,
    UI_MOD_ALT   = 1 << 2,
    UI_MOD_SUPER = 1 << 3
} ui_mod;

/* Font metrics callback: measure single-line UTF-8 slice in logical pixels */
typedef ui_vec2 (*ui_measure_text_fn)(
    const char    *text,
    size_t         len,
    ui_font_family family,
    float          font_size,
    ui_font_weight weight,
    void          *user_data
);

/* Optional clipboard callbacks */
typedef const char *(*ui_clipboard_get_fn)(void *user_data);
typedef void        (*ui_clipboard_set_fn)(const char *text, void *user_data);

/* Optional UI feedback bridge: applications may synthesize sounds and/or haptics. */
typedef enum ui_feedback_event {
    UI_FEEDBACK_HOVER = 0,
    UI_FEEDBACK_FOCUS,
    UI_FEEDBACK_PRESS,
    UI_FEEDBACK_ACTIVATE,
    UI_FEEDBACK_VALUE_CHANGE,
    UI_FEEDBACK_MENU_OPEN,
    UI_FEEDBACK_DRAG_START,
    UI_FEEDBACK_DRAG_DROP,
    UI_FEEDBACK_ERROR,
    UI_FEEDBACK_EVENT_COUNT
} ui_feedback_event;

typedef void (*ui_feedback_fn)(ui_ctx *ctx, ui_feedback_event event,
                               float intensity_01, void *user_data);

/* Multi-Touch & Gesture Recognition (pinch-to-zoom, two-finger twist, pan & kinetic flick) */
#define UI_MAX_TOUCH_POINTS  10
#define UI_MAX_DROPPED_FILES 16

typedef enum ui_touch_phase {
    UI_TOUCH_DOWN = 0,
    UI_TOUCH_MOVE,
    UI_TOUCH_UP,
    UI_TOUCH_CANCEL
} ui_touch_phase;

typedef struct ui_gesture {
    int      active_touches;   /* Number of fingers currently touching */
    bool     tapped;           /* Quick single-finger tap completed this frame */
    bool     long_pressed;     /* Single finger held steady >= 0.48s this frame */
    bool     panning;          /* Single/multi-finger drag active */
    bool     pinching;         /* Two-finger pinch/twist active */
    bool     flicked;          /* High-velocity finger release triggered kinetic flick */
    ui_vec2  center;           /* Current gesture centroid in logical px */
    ui_vec2  pan_delta;        /* Frame centroid delta in logical px */
    ui_vec2  velocity;         /* Smoothed finger velocity in logical px/sec */
    float    pinch_scale;      /* Cumulative pinch ratio since 2-finger start (1.0 = neutral) */
    float    pinch_delta;      /* Per-frame multiplicative scale delta (1.0 = no change) */
    float    rotate_delta;     /* Per-frame 2-finger twist delta in radians */
} ui_gesture;

/* Input feed functions (call between frames from your platform event loop) */
void ui_input_mouse_move(ui_ctx *ctx, float x, float y);
void ui_input_mouse_button(ui_ctx *ctx, ui_mouse_button btn, bool down);
void ui_input_scroll(ui_ctx *ctx, float dx, float dy);
void ui_input_key(ui_ctx *ctx, ui_key key, bool down, uint32_t mods);
void ui_input_text(ui_ctx *ctx, const char *utf8);
/* IME lifecycle: preedit is temporary UTF-8 text; cursor/selection are byte offsets.
   Commit replaces the selection that was active when preedit began; cancel discards it. */
void ui_input_ime_preedit(ui_ctx *ctx, const char *utf8,
                          size_t cursor_byte, size_t selection_len_bytes);
void ui_input_ime_commit(ui_ctx *ctx, const char *utf8);
void ui_input_ime_cancel(ui_ctx *ctx);
/* Last focused editor caret rectangle in logical viewport coordinates, for native IME UI. */
bool ui_text_input_caret_rect(const ui_ctx *ctx, ui_rect *out_rect);
void ui_input_modifiers(ui_ctx *ctx, uint32_t mods);
void ui_input_touch(ui_ctx *ctx, int64_t touch_id, ui_touch_phase phase, float x, float y);
void ui_input_pinch(ui_ctx *ctx, float cx, float cy, float scale_delta, float rotate_delta_rad);
void ui_input_drag_hover(ui_ctx *ctx, bool active, float x, float y);
void ui_input_drop_file(ui_ctx *ctx, const char *path, float x, float y);

/* ============================================================================
 * 6. IMAGES, TEXTURES, SPRITE ATLAS & BACKEND-AGNOSTIC 2D COMMAND STREAM
 * ========================================================================= */

typedef uint32_t ui_image_id;  /* 0 = invalid / null image handle */

typedef enum ui_image_flags {
    UI_IMG_DEFAULT       = 0,          /* Bilinear filtering, straight RGBA8 */
    UI_IMG_NEAREST       = 1 << 0,     /* Crisp pixel-art nearest-neighbor sampling */
    UI_IMG_PREMULTIPLIED = 1 << 1,     /* Source RGBA8 is already premultiplied */
    UI_IMG_REPEAT        = 1 << 2      /* Tile texture UVs instead of clamping */
} ui_image_flags;

typedef enum ui_object_fit {
    UI_FIT_FILL = 0,       /* Stretch to fill destination box */
    UI_FIT_CONTAIN,        /* Scale uniformly to fit inside box (letterbox) */
    UI_FIT_COVER,          /* Scale uniformly to cover box (center crop) */
    UI_FIT_NONE,           /* Render at 1:1 intrinsic texel size, centered */
    UI_FIT_SCALE_DOWN      /* Like CONTAIN, but never scale above 1.0x */
} ui_object_fit;

/* Normalized texture coordinate sub-rectangle (0..1) */
typedef struct ui_uv_rect {
    float u0, v0, u1, v1;
} ui_uv_rect;

#define UI_UV_FULL ((ui_uv_rect){ 0.0f, 0.0f, 1.0f, 1.0f })

/* Nine-slice border inset specification (top/right/bottom/left in source texels) */
typedef struct ui_9slice {
    ui_edges slice;        /* Inset widths in source image pixels */
    float    border_scale; /* Destination border scale multiplier (0 = 1.0x) */
} ui_9slice;

#define UI_9SLICE_ALL(px)          ((ui_9slice){ UI_PAD_ALL(px), 1.0f })
#define UI_9SLICE(t, r, b, l, sc)  ((ui_9slice){ UI_PAD4(t, r, b, l), (sc) })

typedef struct ui_image_info_t {
    uint16_t       width;
    uint16_t       height;
    uint32_t       flags;
    uint32_t       generation;
    const uint8_t *pixels; /* RGBA8 pixel buffer (width * height * 4 bytes) */
} ui_image_info_t;

typedef enum ui_cmd_type {
    UI_CMD_CLIP_PUSH = 1,
    UI_CMD_CLIP_POP,
    UI_CMD_SHADOW,
    UI_CMD_INSET_SHADOW,       /* Inner cavity box-shadow clipped inside rounded rect */
    UI_CMD_BACKDROP_BLUR,      /* CSS backdrop-filter: blur() + saturate() frosted glass */
    UI_CMD_BLEND_MODE,         /* Set active compositing blend mode (UI_BLEND_*) */
    UI_CMD_RECT,
    UI_CMD_BORDER,
    UI_CMD_TEXT,
    UI_CMD_LINE,
    UI_CMD_ARC,
    UI_CMD_PATH,
    UI_CMD_IMAGE,              /* Raster texture, sprite atlas region, or 9-slice frame */
    UI_CMD_CUSTOM,
    UI_CMD_TRANSFORM_PUSH,     /* 2D scale + rotation around pivot (origin_x, origin_y) */
    UI_CMD_TRANSFORM_POP,
    UI_CMD_CLIP_PATH           /* Arbitrary vector Bezier path clip (popped via UI_CMD_CLIP_POP) */
} ui_cmd_type;

typedef enum ui_path_op_type {
    UI_PATH_MOVE = 0,
    UI_PATH_LINE = 1,
    UI_PATH_CUBIC = 2,
    UI_PATH_CLOSE = 3
} ui_path_op_type;

typedef struct ui_path_op {
    ui_path_op_type op;
    float           x1, y1;  /* Control point 1 (cubic) or target (move/line) */
    float           x2, y2;  /* Control point 2 (cubic) */
    float           x, y;    /* Endpoint (cubic) */
} ui_path_op;

typedef enum ui_line_cap {
    UI_CAP_ROUND = 0,
    UI_CAP_BUTT,
    UI_CAP_SQUARE
} ui_line_cap;

typedef void (*ui_custom_draw_fn)(ui_rect rect, void *user_data);

typedef struct ui_cmd {
    ui_cmd_type type;
    ui_rect     rect;
    ui_corners  radius;
    ui_color    color;

    union {
        struct {
            float    offset_x, offset_y;
            float    blur, spread;
        } shadow;

        struct {
            float blur;             /* Blur sigma/radius in logical px */
            float saturate;         /* Color saturation factor (1.0 = unchanged, >1 = vibrant) */
            float refraction;       /* Radial edge displacement in logical px */
        } backdrop;

        struct {
            ui_blend_mode mode;
        } blend;

        struct {
            ui_gradient gradient;
        } rect_fill;

        struct {
            ui_border border;
            ui_dash   dash;
        } border;

        struct {
            const char    *str;    /* Arena-allocated UTF-8 slice (also NUL-terminated) */
            uint32_t       len;
            ui_font_family family;
            float          size;
            ui_font_weight weight;
            float          letter_spacing; /* Extra logical px between UTF-8 glyphs */
            bool           italic;
        } text;

        struct {
            float       x0, y0, x1, y1;
            float       width;
            ui_line_cap cap;
            ui_dash     dash;
        } line;

        struct {
            float   cx, cy, r;
            float   a0, a1;        /* Radians */
            float   width;         /* 0 = solid pie/circle fill; >0 = stroked arc */
            bool    round_cap;
            ui_dash dash;
        } arc;

        struct {
            const ui_path_op *ops;
            uint32_t          op_count;
            float             stroke_width;
            bool              filled;
            ui_gradient       gradient;
            ui_rect           grad_bounds;
            ui_line_cap       cap;
            ui_dash           dash;
        } path;

        struct {
            float origin_x, origin_y;
            float scale;
            float rotate_rad;
        } xform;

        struct {
            ui_image_id    image_id;
            const uint8_t *pixels;     /* RGBA8 source pixels for zero-lookup backend upload */
            uint16_t       tex_w;
            uint16_t       tex_h;
            uint32_t       generation; /* Increments when pixels mutate (GPU texture cache key) */
            uint32_t       flags;      /* ui_image_flags */
            ui_uv_rect     uv;         /* Normalized [0..1] source UV rectangle */
            ui_9slice      nine;       /* Active when is_9slice == true */
            bool           is_9slice;
        } image;

        struct {
            ui_custom_draw_fn fn;
            void             *user_data;
        } custom;
    } u;
} ui_cmd;

typedef struct ui_cmd_list {
    const ui_cmd *items;
    uint32_t      count;
} ui_cmd_list;

/* ============================================================================
 * 7. CONTEXT LIFECYCLE, STATS & INSPECTOR
 * ========================================================================= */

typedef struct ui_config {
    size_t              frame_arena_size;  /* Default: 2 MB if 0 */
    uint32_t            max_nodes;         /* Default: 4096 if 0 */
    uint32_t            max_cmds;          /* Default: 8192 if 0 */
    uint32_t            max_widgets;       /* Default: 2048 if 0 */
    uint32_t            max_images;        /* Default: 256 if 0 */
    ui_measure_text_fn  measure_text;      /* Optional (built-in fallback metrics if NULL) */
    ui_clipboard_get_fn clipboard_get;
    ui_clipboard_set_fn clipboard_set;
    void               *user_data;
    ui_feedback_fn      feedback;           /* Optional hover/click/value-change audio or haptics hook */
    void               *feedback_user_data; /* Separate from text/clipboard user_data */
    ui_accessibility_options accessibility;
    ui_theme_preset     theme;
} ui_config;

typedef struct ui_stats {
    uint32_t node_count;
    uint32_t cmd_count;
    uint32_t widget_state_count;
    size_t   arena_used;
    size_t   arena_capacity;
    float    viewport_w;
    float    viewport_h;
    float    dt;
    uint64_t frame_index;
} ui_stats;

/* Calculate exact bytes required for zero-malloc fixed-buffer creation */
size_t      ui_memory_size(const ui_config *cfg);
ui_ctx     *ui_create_in_memory(void *buffer, size_t buffer_size, const ui_config *cfg);

#ifndef VELLUM_FREESTANDING
ui_ctx     *ui_create(const ui_config *cfg);
void        ui_destroy(ui_ctx *ctx);
#endif

void        ui_set_context(ui_ctx *ctx);
ui_ctx     *ui_get_context(void);

/* Feedback callback can be replaced at runtime. Emit custom semantic events from app code. */
void        ui_set_feedback_callback(ui_ctx *ctx, ui_feedback_fn callback, void *user_data);
void        ui_feedback_emit(ui_ctx *ctx, ui_feedback_event event, float intensity_01);

void        ui_begin_frame(ui_ctx *ctx, float viewport_w, float viewport_h, float dt);
ui_cmd_list ui_end_frame(ui_ctx *ctx);

ui_cursor   ui_get_cursor(const ui_ctx *ctx);
ui_stats    ui_get_stats(const ui_ctx *ctx);
bool        ui_wants_keyboard(const ui_ctx *ctx);

/* Semantic accessibility snapshot for native UIA/AT-SPI/NSAccessibility and DOM bridges.
   Snapshot strings and node indices remain valid until the next ui_begin_frame(). */
uint32_t    ui_accessibility_node_count(const ui_ctx *ctx);
bool        ui_accessibility_node_at(const ui_ctx *ctx, uint32_t accessible_index,
                                     ui_accessible_node *out_node);
bool        ui_accessibility_find(const ui_ctx *ctx, ui_id id, ui_accessible_node *out_node);
/* Annotates the most recently completed builder node; use for custom widget semantics. */
void        ui_accessibility_set_last(ui_accessible_semantics semantics);
void        ui_accessibility_set(ui_ctx *ctx, ui_id id, ui_accessible_semantics semantics);
/* Host-driven actions are queued for the next frame. Focus is immediate; activation and
   range actions are consumed by the corresponding widget while it is built. */
bool        ui_accessibility_focus(ui_ctx *ctx, ui_id id);
bool        ui_accessibility_perform_action(ui_ctx *ctx, ui_id id,
                                            ui_accessible_action action, float value);
/* Queue replacement text for an editable textbox, searchbox, textarea or date/time editor.
   Returns false when the ID is not an editable text control or UTF-8 exceeds 4095 bytes. */
bool        ui_accessibility_set_text(ui_ctx *ctx, ui_id id, const char *utf8);

ui_vec2     ui_mouse_pos(void);
bool        ui_key_pressed(ui_key key);
uint32_t    ui_modifiers(void);

/* Multi-touch gesture & OS file drag-and-drop queries (valid for current frame) */
ui_gesture          ui_get_gesture(void);
ui_gesture          ui_gesture_in_rect(ui_rect rect);
bool                ui_is_drag_hovering(void);
ui_vec2             ui_drag_hover_pos(void);
const char *const  *ui_dropped_files(int *out_count);
const char *const  *ui_dropped_files_in_rect(ui_rect rect, int *out_count);

/* Exact inverse-transform hit-test (supports nested rotate_deg + scale + rounded corners) */
bool                ui_point_in_node(ui_id id, float x, float y);
bool                ui_point_in_node_str(const char *id, float x, float y);

/* Core RGBA8 image/texture registry (freestanding-safe; caller owns pixels if borrow=true) */
ui_image_id ui_image_register(ui_ctx *ctx, const uint8_t *rgba8, uint16_t w, uint16_t h,
                              uint32_t flags, bool borrow_pixels);
bool        ui_image_update(ui_ctx *ctx, ui_image_id id, const uint8_t *rgba8, uint16_t w, uint16_t h);
void        ui_image_unregister(ui_ctx *ctx, ui_image_id id);
bool        ui_image_info(const ui_ctx *ctx, ui_image_id id, ui_image_info_t *out_info);

/* Skyline Bin-Packing Sprite Atlas (packs icons/sprites into a single GPU/CPU texture) */
typedef struct ui_atlas ui_atlas;
typedef int32_t         ui_sprite_id; /* -1 on failure */

#ifndef VELLUM_FREESTANDING
ui_atlas    *ui_atlas_create(ui_ctx *ctx, uint16_t width, uint16_t height, uint32_t flags);
void         ui_atlas_destroy(ui_atlas *atlas);
ui_sprite_id ui_atlas_add_rgba(ui_atlas *atlas, const uint8_t *rgba8, uint16_t w, uint16_t h);
ui_image_id  ui_atlas_image(const ui_atlas *atlas);
ui_uv_rect   ui_atlas_uv(const ui_atlas *atlas, ui_sprite_id sprite);
ui_vec2      ui_atlas_sprite_size(const ui_atlas *atlas, ui_sprite_id sprite);
int          ui_atlas_sprite_count(const ui_atlas *atlas);
float        ui_atlas_occupancy(const ui_atlas *atlas);
#endif

/* Built-in CSS Flexbox Box-Model DevTools Inspector */
void        ui_set_inspector(ui_ctx *ctx, bool enabled);
bool        ui_get_inspector(const ui_ctx *ctx);
void        ui_toggle_inspector(ui_ctx *ctx);

/* Clipboard helper for application code */
void        ui_set_clipboard(const char *text);
const char *ui_get_clipboard(void);

/* Frame-arena string formatting (zero-malloc, valid for current frame) */
const char *ui_fmt(const char *fmt, ...);
const char *ui_vfmt(const char *fmt, va_list ap);
void       *ui_frame_alloc(size_t size, size_t align);

/* ============================================================================
 * 8. ANIMATION ENGINE (Springs, Easing & Retained Transitions)
 * ========================================================================= */

typedef enum ui_ease {
    UI_EASE_LINEAR = 0,
    UI_EASE_OUT_CUBIC,
    UI_EASE_IN_OUT_CUBIC,
    UI_EASE_OUT_EXPO,
    UI_EASE_OUT_BACK
} ui_ease;

float    ui_ease_eval(ui_ease ease, float t);
float    ui_animate(const char *id, float target, float duration_sec);
float    ui_spring(const char *id, float target, float stiffness, float damping);
ui_color ui_animate_color(const char *id, ui_color target, float duration_sec);
float    ui_time(void);

/* ============================================================================
 * 9. ID STACK & DECLARATIVE LAYOUT PRIMITIVES
 * ========================================================================= */

ui_id       ui_hash_id(const char *str);
void        ui_push_id(const char *str);
void        ui_push_id_int(int index);
void        ui_pop_id(void);

ui_response ui_box_begin(const ui_box_desc *desc);
ui_response ui_row_begin(const ui_box_desc *desc);
ui_response ui_col_begin(const ui_box_desc *desc);
ui_response ui_grid_begin(const ui_box_desc *desc);
ui_response ui_grid_cols_begin(uint8_t equal_cols, const ui_box_desc *desc);
void        ui_box_end(void);

ui_response ui_scroll_begin(const char *id, const ui_box_desc *desc);
void        ui_scroll_end(void);
void        ui_scroll_set(const char *id, float scroll_y);
float       ui_scroll_get(const char *id);

typedef struct ui_virtual_range {
    int   first;         /* First visible item index (inclusive) */
    int   end;           /* One past the last item index (exclusive) */
    int   item_count;
    float item_height;
    bool  active;        /* True when the matching ui_virtual_list_end() is required */
} ui_virtual_range;

/* Fixed-height viewport; build only [range.first, range.end), then always call end(). */
ui_virtual_range ui_virtual_list_begin(const char *id, int item_count,
                                        float item_height, float viewport_height);
void              ui_virtual_list_end(ui_virtual_range range);

void        ui_spacer(void);             /* Flex-grow 1 invisible spacer */
void        ui_gap_box(float px);        /* Fixed pixel spacing node */
void        ui_divider(void);            /* Horizontal 1px border rule */
void        ui_vdivider(float height);   /* Vertical 1px border rule */
void        ui_divider_label(const char *label);

/* Lookup a node's resolved rect from the last completed layout pass */
ui_rect     ui_lookup_rect(ui_id id);
ui_rect     ui_lookup_rect_str(const char *id);

/* Declarative scoped layout macros — standard ISO C99, reads like HTML/CSS */
#define UI_BOX(...) \
    for (int UI_CAT(_ui_b_, __LINE__) = (ui_box_begin(&(ui_box_desc){ __VA_ARGS__ }), 0); \
         !UI_CAT(_ui_b_, __LINE__); UI_CAT(_ui_b_, __LINE__) = 1, ui_box_end())

#define UI_ROW(...) \
    for (int UI_CAT(_ui_r_, __LINE__) = (ui_row_begin(&(ui_box_desc){ __VA_ARGS__ }), 0); \
         !UI_CAT(_ui_r_, __LINE__); UI_CAT(_ui_r_, __LINE__) = 1, ui_box_end())

#define UI_COL(...) \
    for (int UI_CAT(_ui_c_, __LINE__) = (ui_col_begin(&(ui_box_desc){ __VA_ARGS__ }), 0); \
         !UI_CAT(_ui_c_, __LINE__); UI_CAT(_ui_c_, __LINE__) = 1, ui_box_end())

/* CSS Grid shorthand: UI_GRID(3, .gap = 12) => grid-template-columns: repeat(3, 1fr) */
#define UI_GRID(cols_n, ...) \
    for (int UI_CAT(_ui_g_, __LINE__) = (ui_grid_cols_begin((uint8_t)(cols_n), &(ui_box_desc){ __VA_ARGS__ }), 0); \
         !UI_CAT(_ui_g_, __LINE__); UI_CAT(_ui_g_, __LINE__) = 1, ui_box_end())

/* Explicit track CSS Grid: UI_GRID_EX(.grid_col_count=3, .grid_cols={UI_GRID_PX(180), UI_FR(1), UI_FR(2)}) */
#define UI_GRID_EX(...) \
    for (int UI_CAT(_ui_gx_, __LINE__) = (ui_grid_begin(&(ui_box_desc){ __VA_ARGS__ }), 0); \
         !UI_CAT(_ui_gx_, __LINE__); UI_CAT(_ui_gx_, __LINE__) = 1, ui_box_end())

#define UI_SCROLL(id_str, ...) \
    for (int UI_CAT(_ui_s_, __LINE__) = (ui_scroll_begin((id_str), &(ui_box_desc){ __VA_ARGS__ }), 0); \
         !UI_CAT(_ui_s_, __LINE__); UI_CAT(_ui_s_, __LINE__) = 1, ui_scroll_end())

#define UI_ID_SCOPE(id_str) \
    for (int UI_CAT(_ui_i_, __LINE__) = (ui_push_id(id_str), 0); \
         !UI_CAT(_ui_i_, __LINE__); UI_CAT(_ui_i_, __LINE__) = 1, ui_pop_id())

#define UI_ID_INDEX(idx) \
    for (int UI_CAT(_ui_n_, __LINE__) = (ui_push_id_int(idx), 0); \
         !UI_CAT(_ui_n_, __LINE__); UI_CAT(_ui_n_, __LINE__) = 1, ui_pop_id())

/* Styled surface card shorthand */
#define UI_CARD(...) \
    for (int UI_CAT(_ui_k_, __LINE__) = (ui_card_begin(&(ui_box_desc){ __VA_ARGS__ }), 0); \
         !UI_CAT(_ui_k_, __LINE__); UI_CAT(_ui_k_, __LINE__) = 1, ui_box_end())

ui_response ui_card_begin(const ui_box_desc *overrides);

/* ============================================================================
 * 10. TYPOGRAPHY & ICON WIDGETS
 * ========================================================================= */

typedef struct ui_text_desc {
    const char    *text;
    ui_font_family family;
    float          size;
    ui_font_weight weight;
    float          line_height;     /* Multiplier, default 1.42 */
    float          letter_spacing;  /* CSS letter-spacing in logical px (default 0) */
    ui_color       color;
    ui_text_align  align;
    ui_text_wrap   wrap;
    bool           italic;
    ui_size        width;
} ui_text_desc;

/* Measure a UTF-8 string width/height using the active font engine (incl. letter_spacing) */
ui_vec2 ui_measure_text_ex(const char *text, ui_font_family family, float size,
                           ui_font_weight weight, float letter_spacing);

void ui_text_opt(const ui_text_desc *desc);
#define ui_text_ex(str, ...) ui_text_opt(&(ui_text_desc){ .text = (str), __VA_ARGS__ })
/* Single-line static text with mouse/keyboard selection and Ctrl/Cmd+C support. */
void ui_text_selectable(const char *id, const char *text);

void ui_text(const char *text);
void ui_text_muted(const char *text);
void ui_text_small(const char *text, ui_color color);
void ui_h1(const char *text);
void ui_h2(const char *text);
void ui_h3(const char *text);
void ui_h4(const char *text);
void ui_label(const char *text);
void ui_code(const char *text);       /* Inline monospace pill */
void ui_kbd(const char *shortcut);    /* Keyboard shortcut keycap */
void ui_icon(ui_icon_id icon, float size, ui_color color);

/* ============================================================================
 * 11. INTERACTIVE WIDGET SUITE
 * ========================================================================= */

/* --- Buttons --- */
typedef enum ui_btn_variant {
    UI_BTN_PRIMARY = 0,
    UI_BTN_SECONDARY,
    UI_BTN_OUTLINE,
    UI_BTN_GHOST,
    UI_BTN_SOFT,
    UI_BTN_DANGER
} ui_btn_variant;

typedef enum ui_size_preset {
    UI_SZ_MD = 0,
    UI_SZ_SM,
    UI_SZ_LG
} ui_size_preset;

typedef struct ui_button_desc {
    const char    *id;
    const char    *label;
    ui_btn_variant variant;
    ui_size_preset size;
    ui_icon_id     icon;
    ui_icon_id     trailing_icon;
    bool           full_width;
    bool           loading;
    bool           disabled;
    const char    *tooltip;
} ui_button_desc;

bool ui_button(const char *label);
bool ui_button_opt(const ui_button_desc *desc);
bool ui_icon_button(const char *id, ui_icon_id icon, ui_btn_variant variant, const char *tooltip);

#define ui_button_ex(label_str, ...) \
    ui_button_opt(&(ui_button_desc){ .label = (label_str), __VA_ARGS__ })

/* --- Badges, Tags & Avatars --- */
typedef enum ui_variant {
    UI_VAR_NEUTRAL = 0,
    UI_VAR_PRIMARY,
    UI_VAR_SUCCESS,
    UI_VAR_WARNING,
    UI_VAR_DANGER,
    UI_VAR_INFO,
    UI_VAR_OUTLINE
} ui_variant;

void ui_badge(const char *text, ui_variant variant);
void ui_status_badge(const char *text, ui_variant variant); /* Badge with colored status dot */
bool ui_tag(const char *id, const char *label, ui_variant variant, bool dismissible);
void ui_avatar(const char *initials, float size, ui_color bg, int status /* 0=none,1=online,2=busy,3=away */);
bool ui_color_swatch(const char *id, ui_color color, float size, bool selected);

/* --- Text Inputs & Multiline Textarea --- */
typedef struct ui_input_desc {
    const char *id;
    char       *buf;
    size_t      cap;
    const char *placeholder;
    const char *accessible_name;        /* Screen-reader label when no visible label is adjacent */
    const char *accessible_description;
    ui_icon_id  icon;
    bool        password;
    bool        clearable;
    bool        disabled;
    bool        invalid;
    bool        monospace;
    bool        auto_focus;
    ui_size     width;          /* Default: UI_FILL */
    float       height;         /* For textarea; default 96 */
} ui_input_desc;

ui_response ui_input_opt(const ui_input_desc *desc);
ui_response ui_input(const char *id, char *buf, size_t cap, const char *placeholder);
ui_response ui_textarea_opt(const ui_input_desc *desc);
ui_response ui_textarea(const char *id, char *buf, size_t cap, const char *placeholder, float height);

#define ui_input_ex(id_s, buf_p, cap_n, ...) \
    ui_input_opt(&(ui_input_desc){ .id = (id_s), .buf = (buf_p), .cap = (cap_n), __VA_ARGS__ })

/* --- Toggles, Checkboxes, Radios --- */
bool ui_checkbox(const char *id, const char *label, bool *checked);
bool ui_switch(const char *id, const char *label, bool *on);
bool ui_switch_card(const char *id, const char *title, const char *subtitle, bool *on);
bool ui_radio(const char *id, const char *label, int *value, int option_value);

/* --- Sliders & Steppers --- */
typedef struct ui_slider_desc {
    const char *id;
    const char *label;
    float      *value;
    float       min;
    float       max;
    float       step;           /* 0 = continuous */
    const char *fmt;            /* Value format e.g. "%.0f%%", default "%.1f" */
    bool        hide_value;
    bool        disabled;
    ui_size     width;          /* Default: UI_FILL */
} ui_slider_desc;

bool ui_slider_opt(const ui_slider_desc *desc);
bool ui_slider(const char *id, float *value, float min, float max);
bool ui_range_slider(const char *id, float *low, float *high, float min, float max, const char *fmt);
bool ui_stepper(const char *id, int *value, int min, int max, int step);

#define ui_slider_ex(id_s, val_p, min_v, max_v, ...) \
    ui_slider_opt(&(ui_slider_desc){ .id = (id_s), .value = (val_p), .min = (min_v), .max = (max_v), __VA_ARGS__ })

/* --- Select Dropdown (Floating z-indexed popover) --- */
typedef struct ui_select_desc {
    const char        *id;
    int               *selected;
    const char *const *items;
    int                count;
    const char        *placeholder;
    const char        *accessible_name;
    ui_icon_id         icon;
    ui_size            width;   /* Default: UI_FILL */
    bool               disabled;
} ui_select_desc;

bool ui_select_opt(const ui_select_desc *desc);
bool ui_select(const char *id, int *selected, const char *const *items, int count);

#define ui_select_ex(id_s, sel_p, items_p, cnt_n, ...) \
    ui_select_opt(&(ui_select_desc){ .id = (id_s), .selected = (sel_p), .items = (items_p), .count = (cnt_n), __VA_ARGS__ })

/* --- Navigation: Tabs, Sidebar Items, Breadcrumbs, Accordion, Tree --- */
typedef enum ui_tab_style {
    UI_TABS_SEGMENTED = 0,     /* Pill container with sliding elevated active indicator */
    UI_TABS_UNDERLINE          /* Clean border bar with sliding accent bottom indicator */
} ui_tab_style;

bool ui_tabs(const char *id, int *active, const char *const *labels, int count, ui_tab_style style);
bool ui_sidebar_item(const char *id, ui_icon_id icon, const char *label, bool active, const char *badge);
int  ui_breadcrumb(const char *const *items, int count); /* Returns clicked index or -1 */

bool ui_accordion_begin(const char *id, const char *title, bool *open);
void ui_accordion_end(void);

bool ui_tree_node(const char *id, const char *label, ui_icon_id icon, int depth, bool is_leaf, bool *open, bool selected);

/* --- Progress, Feedback & Overlays --- */
void ui_progress(const char *id, float value_01, float height, ui_color color);
void ui_progress_ring(const char *id, float value_01, float diameter, float thickness, ui_color color, const char *center_text);
void ui_spinner(float size, ui_color color);
void ui_alert(ui_variant variant, const char *title, const char *message);

/* Attach a floating hover tooltip to the most recently added widget/box */
void ui_tooltip(const char *text);

/* Floating Modal Dialog with animated scrim & Escape/backdrop dismiss */
typedef struct ui_modal_desc {
    const char *id;
    bool       *open;
    const char *title;
    const char *subtitle;
    float       width;          /* Default: 460 */
} ui_modal_desc;

bool ui_modal_begin(const ui_modal_desc *desc);
void ui_modal_end(void);

#define UI_MODAL(id_s, open_p, ...) \
    for (int UI_CAT(_ui_m_, __LINE__) = ui_modal_begin(&(ui_modal_desc){ .id = (id_s), .open = (open_p), __VA_ARGS__ }) ? 0 : 2; \
         UI_CAT(_ui_m_, __LINE__) == 0; \
         UI_CAT(_ui_m_, __LINE__) = 1, ui_modal_end())

/* Stacked animated Toast Notifications */
void ui_toast(ui_variant variant, const char *title, const char *message);

/* Linear/Raycast-style Ctrl+K Fuzzy Command Palette */
typedef struct ui_cmd_action {
    const char *label;
    const char *category;
    const char *shortcut;
    ui_icon_id  icon;
} ui_cmd_action;

/* Returns index of triggered action (0..count-1) or -1 */
int ui_command_palette(const char *id, bool *open, const ui_cmd_action *actions, int count);

/* --- Structured Sortable Data Table --- */
typedef struct ui_table_col {
    const char *title;
    ui_size     width;
    bool        sortable;
    ui_align    align;
} ui_table_col;

void ui_table_begin(const char *id, const ui_table_col *cols, int col_count);
/* Emits header row; updates *sort_col and *sort_asc if user clicks a sortable header; returns true if changed */
bool ui_table_header(int *sort_col, bool *sort_asc);
bool ui_table_row_begin(int row_index, bool selected);
void ui_table_cell_begin(int col_index);
void ui_table_cell_end(void);
void ui_table_row_end(void);
void ui_table_end(void);

#define UI_TABLE_CELL(col_idx) \
    for (int UI_CAT(_ui_tc_, __LINE__) = (ui_table_cell_begin(col_idx), 0); \
         !UI_CAT(_ui_tc_, __LINE__); UI_CAT(_ui_tc_, __LINE__) = 1, ui_table_cell_end())

/* --- Images, Sprites, Nine-Slice Panels & OS File Drop Zones --- */
typedef struct ui_image_desc {
    const char   *id;
    ui_image_id   image;
    ui_size       width;        /* Default: intrinsic width (or UI_FILL) */
    ui_size       height;       /* Default: intrinsic height (or aspect-computed) */
    float         aspect_ratio; /* Optional CSS aspect-ratio override */
    ui_object_fit fit;          /* FILL, CONTAIN, COVER, NONE, SCALE_DOWN */
    ui_uv_rect    uv;           /* Optional sub-rect (zero = UI_UV_FULL) */
    ui_corners    radius;       /* Rounded corner mask */
    ui_border     border;       /* Optional crisp frame border */
    ui_shadow     shadow;       /* Optional drop shadow */
    ui_color      tint;         /* Multiplicative RGBA tint (zero = UI_COLOR_WHITE) */
    ui_blend_mode blend_mode;   /* Optional mix-blend-mode */
    float         rotate_deg;   /* Optional 2D rotation */
    float         scale;        /* Optional 2D scale */
    const char   *alt;          /* Screen-reader alternative text */
    const char   *tooltip;
} ui_image_desc;

ui_response ui_image_opt(const ui_image_desc *desc);
ui_response ui_image(ui_image_id image, ui_size width, ui_size height, ui_object_fit fit);
ui_response ui_image_9slice(ui_image_id image, ui_9slice nine, ui_size width, ui_size height, ui_color tint);

#define ui_image_ex(img_id, ...) \
    ui_image_opt(&(ui_image_desc){ .image = (img_id), __VA_ARGS__ })

#ifndef VELLUM_FREESTANDING
ui_response ui_sprite(const ui_atlas *atlas, ui_sprite_id sprite, ui_size width, ui_size height, ui_color tint);
#endif

/* Interactive dashed drag-and-drop file target; returns dropped file count on this zone */
int ui_drop_zone(const char *id, ui_size width, ui_size height,
                 const char *title, const char *subtitle, const char *const **out_files);

/* ============================================================================
 * 12. CUSTOM 2D VECTOR CANVAS & DATA VISUALIZATION
 * ========================================================================= */

typedef struct ui_canvas {
    ui_id   id;
    ui_rect rect;
    ui_vec2 mouse;
    bool    hovered;
    bool    held;
    bool    pressed;
    bool    clicked;
    float   hover_t;
    float   active_t;
} ui_canvas;

ui_canvas ui_canvas_begin(const char *id, ui_size width, ui_size height);
ui_canvas ui_canvas_begin_ex(const char *id, ui_size width, ui_size height, bool clip, ui_cursor cursor);
void      ui_canvas_end(void);

void ui_canvas_rect(ui_rect rect, ui_corners radius, ui_color color);
void ui_canvas_rect_grad(ui_rect rect, ui_corners radius, ui_gradient grad);
void ui_canvas_border(ui_rect rect, ui_corners radius, float width, ui_color color);
void ui_canvas_shadow(ui_rect rect, ui_corners radius, ui_shadow shadow);
void ui_canvas_inset_shadow(ui_rect rect, ui_corners radius, ui_inset_shadow shadow);
void ui_canvas_backdrop_blur(ui_rect rect, ui_corners radius, float blur_px, float saturate, ui_color tint);
void ui_canvas_backdrop_blur_ex(ui_rect rect, ui_corners radius, float blur_px,
                                float saturate, float refraction_px, ui_color tint);
void ui_canvas_blend_push(ui_blend_mode mode);
void ui_canvas_blend_pop(void);
void ui_canvas_glow(float cx, float cy, float radius, ui_color color);
void ui_canvas_border_dashed(ui_rect rect, ui_corners radius, float width, ui_color color, ui_dash dash);
void ui_canvas_line(float x0, float y0, float x1, float y1, float width, ui_color color);
void ui_canvas_line_dashed(float x0, float y0, float x1, float y1, float width, ui_color color, ui_dash dash);
void ui_canvas_circle(float cx, float cy, float r, ui_color fill, float stroke_w, ui_color stroke);
void ui_canvas_arc(float cx, float cy, float r, float a0, float a1, float width, ui_color color, bool round_cap);
void ui_canvas_arc_dashed(float cx, float cy, float r, float a0, float a1, float width,
                          ui_color color, bool round_cap, ui_dash dash);
void ui_canvas_path(const ui_path_op *ops, uint32_t count, float stroke_w, ui_color color, bool filled);
void ui_canvas_path_dashed(const ui_path_op *ops, uint32_t count, float stroke_w,
                           ui_color color, ui_line_cap cap, ui_dash dash);
void ui_canvas_path_grad(const ui_path_op *ops, uint32_t count, ui_gradient grad, ui_rect bounds);
float ui_path_length(const ui_path_op *ops, uint32_t count); /* Exact polyline/Bezier arc length for dashoffset */
void ui_canvas_image(ui_image_id image, ui_rect rect, ui_corners radius, ui_color tint);
void ui_canvas_image_uv(ui_image_id image, ui_rect rect, ui_uv_rect uv, ui_corners radius, ui_color tint);
void ui_canvas_image_9slice(ui_image_id image, ui_rect rect, ui_9slice nine, ui_color tint);
void ui_canvas_clip_rect(ui_rect rect, ui_corners radius);
void ui_canvas_clip_path(const ui_path_op *ops, uint32_t count);
void ui_canvas_clip_pop(void);
void ui_canvas_transform_push(float origin_x, float origin_y, float scale, float rotate_deg);
void ui_canvas_transform_pop(void);
void ui_canvas_text(float x, float y, const char *text, float size, ui_font_weight weight, ui_color color);
void ui_canvas_text_ex(float x, float y, const char *text, ui_font_family family,
                       float size, ui_font_weight weight, float letter_spacing, ui_color color);
void ui_canvas_text_centered(float cx, float cy, const char *text, ui_font_family family,
                             float size, ui_font_weight weight, float letter_spacing, ui_color color);

/* Build a smooth filleted annular ring-wedge path into out_ops (capacity >= 48); returns op count */
uint32_t ui_build_ring_segment(ui_path_op *out_ops, uint32_t max_ops,
                               float cx, float cy, float r_inner, float r_outer,
                               float a0, float a1, float corner_r);

/* Draw a complete rounded annular ring segment with optional fill, gradient, and stroke */
void ui_canvas_ring_segment(float cx, float cy, float r_inner, float r_outer,
                            float a0, float a1, float corner_r,
                            ui_color fill, float stroke_w, ui_color stroke);

/* Built-in Interactive Charts */
typedef struct ui_chart_series {
    const char  *name;
    const float *values;
    ui_color     color;
    bool         area_fill;
} ui_chart_series;

void ui_line_chart(
    const char            *id,
    const ui_chart_series *series,
    int                    series_count,
    const char *const     *labels,
    int                    point_count,
    float                  height,
    const char            *value_prefix,
    const char            *value_suffix
);

void ui_bar_chart(
    const char        *id,
    const float       *values,
    const char *const *labels,
    int                count,
    float              height,
    ui_color           bar_color,
    const char        *value_suffix
);

typedef struct ui_donut_slice {
    const char *label;
    float       value;
    ui_color    color;
} ui_donut_slice;

void ui_donut_chart(
    const char           *id,
    const ui_donut_slice *slices,
    int                   count,
    float                 diameter,
    float                 thickness,
    const char           *center_title,
    const char           *center_subtitle
);

void ui_sparkline(const char *id, const float *values, int count, float width, float height, ui_color color);

#ifdef __cplusplus
}
#endif

#endif /* VELLUM_H */


#ifdef VELLUM_IMPLEMENTATION
#ifndef VELLUM_IMPL_GUARD_
#define VELLUM_IMPL_GUARD_


/* ---- Begin src/vl_internal.h ---- */
/*
 * vl_internal.h — Internal structures & portable freestanding C99 helpers
 */

#ifndef VL_INTERNAL_H
#define VL_INTERNAL_H

#include <float.h>

#ifndef VELLUM_FREESTANDING
#include <stdlib.h>
#include <string.h>
#include <math.h>
#endif

/* ============================================================================
 * CONSTANTS & LIMITS
 * ========================================================================= */

#define VL_PI                3.14159265358979323846f
#define VL_TAU               6.28318530717958647692f
#define VL_HALF_PI           1.57079632679489661923f

#define VL_DEFAULT_ARENA     (2u * 1024u * 1024u)
#define VL_DEFAULT_NODES     4096u
#define VL_DEFAULT_CMDS      12288u
#define VL_DEFAULT_WIDGETS   2048u
#define VL_DEFAULT_IMAGES    256u
#define VL_MAX_DROP_PATH     384
#define VL_MAX_XFORM_STACK   32
#define VL_MAX_GRID_ROWS     64

#define VL_MAX_ID_STACK      64
#define VL_MAX_PARENT_STACK  64
#define VL_MAX_CLIP_STACK    32
#define VL_MAX_Z_LAYERS      128
#define VL_MAX_TEXT_INPUT    4096
#define VL_MAX_ACCESSIBILITY_TEXT 4096
#define VL_MAX_TOASTS        6
#define VL_MAX_TABLE_COLS    16
#define VL_MAX_UNDO          16
#define VL_UNDO_BUF_CAP      512

/* Z-Index convention across Vellum */
#define VL_Z_BASE            0
#define VL_Z_DROPDOWN        250
#define VL_Z_MODAL_BACKDROP  400
#define VL_Z_MODAL           410
#define VL_Z_CMD_BACKDROP    500
#define VL_Z_CMD_PALETTE     510
#define VL_Z_TOAST           650
#define VL_Z_TOOLTIP         750
#define VL_Z_INSPECTOR       900

/* ============================================================================
 * PORTABLE RUNTIME HELPERS (Hosted + Freestanding / WASM)
 * ========================================================================= */

void  *vl_memcpy(void *dst, const void *src, size_t n);
void  *vl_memmove(void *dst, const void *src, size_t n);
void  *vl_memset(void *dst, int c, size_t n);
size_t vl_strlen(const char *s);
int    vl_strcmp(const char *a, const char *b);
int    vl_strncmp(const char *a, const char *b, size_t n);
char  *vl_strncpy(char *dst, const char *src, size_t cap);
int    vl_tolower(int c);
bool   vl_str_icontains(const char *haystack, const char *needle);

float  vl_fabsf(float x);
float  vl_floorf(float x);
float  vl_ceilf(float x);
float  vl_roundf(float x);
float  vl_sqrtf(float x);
float  vl_sinf(float x);
float  vl_cosf(float x);
float  vl_expf(float x);
float  vl_powf(float base, float exp);
float  vl_atan2f(float y, float x);
float  vl_fmodf(float x, float y);

static inline float vl_minf(float a, float b) { return a < b ? a : b; }
static inline float vl_maxf(float a, float b) { return a > b ? a : b; }
static inline float vl_clampf(float x, float lo, float hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}
static inline int vl_mini(int a, int b) { return a < b ? a : b; }
static inline int vl_maxi(int a, int b) { return a > b ? a : b; }
static inline int vl_clampi(int x, int lo, int hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}
static inline float vl_lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

int vl_vsnprintf(char *buf, size_t cap, const char *fmt, va_list ap);
int vl_snprintf(char *buf, size_t cap, const char *fmt, ...);

/* UTF-8 helpers */
bool   vl_utf8_is_cont(unsigned char c);
size_t vl_utf8_prev(const char *s, size_t pos);
size_t vl_utf8_next(const char *s, size_t len, size_t pos);
size_t vl_utf8_grapheme_prev(const char *s, size_t pos);
size_t vl_utf8_grapheme_next(const char *s, size_t len, size_t pos);
size_t vl_utf8_grapheme_floor(const char *s, size_t len, size_t pos);
bool   vl_is_word_char(char c);

/* Rect helpers */
ui_rect vl_rect_intersect(ui_rect a, ui_rect b);
bool    vl_rect_contains(ui_rect r, float x, float y);
ui_rect vl_rect_inset(ui_rect r, ui_edges e);
ui_rect vl_rect_expand(ui_rect r, float amount);

/* ============================================================================
 * FRAME ARENA ALLOCATOR
 * ========================================================================= */

typedef struct vl_arena {
    uint8_t *base;
    size_t   cap;
    size_t   offset;
} vl_arena;

void       *vl_arena_alloc(vl_arena *a, size_t size, size_t align);
char       *vl_arena_strdup(vl_arena *a, const char *s, size_t len);
const char *vl_arena_vfmt(vl_arena *a, const char *fmt, va_list ap);
const char *vl_arena_fmt(vl_arena *a, const char *fmt, ...);

/* ============================================================================
 * RETAINED WIDGET STATE STORE (Open-addressing hash map by ui_id)
 * ========================================================================= */

typedef struct vl_widget_state {
    ui_id    id;            /* 0 = empty slot */
    uint64_t last_frame;    /* For LRU/stale eviction */

    /* Cached layout, rounded mask & inverse 2D affine transform from previous frame */
    ui_rect    rect;
    ui_rect    clip;
    ui_corners radius;
    float      inv_m[6];      /* [a, b, c, d, tx, ty]: local = (a*x+c*y+tx, b*x+d*y+ty) */
    bool       has_xform;     /* true when node or ancestor has rotate_deg or scale != 1 */
    float      content_w;
    float      content_h;
    int16_t    z_layer;
    uint32_t   draw_order;
    bool       interactive;
    bool       focusable;
    bool       scrollable_x;
    bool       scrollable_y;
    bool       has_rect;

    /* Smooth animated pseudo-states */
    float    hover_t;
    float    active_t;
    float    focus_t;

    /* Scroll state (smooth target + interpolated current + kinetic flick + scrollbar drag) */
    float    scroll_x, scroll_y;
    float    scroll_target_x, scroll_target_y;
    float    flick_vx, flick_vy; /* Inertial touch flick velocity (logical px/s) */
    float    scrollbar_alpha;
    float    drag_grab_offset;
    bool     dragging_vbar;

    /* Generic retained animation / spring channels */
    float    anim_val;
    float    anim_vel;
    float    anim_from;
    float    anim_target;
    float    anim_elapsed;
    bool     anim_init;

    /* Color animation state */
    ui_color col_cur;
    bool     col_init;

    /* Open / toggle / sub-control state (dropdowns, password reveal, range thumb) */
    bool     open;
    bool     alt_flag;      /* e.g. password visible toggle */
    int      highlight_idx; /* Keyboard highlight inside dropdown / palette */
    int      active_thumb;  /* 0 = low, 1 = high for range slider */
    float    hover_timer;   /* For tooltip delay */
} vl_widget_state;

/* Dedicated retained state for the currently focused text editor */
typedef struct vl_undo_entry {
    char   text[VL_UNDO_BUF_CAP];
    size_t cursor;
    size_t sel_start;
    bool   valid;
} vl_undo_entry;

typedef struct vl_textedit_state {
    ui_id         active_id;
    size_t        cursor;       /* Byte offset */
    size_t        sel_anchor;   /* Byte offset (== cursor when no selection) */
    float         scroll_x;
    float         scroll_y;
    float         blink_t;
    float         last_click_t;
    size_t        last_click_pos;
    bool          dragging;
    bool          composing;
    size_t        composition_start;
    size_t        composition_end;
    size_t        composition_cursor_before;
    size_t        composition_anchor_before;
    vl_undo_entry undo[VL_MAX_UNDO];
    int           undo_head;
    int           undo_count;
    int           redo_count;
} vl_textedit_state;

typedef struct vl_text_select_state {
    ui_id   id;
    size_t  cursor;
    size_t  anchor;
    bool    dragging;
} vl_text_select_state;

/* ============================================================================
 * LAYOUT TREE NODE
 * ========================================================================= */

typedef struct vl_text_line {
    const char *str;
    uint32_t    len;
    float       width;
} vl_text_line;

typedef struct vl_node vl_node;
typedef void (*vl_paint_fn)(ui_ctx *ctx, const vl_node *node, void *data);

typedef struct vl_canvas_op {
    ui_cmd               cmd;
    struct vl_canvas_op *next;
} vl_canvas_op;

typedef enum vl_node_kind {
    VL_NODE_BOX = 0,
    VL_NODE_TEXT,
    VL_NODE_CUSTOM
} vl_node_kind;

struct vl_node {
    vl_node_kind    kind;
    ui_id           id;
    const char     *debug_id;      /* For DevTools box-model inspector */

    /* Tree links (indices into ctx->nodes, -1 = none) */
    int32_t         parent;
    int32_t         first_child;
    int32_t         last_child;
    int32_t         next_sibling;
    uint16_t        child_count;

    /* Resolved style for this frame (including animated pseudo-states) */
    ui_style        style;
    bool            interactive;
    bool            focusable;
    bool            disabled;
    ui_cursor       cursor;

    /* Screen-reader semantics (strings live in the frame arena) */
    ui_accessible_role accessible_role;
    uint32_t        accessible_state;
    const char     *accessible_name;
    const char     *accessible_description;
    const char     *accessible_value;
    float           accessible_value_min;
    float           accessible_value_max;
    float           accessible_value_now;

    /* Text payload (when kind == VL_NODE_TEXT) */
    const char     *text;
    uint32_t        text_len;
    ui_font_family  font_family;
    float           font_size;
    ui_font_weight  font_weight;
    float           line_height;
    float           letter_spacing;
    ui_color        text_color;
    ui_text_align   text_align;
    ui_text_wrap    text_wrap;
    bool            italic;
    vl_text_line   *lines;
    uint16_t        line_count;

    /* Deferred post-layout custom painter (icons, charts, checkmarks, rings) */
    vl_paint_fn     paint_fn;
    void           *paint_data;

    /* Recorded user canvas commands (auto-offset to resolved node rect) */
    vl_canvas_op   *canvas_head;
    vl_canvas_op   *canvas_tail;
    ui_vec2         canvas_origin;

    /* Computed layout geometry */
    float           fit_w, fit_h;
    float           content_w, content_h;
    ui_rect         rect;          /* Final border-box in screen space */
    ui_rect         clip_rect;     /* Effective ancestor scissor rect */
    int16_t         eff_z;         /* Effective stacking layer */
    uint16_t        wrap_line;     /* Flex-wrap line index */
    uint8_t         res_gcol;      /* Resolved 0-based CSS Grid column */
    uint8_t         res_grow;      /* Resolved 0-based CSS Grid row */
    uint8_t         res_cspan;     /* Resolved CSS Grid col span */
    uint8_t         res_rspan;     /* Resolved CSS Grid row span */
    bool            is_z_root;     /* Starts a new stacking layer */

    /* Pointer to persistent widget state if node has an ID */
    vl_widget_state *state;
};

/* ============================================================================
 * IMAGE REGISTRY, MULTI-TOUCH & FILE DROP SLOTS
 * ========================================================================= */

typedef struct vl_image_slot {
    bool           used;
    bool           owns_pixels;
    uint16_t       width;
    uint16_t       height;
    uint32_t       flags;
    uint32_t       generation;
    uint8_t       *pixels;         /* Owned heap buffer when owns_pixels=true */
    const uint8_t *const_pixels;   /* Always points to valid RGBA8 data */
} vl_image_slot;

typedef struct vl_touch_point {
    bool    active;
    int64_t id;
    ui_vec2 start_pos;
    ui_vec2 pos;
    ui_vec2 prev_pos;
    float   start_time;
    bool    moved;
    bool    long_fired;
} vl_touch_point;

typedef struct vl_touch_event {
    int64_t        id;
    ui_touch_phase phase;
    float          x, y;
} vl_touch_event;

typedef struct vl_drop_item {
    char    path[VL_MAX_DROP_PATH];
    ui_vec2 pos;
} vl_drop_item;

/* ============================================================================
 * TOAST, TOOLTIP, TABLE & MODAL AUX STATE
 * ========================================================================= */

typedef struct vl_toast_item {
    bool       active;
    ui_variant variant;
    char       title[96];
    char       message[192];
    float      age;
    float      duration;
    float      slide_t;
} vl_toast_item;

typedef struct vl_table_state {
    bool         active;
    ui_id        id;
    ui_table_col cols[VL_MAX_TABLE_COLS];
    int          col_count;
    int          cur_row;
    bool         row_hovered;
    bool         row_selected;
} vl_table_state;

/* ============================================================================
 * MAIN UI CONTEXT
 * ========================================================================= */

struct ui_ctx {
    bool                owns_memory;
    ui_config           cfg;
    ui_theme            theme;
    ui_theme            base_theme;
    ui_accessibility_options accessibility;

    /* Memory & buffers */
    vl_arena            arena;
    vl_node            *nodes;
    uint32_t            node_count;
    uint32_t            node_cap;
    uint32_t           *accessibility_raw_nodes;
    uint32_t            accessibility_node_count;
    bool                accessibility_snapshot_ready;

    ui_cmd             *cmds;
    uint32_t            cmd_count;
    uint32_t            cmd_cap;

    vl_widget_state    *widgets;      /* Power-of-two capacity hash table */
    uint32_t            widget_cap;
    uint32_t            widget_used;

    /* Frame timing & viewport */
    float               viewport_w;
    float               viewport_h;
    float               dt;
    float               time;
    uint64_t            frame;

    /* Builder stacks */
    ui_id               id_stack[VL_MAX_ID_STACK];
    int                 id_top;
    int32_t             parent_stack[VL_MAX_PARENT_STACK];
    int                 parent_top;
    ui_rect             clip_stack[VL_MAX_CLIP_STACK];
    int                 clip_top;
    int32_t             last_node;     /* Last added/ended widget node for ui_tooltip() */
    ui_id               last_widget_id;
    int32_t             active_canvas_node;

    /* Focus traversal list (frame-tracked) */
    ui_id               prev_focus;
    ui_id               next_focus_candidate;
    ui_id               first_focusable;
    ui_id               last_focusable;
    bool                seen_focused;
    bool                focus_advance_next;
    bool                focus_advance_prev;
    bool                arrow_key_consumed;

    /* Input state (accumulated between frames, latched at begin_frame) */
    ui_vec2             mouse;
    ui_vec2             prev_mouse;
    bool                mouse_down[UI_MOUSE_COUNT];
    bool                mouse_pressed[UI_MOUSE_COUNT];
    bool                mouse_released[UI_MOUSE_COUNT];
    bool                mouse_double_clicked;
    float               last_click_time;
    ui_vec2             last_click_pos;
    float               scroll_dx;
    float               scroll_dy;
    bool                key_down[UI_KEY_COUNT];
    bool                key_pressed[UI_KEY_COUNT];
    uint32_t            mods;
    char                text_input[VL_MAX_TEXT_INPUT];
    size_t              text_input_len;

    /* Pending input buffer (fed between frames) */
    bool                in_mouse_pressed[UI_MOUSE_COUNT];
    bool                in_mouse_released[UI_MOUSE_COUNT];
    float               in_scroll_dx;
    float               in_scroll_dy;
    bool                in_key_pressed[UI_KEY_COUNT];
    char                in_text[VL_MAX_TEXT_INPUT];
    size_t              in_text_len;

    /* IME events are latched once at begin_frame; preedit remains visible between updates. */
    char                in_ime_preedit[VL_MAX_TEXT_INPUT];
    size_t              in_ime_preedit_len;
    size_t              in_ime_cursor;
    size_t              in_ime_selection;
    bool                in_ime_preedit_pending;
    char                in_ime_commit[VL_MAX_TEXT_INPUT];
    size_t              in_ime_commit_len;
    bool                in_ime_commit_pending;
    bool                in_ime_cancel_pending;
    char                ime_preedit[VL_MAX_TEXT_INPUT];
    size_t              ime_preedit_len;
    size_t              ime_cursor;
    size_t              ime_selection;
    bool                ime_active;
    bool                ime_preedit_event;
    char                ime_commit[VL_MAX_TEXT_INPUT];
    size_t              ime_commit_len;
    bool                ime_commit_event;
    bool                ime_cancel_event;
    ui_rect             text_caret_rect;
    bool                text_caret_rect_valid;

    /* Hit-testing & interaction state */
    ui_id               hovered_id;
    int16_t             hovered_z;
    ui_id               scroll_target_id;
    ui_id               active_id;     /* Currently held widget */
    ui_id               focused_id;    /* Keyboard/input focus */
    ui_id               open_popup_id; /* Active floating dropdown */
    ui_id               feedback_hover_id; /* Last pointer target announced to feedback bridge */
    ui_id               accessibility_action_id;
    ui_accessible_action accessibility_action;
    float               accessibility_action_value;
    bool                accessibility_action_pending;
    ui_id               accessibility_text_id;
    char                accessibility_text[VL_MAX_ACCESSIBILITY_TEXT];
    bool                accessibility_text_pending;
    int16_t             top_overlay_z; /* Blocks hover/shortcuts below modal */
    ui_cursor           cursor;
    bool                wants_keyboard;

    /* Internal fallback clipboard (when platform callback not supplied) */
    char                internal_clipboard[1024];

    /* Text editing and selectable-static-text state */
    vl_textedit_state   textedit;
    vl_text_select_state text_select;

    /* Pending tooltip for current frame */
    const char         *tooltip_text;
    ui_rect             tooltip_anchor;
    float               tooltip_alpha;
    ui_id               tooltip_owner;

    /* Stacked toast notifications */
    vl_toast_item       toasts[VL_MAX_TOASTS];

    /* Active table builder state */
    vl_table_state      table;

    /* Active modal stack state */
    bool                modal_open_this_frame;

    /* Core RGBA8 image registry (index = ui_image_id - 1) */
    vl_image_slot      *images;
    uint32_t            image_cap;
    uint32_t            image_gen_counter;

    /* 2D affine transform stack during command emission (for inverse polygon hit-test) */
    float               xform_stack[VL_MAX_XFORM_STACK][6];
    int                 xform_top;

    /* Multi-touch & gesture synthesizer (pinch, twist, pan, tap, long-press, kinetic flick) */
    vl_touch_point      touches[UI_MAX_TOUCH_POINTS];
    vl_touch_event      in_touches[32];
    int                 in_touch_count;
    bool                in_has_pinch;
    ui_vec2             in_pinch_center;
    float               in_pinch_scale_delta;
    float               in_pinch_rot_delta;
    float               pinch_init_dist;
    float               pinch_prev_dist;
    float               pinch_prev_angle;
    bool                pinch_tracking;
    ui_id               touch_scroll_id;
    ui_vec2             touch_vel;
    ui_gesture          gesture;

    /* OS file drag-and-drop state */
    bool                drag_hovering;
    ui_vec2             drag_pos;
    vl_drop_item        in_drops[UI_MAX_DROPPED_FILES];
    int                 in_drop_count;
    vl_drop_item        drops[UI_MAX_DROPPED_FILES];
    const char         *drop_ptrs[UI_MAX_DROPPED_FILES];
    const char         *drop_filtered[UI_MAX_DROPPED_FILES];
    int                 drop_count;

    /* DevTools Box-Model Inspector */
    bool                inspector;
    int32_t             inspected_node;
    ui_rect             prev_inspect_rect;
    ui_edges            prev_inspect_pad;
    ui_edges            prev_inspect_margin;
    const char         *prev_inspect_id;
    char                prev_inspect_info[128];
    bool                has_inspect_target;
};

/* ============================================================================
 * INTERNAL MODULE FUNCTIONS
 * ========================================================================= */

/* vl_core.c */
ui_ctx          *vl_ctx(void);
void             vl_apply_accessibility_theme(ui_ctx *ctx);
ui_id            vl_hash_bytes(ui_id seed, const void *data, size_t len);
ui_id            vl_hash_str(ui_id seed, const char *str);
ui_id            vl_id(const char *str);
vl_widget_state *vl_state_get(ui_ctx *ctx, ui_id id, bool create);
vl_widget_state *vl_state_find(const ui_ctx *ctx, ui_id id);
int32_t          vl_node_push(ui_ctx *ctx, vl_node_kind kind);
void             vl_node_set_accessibility(ui_ctx *ctx, vl_node *node,
                                            const ui_accessible_semantics *semantics);
bool             vl_accessibility_take_action(ui_ctx *ctx, ui_id id,
                                               ui_accessible_action *action, float *value);
const char     *vl_accessibility_take_text(ui_ctx *ctx, ui_id id);
void             vl_parent_push(ui_ctx *ctx, int32_t node_idx);
void             vl_parent_pop(ui_ctx *ctx);
ui_response      vl_interact(ui_ctx *ctx, ui_id id, bool focusable, bool disabled, float trans_sec);
ui_vec2          vl_measure_text(ui_ctx *ctx, const char *s, size_t len,
                                 ui_font_family fam, float size, ui_font_weight weight);
ui_vec2          vl_measure_text_ls(ui_ctx *ctx, const char *s, size_t len,
                                    ui_font_family fam, float size, ui_font_weight weight, float ls);
ui_cmd          *vl_cmd_push(ui_ctx *ctx, ui_cmd_type type);
bool             vl_rounded_rect_contains(ui_rect r, ui_corners rad, float x, float y);
bool             vl_hit_widget_state(const vl_widget_state *s, float mx, float my);
void             vl_mat2d_identity(float m[6]);
void             vl_mat2d_mul(float out[6], const float a[6], const float b[6]);
bool             vl_mat2d_invert(float out[6], const float m[6]);
void             vl_emit_rect(ui_ctx *ctx, ui_rect r, ui_corners rad, ui_color col, const ui_gradient *grad);
void             vl_emit_border(ui_ctx *ctx, ui_rect r, ui_corners rad, ui_border border);
void             vl_emit_border_dashed(ui_ctx *ctx, ui_rect r, ui_corners rad, ui_border border, ui_dash dash);
void             vl_emit_shadow(ui_ctx *ctx, ui_rect r, ui_corners rad, ui_shadow sh, float alpha_scale);
void             vl_emit_inset_shadow(ui_ctx *ctx, ui_rect r, ui_corners rad, ui_inset_shadow sh, float alpha_scale);
void             vl_emit_backdrop_blur(ui_ctx *ctx, ui_rect r, ui_corners rad, float blur,
                                       float saturate, float refraction, ui_color tint,
                                       float alpha_scale);
void             vl_emit_blend_mode(ui_ctx *ctx, ui_blend_mode mode);
void             vl_emit_image(ui_ctx *ctx, ui_image_id id, ui_rect r, ui_uv_rect uv,
                               ui_corners rad, ui_color tint, const ui_9slice *nine);
void             vl_emit_text(ui_ctx *ctx, float x, float y, const char *s, uint32_t len,
                              ui_font_family fam, float size, ui_font_weight weight, bool italic, ui_color col);
void             vl_emit_text_ls(ui_ctx *ctx, float x, float y, const char *s, uint32_t len,
                                 ui_font_family fam, float size, ui_font_weight weight,
                                 float letter_spacing, bool italic, ui_color col);
void             vl_emit_transform_push(ui_ctx *ctx, float ox, float oy, float scale, float rotate_rad);
void             vl_emit_transform_pop(ui_ctx *ctx);
void             vl_emit_line(ui_ctx *ctx, float x0, float y0, float x1, float y1,
                              float w, ui_color col, ui_line_cap cap);
void             vl_emit_arc(ui_ctx *ctx, float cx, float cy, float r, float a0, float a1,
                             float w, ui_color col, bool round_cap);
void             vl_emit_path(ui_ctx *ctx, const ui_path_op *ops, uint32_t count,
                              float stroke_w, ui_color col, bool filled, ui_line_cap cap);
void             vl_emit_path_grad(ui_ctx *ctx, const ui_path_op *ops, uint32_t count,
                                   ui_gradient grad, ui_rect bounds);
void             vl_emit_clip_push(ui_ctx *ctx, ui_rect r, ui_corners rad);
void             vl_emit_clip_pop(ui_ctx *ctx);

/* vl_anim.c */
float            vl_step_towards(float cur, float target, float dt, float duration);
float            vl_smooth_damp(float cur, float target, float dt, float speed);

/* vl_layout.c */
void             vl_layout_and_render(ui_ctx *ctx);

/* vl_icons.c */
void             vl_draw_icon(ui_ctx *ctx, ui_icon_id icon, ui_rect r, ui_color color, float stroke_w);

/* vl_widgets.c */
void             vl_overlays_emit(ui_ctx *ctx);

#endif /* VL_INTERNAL_H */
/* ---- End src/vl_internal.h ---- */


/* ---- Begin src/vl_unicode_grapheme.h ---- */
/* Generated by tools/gen_unicode_grapheme.py; property tables from regex 2026.11.9. */

typedef struct vl_unicode_range { uint32_t first, last; } vl_unicode_range;

static const vl_unicode_range vl_unicode_extend_ranges[] = {
    { 0x300u, 0x36Fu },
    { 0x483u, 0x489u },
    { 0x591u, 0x5BDu },
    { 0x5BFu, 0x5BFu },
    { 0x5C1u, 0x5C2u },
    { 0x5C4u, 0x5C5u },
    { 0x5C7u, 0x5C9u },
    { 0x610u, 0x61Au },
    { 0x64Bu, 0x65Fu },
    { 0x670u, 0x670u },
    { 0x6D6u, 0x6DCu },
    { 0x6DFu, 0x6E4u },
    { 0x6E7u, 0x6E8u },
    { 0x6EAu, 0x6EDu },
    { 0x711u, 0x711u },
    { 0x730u, 0x74Au },
    { 0x7A6u, 0x7B0u },
    { 0x7EBu, 0x7F3u },
    { 0x7FDu, 0x7FDu },
    { 0x816u, 0x819u },
    { 0x81Bu, 0x823u },
    { 0x825u, 0x827u },
    { 0x829u, 0x82Du },
    { 0x859u, 0x85Bu },
    { 0x897u, 0x89Fu },
    { 0x8CAu, 0x8E1u },
    { 0x8E3u, 0x902u },
    { 0x93Au, 0x93Au },
    { 0x93Cu, 0x93Cu },
    { 0x941u, 0x948u },
    { 0x94Du, 0x94Du },
    { 0x951u, 0x957u },
    { 0x962u, 0x963u },
    { 0x981u, 0x981u },
    { 0x9BCu, 0x9BCu },
    { 0x9BEu, 0x9BEu },
    { 0x9C1u, 0x9C4u },
    { 0x9CDu, 0x9CDu },
    { 0x9D7u, 0x9D7u },
    { 0x9E2u, 0x9E3u },
    { 0x9FEu, 0x9FEu },
    { 0xA01u, 0xA02u },
    { 0xA3Cu, 0xA3Cu },
    { 0xA41u, 0xA42u },
    { 0xA47u, 0xA48u },
    { 0xA4Bu, 0xA4Du },
    { 0xA51u, 0xA51u },
    { 0xA70u, 0xA71u },
    { 0xA75u, 0xA75u },
    { 0xA81u, 0xA82u },
    { 0xABCu, 0xABCu },
    { 0xAC1u, 0xAC5u },
    { 0xAC7u, 0xAC8u },
    { 0xACDu, 0xACDu },
    { 0xAE2u, 0xAE3u },
    { 0xAFAu, 0xAFFu },
    { 0xB01u, 0xB01u },
    { 0xB3Cu, 0xB3Cu },
    { 0xB3Eu, 0xB3Fu },
    { 0xB41u, 0xB44u },
    { 0xB4Du, 0xB4Du },
    { 0xB53u, 0xB57u },
    { 0xB62u, 0xB63u },
    { 0xB82u, 0xB82u },
    { 0xBBEu, 0xBBEu },
    { 0xBC0u, 0xBC0u },
    { 0xBCDu, 0xBCDu },
    { 0xBD7u, 0xBD7u },
    { 0xC00u, 0xC00u },
    { 0xC04u, 0xC04u },
    { 0xC3Cu, 0xC3Cu },
    { 0xC3Eu, 0xC40u },
    { 0xC46u, 0xC48u },
    { 0xC4Au, 0xC4Du },
    { 0xC55u, 0xC56u },
    { 0xC62u, 0xC63u },
    { 0xC81u, 0xC81u },
    { 0xCBCu, 0xCBCu },
    { 0xCBFu, 0xCC0u },
    { 0xCC2u, 0xCC2u },
    { 0xCC6u, 0xCC8u },
    { 0xCCAu, 0xCCDu },
    { 0xCD5u, 0xCD6u },
    { 0xCE2u, 0xCE3u },
    { 0xD00u, 0xD01u },
    { 0xD3Bu, 0xD3Cu },
    { 0xD3Eu, 0xD3Eu },
    { 0xD41u, 0xD44u },
    { 0xD4Du, 0xD4Du },
    { 0xD57u, 0xD57u },
    { 0xD62u, 0xD63u },
    { 0xD81u, 0xD81u },
    { 0xDCAu, 0xDCAu },
    { 0xDCFu, 0xDCFu },
    { 0xDD2u, 0xDD4u },
    { 0xDD6u, 0xDD6u },
    { 0xDDFu, 0xDDFu },
    { 0xE31u, 0xE31u },
    { 0xE34u, 0xE3Au },
    { 0xE47u, 0xE4Eu },
    { 0xEB1u, 0xEB1u },
    { 0xEB4u, 0xEBCu },
    { 0xEC8u, 0xECEu },
    { 0xF18u, 0xF19u },
    { 0xF35u, 0xF35u },
    { 0xF37u, 0xF37u },
    { 0xF39u, 0xF39u },
    { 0xF71u, 0xF7Eu },
    { 0xF80u, 0xF84u },
    { 0xF86u, 0xF87u },
    { 0xF8Du, 0xF97u },
    { 0xF99u, 0xFBCu },
    { 0xFC6u, 0xFC6u },
    { 0x102Du, 0x1030u },
    { 0x1032u, 0x1037u },
    { 0x1039u, 0x103Au },
    { 0x103Du, 0x103Eu },
    { 0x1058u, 0x1059u },
    { 0x105Eu, 0x1060u },
    { 0x1071u, 0x1074u },
    { 0x1082u, 0x1082u },
    { 0x1085u, 0x1086u },
    { 0x108Du, 0x108Du },
    { 0x109Du, 0x109Du },
    { 0x135Du, 0x135Fu },
    { 0x1712u, 0x1715u },
    { 0x1732u, 0x1734u },
    { 0x1752u, 0x1753u },
    { 0x1772u, 0x1773u },
    { 0x17B4u, 0x17B5u },
    { 0x17B7u, 0x17BDu },
    { 0x17C6u, 0x17C6u },
    { 0x17C9u, 0x17D3u },
    { 0x17DDu, 0x17DDu },
    { 0x180Bu, 0x180Du },
    { 0x180Fu, 0x180Fu },
    { 0x1885u, 0x1886u },
    { 0x18A9u, 0x18A9u },
    { 0x1920u, 0x1922u },
    { 0x1927u, 0x1928u },
    { 0x1932u, 0x1932u },
    { 0x1939u, 0x193Bu },
    { 0x1A17u, 0x1A18u },
    { 0x1A1Bu, 0x1A1Bu },
    { 0x1A56u, 0x1A56u },
    { 0x1A58u, 0x1A5Eu },
    { 0x1A60u, 0x1A60u },
    { 0x1A62u, 0x1A62u },
    { 0x1A65u, 0x1A6Cu },
    { 0x1A73u, 0x1A7Cu },
    { 0x1A7Fu, 0x1A7Fu },
    { 0x1AB0u, 0x1AF0u },
    { 0x1B00u, 0x1B03u },
    { 0x1B34u, 0x1B3Du },
    { 0x1B42u, 0x1B44u },
    { 0x1B6Bu, 0x1B73u },
    { 0x1B80u, 0x1B81u },
    { 0x1BA2u, 0x1BA5u },
    { 0x1BA8u, 0x1BADu },
    { 0x1BE6u, 0x1BE6u },
    { 0x1BE8u, 0x1BE9u },
    { 0x1BEDu, 0x1BEDu },
    { 0x1BEFu, 0x1BF3u },
    { 0x1C2Cu, 0x1C33u },
    { 0x1C36u, 0x1C37u },
    { 0x1CD0u, 0x1CD2u },
    { 0x1CD4u, 0x1CE0u },
    { 0x1CE2u, 0x1CE8u },
    { 0x1CEDu, 0x1CEDu },
    { 0x1CF4u, 0x1CF4u },
    { 0x1CF8u, 0x1CF9u },
    { 0x1DC0u, 0x1DFFu },
    { 0x200Cu, 0x200Cu },
    { 0x20D0u, 0x20F0u },
    { 0x2CEFu, 0x2CF1u },
    { 0x2D7Fu, 0x2D7Fu },
    { 0x2DE0u, 0x2DFFu },
    { 0x302Au, 0x302Fu },
    { 0x3099u, 0x309Au },
    { 0xA66Fu, 0xA672u },
    { 0xA674u, 0xA67Du },
    { 0xA69Eu, 0xA69Fu },
    { 0xA6F0u, 0xA6F1u },
    { 0xA802u, 0xA802u },
    { 0xA806u, 0xA806u },
    { 0xA80Bu, 0xA80Bu },
    { 0xA825u, 0xA826u },
    { 0xA82Cu, 0xA82Cu },
    { 0xA8C4u, 0xA8C5u },
    { 0xA8E0u, 0xA8F1u },
    { 0xA8FFu, 0xA8FFu },
    { 0xA926u, 0xA92Du },
    { 0xA947u, 0xA951u },
    { 0xA953u, 0xA953u },
    { 0xA980u, 0xA982u },
    { 0xA9B3u, 0xA9B3u },
    { 0xA9B6u, 0xA9B9u },
    { 0xA9BCu, 0xA9BDu },
    { 0xA9C0u, 0xA9C0u },
    { 0xA9E5u, 0xA9E5u },
    { 0xAA29u, 0xAA2Eu },
    { 0xAA31u, 0xAA32u },
    { 0xAA35u, 0xAA36u },
    { 0xAA43u, 0xAA43u },
    { 0xAA4Cu, 0xAA4Cu },
    { 0xAA7Cu, 0xAA7Cu },
    { 0xAAB0u, 0xAAB0u },
    { 0xAAB2u, 0xAAB4u },
    { 0xAAB7u, 0xAAB8u },
    { 0xAABEu, 0xAABFu },
    { 0xAAC1u, 0xAAC1u },
    { 0xAAECu, 0xAAEDu },
    { 0xAAF6u, 0xAAF6u },
    { 0xABE5u, 0xABE5u },
    { 0xABE8u, 0xABE8u },
    { 0xABEDu, 0xABEDu },
    { 0xFB1Eu, 0xFB1Eu },
    { 0xFE00u, 0xFE0Fu },
    { 0xFE20u, 0xFE2Fu },
    { 0xFF9Eu, 0xFF9Fu },
    { 0x101FDu, 0x101FDu },
    { 0x102E0u, 0x102E0u },
    { 0x10376u, 0x1037Au },
    { 0x10A01u, 0x10A03u },
    { 0x10A05u, 0x10A06u },
    { 0x10A0Cu, 0x10A0Fu },
    { 0x10A38u, 0x10A3Au },
    { 0x10A3Fu, 0x10A3Fu },
    { 0x10AE5u, 0x10AE6u },
    { 0x10D24u, 0x10D27u },
    { 0x10D69u, 0x10D6Du },
    { 0x10EABu, 0x10EACu },
    { 0x10ECBu, 0x10ECFu },
    { 0x10EF0u, 0x10EFFu },
    { 0x10F46u, 0x10F50u },
    { 0x10F82u, 0x10F85u },
    { 0x11001u, 0x11001u },
    { 0x11038u, 0x11046u },
    { 0x11070u, 0x11070u },
    { 0x11073u, 0x11074u },
    { 0x1107Fu, 0x11081u },
    { 0x110B3u, 0x110B6u },
    { 0x110B9u, 0x110BAu },
    { 0x110C2u, 0x110C2u },
    { 0x11100u, 0x11102u },
    { 0x11127u, 0x1112Bu },
    { 0x1112Du, 0x11134u },
    { 0x11173u, 0x11173u },
    { 0x11180u, 0x11181u },
    { 0x111B6u, 0x111BEu },
    { 0x111C0u, 0x111C0u },
    { 0x111C9u, 0x111CCu },
    { 0x111CFu, 0x111CFu },
    { 0x1122Fu, 0x11231u },
    { 0x11234u, 0x11237u },
    { 0x1123Eu, 0x1123Eu },
    { 0x11241u, 0x11241u },
    { 0x112DFu, 0x112DFu },
    { 0x112E3u, 0x112EAu },
    { 0x11300u, 0x11301u },
    { 0x1133Bu, 0x1133Cu },
    { 0x1133Eu, 0x1133Eu },
    { 0x11340u, 0x11340u },
    { 0x1134Du, 0x1134Du },
    { 0x11357u, 0x11357u },
    { 0x11366u, 0x1136Cu },
    { 0x11370u, 0x11374u },
    { 0x113B8u, 0x113B8u },
    { 0x113BBu, 0x113C0u },
    { 0x113C2u, 0x113C2u },
    { 0x113C5u, 0x113C5u },
    { 0x113C7u, 0x113C9u },
    { 0x113CEu, 0x113D0u },
    { 0x113D2u, 0x113D2u },
    { 0x113E1u, 0x113E2u },
    { 0x11438u, 0x1143Fu },
    { 0x11442u, 0x11444u },
    { 0x11446u, 0x11446u },
    { 0x1145Eu, 0x1145Eu },
    { 0x114B0u, 0x114B0u },
    { 0x114B3u, 0x114B8u },
    { 0x114BAu, 0x114BAu },
    { 0x114BDu, 0x114BDu },
    { 0x114BFu, 0x114C0u },
    { 0x114C2u, 0x114C3u },
    { 0x115AFu, 0x115AFu },
    { 0x115B2u, 0x115B5u },
    { 0x115BCu, 0x115BDu },
    { 0x115BFu, 0x115C0u },
    { 0x115DCu, 0x115DDu },
    { 0x11633u, 0x1163Au },
    { 0x1163Du, 0x1163Du },
    { 0x1163Fu, 0x11640u },
    { 0x116ABu, 0x116ABu },
    { 0x116ADu, 0x116ADu },
    { 0x116B0u, 0x116B7u },
    { 0x1171Du, 0x1171Du },
    { 0x1171Fu, 0x1171Fu },
    { 0x11722u, 0x11725u },
    { 0x11727u, 0x1172Bu },
    { 0x1182Fu, 0x11837u },
    { 0x11839u, 0x1183Au },
    { 0x11930u, 0x11930u },
    { 0x1193Bu, 0x1193Eu },
    { 0x11943u, 0x11943u },
    { 0x119D4u, 0x119D7u },
    { 0x119DAu, 0x119DBu },
    { 0x119E0u, 0x119E0u },
    { 0x11A01u, 0x11A0Au },
    { 0x11A33u, 0x11A38u },
    { 0x11A3Bu, 0x11A3Eu },
    { 0x11A47u, 0x11A47u },
    { 0x11A51u, 0x11A56u },
    { 0x11A59u, 0x11A5Bu },
    { 0x11A8Au, 0x11A96u },
    { 0x11A98u, 0x11A99u },
    { 0x11B60u, 0x11B60u },
    { 0x11B62u, 0x11B64u },
    { 0x11B66u, 0x11B66u },
    { 0x11C30u, 0x11C36u },
    { 0x11C38u, 0x11C3Du },
    { 0x11C3Fu, 0x11C3Fu },
    { 0x11C92u, 0x11CA7u },
    { 0x11CAAu, 0x11CB0u },
    { 0x11CB2u, 0x11CB3u },
    { 0x11CB5u, 0x11CB6u },
    { 0x11D31u, 0x11D36u },
    { 0x11D3Au, 0x11D3Au },
    { 0x11D3Cu, 0x11D3Du },
    { 0x11D3Fu, 0x11D45u },
    { 0x11D47u, 0x11D47u },
    { 0x11D90u, 0x11D91u },
    { 0x11D95u, 0x11D95u },
    { 0x11D97u, 0x11D97u },
    { 0x11DF0u, 0x11DF0u },
    { 0x11EF3u, 0x11EF4u },
    { 0x11F00u, 0x11F01u },
    { 0x11F36u, 0x11F3Au },
    { 0x11F40u, 0x11F42u },
    { 0x11F5Au, 0x11F5Au },
    { 0x13440u, 0x13440u },
    { 0x13447u, 0x13455u },
    { 0x1611Eu, 0x16129u },
    { 0x1612Du, 0x1612Fu },
    { 0x16AF0u, 0x16AF4u },
    { 0x16B30u, 0x16B36u },
    { 0x16F4Fu, 0x16F4Fu },
    { 0x16F8Fu, 0x16F92u },
    { 0x16FE4u, 0x16FE4u },
    { 0x16FF0u, 0x16FF1u },
    { 0x1BC9Du, 0x1BC9Eu },
    { 0x1CF00u, 0x1CF2Du },
    { 0x1CF30u, 0x1CF46u },
    { 0x1D127u, 0x1D128u },
    { 0x1D165u, 0x1D169u },
    { 0x1D16Du, 0x1D172u },
    { 0x1D17Bu, 0x1D182u },
    { 0x1D185u, 0x1D18Bu },
    { 0x1D1AAu, 0x1D1ADu },
    { 0x1D242u, 0x1D244u },
    { 0x1D250u, 0x1D252u },
    { 0x1D25Bu, 0x1D25Cu },
    { 0x1D25Fu, 0x1D25Fu },
    { 0x1D280u, 0x1D281u },
    { 0x1DA00u, 0x1DA36u },
    { 0x1DA3Bu, 0x1DA6Cu },
    { 0x1DA75u, 0x1DA75u },
    { 0x1DA84u, 0x1DA84u },
    { 0x1DA9Bu, 0x1DA9Fu },
    { 0x1DAA1u, 0x1DAAFu },
    { 0x1E000u, 0x1E006u },
    { 0x1E008u, 0x1E018u },
    { 0x1E01Bu, 0x1E021u },
    { 0x1E023u, 0x1E024u },
    { 0x1E026u, 0x1E02Au },
    { 0x1E08Fu, 0x1E08Fu },
    { 0x1E130u, 0x1E136u },
    { 0x1E2AEu, 0x1E2AEu },
    { 0x1E2ECu, 0x1E2EFu },
    { 0x1E4ECu, 0x1E4EFu },
    { 0x1E5EEu, 0x1E5EFu },
    { 0x1E6E3u, 0x1E6E3u },
    { 0x1E6E6u, 0x1E6E6u },
    { 0x1E6EEu, 0x1E6EFu },
    { 0x1E6F5u, 0x1E6F5u },
    { 0x1E8D0u, 0x1E8D6u },
    { 0x1E944u, 0x1E94Au },
    { 0x1F3FBu, 0x1F3FFu },
    { 0xE0020u, 0xE007Fu },
    { 0xE0100u, 0xE01EFu },
};

static const vl_unicode_range vl_unicode_spacing_mark_ranges[] = {
    { 0x903u, 0x903u },
    { 0x93Bu, 0x93Bu },
    { 0x93Eu, 0x940u },
    { 0x949u, 0x94Cu },
    { 0x94Eu, 0x94Fu },
    { 0x982u, 0x983u },
    { 0x9BFu, 0x9C0u },
    { 0x9C7u, 0x9C8u },
    { 0x9CBu, 0x9CCu },
    { 0xA03u, 0xA03u },
    { 0xA3Eu, 0xA40u },
    { 0xA83u, 0xA83u },
    { 0xABEu, 0xAC0u },
    { 0xAC9u, 0xAC9u },
    { 0xACBu, 0xACCu },
    { 0xB02u, 0xB03u },
    { 0xB40u, 0xB40u },
    { 0xB47u, 0xB48u },
    { 0xB4Bu, 0xB4Cu },
    { 0xBBFu, 0xBBFu },
    { 0xBC1u, 0xBC2u },
    { 0xBC6u, 0xBC8u },
    { 0xBCAu, 0xBCCu },
    { 0xC01u, 0xC03u },
    { 0xC41u, 0xC44u },
    { 0xC82u, 0xC83u },
    { 0xCBEu, 0xCBEu },
    { 0xCC1u, 0xCC1u },
    { 0xCC3u, 0xCC4u },
    { 0xCF3u, 0xCF3u },
    { 0xD02u, 0xD03u },
    { 0xD3Fu, 0xD40u },
    { 0xD46u, 0xD48u },
    { 0xD4Au, 0xD4Cu },
    { 0xD82u, 0xD83u },
    { 0xDD0u, 0xDD1u },
    { 0xDD8u, 0xDDEu },
    { 0xDF2u, 0xDF3u },
    { 0xE33u, 0xE33u },
    { 0xEB3u, 0xEB3u },
    { 0xF3Eu, 0xF3Fu },
    { 0xF7Fu, 0xF7Fu },
    { 0x1031u, 0x1031u },
    { 0x103Bu, 0x103Cu },
    { 0x1056u, 0x1057u },
    { 0x1084u, 0x1084u },
    { 0x17B6u, 0x17B6u },
    { 0x17BEu, 0x17C5u },
    { 0x17C7u, 0x17C8u },
    { 0x1923u, 0x1926u },
    { 0x1929u, 0x192Bu },
    { 0x1930u, 0x1931u },
    { 0x1933u, 0x1938u },
    { 0x1A19u, 0x1A1Au },
    { 0x1A55u, 0x1A55u },
    { 0x1A57u, 0x1A57u },
    { 0x1A6Du, 0x1A72u },
    { 0x1B04u, 0x1B04u },
    { 0x1B3Eu, 0x1B41u },
    { 0x1B82u, 0x1B82u },
    { 0x1BA1u, 0x1BA1u },
    { 0x1BA6u, 0x1BA7u },
    { 0x1BE7u, 0x1BE7u },
    { 0x1BEAu, 0x1BECu },
    { 0x1BEEu, 0x1BEEu },
    { 0x1C24u, 0x1C2Bu },
    { 0x1C34u, 0x1C35u },
    { 0x1CE1u, 0x1CE1u },
    { 0x1CF7u, 0x1CF7u },
    { 0xA823u, 0xA824u },
    { 0xA827u, 0xA827u },
    { 0xA880u, 0xA881u },
    { 0xA8B4u, 0xA8C3u },
    { 0xA952u, 0xA952u },
    { 0xA983u, 0xA983u },
    { 0xA9B4u, 0xA9B5u },
    { 0xA9BAu, 0xA9BBu },
    { 0xA9BEu, 0xA9BFu },
    { 0xAA2Fu, 0xAA30u },
    { 0xAA33u, 0xAA34u },
    { 0xAA4Du, 0xAA4Du },
    { 0xAAEBu, 0xAAEBu },
    { 0xAAEEu, 0xAAEFu },
    { 0xAAF5u, 0xAAF5u },
    { 0xABE3u, 0xABE4u },
    { 0xABE6u, 0xABE7u },
    { 0xABE9u, 0xABEAu },
    { 0xABECu, 0xABECu },
    { 0x11000u, 0x11000u },
    { 0x11002u, 0x11002u },
    { 0x11082u, 0x11082u },
    { 0x110B0u, 0x110B2u },
    { 0x110B7u, 0x110B8u },
    { 0x1112Cu, 0x1112Cu },
    { 0x11145u, 0x11146u },
    { 0x11182u, 0x11182u },
    { 0x111B3u, 0x111B5u },
    { 0x111BFu, 0x111BFu },
    { 0x111CEu, 0x111CEu },
    { 0x1122Cu, 0x1122Eu },
    { 0x11232u, 0x11233u },
    { 0x112E0u, 0x112E2u },
    { 0x11302u, 0x11303u },
    { 0x1133Fu, 0x1133Fu },
    { 0x11341u, 0x11344u },
    { 0x11347u, 0x11348u },
    { 0x1134Bu, 0x1134Cu },
    { 0x11362u, 0x11363u },
    { 0x113B9u, 0x113BAu },
    { 0x113CAu, 0x113CAu },
    { 0x113CCu, 0x113CDu },
    { 0x11435u, 0x11437u },
    { 0x11440u, 0x11441u },
    { 0x11445u, 0x11445u },
    { 0x114B1u, 0x114B2u },
    { 0x114B9u, 0x114B9u },
    { 0x114BBu, 0x114BCu },
    { 0x114BEu, 0x114BEu },
    { 0x114C1u, 0x114C1u },
    { 0x115B0u, 0x115B1u },
    { 0x115B8u, 0x115BBu },
    { 0x115BEu, 0x115BEu },
    { 0x11630u, 0x11632u },
    { 0x1163Bu, 0x1163Cu },
    { 0x1163Eu, 0x1163Eu },
    { 0x116ACu, 0x116ACu },
    { 0x116AEu, 0x116AFu },
    { 0x1171Eu, 0x1171Eu },
    { 0x11726u, 0x11726u },
    { 0x1182Cu, 0x1182Eu },
    { 0x11838u, 0x11838u },
    { 0x11931u, 0x11935u },
    { 0x11937u, 0x11938u },
    { 0x11940u, 0x11940u },
    { 0x11942u, 0x11942u },
    { 0x119D1u, 0x119D3u },
    { 0x119DCu, 0x119DFu },
    { 0x119E4u, 0x119E4u },
    { 0x11A39u, 0x11A39u },
    { 0x11A57u, 0x11A58u },
    { 0x11A97u, 0x11A97u },
    { 0x11B61u, 0x11B61u },
    { 0x11B65u, 0x11B65u },
    { 0x11B67u, 0x11B67u },
    { 0x11C2Fu, 0x11C2Fu },
    { 0x11C3Eu, 0x11C3Eu },
    { 0x11CA9u, 0x11CA9u },
    { 0x11CB1u, 0x11CB1u },
    { 0x11CB4u, 0x11CB4u },
    { 0x11D8Au, 0x11D8Eu },
    { 0x11D93u, 0x11D94u },
    { 0x11D96u, 0x11D96u },
    { 0x11EF5u, 0x11EF6u },
    { 0x11F03u, 0x11F03u },
    { 0x11F34u, 0x11F35u },
    { 0x11F3Eu, 0x11F3Fu },
    { 0x1612Au, 0x1612Cu },
    { 0x16F51u, 0x16F87u },
};

static const vl_unicode_range vl_unicode_prepend_ranges[] = {
    { 0x600u, 0x605u },
    { 0x6DDu, 0x6DDu },
    { 0x70Fu, 0x70Fu },
    { 0x890u, 0x891u },
    { 0x8E2u, 0x8E2u },
    { 0xD4Eu, 0xD4Eu },
    { 0x110BDu, 0x110BDu },
    { 0x110CDu, 0x110CDu },
    { 0x111C2u, 0x111C3u },
    { 0x113D1u, 0x113D1u },
    { 0x1193Fu, 0x1193Fu },
    { 0x11941u, 0x11941u },
    { 0x11A84u, 0x11A89u },
    { 0x11D46u, 0x11D46u },
    { 0x11F02u, 0x11F02u },
};

static const vl_unicode_range vl_unicode_control_ranges[] = {
    { 0x0u, 0x9u },
    { 0xBu, 0xCu },
    { 0xEu, 0x1Fu },
    { 0x7Fu, 0x9Fu },
    { 0xADu, 0xADu },
    { 0x61Cu, 0x61Cu },
    { 0x180Eu, 0x180Eu },
    { 0x200Bu, 0x200Bu },
    { 0x200Eu, 0x200Fu },
    { 0x2028u, 0x202Eu },
    { 0x2060u, 0x206Fu },
    { 0xFEFFu, 0xFEFFu },
    { 0xFFF0u, 0xFFFBu },
    { 0x13430u, 0x1343Fu },
    { 0x1BCA0u, 0x1BCA3u },
    { 0x1D173u, 0x1D17Au },
    { 0xE0000u, 0xE001Fu },
    { 0xE0080u, 0xE00FFu },
    { 0xE01F0u, 0xE0FFFu },
};

static const vl_unicode_range vl_unicode_ep_ranges[] = {
    { 0xA9u, 0xA9u },
    { 0xAEu, 0xAEu },
    { 0x203Cu, 0x203Cu },
    { 0x2049u, 0x2049u },
    { 0x2122u, 0x2122u },
    { 0x2139u, 0x2139u },
    { 0x2194u, 0x2199u },
    { 0x21A9u, 0x21AAu },
    { 0x231Au, 0x231Bu },
    { 0x2328u, 0x2328u },
    { 0x23CFu, 0x23CFu },
    { 0x23E9u, 0x23F3u },
    { 0x23F8u, 0x23FAu },
    { 0x24C2u, 0x24C2u },
    { 0x25AAu, 0x25ABu },
    { 0x25B6u, 0x25B6u },
    { 0x25C0u, 0x25C0u },
    { 0x25FBu, 0x25FEu },
    { 0x2600u, 0x2604u },
    { 0x260Eu, 0x260Eu },
    { 0x2611u, 0x2611u },
    { 0x2614u, 0x2615u },
    { 0x2618u, 0x2618u },
    { 0x261Du, 0x261Du },
    { 0x2620u, 0x2620u },
    { 0x2622u, 0x2623u },
    { 0x2626u, 0x2626u },
    { 0x262Au, 0x262Au },
    { 0x262Eu, 0x262Fu },
    { 0x2638u, 0x263Au },
    { 0x2640u, 0x2640u },
    { 0x2642u, 0x2642u },
    { 0x2648u, 0x2653u },
    { 0x265Fu, 0x2660u },
    { 0x2663u, 0x2663u },
    { 0x2665u, 0x2666u },
    { 0x2668u, 0x2668u },
    { 0x267Bu, 0x267Bu },
    { 0x267Eu, 0x267Fu },
    { 0x2692u, 0x2697u },
    { 0x2699u, 0x2699u },
    { 0x269Bu, 0x269Cu },
    { 0x26A0u, 0x26A1u },
    { 0x26A7u, 0x26A7u },
    { 0x26AAu, 0x26ABu },
    { 0x26B0u, 0x26B1u },
    { 0x26BDu, 0x26BEu },
    { 0x26C4u, 0x26C5u },
    { 0x26C8u, 0x26C8u },
    { 0x26CEu, 0x26CFu },
    { 0x26D1u, 0x26D1u },
    { 0x26D3u, 0x26D4u },
    { 0x26E9u, 0x26EAu },
    { 0x26F0u, 0x26F5u },
    { 0x26F7u, 0x26FAu },
    { 0x26FDu, 0x26FDu },
    { 0x2702u, 0x2702u },
    { 0x2705u, 0x2705u },
    { 0x2708u, 0x270Du },
    { 0x270Fu, 0x270Fu },
    { 0x2712u, 0x2712u },
    { 0x2714u, 0x2714u },
    { 0x2716u, 0x2716u },
    { 0x271Du, 0x271Du },
    { 0x2721u, 0x2721u },
    { 0x2728u, 0x2728u },
    { 0x2733u, 0x2734u },
    { 0x2744u, 0x2744u },
    { 0x2747u, 0x2747u },
    { 0x274Cu, 0x274Cu },
    { 0x274Eu, 0x274Eu },
    { 0x2753u, 0x2755u },
    { 0x2757u, 0x2757u },
    { 0x2763u, 0x2764u },
    { 0x2795u, 0x2797u },
    { 0x27A1u, 0x27A1u },
    { 0x27B0u, 0x27B0u },
    { 0x27BFu, 0x27BFu },
    { 0x2934u, 0x2935u },
    { 0x2B05u, 0x2B07u },
    { 0x2B1Bu, 0x2B1Cu },
    { 0x2B50u, 0x2B50u },
    { 0x2B55u, 0x2B55u },
    { 0x3030u, 0x3030u },
    { 0x303Du, 0x303Du },
    { 0x3297u, 0x3297u },
    { 0x3299u, 0x3299u },
    { 0x1F004u, 0x1F004u },
    { 0x1F02Cu, 0x1F02Fu },
    { 0x1F094u, 0x1F09Fu },
    { 0x1F0AFu, 0x1F0B0u },
    { 0x1F0C0u, 0x1F0C0u },
    { 0x1F0CFu, 0x1F0D0u },
    { 0x1F0F6u, 0x1F0FFu },
    { 0x1F170u, 0x1F171u },
    { 0x1F17Eu, 0x1F17Fu },
    { 0x1F18Eu, 0x1F18Eu },
    { 0x1F191u, 0x1F19Au },
    { 0x1F1AFu, 0x1F1E5u },
    { 0x1F201u, 0x1F20Fu },
    { 0x1F21Au, 0x1F21Au },
    { 0x1F22Fu, 0x1F22Fu },
    { 0x1F232u, 0x1F23Au },
    { 0x1F23Cu, 0x1F23Fu },
    { 0x1F249u, 0x1F25Fu },
    { 0x1F266u, 0x1F321u },
    { 0x1F324u, 0x1F393u },
    { 0x1F396u, 0x1F397u },
    { 0x1F399u, 0x1F39Bu },
    { 0x1F39Eu, 0x1F3F0u },
    { 0x1F3F3u, 0x1F3F5u },
    { 0x1F3F7u, 0x1F3FAu },
    { 0x1F400u, 0x1F4FDu },
    { 0x1F4FFu, 0x1F53Du },
    { 0x1F549u, 0x1F54Eu },
    { 0x1F550u, 0x1F567u },
    { 0x1F56Fu, 0x1F570u },
    { 0x1F573u, 0x1F57Au },
    { 0x1F587u, 0x1F587u },
    { 0x1F58Au, 0x1F58Du },
    { 0x1F590u, 0x1F590u },
    { 0x1F595u, 0x1F596u },
    { 0x1F5A4u, 0x1F5A5u },
    { 0x1F5A8u, 0x1F5A8u },
    { 0x1F5B1u, 0x1F5B2u },
    { 0x1F5BCu, 0x1F5BCu },
    { 0x1F5C2u, 0x1F5C4u },
    { 0x1F5D1u, 0x1F5D3u },
    { 0x1F5DCu, 0x1F5DEu },
    { 0x1F5E1u, 0x1F5E1u },
    { 0x1F5E3u, 0x1F5E3u },
    { 0x1F5E8u, 0x1F5E8u },
    { 0x1F5EFu, 0x1F5EFu },
    { 0x1F5F3u, 0x1F5F3u },
    { 0x1F5FAu, 0x1F64Fu },
    { 0x1F680u, 0x1F6C5u },
    { 0x1F6CBu, 0x1F6D2u },
    { 0x1F6D5u, 0x1F6E5u },
    { 0x1F6E9u, 0x1F6E9u },
    { 0x1F6EBu, 0x1F6F0u },
    { 0x1F6F3u, 0x1F6FFu },
    { 0x1F7DCu, 0x1F7F0u },
    { 0x1F80Cu, 0x1F80Fu },
    { 0x1F848u, 0x1F84Fu },
    { 0x1F85Au, 0x1F85Fu },
    { 0x1F888u, 0x1F88Fu },
    { 0x1F8AEu, 0x1F8AFu },
    { 0x1F8BCu, 0x1F8BFu },
    { 0x1F8C2u, 0x1F8CFu },
    { 0x1F8D9u, 0x1F8FFu },
    { 0x1F90Cu, 0x1F93Au },
    { 0x1F93Cu, 0x1F945u },
    { 0x1F947u, 0x1F9FFu },
    { 0x1FA58u, 0x1FA5Fu },
    { 0x1FA6Eu, 0x1FAFFu },
    { 0x1FC00u, 0x1FFFDu },
};

static const vl_unicode_range vl_unicode_incb_consonant_ranges[] = {
    { 0x915u, 0x939u },
    { 0x958u, 0x95Fu },
    { 0x978u, 0x97Fu },
    { 0x995u, 0x9A8u },
    { 0x9AAu, 0x9B0u },
    { 0x9B2u, 0x9B2u },
    { 0x9B6u, 0x9B9u },
    { 0x9DCu, 0x9DDu },
    { 0x9DFu, 0x9DFu },
    { 0x9F0u, 0x9F1u },
    { 0xA95u, 0xAA8u },
    { 0xAAAu, 0xAB0u },
    { 0xAB2u, 0xAB3u },
    { 0xAB5u, 0xAB9u },
    { 0xAF9u, 0xAF9u },
    { 0xB15u, 0xB28u },
    { 0xB2Au, 0xB30u },
    { 0xB32u, 0xB33u },
    { 0xB35u, 0xB39u },
    { 0xB5Cu, 0xB5Du },
    { 0xB5Fu, 0xB5Fu },
    { 0xB71u, 0xB71u },
    { 0xC15u, 0xC28u },
    { 0xC2Au, 0xC39u },
    { 0xC58u, 0xC5Au },
    { 0xD15u, 0xD3Au },
    { 0x1000u, 0x102Au },
    { 0x103Fu, 0x103Fu },
    { 0x1050u, 0x1055u },
    { 0x105Au, 0x105Du },
    { 0x1061u, 0x1061u },
    { 0x1065u, 0x1066u },
    { 0x106Eu, 0x1070u },
    { 0x1075u, 0x1081u },
    { 0x108Eu, 0x108Eu },
    { 0x1780u, 0x17B3u },
    { 0x1A20u, 0x1A54u },
    { 0x1B0Bu, 0x1B0Cu },
    { 0x1B13u, 0x1B33u },
    { 0x1B45u, 0x1B4Cu },
    { 0x1B83u, 0x1BA0u },
    { 0x1BAEu, 0x1BAFu },
    { 0x1BBBu, 0x1BBDu },
    { 0xA989u, 0xA98Bu },
    { 0xA98Fu, 0xA9B2u },
    { 0xA9E0u, 0xA9E4u },
    { 0xA9E7u, 0xA9EFu },
    { 0xA9FAu, 0xA9FEu },
    { 0xAA60u, 0xAA6Fu },
    { 0xAA71u, 0xAA73u },
    { 0xAA7Au, 0xAA7Au },
    { 0xAA7Eu, 0xAA7Fu },
    { 0xAAE0u, 0xAAEAu },
    { 0xABC0u, 0xABDAu },
    { 0x10A00u, 0x10A00u },
    { 0x10A10u, 0x10A13u },
    { 0x10A15u, 0x10A17u },
    { 0x10A19u, 0x10A35u },
    { 0x11103u, 0x11126u },
    { 0x11144u, 0x11144u },
    { 0x11147u, 0x11147u },
    { 0x11380u, 0x11389u },
    { 0x1138Bu, 0x1138Bu },
    { 0x1138Eu, 0x1138Eu },
    { 0x11390u, 0x113B5u },
    { 0x11900u, 0x11906u },
    { 0x11909u, 0x11909u },
    { 0x1190Cu, 0x11913u },
    { 0x11915u, 0x11916u },
    { 0x11918u, 0x1192Fu },
    { 0x11A00u, 0x11A00u },
    { 0x11A0Bu, 0x11A32u },
    { 0x11A50u, 0x11A50u },
    { 0x11A5Cu, 0x11A83u },
    { 0x11B0Au, 0x11B0Au },
    { 0x11DF1u, 0x11DF1u },
    { 0x11F04u, 0x11F10u },
    { 0x11F12u, 0x11F33u },
};

static const vl_unicode_range vl_unicode_incb_extend_ranges[] = {
    { 0x300u, 0x36Fu },
    { 0x483u, 0x489u },
    { 0x591u, 0x5BDu },
    { 0x5BFu, 0x5BFu },
    { 0x5C1u, 0x5C2u },
    { 0x5C4u, 0x5C5u },
    { 0x5C7u, 0x5C9u },
    { 0x610u, 0x61Au },
    { 0x64Bu, 0x65Fu },
    { 0x670u, 0x670u },
    { 0x6D6u, 0x6DCu },
    { 0x6DFu, 0x6E4u },
    { 0x6E7u, 0x6E8u },
    { 0x6EAu, 0x6EDu },
    { 0x711u, 0x711u },
    { 0x730u, 0x74Au },
    { 0x7A6u, 0x7B0u },
    { 0x7EBu, 0x7F3u },
    { 0x7FDu, 0x7FDu },
    { 0x816u, 0x819u },
    { 0x81Bu, 0x823u },
    { 0x825u, 0x827u },
    { 0x829u, 0x82Du },
    { 0x859u, 0x85Bu },
    { 0x897u, 0x89Fu },
    { 0x8CAu, 0x8E1u },
    { 0x8E3u, 0x902u },
    { 0x93Au, 0x93Au },
    { 0x93Cu, 0x93Cu },
    { 0x941u, 0x948u },
    { 0x951u, 0x957u },
    { 0x962u, 0x963u },
    { 0x981u, 0x981u },
    { 0x9BCu, 0x9BCu },
    { 0x9BEu, 0x9BEu },
    { 0x9C1u, 0x9C4u },
    { 0x9D7u, 0x9D7u },
    { 0x9E2u, 0x9E3u },
    { 0x9FEu, 0x9FEu },
    { 0xA01u, 0xA02u },
    { 0xA3Cu, 0xA3Cu },
    { 0xA41u, 0xA42u },
    { 0xA47u, 0xA48u },
    { 0xA4Bu, 0xA4Du },
    { 0xA51u, 0xA51u },
    { 0xA70u, 0xA71u },
    { 0xA75u, 0xA75u },
    { 0xA81u, 0xA82u },
    { 0xABCu, 0xABCu },
    { 0xAC1u, 0xAC5u },
    { 0xAC7u, 0xAC8u },
    { 0xAE2u, 0xAE3u },
    { 0xAFAu, 0xAFFu },
    { 0xB01u, 0xB01u },
    { 0xB3Cu, 0xB3Cu },
    { 0xB3Eu, 0xB3Fu },
    { 0xB41u, 0xB44u },
    { 0xB53u, 0xB57u },
    { 0xB62u, 0xB63u },
    { 0xB82u, 0xB82u },
    { 0xBBEu, 0xBBEu },
    { 0xBC0u, 0xBC0u },
    { 0xBCDu, 0xBCDu },
    { 0xBD7u, 0xBD7u },
    { 0xC00u, 0xC00u },
    { 0xC04u, 0xC04u },
    { 0xC3Cu, 0xC3Cu },
    { 0xC3Eu, 0xC40u },
    { 0xC46u, 0xC48u },
    { 0xC4Au, 0xC4Cu },
    { 0xC55u, 0xC56u },
    { 0xC62u, 0xC63u },
    { 0xC81u, 0xC81u },
    { 0xCBCu, 0xCBCu },
    { 0xCBFu, 0xCC0u },
    { 0xCC2u, 0xCC2u },
    { 0xCC6u, 0xCC8u },
    { 0xCCAu, 0xCCDu },
    { 0xCD5u, 0xCD6u },
    { 0xCE2u, 0xCE3u },
    { 0xD00u, 0xD01u },
    { 0xD3Bu, 0xD3Cu },
    { 0xD3Eu, 0xD3Eu },
    { 0xD41u, 0xD44u },
    { 0xD57u, 0xD57u },
    { 0xD62u, 0xD63u },
    { 0xD81u, 0xD81u },
    { 0xDCAu, 0xDCAu },
    { 0xDCFu, 0xDCFu },
    { 0xDD2u, 0xDD4u },
    { 0xDD6u, 0xDD6u },
    { 0xDDFu, 0xDDFu },
    { 0xE31u, 0xE31u },
    { 0xE34u, 0xE3Au },
    { 0xE47u, 0xE4Eu },
    { 0xEB1u, 0xEB1u },
    { 0xEB4u, 0xEBCu },
    { 0xEC8u, 0xECEu },
    { 0xF18u, 0xF19u },
    { 0xF35u, 0xF35u },
    { 0xF37u, 0xF37u },
    { 0xF39u, 0xF39u },
    { 0xF71u, 0xF7Eu },
    { 0xF80u, 0xF84u },
    { 0xF86u, 0xF87u },
    { 0xF8Du, 0xF97u },
    { 0xF99u, 0xFBCu },
    { 0xFC6u, 0xFC6u },
    { 0x102Du, 0x1030u },
    { 0x1032u, 0x1037u },
    { 0x103Au, 0x103Au },
    { 0x103Du, 0x103Eu },
    { 0x1058u, 0x1059u },
    { 0x105Eu, 0x1060u },
    { 0x1071u, 0x1074u },
    { 0x1082u, 0x1082u },
    { 0x1085u, 0x1086u },
    { 0x108Du, 0x108Du },
    { 0x109Du, 0x109Du },
    { 0x135Du, 0x135Fu },
    { 0x1712u, 0x1715u },
    { 0x1732u, 0x1734u },
    { 0x1752u, 0x1753u },
    { 0x1772u, 0x1773u },
    { 0x17B4u, 0x17B5u },
    { 0x17B7u, 0x17BDu },
    { 0x17C6u, 0x17C6u },
    { 0x17C9u, 0x17D1u },
    { 0x17D3u, 0x17D3u },
    { 0x17DDu, 0x17DDu },
    { 0x180Bu, 0x180Du },
    { 0x180Fu, 0x180Fu },
    { 0x1885u, 0x1886u },
    { 0x18A9u, 0x18A9u },
    { 0x1920u, 0x1922u },
    { 0x1927u, 0x1928u },
    { 0x1932u, 0x1932u },
    { 0x1939u, 0x193Bu },
    { 0x1A17u, 0x1A18u },
    { 0x1A1Bu, 0x1A1Bu },
    { 0x1A56u, 0x1A56u },
    { 0x1A58u, 0x1A5Eu },
    { 0x1A62u, 0x1A62u },
    { 0x1A65u, 0x1A6Cu },
    { 0x1A73u, 0x1A7Cu },
    { 0x1A7Fu, 0x1A7Fu },
    { 0x1AB0u, 0x1AF0u },
    { 0x1B00u, 0x1B03u },
    { 0x1B34u, 0x1B3Du },
    { 0x1B42u, 0x1B43u },
    { 0x1B6Bu, 0x1B73u },
    { 0x1B80u, 0x1B81u },
    { 0x1BA2u, 0x1BA5u },
    { 0x1BA8u, 0x1BAAu },
    { 0x1BACu, 0x1BADu },
    { 0x1BE6u, 0x1BE6u },
    { 0x1BE8u, 0x1BE9u },
    { 0x1BEDu, 0x1BEDu },
    { 0x1BEFu, 0x1BF3u },
    { 0x1C2Cu, 0x1C33u },
    { 0x1C36u, 0x1C37u },
    { 0x1CD0u, 0x1CD2u },
    { 0x1CD4u, 0x1CE0u },
    { 0x1CE2u, 0x1CE8u },
    { 0x1CEDu, 0x1CEDu },
    { 0x1CF4u, 0x1CF4u },
    { 0x1CF8u, 0x1CF9u },
    { 0x1DC0u, 0x1DFFu },
    { 0x200Du, 0x200Du },
    { 0x20D0u, 0x20F0u },
    { 0x2CEFu, 0x2CF1u },
    { 0x2D7Fu, 0x2D7Fu },
    { 0x2DE0u, 0x2DFFu },
    { 0x302Au, 0x302Fu },
    { 0x3099u, 0x309Au },
    { 0xA66Fu, 0xA672u },
    { 0xA674u, 0xA67Du },
    { 0xA69Eu, 0xA69Fu },
    { 0xA6F0u, 0xA6F1u },
    { 0xA802u, 0xA802u },
    { 0xA806u, 0xA806u },
    { 0xA80Bu, 0xA80Bu },
    { 0xA825u, 0xA826u },
    { 0xA82Cu, 0xA82Cu },
    { 0xA8C4u, 0xA8C5u },
    { 0xA8E0u, 0xA8F1u },
    { 0xA8FFu, 0xA8FFu },
    { 0xA926u, 0xA92Du },
    { 0xA947u, 0xA951u },
    { 0xA953u, 0xA953u },
    { 0xA980u, 0xA982u },
    { 0xA9B3u, 0xA9B3u },
    { 0xA9B6u, 0xA9B9u },
    { 0xA9BCu, 0xA9BDu },
    { 0xA9E5u, 0xA9E5u },
    { 0xAA29u, 0xAA2Eu },
    { 0xAA31u, 0xAA32u },
    { 0xAA35u, 0xAA36u },
    { 0xAA43u, 0xAA43u },
    { 0xAA4Cu, 0xAA4Cu },
    { 0xAA7Cu, 0xAA7Cu },
    { 0xAAB0u, 0xAAB0u },
    { 0xAAB2u, 0xAAB4u },
    { 0xAAB7u, 0xAAB8u },
    { 0xAABEu, 0xAABFu },
    { 0xAAC1u, 0xAAC1u },
    { 0xAAECu, 0xAAEDu },
    { 0xABE5u, 0xABE5u },
    { 0xABE8u, 0xABE8u },
    { 0xABEDu, 0xABEDu },
    { 0xFB1Eu, 0xFB1Eu },
    { 0xFE00u, 0xFE0Fu },
    { 0xFE20u, 0xFE2Fu },
    { 0xFF9Eu, 0xFF9Fu },
    { 0x101FDu, 0x101FDu },
    { 0x102E0u, 0x102E0u },
    { 0x10376u, 0x1037Au },
    { 0x10A01u, 0x10A03u },
    { 0x10A05u, 0x10A06u },
    { 0x10A0Cu, 0x10A0Fu },
    { 0x10A38u, 0x10A3Au },
    { 0x10AE5u, 0x10AE6u },
    { 0x10D24u, 0x10D27u },
    { 0x10D69u, 0x10D6Du },
    { 0x10EABu, 0x10EACu },
    { 0x10ECBu, 0x10ECFu },
    { 0x10EF0u, 0x10EFFu },
    { 0x10F46u, 0x10F50u },
    { 0x10F82u, 0x10F85u },
    { 0x11001u, 0x11001u },
    { 0x11038u, 0x11046u },
    { 0x11070u, 0x11070u },
    { 0x11073u, 0x11074u },
    { 0x1107Fu, 0x11081u },
    { 0x110B3u, 0x110B6u },
    { 0x110B9u, 0x110BAu },
    { 0x110C2u, 0x110C2u },
    { 0x11100u, 0x11102u },
    { 0x11127u, 0x1112Bu },
    { 0x1112Du, 0x11132u },
    { 0x11134u, 0x11134u },
    { 0x11173u, 0x11173u },
    { 0x11180u, 0x11181u },
    { 0x111B6u, 0x111BEu },
    { 0x111C0u, 0x111C0u },
    { 0x111C9u, 0x111CCu },
    { 0x111CFu, 0x111CFu },
    { 0x1122Fu, 0x11231u },
    { 0x11234u, 0x11237u },
    { 0x1123Eu, 0x1123Eu },
    { 0x11241u, 0x11241u },
    { 0x112DFu, 0x112DFu },
    { 0x112E3u, 0x112EAu },
    { 0x11300u, 0x11301u },
    { 0x1133Bu, 0x1133Cu },
    { 0x1133Eu, 0x1133Eu },
    { 0x11340u, 0x11340u },
    { 0x1134Du, 0x1134Du },
    { 0x11357u, 0x11357u },
    { 0x11366u, 0x1136Cu },
    { 0x11370u, 0x11374u },
    { 0x113B8u, 0x113B8u },
    { 0x113BBu, 0x113C0u },
    { 0x113C2u, 0x113C2u },
    { 0x113C5u, 0x113C5u },
    { 0x113C7u, 0x113C9u },
    { 0x113CEu, 0x113CFu },
    { 0x113D2u, 0x113D2u },
    { 0x113E1u, 0x113E2u },
    { 0x11438u, 0x1143Fu },
    { 0x11442u, 0x11444u },
    { 0x11446u, 0x11446u },
    { 0x1145Eu, 0x1145Eu },
    { 0x114B0u, 0x114B0u },
    { 0x114B3u, 0x114B8u },
    { 0x114BAu, 0x114BAu },
    { 0x114BDu, 0x114BDu },
    { 0x114BFu, 0x114C0u },
    { 0x114C2u, 0x114C3u },
    { 0x115AFu, 0x115AFu },
    { 0x115B2u, 0x115B5u },
    { 0x115BCu, 0x115BDu },
    { 0x115BFu, 0x115C0u },
    { 0x115DCu, 0x115DDu },
    { 0x11633u, 0x1163Au },
    { 0x1163Du, 0x1163Du },
    { 0x1163Fu, 0x11640u },
    { 0x116ABu, 0x116ABu },
    { 0x116ADu, 0x116ADu },
    { 0x116B0u, 0x116B7u },
    { 0x1171Du, 0x1171Du },
    { 0x1171Fu, 0x1171Fu },
    { 0x11722u, 0x11725u },
    { 0x11727u, 0x1172Bu },
    { 0x1182Fu, 0x11837u },
    { 0x11839u, 0x1183Au },
    { 0x11930u, 0x11930u },
    { 0x1193Bu, 0x1193Du },
    { 0x11943u, 0x11943u },
    { 0x119D4u, 0x119D7u },
    { 0x119DAu, 0x119DBu },
    { 0x119E0u, 0x119E0u },
    { 0x11A01u, 0x11A0Au },
    { 0x11A33u, 0x11A38u },
    { 0x11A3Bu, 0x11A3Eu },
    { 0x11A51u, 0x11A56u },
    { 0x11A59u, 0x11A5Bu },
    { 0x11A8Au, 0x11A96u },
    { 0x11A98u, 0x11A98u },
    { 0x11B60u, 0x11B60u },
    { 0x11B62u, 0x11B64u },
    { 0x11B66u, 0x11B66u },
    { 0x11C30u, 0x11C36u },
    { 0x11C38u, 0x11C3Du },
    { 0x11C3Fu, 0x11C3Fu },
    { 0x11C92u, 0x11CA7u },
    { 0x11CAAu, 0x11CB0u },
    { 0x11CB2u, 0x11CB3u },
    { 0x11CB5u, 0x11CB6u },
    { 0x11D31u, 0x11D36u },
    { 0x11D3Au, 0x11D3Au },
    { 0x11D3Cu, 0x11D3Du },
    { 0x11D3Fu, 0x11D45u },
    { 0x11D47u, 0x11D47u },
    { 0x11D90u, 0x11D91u },
    { 0x11D95u, 0x11D95u },
    { 0x11D97u, 0x11D97u },
    { 0x11DF0u, 0x11DF0u },
    { 0x11EF3u, 0x11EF4u },
    { 0x11F00u, 0x11F01u },
    { 0x11F36u, 0x11F3Au },
    { 0x11F40u, 0x11F41u },
    { 0x11F5Au, 0x11F5Au },
    { 0x13440u, 0x13440u },
    { 0x13447u, 0x13455u },
    { 0x1611Eu, 0x16129u },
    { 0x1612Du, 0x1612Fu },
    { 0x16AF0u, 0x16AF4u },
    { 0x16B30u, 0x16B36u },
    { 0x16F4Fu, 0x16F4Fu },
    { 0x16F8Fu, 0x16F92u },
    { 0x16FE4u, 0x16FE4u },
    { 0x16FF0u, 0x16FF1u },
    { 0x1BC9Du, 0x1BC9Eu },
    { 0x1CF00u, 0x1CF2Du },
    { 0x1CF30u, 0x1CF46u },
    { 0x1D127u, 0x1D128u },
    { 0x1D165u, 0x1D169u },
    { 0x1D16Du, 0x1D172u },
    { 0x1D17Bu, 0x1D182u },
    { 0x1D185u, 0x1D18Bu },
    { 0x1D1AAu, 0x1D1ADu },
    { 0x1D242u, 0x1D244u },
    { 0x1D250u, 0x1D252u },
    { 0x1D25Bu, 0x1D25Cu },
    { 0x1D25Fu, 0x1D25Fu },
    { 0x1D280u, 0x1D281u },
    { 0x1DA00u, 0x1DA36u },
    { 0x1DA3Bu, 0x1DA6Cu },
    { 0x1DA75u, 0x1DA75u },
    { 0x1DA84u, 0x1DA84u },
    { 0x1DA9Bu, 0x1DA9Fu },
    { 0x1DAA1u, 0x1DAAFu },
    { 0x1E000u, 0x1E006u },
    { 0x1E008u, 0x1E018u },
    { 0x1E01Bu, 0x1E021u },
    { 0x1E023u, 0x1E024u },
    { 0x1E026u, 0x1E02Au },
    { 0x1E08Fu, 0x1E08Fu },
    { 0x1E130u, 0x1E136u },
    { 0x1E2AEu, 0x1E2AEu },
    { 0x1E2ECu, 0x1E2EFu },
    { 0x1E4ECu, 0x1E4EFu },
    { 0x1E5EEu, 0x1E5EFu },
    { 0x1E6E3u, 0x1E6E3u },
    { 0x1E6E6u, 0x1E6E6u },
    { 0x1E6EEu, 0x1E6EFu },
    { 0x1E6F5u, 0x1E6F5u },
    { 0x1E8D0u, 0x1E8D6u },
    { 0x1E944u, 0x1E94Au },
    { 0x1F3FBu, 0x1F3FFu },
    { 0xE0020u, 0xE007Fu },
    { 0xE0100u, 0xE01EFu },
};

static const vl_unicode_range vl_unicode_incb_linker_ranges[] = {
    { 0x94Du, 0x94Du },
    { 0x9CDu, 0x9CDu },
    { 0xACDu, 0xACDu },
    { 0xB4Du, 0xB4Du },
    { 0xC4Du, 0xC4Du },
    { 0xD4Du, 0xD4Du },
    { 0x1039u, 0x1039u },
    { 0x17D2u, 0x17D2u },
    { 0x1A60u, 0x1A60u },
    { 0x1B44u, 0x1B44u },
    { 0x1BABu, 0x1BABu },
    { 0x1CF5u, 0x1CF6u },
    { 0xA9C0u, 0xA9C0u },
    { 0xAAF6u, 0xAAF6u },
    { 0x10A3Fu, 0x10A3Fu },
    { 0x11133u, 0x11133u },
    { 0x113D0u, 0x113D0u },
    { 0x1193Eu, 0x1193Eu },
    { 0x11A3Au, 0x11A3Au },
    { 0x11A47u, 0x11A47u },
    { 0x11A99u, 0x11A99u },
    { 0x11F42u, 0x11F42u },
};
/* ---- End src/vl_unicode_grapheme.h ---- */


/* ---- Begin src/vl_core.c ---- */
/*
 * vl_core.c — Runtime, arena, context, state map, input, hit-testing & cmd stream
 */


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
/* ---- End src/vl_core.c ---- */


/* ---- Begin src/vl_style.c ---- */
/*
 * vl_style.c — Color math, CSS gradients, shadows & curated design-system themes
 */

/* ============================================================================
 * COLOR UTILITIES
 * ========================================================================= */

ui_color ui_hex(uint32_t rgb) {
    return UI_RGBA((rgb >> 16) & 0xFFu, (rgb >> 8) & 0xFFu, rgb & 0xFFu, 255u);
}

ui_color ui_hexa(uint32_t rgba) {
    return UI_RGBA((rgba >> 24) & 0xFFu, (rgba >> 16) & 0xFFu, (rgba >> 8) & 0xFFu, rgba & 0xFFu);
}

static float vl_hue2rgb(float p, float q, float t) {
    if (t < 0.0f) t += 1.0f;
    if (t > 1.0f) t -= 1.0f;
    if (t < 1.0f / 6.0f) return p + (q - p) * 6.0f * t;
    if (t < 0.5f)        return q;
    if (t < 2.0f / 3.0f) return p + (q - p) * (2.0f / 3.0f - t) * 6.0f;
    return p;
}

ui_color ui_hsl(float h_deg, float s, float l, float a) {
    float h = vl_fmodf(h_deg, 360.0f);
    if (h < 0.0f) h += 360.0f;
    h /= 360.0f;
    s = vl_clampf(s, 0.0f, 1.0f);
    l = vl_clampf(l, 0.0f, 1.0f);
    a = vl_clampf(a, 0.0f, 1.0f);

    float r, g, b;
    if (s <= 0.0001f) {
        r = g = b = l;
    } else {
        float q = l < 0.5f ? l * (1.0f + s) : (l + s - l * s);
        float p = 2.0f * l - q;
        r = vl_hue2rgb(p, q, h + 1.0f / 3.0f);
        g = vl_hue2rgb(p, q, h);
        b = vl_hue2rgb(p, q, h - 1.0f / 3.0f);
    }
    return UI_RGBA(
        (uint8_t)vl_roundf(r * 255.0f),
        (uint8_t)vl_roundf(g * 255.0f),
        (uint8_t)vl_roundf(b * 255.0f),
        (uint8_t)vl_roundf(a * 255.0f)
    );
}

ui_color ui_alpha(ui_color c, float alpha_01) {
    float a = ((float)c.a / 255.0f) * vl_clampf(alpha_01, 0.0f, 1.0f);
    c.a = (uint8_t)vl_roundf(a * 255.0f);
    return c;
}

ui_color ui_mix(ui_color a, ui_color b, float t) {
    t = vl_clampf(t, 0.0f, 1.0f);
    /* If interpolating from full transparent, adopt target RGB to avoid dark fringe */
    if (a.a == 0 && b.a > 0) { a.r = b.r; a.g = b.g; a.b = b.b; }
    else if (b.a == 0 && a.a > 0) { b.r = a.r; b.g = a.g; b.b = a.b; }
    return UI_RGBA(
        (uint8_t)vl_roundf(vl_lerpf((float)a.r, (float)b.r, t)),
        (uint8_t)vl_roundf(vl_lerpf((float)a.g, (float)b.g, t)),
        (uint8_t)vl_roundf(vl_lerpf((float)a.b, (float)b.b, t)),
        (uint8_t)vl_roundf(vl_lerpf((float)a.a, (float)b.a, t))
    );
}

ui_color ui_lighten(ui_color c, float amount_01) {
    ui_color white = UI_RGBA(255, 255, 255, c.a);
    return ui_mix(c, white, vl_clampf(amount_01, 0.0f, 1.0f));
}

ui_color ui_darken(ui_color c, float amount_01) {
    ui_color black = UI_RGBA(0, 0, 0, c.a);
    return ui_mix(c, black, vl_clampf(amount_01, 0.0f, 1.0f));
}

ui_color ui_contrast_text(ui_color bg) {
    /* Perceived relative luminance (WCAG sRGB approx) */
    float lum = (0.2126f * (float)bg.r + 0.7152f * (float)bg.g + 0.0722f * (float)bg.b) / 255.0f;
    return lum > 0.58f ? ui_hex(0x0F172A) : UI_COLOR_WHITE;
}

bool ui_color_eq(ui_color a, ui_color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

/* ============================================================================
 * GRADIENTS & SHADOWS
 * ========================================================================= */

ui_gradient ui_linear_gradient(float angle_deg, ui_color from, ui_color to) {
    ui_gradient g;
    vl_memset(&g, 0, sizeof(g));
    g.type = UI_GRAD_LINEAR;
    g.angle_deg = angle_deg;
    g.stop_count = 2;
    g.stops[0] = (ui_gradient_stop){ 0.0f, from };
    g.stops[1] = (ui_gradient_stop){ 1.0f, to };
    return g;
}

ui_gradient ui_linear_gradient3(float angle_deg, ui_color c0, float mid_pos, ui_color c1, ui_color c2) {
    ui_gradient g;
    vl_memset(&g, 0, sizeof(g));
    g.type = UI_GRAD_LINEAR;
    g.angle_deg = angle_deg;
    g.stop_count = 3;
    g.stops[0] = (ui_gradient_stop){ 0.0f, c0 };
    g.stops[1] = (ui_gradient_stop){ vl_clampf(mid_pos, 0.01f, 0.99f), c1 };
    g.stops[2] = (ui_gradient_stop){ 1.0f, c2 };
    return g;
}

ui_gradient ui_radial_gradient(ui_color inner, ui_color outer) {
    ui_gradient g;
    vl_memset(&g, 0, sizeof(g));
    g.type = UI_GRAD_RADIAL;
    g.stop_count = 2;
    g.stops[0] = (ui_gradient_stop){ 0.0f, inner };
    g.stops[1] = (ui_gradient_stop){ 1.0f, outer };
    return g;
}

ui_shadow ui_shadow_make(float ox, float oy, float blur, float spread, ui_color color) {
    ui_shadow s;
    vl_memset(&s, 0, sizeof(s));
    s.offset_x = ox;
    s.offset_y = oy;
    s.blur = blur;
    s.spread = spread;
    s.color = color;
    return s;
}

ui_shadow ui_shadow_glow(ui_color color, float blur, float spread) {
    return ui_shadow_make(0.0f, 0.0f, blur, spread, color);
}

ui_inset_shadow ui_shadow_inset(float ox, float oy, float blur, float spread, ui_color color) {
    ui_inset_shadow s;
    s.offset_x = ox;
    s.offset_y = oy;
    s.blur     = blur > 0.0f ? blur : 0.0f;
    s.spread   = spread;
    s.color    = color;
    return s;
}

/* ============================================================================
 * CURATED DESIGN-SYSTEM THEMES
 * ========================================================================= */

static void vl_init_common_metrics(ui_theme *t) {
    ui_theme_apply_radius(t, 1.0f);

    t->font_size_xs   = 11.0f;
    t->font_size_sm   = 12.0f;
    t->font_size_base = 13.5f;
    t->font_size_md   = 15.0f;
    t->font_size_lg   = 17.5f;
    t->font_size_xl   = 21.0f;
    t->font_size_2xl  = 26.0f;

    if (!t->is_dark) {
        /* Crisp Tailwind/Stripe dual-layer soft shadows for light mode */
        t->shadow_xs = (ui_shadow){
            0.0f, 1.0f, 2.0f, 0.0f, UI_RGBA(15, 23, 42, 13),
            0.0f, 0.0f, UI_COLOR_NONE
        };
        t->shadow_sm = (ui_shadow){
            0.0f, 1.0f, 3.0f, 0.0f, UI_RGBA(15, 23, 42, 18),
            1.0f, 2.0f, UI_RGBA(15, 23, 42, 10)
        };
        t->shadow_md = (ui_shadow){
            0.0f, 4.0f, 10.0f, -1.0f, UI_RGBA(15, 23, 42, 22),
            2.0f, 4.0f, UI_RGBA(15, 23, 42, 12)
        };
        t->shadow_lg = (ui_shadow){
            0.0f, 12.0f, 24.0f, -3.0f, UI_RGBA(15, 23, 42, 28),
            4.0f, 8.0f, UI_RGBA(15, 23, 42, 14)
        };
        t->shadow_xl = (ui_shadow){
            0.0f, 22.0f, 42.0f, -6.0f, UI_RGBA(15, 23, 42, 38),
            8.0f, 14.0f, UI_RGBA(15, 23, 42, 18)
        };
        t->overlay         = UI_RGBA(15, 23, 42, 115);
        t->scrollbar       = UI_RGBA(100, 116, 139, 72);
        t->scrollbar_hover = UI_RGBA(71, 85, 105, 135);
        t->tooltip_bg      = ui_hex(0x0F172A);
        t->tooltip_text    = ui_hex(0xF8FAFC);
    } else {
        /* Rich deep shadows for dark surfaces */
        t->shadow_xs = (ui_shadow){
            0.0f, 1.0f, 2.0f, 0.0f, UI_RGBA(0, 0, 0, 64),
            0.0f, 0.0f, UI_COLOR_NONE
        };
        t->shadow_sm = (ui_shadow){
            0.0f, 2.0f, 5.0f, 0.0f, UI_RGBA(0, 0, 0, 82),
            1.0f, 2.0f, UI_RGBA(0, 0, 0, 48)
        };
        t->shadow_md = (ui_shadow){
            0.0f, 6.0f, 14.0f, -1.0f, UI_RGBA(0, 0, 0, 110),
            2.0f, 5.0f, UI_RGBA(0, 0, 0, 60)
        };
        t->shadow_lg = (ui_shadow){
            0.0f, 14.0f, 28.0f, -3.0f, UI_RGBA(0, 0, 0, 138),
            5.0f, 10.0f, UI_RGBA(0, 0, 0, 72)
        };
        t->shadow_xl = (ui_shadow){
            0.0f, 24.0f, 48.0f, -6.0f, UI_RGBA(0, 0, 0, 168),
            8.0f, 16.0f, UI_RGBA(0, 0, 0, 90)
        };
        t->overlay         = UI_RGBA(2, 6, 14, 168);
        t->scrollbar       = UI_RGBA(148, 163, 184, 65);
        t->scrollbar_hover = UI_RGBA(148, 163, 184, 125);
        t->tooltip_bg      = ui_hex(0xF8FAFC);
        t->tooltip_text    = ui_hex(0x0F172A);
    }
}

void ui_theme_apply_radius(ui_theme *t, float scale) {
    if (!t) return;
    scale = vl_clampf(scale, 0.0f, 2.0f);
    t->radius_scale = scale;
    t->radius_xs = vl_roundf(4.0f  * scale);
    t->radius_sm = vl_roundf(6.0f  * scale);
    t->radius_md = vl_roundf(8.0f  * scale);
    t->radius_lg = vl_roundf(12.0f * scale);
    t->radius_xl = vl_roundf(16.0f * scale);
}

void ui_theme_apply_accent(ui_theme *t, ui_color accent) {
    if (!t) return;
    t->accent = accent;
    if (t->is_dark) {
        t->accent_hover  = ui_lighten(accent, 0.10f);
        t->accent_active = ui_darken(accent, 0.08f);
        t->accent_soft   = ui_alpha(accent, 0.16f);
        t->accent_border = ui_alpha(accent, 0.38f);
        t->focus_ring    = ui_alpha(accent, 0.34f);
        t->selection     = ui_alpha(accent, 0.32f);
    } else {
        t->accent_hover  = ui_darken(accent, 0.09f);
        t->accent_active = ui_darken(accent, 0.16f);
        t->accent_soft   = ui_alpha(accent, 0.10f);
        t->accent_border = ui_alpha(accent, 0.30f);
        t->focus_ring    = ui_alpha(accent, 0.24f);
        t->selection     = ui_alpha(accent, 0.20f);
    }
    t->text_on_accent = ui_contrast_text(accent);
    t->chart[0] = accent;
}

ui_theme ui_theme_make(ui_theme_preset preset) {
    ui_theme t;
    vl_memset(&t, 0, sizeof(t));

    switch (preset) {
        case UI_THEME_DARK:
            t.name           = "Obsidian";
            t.is_dark        = true;
            t.bg_canvas      = ui_hex(0x0B0E14);
            t.bg_sidebar     = ui_hex(0x0E121A);
            t.bg_surface     = ui_hex(0x131822);
            t.bg_elevated    = ui_hex(0x1A202E);
            t.bg_subtle      = ui_hex(0x171D29);
            t.bg_hover       = ui_hex(0x1E2636);
            t.bg_active      = ui_hex(0x252F42);
            t.bg_input       = ui_hex(0x0F131C);
            t.border         = ui_hex(0x232B3B);
            t.border_subtle  = ui_hex(0x1B2230);
            t.border_strong  = ui_hex(0x333F56);
            t.text_primary   = ui_hex(0xF1F5F9);
            t.text_secondary = ui_hex(0xB4C0D3);
            t.text_muted     = ui_hex(0x76839A);
            t.success        = ui_hex(0x22C55E);
            t.warning        = ui_hex(0xF59E0B);
            t.danger         = ui_hex(0xEF4444);
            t.info           = ui_hex(0x38BDF8);
            t.chart[0]       = ui_hex(0x6366F1);
            t.chart[1]       = ui_hex(0x22D3EE);
            t.chart[2]       = ui_hex(0x34D399);
            t.chart[3]       = ui_hex(0xFBBF24);
            t.chart[4]       = ui_hex(0xF472B6);
            t.chart[5]       = ui_hex(0xA78BFA);
            ui_theme_apply_accent(&t, ui_hex(0x6366F1));
            break;

        case UI_THEME_PAPER:
            t.name           = "Atelier Paper";
            t.is_dark        = false;
            t.bg_canvas      = ui_hex(0xF6F2EA);
            t.bg_sidebar     = ui_hex(0xEFEAE0);
            t.bg_surface     = ui_hex(0xFFFDFA);
            t.bg_elevated    = ui_hex(0xFFFFFF);
            t.bg_subtle      = ui_hex(0xF1ECE2);
            t.bg_hover       = ui_hex(0xEAE3D6);
            t.bg_active      = ui_hex(0xE1D8C8);
            t.bg_input       = ui_hex(0xFFFDFA);
            t.border         = ui_hex(0xE2DACB);
            t.border_subtle  = ui_hex(0xECE6DA);
            t.border_strong  = ui_hex(0xC9BFAE);
            t.text_primary   = ui_hex(0x1C1917);
            t.text_secondary = ui_hex(0x44403C);
            t.text_muted     = ui_hex(0x78716C);
            t.success        = ui_hex(0x15803D);
            t.warning        = ui_hex(0xB45309);
            t.danger         = ui_hex(0xB91C1C);
            t.info           = ui_hex(0x0369A1);
            t.chart[0]       = ui_hex(0xC2512A);
            t.chart[1]       = ui_hex(0x2A7B6F);
            t.chart[2]       = ui_hex(0xD98A2B);
            t.chart[3]       = ui_hex(0x52658F);
            t.chart[4]       = ui_hex(0x9E4770);
            t.chart[5]       = ui_hex(0x6B8E4E);
            ui_theme_apply_accent(&t, ui_hex(0xC2512A));
            break;

        case UI_THEME_NORDIC:
            t.name           = "Fjord";
            t.is_dark        = true;
            t.bg_canvas      = ui_hex(0x0D1525);
            t.bg_sidebar     = ui_hex(0x101A2D);
            t.bg_surface     = ui_hex(0x152238);
            t.bg_elevated    = ui_hex(0x1C2D48);
            t.bg_subtle      = ui_hex(0x192740);
            t.bg_hover       = ui_hex(0x213352);
            t.bg_active      = ui_hex(0x283E63);
            t.bg_input       = ui_hex(0x101B2E);
            t.border         = ui_hex(0x253855);
            t.border_subtle  = ui_hex(0x1D2D46);
            t.border_strong  = ui_hex(0x365077);
            t.text_primary   = ui_hex(0xECF3FC);
            t.text_secondary = ui_hex(0xB3C5DE);
            t.text_muted     = ui_hex(0x7A91B0);
            t.success        = ui_hex(0x34D399);
            t.warning        = ui_hex(0xFBBF24);
            t.danger         = ui_hex(0xF87171);
            t.info           = ui_hex(0x38BDF8);
            t.chart[0]       = ui_hex(0x38BDF8);
            t.chart[1]       = ui_hex(0x818CF8);
            t.chart[2]       = ui_hex(0x34D399);
            t.chart[3]       = ui_hex(0xFBBF24);
            t.chart[4]       = ui_hex(0xFB7185);
            t.chart[5]       = ui_hex(0x2DD4BF);
            ui_theme_apply_accent(&t, ui_hex(0x38BDF8));
            break;

        case UI_THEME_FOREST:
            t.name           = "Botanical";
            t.is_dark        = true;
            t.bg_canvas      = ui_hex(0x0B1210);
            t.bg_sidebar     = ui_hex(0x0E1714);
            t.bg_surface     = ui_hex(0x131F1B);
            t.bg_elevated    = ui_hex(0x192924);
            t.bg_subtle      = ui_hex(0x16241F);
            t.bg_hover       = ui_hex(0x1E302A);
            t.bg_active      = ui_hex(0x253B33);
            t.bg_input       = ui_hex(0x0F1815);
            t.border         = ui_hex(0x233830);
            t.border_subtle  = ui_hex(0x1B2B25);
            t.border_strong  = ui_hex(0x325045);
            t.text_primary   = ui_hex(0xECFDF5);
            t.text_secondary = ui_hex(0xB2CFC2);
            t.text_muted     = ui_hex(0x739587);
            t.success        = ui_hex(0x10B981);
            t.warning        = ui_hex(0xF59E0B);
            t.danger         = ui_hex(0xF87171);
            t.info           = ui_hex(0x38BDF8);
            t.chart[0]       = ui_hex(0x10B981);
            t.chart[1]       = ui_hex(0x2DD4BF);
            t.chart[2]       = ui_hex(0xA3E635);
            t.chart[3]       = ui_hex(0xFBBF24);
            t.chart[4]       = ui_hex(0x60A5FA);
            t.chart[5]       = ui_hex(0xF472B6);
            ui_theme_apply_accent(&t, ui_hex(0x10B981));
            break;

        case UI_THEME_LIGHT:
        default:
            t.name           = "Daylight";
            t.is_dark        = false;
            t.bg_canvas      = ui_hex(0xF6F8FB);
            t.bg_sidebar     = ui_hex(0xFFFFFF);
            t.bg_surface     = ui_hex(0xFFFFFF);
            t.bg_elevated    = ui_hex(0xFFFFFF);
            t.bg_subtle      = ui_hex(0xF1F4F9);
            t.bg_hover       = ui_hex(0xEDF1F7);
            t.bg_active      = ui_hex(0xE2E8F0);
            t.bg_input       = ui_hex(0xFFFFFF);
            t.border         = ui_hex(0xE2E8F0);
            t.border_subtle  = ui_hex(0xEEF2F7);
            t.border_strong  = ui_hex(0xCBD5E1);
            t.text_primary   = ui_hex(0x0F172A);
            t.text_secondary = ui_hex(0x334155);
            t.text_muted     = ui_hex(0x64748B);
            t.success        = ui_hex(0x10B981);
            t.warning        = ui_hex(0xD97706);
            t.danger         = ui_hex(0xE11D48);
            t.info           = ui_hex(0x0284C7);
            t.chart[0]       = ui_hex(0x4F46E5);
            t.chart[1]       = ui_hex(0x0EA5E9);
            t.chart[2]       = ui_hex(0x10B981);
            t.chart[3]       = ui_hex(0xF59E0B);
            t.chart[4]       = ui_hex(0xEC4899);
            t.chart[5]       = ui_hex(0x8B5CF6);
            ui_theme_apply_accent(&t, ui_hex(0x4F46E5));
            break;
    }

    float soft_a = t.is_dark ? 0.16f : 0.11f;
    t.success_soft = ui_alpha(t.success, soft_a);
    t.warning_soft = ui_alpha(t.warning, soft_a);
    t.danger_soft  = ui_alpha(t.danger, soft_a);
    t.info_soft    = ui_alpha(t.info, soft_a);

    vl_init_common_metrics(&t);
    return t;
}

const ui_theme *ui_get_theme(void) {
    static ui_theme fallback;
    static bool init = false;
    ui_ctx *ctx = vl_ctx();
    if (ctx) return &ctx->theme;
    if (!init) { fallback = ui_theme_make(UI_THEME_LIGHT); init = true; }
    return &fallback;
}

ui_theme *ui_get_theme_mut(void) {
    ui_ctx *ctx = vl_ctx();
    return ctx ? &ctx->theme : NULL;
}

void vl_apply_accessibility_theme(ui_ctx *ctx) {
    if (!ctx) return;
    ctx->theme = ctx->base_theme;
    if (!ctx->accessibility.high_contrast) return;

    bool dark = ctx->base_theme.is_dark;
    ui_color bg = dark ? UI_RGB(0, 0, 0) : UI_RGB(255, 255, 255);
    ui_color raised = dark ? UI_RGB(8, 8, 8) : UI_RGB(255, 255, 255);
    ui_color text = dark ? UI_RGB(255, 255, 255) : UI_RGB(0, 0, 0);
    ui_color border = dark ? UI_RGB(255, 255, 255) : UI_RGB(0, 0, 0);
    ui_color accent = dark ? ui_hex(0xFFFF00) : ui_hex(0x0033CC);
    ui_color focus = dark ? ui_hex(0x00FFFF) : ui_hex(0x0000CC);

    ctx->theme.bg_canvas = bg;
    ctx->theme.bg_sidebar = bg;
    ctx->theme.bg_surface = raised;
    ctx->theme.bg_elevated = raised;
    ctx->theme.bg_subtle = raised;
    ctx->theme.bg_input = raised;
    ctx->theme.bg_hover = dark ? ui_hex(0x303000) : ui_hex(0xDDE7FF);
    ctx->theme.bg_active = dark ? ui_hex(0x505000) : ui_hex(0xB8CCFF);
    ctx->theme.border = border;
    ctx->theme.border_subtle = border;
    ctx->theme.border_strong = border;
    ctx->theme.text_primary = text;
    ctx->theme.text_secondary = text;
    ctx->theme.text_muted = text;
    ctx->theme.accent = accent;
    ctx->theme.accent_hover = dark ? ui_hex(0xFFFF80) : ui_hex(0x002699);
    ctx->theme.accent_active = dark ? ui_hex(0xFFFFB0) : ui_hex(0x001F7A);
    ctx->theme.accent_soft = ui_alpha(accent, dark ? 0.28f : 0.16f);
    ctx->theme.accent_border = accent;
    ctx->theme.focus_ring = focus;
    ctx->theme.selection = ui_alpha(focus, 0.55f);
    ctx->theme.text_on_accent = ui_contrast_text(accent);
    ctx->theme.scrollbar = border;
    ctx->theme.scrollbar_hover = accent;
    ctx->theme.tooltip_bg = dark ? UI_RGB(0, 0, 0) : UI_RGB(255, 255, 255);
    ctx->theme.tooltip_text = text;
}

void ui_set_accessibility_options(ui_ctx *ctx, ui_accessibility_options options) {
    if (!ctx) return;
    if (options.text_scale <= 0.0f) options.text_scale = 1.0f;
    options.text_scale = vl_clampf(options.text_scale, 0.75f, 2.0f);
    ctx->accessibility = options;
    vl_apply_accessibility_theme(ctx);
}

ui_accessibility_options ui_get_accessibility_options(const ui_ctx *ctx) {
    if (ctx) return ctx->accessibility;
    return (ui_accessibility_options){ false, false, 1.0f };
}

void ui_set_theme(ui_theme theme) {
    ui_ctx *ctx = vl_ctx();
    if (ctx) {
        ctx->base_theme = theme;
        vl_apply_accessibility_theme(ctx);
    }
}

void ui_set_theme_preset(ui_theme_preset preset) {
    ui_ctx *ctx = vl_ctx();
    if (ctx) {
        float prev_scale = ctx->base_theme.radius_scale;
        ctx->base_theme = ui_theme_make(preset);
        ui_theme_apply_radius(&ctx->base_theme, prev_scale);
        vl_apply_accessibility_theme(ctx);
    }
}

float ui_r(float base_radius) {
    const ui_theme *t = ui_get_theme();
    return vl_roundf(base_radius * t->radius_scale);
}
/* ---- End src/vl_style.c ---- */


/* ---- Begin src/vl_anim.c ---- */
/*
 * vl_anim.c — Easing functions, smooth transitions & critically-damped springs
 */

float ui_ease_eval(ui_ease ease, float t) {
    t = vl_clampf(t, 0.0f, 1.0f);
    switch (ease) {
        case UI_EASE_OUT_CUBIC: {
            float u = 1.0f - t;
            return 1.0f - u * u * u;
        }
        case UI_EASE_IN_OUT_CUBIC: {
            if (t < 0.5f) return 4.0f * t * t * t;
            float u = -2.0f * t + 2.0f;
            return 1.0f - (u * u * u) * 0.5f;
        }
        case UI_EASE_OUT_EXPO: {
            return (t >= 0.999f) ? 1.0f : 1.0f - vl_powf(2.0f, -10.0f * t);
        }
        case UI_EASE_OUT_BACK: {
            const float c1 = 1.70158f;
            const float c3 = c1 + 1.0f;
            float u = t - 1.0f;
            return 1.0f + c3 * u * u * u + c1 * u * u;
        }
        case UI_EASE_LINEAR:
        default:
            return t;
    }
}

float vl_step_towards(float cur, float target, float dt, float duration) {
    if (duration <= 0.0001f) return target;
    float step = dt / duration;
    if (cur < target) return vl_minf(target, cur + step);
    if (cur > target) return vl_maxf(target, cur - step);
    return target;
}

float vl_smooth_damp(float cur, float target, float dt, float speed) {
    float diff = target - cur;
    if (vl_fabsf(diff) < 0.0005f) return target;
    float alpha = 1.0f - vl_expf(-speed * dt);
    return cur + diff * vl_clampf(alpha, 0.0f, 1.0f);
}

float ui_animate(const char *id, float target, float duration_sec) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return target;
    vl_widget_state *s = vl_state_get(ctx, vl_id(id), true);
    if (!s) return target;

    if (ctx->accessibility.reduced_motion) {
        s->anim_init = true;
        s->anim_val = s->anim_from = s->anim_target = target;
        s->anim_vel = 0.0f;
        s->anim_elapsed = duration_sec > 0.0f ? duration_sec : 0.0f;
        return target;
    }

    if (!s->anim_init || duration_sec <= 0.001f) {
        s->anim_init = true;
        s->anim_val = target;
        s->anim_from = target;
        s->anim_target = target;
        s->anim_elapsed = duration_sec;
        return target;
    }

    if (vl_fabsf(s->anim_target - target) > 0.0001f) {
        s->anim_from = s->anim_val;
        s->anim_target = target;
        s->anim_elapsed = 0.0f;
    }

    s->anim_elapsed = vl_minf(duration_sec, s->anim_elapsed + ctx->dt);
    float t = s->anim_elapsed / duration_sec;
    float eased = ui_ease_eval(UI_EASE_OUT_CUBIC, t);
    s->anim_val = vl_lerpf(s->anim_from, s->anim_target, eased);
    return s->anim_val;
}

/* Semi-implicit sub-stepped damped harmonic spring (stable at any framerate) */
float ui_spring(const char *id, float target, float stiffness, float damping) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return target;
    vl_widget_state *s = vl_state_get(ctx, vl_id(id), true);
    if (!s) return target;

    if (stiffness <= 0.0f) stiffness = 340.0f;
    if (damping <= 0.0f)   damping   = 26.0f;

    if (ctx->accessibility.reduced_motion) {
        s->anim_init = true;
        s->anim_val = target;
        s->anim_vel = 0.0f;
        s->anim_target = target;
        return target;
    }

    if (!s->anim_init) {
        s->anim_init = true;
        s->anim_val = target;
        s->anim_vel = 0.0f;
        return target;
    }

    /* Sub-step in <= 4ms increments for unconditional stability */
    float rem = ctx->dt;
    while (rem > 0.0f) {
        float h = vl_minf(rem, 0.004f);
        float disp = s->anim_val - target;
        float accel = -stiffness * disp - damping * s->anim_vel;
        s->anim_vel += accel * h;
        s->anim_val += s->anim_vel * h;
        rem -= h;
    }

    if (vl_fabsf(s->anim_val - target) < 0.0005f && vl_fabsf(s->anim_vel) < 0.002f) {
        s->anim_val = target;
        s->anim_vel = 0.0f;
    }
    return s->anim_val;
}

ui_color ui_animate_color(const char *id, ui_color target, float duration_sec) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return target;
    vl_widget_state *s = vl_state_get(ctx, vl_id(id), true);
    if (!s) return target;

    if (ctx->accessibility.reduced_motion) {
        s->col_init = true;
        s->col_cur = target;
        return target;
    }

    if (!s->col_init || duration_sec <= 0.001f) {
        s->col_init = true;
        s->col_cur = target;
        return target;
    }

    float speed = 6.0f / duration_sec;
    float alpha = 1.0f - vl_expf(-speed * ctx->dt);
    s->col_cur = ui_mix(s->col_cur, target, alpha);
    return s->col_cur;
}
/* ---- End src/vl_anim.c ---- */


/* ---- Begin src/vl_layout.c ---- */
/*
 * vl_layout.c — 6-Pass CSS Flexbox Layout Engine, Z-Layer Sorter & DevTools Inspector
 */

static inline float vl_clamp_dim(float v, float mn, float mx) {
    if (mx > 0.0f && v > mx) v = mx;
    if (mn > 0.0f && v < mn) v = mn;
    return v < 0.0f ? 0.0f : v;
}

static inline bool vl_is_flow(const vl_node *n) {
    return n->style.position == UI_POS_RELATIVE;
}

static inline bool vl_is_scroll_y(const vl_node *n) {
    return n->style.overflow_y == UI_OVERFLOW_SCROLL || n->style.overflow_y == UI_OVERFLOW_AUTO;
}

static inline bool vl_is_scroll_x(const vl_node *n) {
    return n->style.overflow_x == UI_OVERFLOW_SCROLL || n->style.overflow_x == UI_OVERFLOW_AUTO;
}

static inline bool vl_clips_children(const vl_node *n) {
    return n->style.clip ||
           n->style.overflow_x != UI_OVERFLOW_VISIBLE ||
           n->style.overflow_y != UI_OVERFLOW_VISIBLE;
}

static inline ui_align vl_child_align(const vl_node *parent, const vl_node *child) {
    if (child->style.align_self != UI_ALIGN_AUTO) return child->style.align_self;
    if (parent->style.align != UI_ALIGN_AUTO) return parent->style.align;
    return UI_ALIGN_START;
}

/* ============================================================================
 * PASS 1: BOTTOM-UP INTRINSIC WIDTHS
 * ========================================================================= */

/* ============================================================================
 * CSS 2D GRID LAYOUT SOLVER (Explicit placement, auto-flow & row/col spans)
 * ========================================================================= */

static int vl_grid_ncols(const ui_style *st) {
    return vl_clampi((int)st->grid_col_count, 1, UI_MAX_GRID_COLS);
}

static bool vl_grid_can_place(const uint16_t occ[VL_MAX_GRID_ROWS], int ncols,
                              int r, int c, int rs, int cs) {
    if (c < 0 || c + cs > ncols || r < 0 || r + rs > VL_MAX_GRID_ROWS) return false;
    uint16_t mask = (uint16_t)(((1u << cs) - 1u) << c);
    for (int rr = r; rr < r + rs; rr++) {
        if ((occ[rr] & mask) != 0) return false;
    }
    return true;
}

static void vl_grid_mark(uint16_t occ[VL_MAX_GRID_ROWS], int r, int c, int rs, int cs) {
    uint16_t mask = (uint16_t)(((1u << cs) - 1u) << c);
    for (int rr = r; rr < r + rs && rr < VL_MAX_GRID_ROWS; rr++) {
        occ[rr] |= mask;
    }
}

static int vl_grid_assign_cells(ui_ctx *ctx, vl_node *n) {
    const ui_style *st = &n->style;
    int ncols = vl_grid_ncols(st);
    uint16_t occ[VL_MAX_GRID_ROWS];
    vl_memset(occ, 0, sizeof(occ));
    int max_row = 0;

    /* Pass A: lock items with both explicit grid_col and grid_row (1-based) */
    for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
        vl_node *ch = &ctx->nodes[c];
        if (!vl_is_flow(ch)) continue;
        int cs = vl_clampi(ch->style.col_span > 0 ? (int)ch->style.col_span : 1, 1, ncols);
        int rs = vl_clampi(ch->style.row_span > 0 ? (int)ch->style.row_span : 1, 1, 16);
        ch->res_cspan = (uint8_t)cs;
        ch->res_rspan = (uint8_t)rs;
        if (ch->style.grid_col > 0 && ch->style.grid_row > 0) {
            int gc = vl_clampi((int)ch->style.grid_col - 1, 0, ncols - cs);
            int gr = vl_clampi((int)ch->style.grid_row - 1, 0, VL_MAX_GRID_ROWS - rs);
            ch->res_gcol = (uint8_t)gc;
            ch->res_grow = (uint8_t)gr;
            vl_grid_mark(occ, gr, gc, rs, cs);
            if (gr + rs > max_row) max_row = gr + rs;
        }
    }

    /* Pass B: CSS auto-placement cursor for remaining flow children */
    int cur_r = 0, cur_c = 0;
    for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
        vl_node *ch = &ctx->nodes[c];
        if (!vl_is_flow(ch)) continue;
        if (ch->style.grid_col > 0 && ch->style.grid_row > 0) continue;
        int cs = (int)ch->res_cspan;
        int rs = (int)ch->res_rspan;
        int placed_r = 0, placed_c = 0;
        bool placed = false;

        if (ch->style.grid_row > 0) {
            int gr = vl_clampi((int)ch->style.grid_row - 1, 0, VL_MAX_GRID_ROWS - rs);
            for (int gc = 0; gc <= ncols - cs; gc++) {
                if (vl_grid_can_place(occ, ncols, gr, gc, rs, cs)) {
                    placed_r = gr; placed_c = gc; placed = true; break;
                }
            }
            if (!placed) { placed_r = gr; placed_c = 0; placed = true; }
        } else if (ch->style.grid_col > 0) {
            int gc = vl_clampi((int)ch->style.grid_col - 1, 0, ncols - cs);
            for (int gr = cur_r; gr <= VL_MAX_GRID_ROWS - rs; gr++) {
                if (vl_grid_can_place(occ, ncols, gr, gc, rs, cs)) {
                    placed_r = gr; placed_c = gc; cur_r = gr; cur_c = gc + cs;
                    placed = true; break;
                }
            }
        } else {
            for (int gr = cur_r; gr <= VL_MAX_GRID_ROWS - rs && !placed; gr++) {
                int start_c = (gr == cur_r) ? cur_c : 0;
                for (int gc = start_c; gc <= ncols - cs; gc++) {
                    if (vl_grid_can_place(occ, ncols, gr, gc, rs, cs)) {
                        placed_r = gr; placed_c = gc;
                        cur_r = gr; cur_c = gc + cs;
                        if (cur_c >= ncols) { cur_r++; cur_c = 0; }
                        placed = true;
                        break;
                    }
                }
            }
        }
        if (!placed) { placed_r = vl_mini(max_row, VL_MAX_GRID_ROWS - rs); placed_c = 0; }
        ch->res_gcol = (uint8_t)placed_c;
        ch->res_grow = (uint8_t)placed_r;
        vl_grid_mark(occ, placed_r, placed_c, rs, cs);
        if (placed_r + rs > max_row) max_row = placed_r + rs;
    }
    return max_row;
}

static void vl_grid_solve_cols(const ui_ctx *ctx, const vl_node *n, float inner_w,
                               float col_w[UI_MAX_GRID_COLS], int *out_ncols) {
    const ui_style *st = &n->style;
    int ncols = vl_grid_ncols(st);
    *out_ncols = ncols;
    float fixed_sum = 0.0f;
    float fr_sum = 0.0f;

    for (int c = 0; c < ncols; c++) {
        ui_grid_track tr = st->grid_cols[c];
        col_w[c] = 0.0f;
        switch (tr.kind) {
            case UI_TRACK_PX:
                col_w[c] = vl_maxf(0.0f, tr.value);
                fixed_sum += col_w[c];
                break;
            case UI_TRACK_AUTO: {
                float mw = 0.0f;
                for (int32_t k = n->first_child; k >= 0; k = ctx->nodes[k].next_sibling) {
                    const vl_node *ch = &ctx->nodes[k];
                    if (!vl_is_flow(ch) || ch->res_gcol != (uint8_t)c || ch->res_cspan != 1) continue;
                    float cw = ch->fit_w + ch->style.margin.left + ch->style.margin.right;
                    if (cw > mw) mw = cw;
                }
                col_w[c] = mw;
                fixed_sum += mw;
                break;
            }
            case UI_TRACK_MINMAX:
                col_w[c] = vl_maxf(0.0f, tr.value);
                fixed_sum += col_w[c];
                fr_sum += (tr.max_fr > 0.0f) ? tr.max_fr : 1.0f;
                break;
            case UI_TRACK_FR:
            default:
                fr_sum += (tr.value > 0.0f) ? tr.value : 1.0f;
                break;
        }
    }

    float gaps = ncols > 1 ? st->gap * (float)(ncols - 1) : 0.0f;
    float rem = vl_maxf(0.0f, inner_w - fixed_sum - gaps);
    if (fr_sum > 0.0001f && rem > 0.0f) {
        for (int c = 0; c < ncols; c++) {
            ui_grid_track tr = st->grid_cols[c];
            if (tr.kind == UI_TRACK_FR) {
                float w = (tr.value > 0.0f) ? tr.value : 1.0f;
                col_w[c] += rem * (w / fr_sum);
            } else if (tr.kind == UI_TRACK_MINMAX) {
                float w = (tr.max_fr > 0.0f) ? tr.max_fr : 1.0f;
                col_w[c] += rem * (w / fr_sum);
            }
        }
    }
}

static int vl_grid_solve_rows(const ui_ctx *ctx, const vl_node *n,
                              float row_h[VL_MAX_GRID_ROWS]) {
    const ui_style *st = &n->style;
    float rgap = st->row_gap > 0.0f ? st->row_gap : st->gap;
    int nrows = 0;
    for (int r = 0; r < VL_MAX_GRID_ROWS; r++) {
        row_h[r] = st->grid_row_height > 0.0f ? st->grid_row_height : 0.0f;
    }

    /* Pass A: single-row items determine baseline row heights */
    for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
        const vl_node *ch = &ctx->nodes[c];
        if (!vl_is_flow(ch)) continue;
        int end_r = (int)ch->res_grow + (int)ch->res_rspan;
        if (end_r > nrows) nrows = end_r;
        if (st->grid_row_height <= 0.0f && ch->res_rspan == 1) {
            float h = ch->fit_h + ch->style.margin.top + ch->style.margin.bottom;
            if (h > row_h[ch->res_grow]) row_h[ch->res_grow] = h;
        }
    }
    /* Pass B: multi-row spanning items expand rows evenly if needed */
    if (st->grid_row_height <= 0.0f) {
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            const vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch) || ch->res_rspan <= 1) continue;
            int r0 = (int)ch->res_grow, rs = (int)ch->res_rspan;
            float need = ch->fit_h + ch->style.margin.top + ch->style.margin.bottom;
            float have = rgap * (float)(rs - 1);
            for (int r = r0; r < r0 + rs && r < VL_MAX_GRID_ROWS; r++) have += row_h[r];
            if (need > have) {
                float add = (need - have) / (float)rs;
                for (int r = r0; r < r0 + rs && r < VL_MAX_GRID_ROWS; r++) row_h[r] += add;
            }
        }
    }
    if (nrows > VL_MAX_GRID_ROWS) nrows = VL_MAX_GRID_ROWS;
    return nrows;
}

static void vl_pass_fit_width(ui_ctx *ctx) {
    for (int32_t i = (int32_t)ctx->node_count - 1; i >= 0; i--) {
        vl_node *n = &ctx->nodes[i];
        const ui_style *st = &n->style;

        if (st->width.kind == UI_SIZE_PX) {
            n->fit_w = vl_clamp_dim(st->width.value, st->min_w, st->max_w);
            continue;
        }
        /* CSS aspect-ratio: derive intrinsic width when height is explicit px */
        if (st->aspect_ratio > 0.001f && st->width.kind == UI_SIZE_FIT &&
            st->height.kind == UI_SIZE_PX && st->height.value > 0.0f) {
            n->fit_w = vl_clamp_dim(st->height.value * st->aspect_ratio, st->min_w, st->max_w);
            continue;
        }

        if (n->kind == VL_NODE_TEXT) {
            float max_lw = 0.0f;
            const char *s = n->text ? n->text : "";
            size_t len = n->text_len;
            size_t start = 0;
            for (size_t k = 0; k <= len; k++) {
                if (k == len || s[k] == '\n') {
                    ui_vec2 m = vl_measure_text_ls(ctx, s + start, k - start,
                                                   n->font_family, n->font_size, n->font_weight,
                                                   n->letter_spacing);
                    /* Tiny safety slack (0.5px) avoids false subpixel wrap on exact fit */
                    if (m.x + 0.5f > max_lw) max_lw = m.x + 0.5f;
                    start = k + 1;
                }
            }
            n->fit_w = vl_clamp_dim(vl_ceilf(max_lw), st->min_w, st->max_w);
            continue;
        }

        float content = 0.0f;
        if (st->dir == UI_DIR_GRID) {
            vl_grid_assign_cells(ctx, n);
            int ncols = vl_grid_ncols(st);
            for (int gc = 0; gc < ncols; gc++) {
                ui_grid_track tr = st->grid_cols[gc];
                if (tr.kind == UI_TRACK_PX || tr.kind == UI_TRACK_MINMAX) {
                    content += vl_maxf(0.0f, tr.value);
                } else {
                    float cw_max = 0.0f;
                    for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                        vl_node *ch = &ctx->nodes[c];
                        if (!vl_is_flow(ch) || ch->res_gcol != (uint8_t)gc || ch->res_cspan != 1) continue;
                        float cw = ch->fit_w + ch->style.margin.left + ch->style.margin.right;
                        if (cw > cw_max) cw_max = cw;
                    }
                    content += cw_max;
                }
            }
            if (ncols > 1) content += st->gap * (float)(ncols - 1);
        } else {
            int flow_cnt = 0;
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                float cw = ch->fit_w + ch->style.margin.left + ch->style.margin.right;
                if (st->dir == UI_DIR_ROW) {
                    content += cw;
                } else {
                    if (cw > content) content = cw;
                }
                flow_cnt++;
            }
            if (st->dir == UI_DIR_ROW && flow_cnt > 1) {
                content += st->gap * (float)(flow_cnt - 1);
            }
        }

        float total = content + st->padding.left + st->padding.right;
        n->fit_w = vl_clamp_dim(total, st->min_w, st->max_w);
    }
}

/* ============================================================================
 * PASS 2: TOP-DOWN WIDTH RESOLUTION & FLEX-WRAP LINE BREAKING
 * ========================================================================= */

static void vl_resolve_row_grow(ui_ctx *ctx, int32_t first, int32_t stop_excl,
                                float avail_w, float gap, bool allow_shrink) {
    float used = 0.0f;
    float total_grow = 0.0f;
    int cnt = 0;

    for (int32_t c = first; c >= 0 && c != stop_excl; c = ctx->nodes[c].next_sibling) {
        vl_node *ch = &ctx->nodes[c];
        if (!vl_is_flow(ch)) continue;
        float mx = ch->style.margin.left + ch->style.margin.right;
        used += ch->rect.w + mx;
        if (ch->style.width.kind == UI_SIZE_GROW && ch->style.width.value > 0.0f) {
            total_grow += ch->style.width.value;
        }
        cnt++;
    }
    if (cnt > 1) used += gap * (float)(cnt - 1);
    float rem = avail_w - used;

    if (rem > 0.01f && total_grow > 0.0f) {
        /* Up to 4 freeze passes to honor min_w / max_w accurately */
        bool frozen[64];
        vl_memset(frozen, 0, sizeof(frozen));
        for (int pass = 0; pass < 4 && rem > 0.05f && total_grow > 0.0f; pass++) {
            float step_rem = rem;
            float step_grow = total_grow;
            bool any_clamped = false;
            int idx = 0;
            for (int32_t c = first; c >= 0 && c != stop_excl; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                bool is_f = (idx < 64) ? frozen[idx] : false;
                if (!is_f && ch->style.width.kind == UI_SIZE_GROW && ch->style.width.value > 0.0f) {
                    float add = step_rem * (ch->style.width.value / step_grow);
                    float target = ch->rect.w + add;
                    float clamped = vl_clamp_dim(target, ch->style.min_w, ch->style.max_w);
                    float delta = clamped - ch->rect.w;
                    ch->rect.w = clamped;
                    rem -= delta;
                    if (vl_fabsf(clamped - target) > 0.05f && idx < 64) {
                        frozen[idx] = true;
                        total_grow -= ch->style.width.value;
                        any_clamped = true;
                    }
                }
                idx++;
            }
            if (!any_clamped) break;
        }
    } else if (rem < -0.01f && allow_shrink) {
        /* CSS Flexbox spec weighted flex-shrink (factor * flex-basis) with min_w freeze passes */
        float overflow = -rem;
        bool frozen[64];
        vl_memset(frozen, 0, sizeof(frozen));
        for (int pass = 0; pass < 4 && overflow > 0.05f; pass++) {
            float weighted_sum = 0.0f;
            int idx = 0;
            for (int32_t c = first; c >= 0 && c != stop_excl; c = ctx->nodes[c].next_sibling, idx++) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch) || ch->style.no_shrink) continue;
                if (idx < 64 && frozen[idx]) continue;
                float sf = ch->style.has_flex_shrink
                    ? vl_maxf(0.0f, ch->style.flex_shrink)
                    : (ch->style.width.kind == UI_SIZE_PX ? 0.0f : 1.0f);
                float room = vl_maxf(0.0f, ch->rect.w - ch->style.min_w);
                if (sf > 0.0f && room > 0.01f) {
                    weighted_sum += sf * vl_maxf(1.0f, ch->rect.w);
                }
            }
            if (weighted_sum <= 0.01f) break;

            float step_ov = overflow;
            bool any_clamped = false;
            idx = 0;
            for (int32_t c = first; c >= 0 && c != stop_excl; c = ctx->nodes[c].next_sibling, idx++) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch) || ch->style.no_shrink) continue;
                if (idx < 64 && frozen[idx]) continue;
                float sf = ch->style.has_flex_shrink
                    ? vl_maxf(0.0f, ch->style.flex_shrink)
                    : (ch->style.width.kind == UI_SIZE_PX ? 0.0f : 1.0f);
                float room = vl_maxf(0.0f, ch->rect.w - ch->style.min_w);
                if (sf <= 0.0f || room <= 0.01f) continue;
                float want = step_ov * ((sf * vl_maxf(1.0f, ch->rect.w)) / weighted_sum);
                if (want >= room - 0.01f) {
                    ch->rect.w -= room;
                    overflow -= room;
                    if (idx < 64) frozen[idx] = true;
                    any_clamped = true;
                } else {
                    ch->rect.w -= want;
                    overflow -= want;
                }
            }
            if (!any_clamped) break;
        }
    }
}

static void vl_pass_resolve_width(ui_ctx *ctx) {
    if (ctx->node_count == 0) return;
    ctx->nodes[0].rect.w = ctx->viewport_w;

    for (uint32_t i = 0; i < ctx->node_count; i++) {
        vl_node *n = &ctx->nodes[i];
        const ui_style *st = &n->style;
        float inner_w = vl_maxf(0.0f, n->rect.w - st->padding.left - st->padding.right);

        /* Resolve out-of-flow (ABSOLUTE / FIXED) children first */
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (vl_is_flow(ch)) continue;
            float ref_w = (ch->style.position == UI_POS_FIXED) ? ctx->viewport_w : n->rect.w;
            float mx = ch->style.margin.left + ch->style.margin.right;
            float w = ch->fit_w;
            if (ch->style.width.kind == UI_SIZE_PX) {
                w = ch->style.width.value;
            } else if (ch->style.width.kind == UI_SIZE_PERCENT) {
                w = ref_w * (ch->style.width.value * 0.01f) - mx;
            } else if (ch->style.width.kind == UI_SIZE_GROW) {
                w = ref_w - ch->style.left - (ch->style.has_right ? ch->style.right : 0.0f) - mx;
            } else if (ch->style.has_right) {
                w = ref_w - ch->style.left - ch->style.right - mx;
            } else {
                w = vl_minf(ch->fit_w, vl_maxf(0.0f, ref_w - mx));
            }
            ch->rect.w = vl_clamp_dim(w, ch->style.min_w, ch->style.max_w);
        }

        if (st->dir == UI_DIR_GRID) {
            vl_grid_assign_cells(ctx, n);
            float col_w[UI_MAX_GRID_COLS];
            int ncols = 1;
            vl_grid_solve_cols(ctx, n, inner_w, col_w, &ncols);
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                int gc = (int)ch->res_gcol, cs = (int)ch->res_cspan;
                float cell_w = 0.0f;
                for (int k = gc; k < gc + cs && k < ncols; k++) cell_w += col_w[k];
                if (cs > 1) cell_w += st->gap * (float)(cs - 1);
                float mx = ch->style.margin.left + ch->style.margin.right;
                float avail = vl_maxf(0.0f, cell_w - mx);
                ui_align al = ch->style.align_self != UI_ALIGN_AUTO ? ch->style.align_self : UI_ALIGN_STRETCH;
                float w = avail;
                if (ch->style.width.kind == UI_SIZE_PX) w = ch->style.width.value;
                else if (ch->style.width.kind == UI_SIZE_PERCENT) w = cell_w * (ch->style.width.value * 0.01f) - mx;
                else if (ch->style.width.kind == UI_SIZE_FIT && al != UI_ALIGN_STRETCH) w = vl_minf(ch->fit_w, avail);
                ch->rect.w = vl_clamp_dim(w, ch->style.min_w, ch->style.max_w);
            }
        } else if (st->dir == UI_DIR_COL) {
            bool scroll_x = vl_is_scroll_x(n);
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                float mx = ch->style.margin.left + ch->style.margin.right;
                float avail = vl_maxf(0.0f, inner_w - mx);
                ui_align al = vl_child_align(n, ch);
                float w = ch->fit_w;

                switch (ch->style.width.kind) {
                    case UI_SIZE_PX:
                        w = ch->style.width.value;
                        break;
                    case UI_SIZE_PERCENT:
                        w = inner_w * (ch->style.width.value * 0.01f) - mx;
                        break;
                    case UI_SIZE_GROW:
                        w = avail;
                        break;
                    case UI_SIZE_FIT:
                    default:
                        if (ch->style.aspect_ratio > 0.001f && ch->style.height.kind == UI_SIZE_PX) {
                            w = ch->fit_w;
                        } else if (al == UI_ALIGN_STRETCH) {
                            w = avail;
                        } else if (!scroll_x) {
                            w = vl_minf(ch->fit_w, avail);
                        }
                        break;
                }
                ch->rect.w = vl_clamp_dim(w, ch->style.min_w, ch->style.max_w);
            }
        } else {
            /* UI_DIR_ROW: seed base widths */
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                float mx = ch->style.margin.left + ch->style.margin.right;
                float w = 0.0f;
                switch (ch->style.width.kind) {
                    case UI_SIZE_PX:
                        w = ch->style.width.value;
                        break;
                    case UI_SIZE_PERCENT:
                        w = inner_w * (ch->style.width.value * 0.01f) - mx;
                        break;
                    case UI_SIZE_GROW:
                        w = st->wrap ? vl_maxf(ch->style.min_w, ch->fit_w) : ch->style.min_w;
                        break;
                    case UI_SIZE_FIT:
                    default:
                        w = st->wrap ? vl_minf(ch->fit_w, vl_maxf(0.0f, inner_w - mx)) : ch->fit_w;
                        break;
                }
                ch->rect.w = vl_clamp_dim(w, ch->style.min_w, ch->style.max_w);
                ch->wrap_line = 0;
            }

            if (!st->wrap) {
                vl_resolve_row_grow(ctx, n->first_child, -1, inner_w, st->gap, !vl_is_scroll_x(n));
            } else {
                /* Flex-wrap: partition into lines and distribute grow within each line */
                uint16_t line = 0;
                float line_w = 0.0f;
                int line_cnt = 0;
                int32_t line_start = -1;

                for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                    vl_node *ch = &ctx->nodes[c];
                    if (!vl_is_flow(ch)) continue;
                    if (line_start < 0) line_start = c;
                    float cw = ch->rect.w + ch->style.margin.left + ch->style.margin.right;
                    float add = (line_cnt > 0 ? st->gap : 0.0f) + cw;
                    if (line_cnt > 0 && line_w + add > inner_w + 0.5f) {
                        vl_resolve_row_grow(ctx, line_start, c, inner_w, st->gap, true);
                        line++;
                        line_start = c;
                        line_w = cw;
                        line_cnt = 1;
                    } else {
                        line_w += add;
                        line_cnt++;
                    }
                    ch->wrap_line = line;
                }
                if (line_start >= 0) {
                    vl_resolve_row_grow(ctx, line_start, -1, inner_w, st->gap, true);
                }
            }
        }
    }
}

/* ============================================================================
 * PASS 3: UTF-8 TEXT WRAPPING & ELLIPSIS TRUNCATION
 * ========================================================================= */

static void vl_wrap_text_node(ui_ctx *ctx, vl_node *n) {
    const char *s = n->text ? n->text : "";
    size_t len = n->text_len;
    float max_w = vl_maxf(1.0f, n->rect.w);
    float lh = vl_ceilf(n->font_size * (n->line_height > 0.1f ? n->line_height : 1.42f));

    if (len == 0) {
        n->lines = NULL;
        n->line_count = 0;
        n->fit_h = lh;
        return;
    }

    if (n->text_wrap == UI_WRAP_NONE) {
        vl_text_line tmp_nl[128];
        uint16_t nl_cnt = 0;
        size_t start = 0;
        for (size_t k = 0; k <= len && nl_cnt < 128; k++) {
            if (k == len || s[k] == '\n') {
                size_t seg = k - start;
                if (seg > 0 && s[start + seg - 1] == '\r') seg--;
                ui_vec2 m = (seg > 0)
                    ? vl_measure_text_ls(ctx, s + start, seg, n->font_family, n->font_size,
                                         n->font_weight, n->letter_spacing)
                    : (ui_vec2){0, 0};
                tmp_nl[nl_cnt].str = s + start;
                tmp_nl[nl_cnt].len = (uint32_t)seg;
                tmp_nl[nl_cnt].width = m.x;
                nl_cnt++;
                start = k + 1;
            }
        }
        if (nl_cnt == 0) nl_cnt = 1;
        vl_text_line *arr = (vl_text_line *)vl_arena_alloc(
            &ctx->arena, sizeof(vl_text_line) * (size_t)nl_cnt, 8);
        if (arr) {
            vl_memcpy(arr, tmp_nl, sizeof(vl_text_line) * (size_t)nl_cnt);
            n->lines = arr;
            n->line_count = nl_cnt;
        }
        n->fit_h = (float)nl_cnt * lh;
        return;
    }

    if (n->text_wrap == UI_WRAP_ELLIPSIS) {
        vl_text_line *ln = (vl_text_line *)vl_arena_alloc(&ctx->arena, sizeof(vl_text_line), 8);
        if (ln) {
            ui_vec2 full = vl_measure_text(ctx, s, len, n->font_family, n->font_size, n->font_weight);
            if (full.x <= max_w + 1.0f) {
                ln->str = s;
                ln->len = (uint32_t)len;
                ln->width = full.x;
            } else {
                const char *dots = "...";
                ui_vec2 dm = vl_measure_text(ctx, dots, 3, n->font_family, n->font_size, n->font_weight);
                float budget = vl_maxf(0.0f, max_w - dm.x);
                size_t keep = 0;
                size_t pos = 0;
                while (pos < len && s[pos] != '\n') {
                    size_t next = vl_utf8_grapheme_next(s, len, pos);
                    ui_vec2 pm = vl_measure_text(ctx, s, next, n->font_family, n->font_size, n->font_weight);
                    if (pm.x > budget) break;
                    keep = next;
                    pos = next;
                }
                char *buf = (char *)vl_arena_alloc(&ctx->arena, keep + 4u, 1);
                if (buf) {
                    if (keep > 0) vl_memcpy(buf, s, keep);
                    vl_memcpy(buf + keep, dots, 4);
                    ui_vec2 fm = vl_measure_text(ctx, buf, keep + 3u, n->font_family, n->font_size, n->font_weight);
                    ln->str = buf;
                    ln->len = (uint32_t)(keep + 3u);
                    ln->width = fm.x;
                }
            }
            n->lines = ln;
            n->line_count = 1;
        }
        n->fit_h = lh;
        return;
    }

    /* Word wrapping into temporary stack array (up to 128 lines per text node) */
    vl_text_line tmp[128];
    uint16_t count = 0;
    size_t i = 0;

    while (i < len && count < 128) {
        if (s[i] == '\n') {
            tmp[count++] = (vl_text_line){ s + i, 0, 0.0f };
            i++;
            continue;
        }
        size_t line_start = i;
        size_t last_good = i;
        float last_w = 0.0f;
        size_t cursor = i;

        while (cursor < len && s[cursor] != '\n') {
            /* Advance one word (including leading spaces on continuation) */
            size_t word_end = cursor;
            while (word_end < len && s[word_end] == ' ') word_end++;
            while (word_end < len && s[word_end] != ' ' && s[word_end] != '\n') {
                word_end = vl_utf8_grapheme_next(s, len, word_end);
            }
            ui_vec2 m = vl_measure_text_ls(ctx, s + line_start, word_end - line_start,
                                           n->font_family, n->font_size, n->font_weight,
                                           n->letter_spacing);
            if (m.x <= max_w + 1.0f) {
                last_good = word_end;
                last_w = m.x;
                cursor = word_end;
            } else {
                if (last_good == line_start) {
                    /* Single very long token: break by UTF-8 codepoint */
                    size_t cp = vl_utf8_grapheme_next(s, len, line_start);
                    last_good = cp;
                    while (cp < word_end) {
                        size_t next_cp = vl_utf8_grapheme_next(s, len, cp);
                        ui_vec2 cm = vl_measure_text_ls(ctx, s + line_start, next_cp - line_start,
                                                        n->font_family, n->font_size, n->font_weight,
                                                        n->letter_spacing);
                        if (cm.x > max_w + 0.5f) break;
                        last_good = next_cp;
                        last_w = cm.x;
                        cp = next_cp;
                    }
                    if (last_w <= 0.0f) {
                        last_w = vl_measure_text_ls(ctx, s + line_start, last_good - line_start,
                                                    n->font_family, n->font_size, n->font_weight,
                                                    n->letter_spacing).x;
                    }
                }
                break;
            }
        }

        tmp[count++] = (vl_text_line){ s + line_start, (uint32_t)(last_good - line_start), last_w };
        i = last_good;
        /* Consume spaces at wrap boundary, or a single newline */
        if (i < len && s[i] == '\n') {
            i++;
        } else {
            while (i < len && s[i] == ' ') i++;
        }
    }

    if (count > 0) {
        vl_text_line *arr = (vl_text_line *)vl_arena_alloc(&ctx->arena, sizeof(vl_text_line) * count, 8);
        if (arr) {
            vl_memcpy(arr, tmp, sizeof(vl_text_line) * count);
            n->lines = arr;
            n->line_count = count;
        }
    }
    n->fit_h = vl_maxf(lh, (float)count * lh);
}

static void vl_pass_wrap_text(ui_ctx *ctx) {
    for (uint32_t i = 0; i < ctx->node_count; i++) {
        if (ctx->nodes[i].kind == VL_NODE_TEXT) {
            vl_wrap_text_node(ctx, &ctx->nodes[i]);
        }
    }
}

/* ============================================================================
 * PASS 4: BOTTOM-UP INTRINSIC HEIGHTS
 * ========================================================================= */

static void vl_pass_fit_height(ui_ctx *ctx) {
    for (int32_t i = (int32_t)ctx->node_count - 1; i >= 0; i--) {
        vl_node *n = &ctx->nodes[i];
        const ui_style *st = &n->style;

        if (n->kind == VL_NODE_TEXT) {
            if (st->height.kind == UI_SIZE_PX) n->fit_h = st->height.value;
            n->fit_h = vl_clamp_dim(n->fit_h, st->min_h, st->max_h);
            continue;
        }

        float content = 0.0f;
        if (st->dir == UI_DIR_GRID) {
            float row_h[VL_MAX_GRID_ROWS];
            int nrows = vl_grid_solve_rows(ctx, n, row_h);
            float rgap = st->row_gap > 0.0f ? st->row_gap : st->gap;
            for (int r = 0; r < nrows; r++) content += row_h[r];
            if (nrows > 1) content += rgap * (float)(nrows - 1);
        } else if (st->dir == UI_DIR_COL) {
            int cnt = 0;
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                content += ch->fit_h + ch->style.margin.top + ch->style.margin.bottom;
                cnt++;
            }
            if (cnt > 1) content += st->gap * (float)(cnt - 1);
        } else if (!st->wrap) {
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                float ch_h = ch->fit_h + ch->style.margin.top + ch->style.margin.bottom;
                if (ch_h > content) content = ch_h;
            }
        } else {
            /* Wrapped row: sum max height of each wrap line */
            float rgap = st->row_gap > 0.0f ? st->row_gap : st->gap;
            uint16_t cur_line = 0;
            float line_max = 0.0f;
            bool any = false;
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                if (any && ch->wrap_line != cur_line) {
                    content += line_max + rgap;
                    cur_line = ch->wrap_line;
                    line_max = 0.0f;
                }
                float ch_h = ch->fit_h + ch->style.margin.top + ch->style.margin.bottom;
                if (ch_h > line_max) line_max = ch_h;
                any = true;
            }
            if (any) content += line_max;
        }

        n->content_h = content + st->padding.top + st->padding.bottom;
        if (st->height.kind == UI_SIZE_PX) {
            n->fit_h = vl_clamp_dim(st->height.value, st->min_h, st->max_h);
        } else if (st->aspect_ratio > 0.001f && st->height.kind == UI_SIZE_FIT && n->rect.w > 0.0f) {
            n->fit_h = vl_clamp_dim(n->rect.w / st->aspect_ratio, st->min_h, st->max_h);
        } else {
            n->fit_h = vl_clamp_dim(n->content_h, st->min_h, st->max_h);
        }
    }
}

/* ============================================================================
 * PASS 5: TOP-DOWN HEIGHT RESOLUTION
 * ========================================================================= */

static void vl_pass_resolve_height(ui_ctx *ctx) {
    if (ctx->node_count == 0) return;
    ctx->nodes[0].rect.h = ctx->viewport_h;

    for (uint32_t i = 0; i < ctx->node_count; i++) {
        vl_node *n = &ctx->nodes[i];
        const ui_style *st = &n->style;
        float inner_h = vl_maxf(0.0f, n->rect.h - st->padding.top - st->padding.bottom);

        /* Out-of-flow children */
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (vl_is_flow(ch)) continue;
            float ref_h = (ch->style.position == UI_POS_FIXED) ? ctx->viewport_h : n->rect.h;
            float my = ch->style.margin.top + ch->style.margin.bottom;
            float h = ch->fit_h;
            if (ch->style.height.kind == UI_SIZE_PX) {
                h = ch->style.height.value;
            } else if (ch->style.height.kind == UI_SIZE_PERCENT) {
                h = ref_h * (ch->style.height.value * 0.01f) - my;
            } else if (ch->style.height.kind == UI_SIZE_GROW) {
                h = ref_h - ch->style.top - (ch->style.has_bottom ? ch->style.bottom : 0.0f) - my;
            } else if (ch->style.has_bottom) {
                h = ref_h - ch->style.top - ch->style.bottom - my;
            }
            ch->rect.h = vl_clamp_dim(h, ch->style.min_h, ch->style.max_h);
        }

        if (st->dir == UI_DIR_GRID) {
            float row_h[VL_MAX_GRID_ROWS];
            int nrows = vl_grid_solve_rows(ctx, n, row_h);
            float rgap = st->row_gap > 0.0f ? st->row_gap : st->gap;
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                int gr = (int)ch->res_grow, rs = (int)ch->res_rspan;
                float cell_h = 0.0f;
                for (int r = gr; r < gr + rs && r < nrows; r++) cell_h += row_h[r];
                if (rs > 1) cell_h += rgap * (float)(rs - 1);
                float my = ch->style.margin.top + ch->style.margin.bottom;
                ui_align al = st->align != UI_ALIGN_AUTO ? st->align : UI_ALIGN_STRETCH;
                float h = ch->fit_h;
                if (ch->style.height.kind == UI_SIZE_PX) h = ch->style.height.value;
                else if (ch->style.height.kind == UI_SIZE_PERCENT) h = cell_h * (ch->style.height.value * 0.01f) - my;
                else if (ch->style.aspect_ratio > 0.001f && ch->style.height.kind == UI_SIZE_FIT) {
                    h = ch->rect.w / ch->style.aspect_ratio;
                } else if (ch->style.height.kind == UI_SIZE_GROW || al == UI_ALIGN_STRETCH) {
                    h = vl_maxf(0.0f, cell_h - my);
                }
                ch->rect.h = vl_clamp_dim(h, ch->style.min_h, ch->style.max_h);
            }
        } else if (st->dir == UI_DIR_COL) {
            bool scroll_y = vl_is_scroll_y(n);
            float used = 0.0f;
            float total_grow = 0.0f;
            int cnt = 0;

            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                float my = ch->style.margin.top + ch->style.margin.bottom;
                float h = ch->fit_h;
                switch (ch->style.height.kind) {
                    case UI_SIZE_PX:
                        h = ch->style.height.value;
                        break;
                    case UI_SIZE_PERCENT:
                        h = inner_h * (ch->style.height.value * 0.01f) - my;
                        break;
                    case UI_SIZE_GROW:
                        if (scroll_y) {
                            h = ch->fit_h;
                        } else {
                            h = ch->style.min_h;
                            total_grow += ch->style.height.value;
                        }
                        break;
                    case UI_SIZE_FIT:
                    default:
                        h = ch->fit_h;
                        break;
                }
                ch->rect.h = vl_clamp_dim(h, ch->style.min_h, ch->style.max_h);
                used += ch->rect.h + my;
                cnt++;
            }
            if (cnt > 1) used += st->gap * (float)(cnt - 1);
            float rem = inner_h - used;

            if (!scroll_y && rem > 0.01f && total_grow > 0.0f) {
                for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                    vl_node *ch = &ctx->nodes[c];
                    if (!vl_is_flow(ch)) continue;
                    if (ch->style.height.kind == UI_SIZE_GROW && ch->style.height.value > 0.0f) {
                        float add = rem * (ch->style.height.value / total_grow);
                        ch->rect.h = vl_clamp_dim(ch->rect.h + add, ch->style.min_h, ch->style.max_h);
                    }
                }
            } else if (!scroll_y && rem < -0.01f) {
                /* CSS flex-shrink on column overflow (explicit flex_shrink + scroll/clip containers) */
                float overflow = -rem;
                float wsum = 0.0f;
                for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                    vl_node *ch = &ctx->nodes[c];
                    if (!vl_is_flow(ch) || ch->style.no_shrink) continue;
                    float sf = 0.0f;
                    if (ch->style.has_flex_shrink) sf = vl_maxf(0.0f, ch->style.flex_shrink);
                    else if (vl_is_scroll_y(ch) || ch->style.overflow_y == UI_OVERFLOW_HIDDEN) sf = 1.0f;
                    float room = vl_maxf(0.0f, ch->rect.h - ch->style.min_h);
                    if (sf > 0.0f && room > 0.01f) wsum += sf * vl_maxf(1.0f, ch->rect.h);
                }
                if (wsum > 0.01f) {
                    for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                        vl_node *ch = &ctx->nodes[c];
                        if (!vl_is_flow(ch) || ch->style.no_shrink) continue;
                        float sf = 0.0f;
                        if (ch->style.has_flex_shrink) sf = vl_maxf(0.0f, ch->style.flex_shrink);
                        else if (vl_is_scroll_y(ch) || ch->style.overflow_y == UI_OVERFLOW_HIDDEN) sf = 1.0f;
                        if (sf <= 0.0f) continue;
                        float want = overflow * ((sf * vl_maxf(1.0f, ch->rect.h)) / wsum);
                        ch->rect.h = vl_maxf(ch->style.min_h, ch->rect.h - want);
                    }
                }
            }
        } else if (!st->wrap) {
            /* Single-line UI_DIR_ROW */
            for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
                vl_node *ch = &ctx->nodes[c];
                if (!vl_is_flow(ch)) continue;
                float my = ch->style.margin.top + ch->style.margin.bottom;
                ui_align al = vl_child_align(n, ch);
                float h = ch->fit_h;
                switch (ch->style.height.kind) {
                    case UI_SIZE_PX:
                        h = ch->style.height.value;
                        break;
                    case UI_SIZE_PERCENT:
                        h = inner_h * (ch->style.height.value * 0.01f) - my;
                        break;
                    case UI_SIZE_GROW:
                        h = vl_maxf(0.0f, inner_h - my);
                        break;
                    case UI_SIZE_FIT:
                    default:
                        if (ch->style.aspect_ratio > 0.001f) h = ch->rect.w / ch->style.aspect_ratio;
                        else if (al == UI_ALIGN_STRETCH) h = vl_maxf(0.0f, inner_h - my);
                        break;
                }
                ch->rect.h = vl_clamp_dim(h, ch->style.min_h, ch->style.max_h);
            }
        } else {
            /* Wrapped UI_DIR_ROW: resolve height per flex line */
            int32_t c = n->first_child;
            while (c >= 0) {
                while (c >= 0 && !vl_is_flow(&ctx->nodes[c])) c = ctx->nodes[c].next_sibling;
                if (c < 0) break;
                uint16_t ln = ctx->nodes[c].wrap_line;
                float line_h = 0.0f;
                int32_t end = c;
                while (end >= 0) {
                    vl_node *ch = &ctx->nodes[end];
                    if (vl_is_flow(ch)) {
                        if (ch->wrap_line != ln) break;
                        float h = (ch->style.height.kind == UI_SIZE_PX) ? ch->style.height.value : ch->fit_h;
                        h = vl_clamp_dim(h, ch->style.min_h, ch->style.max_h);
                        float total = h + ch->style.margin.top + ch->style.margin.bottom;
                        if (total > line_h) line_h = total;
                    }
                    end = ch->next_sibling;
                }
                for (int32_t k = c; k != end && k >= 0; k = ctx->nodes[k].next_sibling) {
                    vl_node *ch = &ctx->nodes[k];
                    if (!vl_is_flow(ch)) continue;
                    float my = ch->style.margin.top + ch->style.margin.bottom;
                    ui_align al = vl_child_align(n, ch);
                    float h = ch->fit_h;
                    if (ch->style.height.kind == UI_SIZE_PX) h = ch->style.height.value;
                    else if (ch->style.height.kind == UI_SIZE_GROW || al == UI_ALIGN_STRETCH) {
                        h = vl_maxf(0.0f, line_h - my);
                    }
                    ch->rect.h = vl_clamp_dim(h, ch->style.min_h, ch->style.max_h);
                }
                c = end;
            }
        }
    }
}

/* ============================================================================
 * PASS 6: FINAL POSITIONING, SCROLL PHYSICS & HIT-TEST CACHE
 * ========================================================================= */

static void vl_compute_justify(ui_justify j, float free_space, int count, float base_gap,
                               float *out_lead, float *out_gap) {
    *out_lead = 0.0f;
    *out_gap = base_gap;
    if (free_space <= 0.0f || count <= 0) return;

    switch (j) {
        case UI_JUSTIFY_CENTER:
            *out_lead = free_space * 0.5f;
            break;
        case UI_JUSTIFY_END:
            *out_lead = free_space;
            break;
        case UI_JUSTIFY_BETWEEN:
            if (count > 1) *out_gap = base_gap + free_space / (float)(count - 1);
            break;
        case UI_JUSTIFY_AROUND: {
            float s = free_space / (float)count;
            *out_lead = s * 0.5f;
            *out_gap = base_gap + s;
            break;
        }
        case UI_JUSTIFY_EVENLY: {
            float s = free_space / (float)(count + 1);
            *out_lead = s;
            *out_gap = base_gap + s;
            break;
        }
        case UI_JUSTIFY_START:
        default:
            break;
    }
}

static void vl_update_scroll_state(ui_ctx *ctx, vl_node *n, float content_w, float content_h) {
    n->content_w = content_w;
    n->content_h = content_h;
    vl_widget_state *s = n->state;
    if (!s) return;

    float max_sx = vl_is_scroll_x(n) ? vl_maxf(0.0f, content_w - n->rect.w) : 0.0f;
    float max_sy = vl_is_scroll_y(n) ? vl_maxf(0.0f, content_h - n->rect.h) : 0.0f;

    /* Interactive scrollbar thumb dragging */
    if (vl_is_scroll_y(n) && max_sy > 0.5f) {
        float track_x = n->rect.x + n->rect.w - 11.0f;
        float track_y = n->rect.y + 4.0f;
        float track_h = vl_maxf(16.0f, n->rect.h - 8.0f);
        float thumb_h = vl_clampf((n->rect.h / content_h) * track_h, 24.0f, track_h);
        float travel  = vl_maxf(1.0f, track_h - thumb_h);
        float thumb_y = track_y + (vl_clampf(s->scroll_y, 0.0f, max_sy) / max_sy) * travel;
        ui_rect bar_rect = { track_x, track_y, 11.0f, track_h };
        ui_rect thumb_rect = { track_x, thumb_y, 11.0f, thumb_h };

        bool over_bar = vl_rect_contains(n->clip_rect, ctx->mouse.x, ctx->mouse.y) &&
                        vl_rect_contains(bar_rect, ctx->mouse.x, ctx->mouse.y) &&
                        ctx->hovered_z <= n->eff_z;

        if (over_bar) {
            s->scrollbar_alpha = 1.0f;
            if (ctx->mouse_pressed[UI_MOUSE_LEFT]) {
                s->dragging_vbar = true;
                ctx->active_id = s->id;
                if (vl_rect_contains(thumb_rect, ctx->mouse.x, ctx->mouse.y)) {
                    s->drag_grab_offset = ctx->mouse.y - thumb_y;
                } else {
                    s->drag_grab_offset = thumb_h * 0.5f;
                }
            }
        }
        if (s->dragging_vbar) {
            if (ctx->mouse_down[UI_MOUSE_LEFT]) {
                float pos = vl_clampf((ctx->mouse.y - s->drag_grab_offset - track_y) / travel, 0.0f, 1.0f);
                s->scroll_target_y = pos * max_sy;
                s->scroll_y = s->scroll_target_y;
                s->scrollbar_alpha = 1.0f;
            } else {
                s->dragging_vbar = false;
                if (ctx->active_id == s->id) ctx->active_id = 0;
            }
        }
    } else {
        s->dragging_vbar = false;
    }

    s->scroll_target_x = vl_clampf(s->scroll_target_x, 0.0f, max_sx);
    s->scroll_target_y = vl_clampf(s->scroll_target_y, 0.0f, max_sy);
    s->scroll_x = vl_clampf(vl_smooth_damp(s->scroll_x, s->scroll_target_x, ctx->dt, 22.0f), 0.0f, max_sx);
    s->scroll_y = vl_clampf(vl_smooth_damp(s->scroll_y, s->scroll_target_y, ctx->dt, 22.0f), 0.0f, max_sy);

    /* Keep subtle scrollbar visibility when hovered over scroll pane */
    bool pane_hovered = vl_rect_contains(n->rect, ctx->mouse.x, ctx->mouse.y) &&
                        ctx->hovered_z <= n->eff_z;
    float target_alpha = (s->dragging_vbar || vl_fabsf(s->scroll_y - s->scroll_target_y) > 0.5f)
                         ? 1.0f : (pane_hovered ? 0.72f : 0.25f);
    s->scrollbar_alpha = vl_smooth_damp(s->scrollbar_alpha, target_alpha, ctx->dt, 8.0f);
}

static void vl_position_node(ui_ctx *ctx, int32_t idx, ui_rect parent_clip, int16_t parent_z) {
    vl_node *n = &ctx->nodes[idx];
    const ui_style *st = &n->style;

    /* Apply CSS translate transform */
    n->rect.x += st->translate_x;
    n->rect.y += st->translate_y;

    /* Determine effective stacking layer */
    if (st->z_index != 0) {
        n->eff_z = st->z_index;
        n->is_z_root = (idx != 0);
        /* FIXED overlays break out of ancestor scroll clips */
        if (st->position == UI_POS_FIXED) {
            parent_clip = (ui_rect){ 0.0f, 0.0f, ctx->viewport_w, ctx->viewport_h };
        }
    } else {
        n->eff_z = parent_z;
        n->is_z_root = (idx == 0);
    }
    n->clip_rect = parent_clip;

    /* Compute actual content dimensions for scroll containers */
    float cw = st->padding.left + st->padding.right;
    float ch_total = st->padding.top + st->padding.bottom;
    if (st->dir == UI_DIR_COL) {
        float sum_h = 0.0f, max_w = 0.0f;
        int cnt = 0;
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch)) continue;
            sum_h += ch->rect.h + ch->style.margin.top + ch->style.margin.bottom;
            float w = ch->rect.w + ch->style.margin.left + ch->style.margin.right;
            if (w > max_w) max_w = w;
            cnt++;
        }
        if (cnt > 1) sum_h += st->gap * (float)(cnt - 1);
        cw += max_w;
        ch_total += sum_h;
    } else if (!st->wrap) {
        float sum_w = 0.0f, max_h = 0.0f;
        int cnt = 0;
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch)) continue;
            sum_w += ch->rect.w + ch->style.margin.left + ch->style.margin.right;
            float h = ch->rect.h + ch->style.margin.top + ch->style.margin.bottom;
            if (h > max_h) max_h = h;
            cnt++;
        }
        if (cnt > 1) sum_w += st->gap * (float)(cnt - 1);
        cw += sum_w;
        ch_total += max_h;
    } else {
        float rgap = st->row_gap > 0.0f ? st->row_gap : st->gap;
        uint16_t cur_ln = 0;
        float lh = 0.0f, sum_h = 0.0f;
        bool any = false;
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch)) continue;
            if (any && ch->wrap_line != cur_ln) {
                sum_h += lh + rgap;
                lh = 0.0f;
                cur_ln = ch->wrap_line;
            }
            float h = ch->rect.h + ch->style.margin.top + ch->style.margin.bottom;
            if (h > lh) lh = h;
            any = true;
        }
        if (any) sum_h += lh;
        cw = n->rect.w;
        ch_total += sum_h;
    }

    float scroll_x = 0.0f, scroll_y = 0.0f;
    if (vl_is_scroll_x(n) || vl_is_scroll_y(n)) {
        vl_update_scroll_state(ctx, n, cw, ch_total);
        if (n->state) {
            scroll_x = n->state->scroll_x;
            scroll_y = n->state->scroll_y;
        }
    } else {
        n->content_w = cw;
        n->content_h = ch_total;
    }

    ui_rect inner = vl_rect_inset(n->rect, st->padding);
    ui_rect child_clip = vl_clips_children(n) ? vl_rect_intersect(parent_clip, n->rect) : parent_clip;

    /* Position out-of-flow children */
    for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
        vl_node *ch = &ctx->nodes[c];
        if (vl_is_flow(ch)) continue;
        ui_rect ref = (ch->style.position == UI_POS_FIXED)
                      ? (ui_rect){ 0.0f, 0.0f, ctx->viewport_w, ctx->viewport_h }
                      : n->rect;
        if (ch->style.has_right && ch->style.left == 0.0f && ch->style.width.kind != UI_SIZE_GROW) {
            ch->rect.x = ref.x + ref.w - ch->style.right - ch->style.margin.right - ch->rect.w;
        } else {
            ch->rect.x = ref.x + ch->style.left + ch->style.margin.left;
        }
        if (ch->style.has_bottom && ch->style.top == 0.0f && ch->style.height.kind != UI_SIZE_GROW) {
            ch->rect.y = ref.y + ref.h - ch->style.bottom - ch->style.margin.bottom - ch->rect.h;
        } else {
            ch->rect.y = ref.y + ch->style.top + ch->style.margin.top;
        }
    }

    /* Position in-flow children */
    if (st->dir == UI_DIR_GRID) {
        float col_w[UI_MAX_GRID_COLS], col_x[UI_MAX_GRID_COLS];
        float row_h[VL_MAX_GRID_ROWS], row_y[VL_MAX_GRID_ROWS];
        int ncols = 1;
        vl_grid_solve_cols(ctx, n, inner.w, col_w, &ncols);
        int nrows = vl_grid_solve_rows(ctx, n, row_h);
        float rgap = st->row_gap > 0.0f ? st->row_gap : st->gap;

        float acc_x = inner.x - scroll_x;
        for (int gc = 0; gc < ncols; gc++) {
            col_x[gc] = acc_x;
            acc_x += col_w[gc] + st->gap;
        }
        float acc_y = inner.y - scroll_y;
        for (int gr = 0; gr < nrows; gr++) {
            row_y[gr] = acc_y;
            acc_y += row_h[gr] + rgap;
        }

        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch)) continue;
            int gc = (int)ch->res_gcol, cs = (int)ch->res_cspan;
            int gr = (int)ch->res_grow, rs = (int)ch->res_rspan;
            float cell_w = 0.0f, cell_h = 0.0f;
            for (int k = gc; k < gc + cs && k < ncols; k++) cell_w += col_w[k];
            if (cs > 1) cell_w += st->gap * (float)(cs - 1);
            for (int r = gr; r < gr + rs && r < nrows; r++) cell_h += row_h[r];
            if (rs > 1) cell_h += rgap * (float)(rs - 1);

            float cx = (gc < ncols ? col_x[gc] : inner.x) + ch->style.margin.left;
            float cy = (gr < nrows ? row_y[gr] : inner.y) + ch->style.margin.top;
            float tw = ch->rect.w + ch->style.margin.left + ch->style.margin.right;
            float th = ch->rect.h + ch->style.margin.top + ch->style.margin.bottom;
            if (ch->style.align_self == UI_ALIGN_CENTER) cx += (cell_w - tw) * 0.5f;
            else if (ch->style.align_self == UI_ALIGN_END) cx += (cell_w - tw);
            if (st->align == UI_ALIGN_CENTER) cy += (cell_h - th) * 0.5f;
            else if (st->align == UI_ALIGN_END) cy += (cell_h - th);

            ch->rect.x = cx;
            ch->rect.y = cy;
        }
    } else if (st->dir == UI_DIR_COL) {
        int cnt = 0;
        float used_h = 0.0f;
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch)) continue;
            used_h += ch->rect.h + ch->style.margin.top + ch->style.margin.bottom;
            cnt++;
        }
        if (cnt > 1) used_h += st->gap * (float)(cnt - 1);
        float lead = 0.0f, eff_gap = st->gap;
        vl_compute_justify(st->justify, inner.h - used_h, cnt, st->gap, &lead, &eff_gap);

        float cy = inner.y + lead - scroll_y;
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch)) continue;
            ui_align al = vl_child_align(n, ch);
            float total_cw = ch->rect.w + ch->style.margin.left + ch->style.margin.right;
            float cx = inner.x + ch->style.margin.left - scroll_x;
            if (al == UI_ALIGN_CENTER) cx += (inner.w - total_cw) * 0.5f;
            else if (al == UI_ALIGN_END) cx += (inner.w - total_cw);

            ch->rect.x = cx;
            ch->rect.y = cy + ch->style.margin.top;
            cy += ch->rect.h + ch->style.margin.top + ch->style.margin.bottom + eff_gap;
        }
    } else if (!st->wrap) {
        int cnt = 0;
        float used_w = 0.0f;
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch)) continue;
            used_w += ch->rect.w + ch->style.margin.left + ch->style.margin.right;
            cnt++;
        }
        if (cnt > 1) used_w += st->gap * (float)(cnt - 1);
        float lead = 0.0f, eff_gap = st->gap;
        vl_compute_justify(st->justify, inner.w - used_w, cnt, st->gap, &lead, &eff_gap);

        float cx = inner.x + lead - scroll_x;
        for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
            vl_node *ch = &ctx->nodes[c];
            if (!vl_is_flow(ch)) continue;
            ui_align al = vl_child_align(n, ch);
            float total_ch = ch->rect.h + ch->style.margin.top + ch->style.margin.bottom;
            float cy = inner.y + ch->style.margin.top - scroll_y;
            if (al == UI_ALIGN_CENTER) cy += (inner.h - total_ch) * 0.5f;
            else if (al == UI_ALIGN_END) cy += (inner.h - total_ch);

            ch->rect.x = cx + ch->style.margin.left;
            ch->rect.y = cy;
            cx += ch->rect.w + ch->style.margin.left + ch->style.margin.right + eff_gap;
        }
    } else {
        /* Wrapped UI_DIR_ROW */
        float rgap = st->row_gap > 0.0f ? st->row_gap : st->gap;
        float cur_y = inner.y - scroll_y;
        int32_t c = n->first_child;
        while (c >= 0) {
            while (c >= 0 && !vl_is_flow(&ctx->nodes[c])) c = ctx->nodes[c].next_sibling;
            if (c < 0) break;
            uint16_t ln = ctx->nodes[c].wrap_line;
            float used_w = 0.0f, line_h = 0.0f;
            int cnt = 0;
            int32_t end = c;
            while (end >= 0) {
                vl_node *ch = &ctx->nodes[end];
                if (vl_is_flow(ch)) {
                    if (ch->wrap_line != ln) break;
                    used_w += ch->rect.w + ch->style.margin.left + ch->style.margin.right;
                    float th = ch->rect.h + ch->style.margin.top + ch->style.margin.bottom;
                    if (th > line_h) line_h = th;
                    cnt++;
                }
                end = ch->next_sibling;
            }
            if (cnt > 1) used_w += st->gap * (float)(cnt - 1);
            float lead = 0.0f, eff_gap = st->gap;
            vl_compute_justify(st->justify, inner.w - used_w, cnt, st->gap, &lead, &eff_gap);

            float cx = inner.x + lead - scroll_x;
            for (int32_t k = c; k != end && k >= 0; k = ctx->nodes[k].next_sibling) {
                vl_node *ch = &ctx->nodes[k];
                if (!vl_is_flow(ch)) continue;
                ui_align al = vl_child_align(n, ch);
                float th = ch->rect.h + ch->style.margin.top + ch->style.margin.bottom;
                float cy = cur_y + ch->style.margin.top;
                if (al == UI_ALIGN_CENTER) cy += (line_h - th) * 0.5f;
                else if (al == UI_ALIGN_END) cy += (line_h - th);
                ch->rect.x = cx + ch->style.margin.left;
                ch->rect.y = cy;
                cx += ch->rect.w + ch->style.margin.left + ch->style.margin.right + eff_gap;
            }
            cur_y += line_h + rgap;
            c = end;
        }
    }

    /* Recurse into all children */
    for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
        vl_position_node(ctx, c, child_clip, n->eff_z);
    }
}

/* ============================================================================
 * PASS 7: Z-LAYER SORTED RENDER COMMAND EMISSION + SCROLLBARS + INSPECTOR
 * ========================================================================= */

typedef struct vl_z_layer {
    int32_t node_idx;
    int16_t z;
} vl_z_layer;

static void vl_emit_canvas_ops(ui_ctx *ctx, const vl_node *n, float alpha) {
    float dx = n->rect.x - n->canvas_origin.x;
    float dy = n->rect.y - n->canvas_origin.y;
    for (const vl_canvas_op *op = n->canvas_head; op; op = op->next) {
        ui_cmd *c = vl_cmd_push(ctx, op->cmd.type);
        if (!c) break;
        *c = op->cmd;
        c->color = ui_alpha(c->color, alpha);
        switch (c->type) {
            case UI_CMD_RECT:
            case UI_CMD_BORDER:
            case UI_CMD_SHADOW:
            case UI_CMD_INSET_SHADOW:
            case UI_CMD_BACKDROP_BLUR:
            case UI_CMD_IMAGE:
            case UI_CMD_TEXT:
            case UI_CMD_CLIP_PUSH:
                c->rect.x += dx;
                c->rect.y += dy;
                break;
            case UI_CMD_LINE:
                c->u.line.x0 += dx; c->u.line.y0 += dy;
                c->u.line.x1 += dx; c->u.line.y1 += dy;
                break;
            case UI_CMD_ARC:
                c->u.arc.cx += dx; c->u.arc.cy += dy;
                break;
            case UI_CMD_PATH:
            case UI_CMD_CLIP_PATH:
                if ((vl_fabsf(dx) > 0.01f || vl_fabsf(dy) > 0.01f) && c->u.path.op_count > 0) {
                    ui_path_op *shifted = (ui_path_op *)vl_arena_alloc(
                        &ctx->arena, sizeof(ui_path_op) * c->u.path.op_count, 4);
                    if (shifted) {
                        for (uint32_t k = 0; k < c->u.path.op_count; k++) {
                            shifted[k] = c->u.path.ops[k];
                            shifted[k].x1 += dx; shifted[k].y1 += dy;
                            shifted[k].x2 += dx; shifted[k].y2 += dy;
                            shifted[k].x  += dx; shifted[k].y  += dy;
                        }
                        c->u.path.ops = shifted;
                    }
                    c->u.path.grad_bounds.x += dx;
                    c->u.path.grad_bounds.y += dy;
                }
                break;
            case UI_CMD_TRANSFORM_PUSH:
                c->u.xform.origin_x += dx;
                c->u.xform.origin_y += dy;
                break;
            default:
                break;
        }
    }
}

static void vl_emit_scrollbar(ui_ctx *ctx, const vl_node *n, float alpha) {
    if (!vl_is_scroll_y(n) || !n->state) return;
    if (n->content_h <= n->rect.h + 1.0f) return;

    float sa = n->state->scrollbar_alpha * alpha;
    if (sa <= 0.02f) return;

    float pad = 3.0f;
    float bar_w = n->state->dragging_vbar ? 6.5f : 5.0f;
    float track_h = vl_maxf(16.0f, n->rect.h - pad * 2.0f);
    float thumb_h = vl_clampf((n->rect.h / n->content_h) * track_h, 24.0f, track_h);
    float max_sy = vl_maxf(1.0f, n->content_h - n->rect.h);
    float ratio = vl_clampf(n->state->scroll_y / max_sy, 0.0f, 1.0f);
    float thumb_y = n->rect.y + pad + ratio * (track_h - thumb_h);
    float thumb_x = n->rect.x + n->rect.w - bar_w - pad;

    ui_color col = n->state->dragging_vbar ? ctx->theme.scrollbar_hover : ctx->theme.scrollbar;
    vl_emit_rect(ctx, (ui_rect){ thumb_x, thumb_y, bar_w, thumb_h },
                 UI_RADIUS_FULL, ui_alpha(col, sa), NULL);
}

static void vl_emit_subtree(ui_ctx *ctx, int32_t idx, bool is_layer_entry,
                            float parent_alpha, uint32_t *draw_counter,
                            vl_z_layer *layers, int *layer_count) {
    vl_node *n = &ctx->nodes[idx];

    /* Defer separate stacking-context roots to their own sorted pass */
    if (!is_layer_entry && n->is_z_root) {
        if (*layer_count < VL_MAX_Z_LAYERS) {
            layers[(*layer_count)++] = (vl_z_layer){ idx, n->eff_z };
        }
        return;
    }

    const ui_style *st = &n->style;
    float local_a = st->has_opacity ? vl_clampf(st->opacity, 0.0f, 1.0f) : 1.0f;
    if (n->disabled) local_a *= 0.52f;
    float alpha = parent_alpha * local_a;

    uint32_t order = ++(*draw_counter);

    /* Accumulate exact 2D affine matrix (scale + rotate around center) for render & inverse hit-test */
    float sc = (st->scale > 0.001f) ? st->scale : 1.0f;
    bool has_local_xform = (vl_fabsf(sc - 1.0f) > 0.0005f || vl_fabsf(st->rotate_deg) > 0.01f);
    bool pushed_xform_mat = false;
    if (has_local_xform && ctx->xform_top + 1 < VL_MAX_XFORM_STACK) {
        float ox = n->rect.x + n->rect.w * 0.5f;
        float oy = n->rect.y + n->rect.h * 0.5f;
        float rad = st->rotate_deg * (VL_PI / 180.0f);
        float cs = vl_cosf(rad) * sc;
        float sn = vl_sinf(rad) * sc;
        float lm[6] = {
            cs, sn, -sn, cs,
            ox - cs * ox + sn * oy,
            oy - sn * ox - cs * oy
        };
        vl_mat2d_mul(ctx->xform_stack[ctx->xform_top + 1], ctx->xform_stack[ctx->xform_top], lm);
        ctx->xform_top++;
        pushed_xform_mat = true;
    }

    bool any_xform = (ctx->xform_top > 0);
    float cur_inv[6];
    if (any_xform) {
        vl_mat2d_invert(cur_inv, ctx->xform_stack[ctx->xform_top]);
    }

    /* Record geometry + exact inverse transform in persistent state for next frame's hit-testing */
    if (n->state) {
        n->state->rect = n->rect;
        n->state->clip = n->clip_rect;
        n->state->radius = st->radius;
        n->state->has_xform = any_xform;
        if (any_xform) {
            for (int k = 0; k < 6; k++) n->state->inv_m[k] = cur_inv[k];
        }
        n->state->content_w = n->content_w;
        n->state->content_h = n->content_h;
        n->state->z_layer = n->eff_z;
        n->state->draw_order = order;
        n->state->interactive = n->interactive && !n->disabled;
        n->state->scrollable_x = vl_is_scroll_x(n);
        n->state->scrollable_y = vl_is_scroll_y(n);
        n->state->has_rect = true;

        /* Set active mouse cursor from hovered widget */
        if (ctx->hovered_id == n->id && n->cursor != UI_CURSOR_AUTO) {
            ctx->cursor = n->disabled ? UI_CURSOR_NOT_ALLOWED : n->cursor;
        }
    }

    /* Track deepest hovered node for DevTools Inspector (respecting rotated transforms!) */
    if (ctx->inspector && n->eff_z < VL_Z_TOOLTIP && idx > 0) {
        float lx = ctx->mouse.x, ly = ctx->mouse.y;
        if (any_xform) {
            lx = cur_inv[0] * ctx->mouse.x + cur_inv[2] * ctx->mouse.y + cur_inv[4];
            ly = cur_inv[1] * ctx->mouse.x + cur_inv[3] * ctx->mouse.y + cur_inv[5];
        }
        if (vl_rect_contains(n->clip_rect, ctx->mouse.x, ctx->mouse.y) &&
            vl_rounded_rect_contains(n->rect, st->radius, lx, ly)) {
            ctx->inspected_node = idx;
        }
    }

    /* Cull nodes completely outside their clip rect (generous bound when transformed) */
    float cull_pad = any_xform ? vl_maxf(n->rect.w, n->rect.h) * vl_maxf(1.2f, sc) + 48.0f : 48.0f;
    ui_rect vis = vl_rect_intersect(vl_rect_expand(n->rect, cull_pad), n->clip_rect);
    bool visible = (alpha > 0.002f) && (vis.w > 0.0f && vis.h > 0.0f);

    /* Optional CSS 2D transform command around box center */
    bool pushed_xform = false;
    if (visible && has_local_xform) {
        vl_emit_transform_push(ctx,
            n->rect.x + n->rect.w * 0.5f,
            n->rect.y + n->rect.h * 0.5f,
            sc, st->rotate_deg * (VL_PI / 180.0f));
        pushed_xform = true;
    }

    /* Optional CSS mix-blend-mode push */
    bool pushed_blend = false;
    if (visible && st->blend_mode != UI_BLEND_NORMAL) {
        vl_emit_blend_mode(ctx, st->blend_mode);
        pushed_blend = true;
    }

    if (visible) {
        /* 1. Outer box shadow */
        vl_emit_shadow(ctx, n->rect, st->radius, st->shadow, alpha);

        /* 1b. Frosted-glass backdrop blur (sampled before painting this node's own bg) */
        if (st->backdrop_blur > 0.1f) {
            vl_emit_backdrop_blur(ctx, n->rect, st->radius,
                                  st->backdrop_blur, st->backdrop_saturate,
                                  st->backdrop_refraction, st->backdrop_tint, alpha);
        }

        /* 2. Background solid or gradient fill */
        if (st->gradient.type != UI_GRAD_NONE && st->gradient.stop_count >= 2) {
            ui_gradient g = st->gradient;
            for (int k = 0; k < g.stop_count; k++) {
                g.stops[k].color = ui_alpha(g.stops[k].color, alpha);
            }
            vl_emit_rect(ctx, n->rect, st->radius, ui_alpha(st->bg, alpha), &g);
        } else if (st->bg.a > 0) {
            vl_emit_rect(ctx, n->rect, st->radius, ui_alpha(st->bg, alpha), NULL);
        }

        /* 2b. CSS inset box-shadow (carved directly inside box surface) */
        if (st->inset_shadow.color.a > 0) {
            vl_emit_inset_shadow(ctx, n->rect, st->radius, st->inset_shadow, alpha);
        }

        /* 3. Text lines */
        if (n->kind == VL_NODE_TEXT && n->lines && n->line_count > 0) {
            float lh = vl_ceilf(n->font_size * (n->line_height > 0.1f ? n->line_height : 1.42f));
            float baseline_pad = (lh - n->font_size) * 0.5f;
            ui_color tc = ui_alpha(n->text_color, alpha);
            for (uint16_t l = 0; l < n->line_count; l++) {
                const vl_text_line *ln = &n->lines[l];
                if (ln->len == 0) continue;
                float tx = n->rect.x;
                if (n->text_align == UI_TEXT_CENTER) tx += (n->rect.w - ln->width) * 0.5f;
                else if (n->text_align == UI_TEXT_RIGHT) tx += (n->rect.w - ln->width);
                float ty = n->rect.y + (float)l * lh + baseline_pad;
                vl_emit_text_ls(ctx, tx, ty, ln->str, ln->len,
                                n->font_family, n->font_size, n->font_weight,
                                n->letter_spacing, n->italic, tc);
            }
        }
    }

    /* 4. Optional scissor clip push */
    bool pushed_clip = false;
    if (visible && vl_clips_children(n) && n->rect.w > 0.0f && n->rect.h > 0.0f) {
        vl_emit_clip_push(ctx, n->rect, st->radius);
        pushed_clip = true;
    }

    /* 5. Deferred node custom painter (icons, checkmarks, charts, text caret/selection) */
    if (visible && n->paint_fn) {
        n->paint_fn(ctx, n, n->paint_data);
    }

    /* 6. Recorded user canvas commands */
    if (visible && n->canvas_head) {
        vl_emit_canvas_ops(ctx, n, alpha);
    }

    /* 7. Children */
    for (int32_t c = n->first_child; c >= 0; c = ctx->nodes[c].next_sibling) {
        vl_emit_subtree(ctx, c, false, alpha, draw_counter, layers, layer_count);
    }

    if (pushed_clip) {
        vl_emit_clip_pop(ctx);
    }

    /* 8. Overlay scrollbar + crisp solid/dashed border drawn over children */
    if (visible) {
        vl_emit_scrollbar(ctx, n, alpha);
        if (st->border.color.a > 0) {
            ui_border b = st->border;
            b.color = ui_alpha(b.color, alpha);
            vl_emit_border_dashed(ctx, n->rect, st->radius, b, st->border_dash);
        }
    }

    if (pushed_blend) {
        vl_emit_blend_mode(ctx, UI_BLEND_NORMAL);
    }
    if (pushed_xform) {
        vl_emit_transform_pop(ctx);
    }
    if (pushed_xform_mat) {
        ctx->xform_top--;
    }
}

/* Built-in CSS Flexbox DevTools Box-Model Inspector Overlay */
static void vl_emit_inspector_overlay(ui_ctx *ctx) {
    if (!ctx->inspector || ctx->inspected_node <= 0) return;
    const vl_node *n = &ctx->nodes[ctx->inspected_node];
    ui_rect r = n->rect;
    ui_edges p = n->style.padding;
    ui_edges m = n->style.margin;

    /* Margin bands (warm orange, like Chrome DevTools) */
    ui_color col_margin  = UI_RGBA(246, 178, 107, 92);
    /* Padding bands (fresh green) */
    ui_color col_padding = UI_RGBA(147, 196, 125, 105);
    /* Content box (sky blue) */
    ui_color col_content = UI_RGBA(111, 168, 220, 88);
    /* Crisp border outline */
    ui_color col_outline = ui_hex(0x3B82F6);

    if (m.top > 0)    vl_emit_rect(ctx, (ui_rect){ r.x - m.left, r.y - m.top, r.w + m.left + m.right, m.top }, UI_RADIUS(0), col_margin, NULL);
    if (m.bottom > 0) vl_emit_rect(ctx, (ui_rect){ r.x - m.left, r.y + r.h, r.w + m.left + m.right, m.bottom }, UI_RADIUS(0), col_margin, NULL);
    if (m.left > 0)   vl_emit_rect(ctx, (ui_rect){ r.x - m.left, r.y, m.left, r.h }, UI_RADIUS(0), col_margin, NULL);
    if (m.right > 0)  vl_emit_rect(ctx, (ui_rect){ r.x + r.w, r.y, m.right, r.h }, UI_RADIUS(0), col_margin, NULL);

    if (p.top > 0)    vl_emit_rect(ctx, (ui_rect){ r.x, r.y, r.w, p.top }, UI_RADIUS(0), col_padding, NULL);
    if (p.bottom > 0) vl_emit_rect(ctx, (ui_rect){ r.x, r.y + r.h - p.bottom, r.w, p.bottom }, UI_RADIUS(0), col_padding, NULL);
    if (p.left > 0)   vl_emit_rect(ctx, (ui_rect){ r.x, r.y + p.top, p.left, vl_maxf(0, r.h - p.top - p.bottom) }, UI_RADIUS(0), col_padding, NULL);
    if (p.right > 0)  vl_emit_rect(ctx, (ui_rect){ r.x + r.w - p.right, r.y + p.top, p.right, vl_maxf(0, r.h - p.top - p.bottom) }, UI_RADIUS(0), col_padding, NULL);

    ui_rect content = vl_rect_inset(r, p);
    vl_emit_rect(ctx, content, UI_RADIUS(0), col_content, NULL);
    vl_emit_border(ctx, r, UI_RADIUS(2), UI_BORDER(1.5f, col_outline));

    /* Floating inspector label pill */
    const char *tag = (n->kind == VL_NODE_TEXT) ? "text" :
                      (n->style.dir == UI_DIR_ROW ? "flex-row" : "flex-col");
    const char *name = n->debug_id ? n->debug_id : tag;
    const char *label = vl_arena_fmt(
        &ctx->arena, "%s  %.0fx%.0f  @ (%.0f,%.0f)  pad:%.0f gap:%.0f %s",
        name, r.w, r.h, r.x, r.y, p.top, n->style.gap, tag
    );
    size_t llen = vl_strlen(label);
    ui_vec2 tm = vl_measure_text(ctx, label, llen, UI_FONT_MONO, 11.0f, UI_WEIGHT_MEDIUM);
    float pw = tm.x + 16.0f;
    float ph = 24.0f;
    float px = vl_clampf(r.x, 8.0f, vl_maxf(8.0f, ctx->viewport_w - pw - 8.0f));
    float py = (r.y - ph - 6.0f >= 6.0f) ? (r.y - ph - 6.0f)
               : vl_minf(ctx->viewport_h - ph - 6.0f, r.y + r.h + 6.0f);

    ui_rect pill = { px, py, pw, ph };
    vl_emit_shadow(ctx, pill, UI_RADIUS(6), ctx->theme.shadow_md, 1.0f);
    vl_emit_rect(ctx, pill, UI_RADIUS(6), ui_hex(0x0F172A), NULL);
    vl_emit_border(ctx, pill, UI_RADIUS(6), UI_BORDER(1.0f, ui_hex(0x3B82F6)));
    vl_emit_text(ctx, px + 8.0f, py + 6.0f, label, (uint32_t)llen,
                 UI_FONT_MONO, 11.0f, UI_WEIGHT_MEDIUM, false, ui_hex(0xF8FAFC));
}

void vl_layout_and_render(ui_ctx *ctx) {
    if (!ctx || ctx->node_count == 0) return;

    /* Run 6-pass CSS Flexbox layout */
    vl_pass_fit_width(ctx);
    vl_pass_resolve_width(ctx);
    vl_pass_wrap_text(ctx);
    vl_pass_fit_height(ctx);
    vl_pass_resolve_height(ctx);

    ui_rect vp = { 0.0f, 0.0f, ctx->viewport_w, ctx->viewport_h };
    ctx->nodes[0].rect.x = 0.0f;
    ctx->nodes[0].rect.y = 0.0f;
    vl_position_node(ctx, 0, vp, VL_Z_BASE);

    /* Emit root stacking layer (z=0), discovering elevated z-index layers */
    vl_z_layer layers[VL_MAX_Z_LAYERS];
    int layer_count = 0;
    uint32_t draw_counter = 0;

    ctx->xform_top = 0;
    vl_mat2d_identity(ctx->xform_stack[0]);
    vl_emit_subtree(ctx, 0, true, 1.0f, &draw_counter, layers, &layer_count);

    /* Emit elevated stacking contexts in stable ascending z_index order */
    int processed = 0;
    while (processed < layer_count) {
        /* Insertion-sort any newly discovered layers */
        for (int i = processed + 1; i < layer_count; i++) {
            vl_z_layer key = layers[i];
            int j = i - 1;
            while (j >= processed && layers[j].z > key.z) {
                layers[j + 1] = layers[j];
                j--;
            }
            layers[j + 1] = key;
        }
        int32_t lnode = layers[processed++].node_idx;
        ctx->xform_top = 0;
        vl_mat2d_identity(ctx->xform_stack[0]);
        vl_emit_subtree(ctx, lnode, true, 1.0f, &draw_counter, layers, &layer_count);
    }

    /* Emit DevTools box-model inspector on the very top if toggled on */
    vl_emit_inspector_overlay(ctx);
}
/* ---- End src/vl_layout.c ---- */


/* ---- Begin src/vl_icons.c ---- */
/*
 * vl_icons.c — Crisp Lucide-style 24x24 geometric vector stroke icons
 */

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
/* ---- End src/vl_icons.c ---- */


/* ---- Begin src/vl_textedit.c ---- */
/*
 * vl_textedit.c — Full UTF-8 single-line & multi-line text input widgets
 *
 * Features: click-to-caret, mouse drag selection, double-click word select,
 * Left/Right, Ctrl+Left/Right word jump, Up/Down (textarea), Home/End,
 * Shift-selection, Backspace/Delete, Ctrl+Backspace, Ctrl+A/C/X/V clipboard,
 * Ctrl+Z/Y undo/redo, password masking + reveal toggle, clear button,
 * smooth animated focus ring, horizontal & vertical auto-scrolling.
 */

static void te_sel_range(const vl_textedit_state *te, size_t *lo, size_t *hi) {
    if (te->cursor < te->sel_anchor) { *lo = te->cursor; *hi = te->sel_anchor; }
    else { *lo = te->sel_anchor; *hi = te->cursor; }
}

static bool te_has_sel(const vl_textedit_state *te) {
    return te->cursor != te->sel_anchor;
}

static void te_push_undo(vl_textedit_state *te, const char *buf) {
    int slot = te->undo_head;
    vl_strncpy(te->undo[slot].text, buf, VL_UNDO_BUF_CAP);
    te->undo[slot].cursor = te->cursor;
    te->undo[slot].sel_start = te->sel_anchor;
    te->undo[slot].valid = true;
    te->undo_head = (te->undo_head + 1) % VL_MAX_UNDO;
    if (te->undo_count < VL_MAX_UNDO) te->undo_count++;
    te->redo_count = 0;
}

static bool te_delete_sel(vl_textedit_state *te, char *buf, size_t *len) {
    size_t lo, hi;
    te_sel_range(te, &lo, &hi);
    if (lo >= hi || lo > *len) return false;
    if (hi > *len) hi = *len;
    vl_memmove(buf + lo, buf + hi, *len - hi + 1u);
    *len -= (hi - lo);
    te->cursor = te->sel_anchor = lo;
    return true;
}

static bool te_insert(vl_textedit_state *te, char *buf, size_t cap, size_t *len,
                      const char *ins, size_t ins_len, bool multiline) {
    if (cap <= 1 || !ins) return false;
    bool changed = te_delete_sel(te, buf, len);
    for (size_t i = 0; i < ins_len;) {
        unsigned char c = (unsigned char)ins[i];
        size_t next = vl_utf8_next(ins, ins_len, i);
        if (next <= i || next > ins_len) next = i + 1u;
        size_t n = next - i;
        if (n == 1u) {
            if (c == '\r' || (c == '\n' && !multiline)) { i = next; continue; }
            if (c < 0x20u && c != '\n' && c != '\t') { i = next; continue; }
            if (c == '\t') {
                char space = ' ';
                if (*len + 1u >= cap) break;
                vl_memmove(buf + te->cursor + 1u, buf + te->cursor, *len - te->cursor + 1u);
                buf[te->cursor++] = space;
                (*len)++;
                changed = true;
                i = next;
                continue;
            }
        }
        if (n >= cap - *len) break;
        vl_memmove(buf + te->cursor + n, buf + te->cursor, *len - te->cursor + 1u);
        vl_memcpy(buf + te->cursor, ins + i, n);
        te->cursor += n;
        *len += n;
        changed = true;
        i = next;
    }
    te->sel_anchor = te->cursor;
    return changed;
}

static void te_restore_before_composition(vl_textedit_state *te) {
    te->cursor = te->composition_cursor_before;
    te->sel_anchor = te->composition_anchor_before;
    te->composing = false;
}

static bool te_handle_ime(ui_ctx *ctx, vl_textedit_state *te, char *buf, size_t cap,
                          size_t *len, bool multiline) {
    bool changed = false;
    if (ctx->ime_preedit_event && ctx->ime_preedit_len > 0 && !te->composing) {
        te->composition_cursor_before = te->cursor;
        te->composition_anchor_before = te->sel_anchor;
        te->composition_start = te->cursor < te->sel_anchor ? te->cursor : te->sel_anchor;
        te->composition_end = te->cursor < te->sel_anchor ? te->sel_anchor : te->cursor;
        te->composing = true;
    }

    if ((ctx->ime_cancel_event ||
         (ctx->ime_preedit_event && ctx->ime_preedit_len == 0 && !ctx->ime_commit_event)) &&
        te->composing) {
        te_restore_before_composition(te);
    }

    if (ctx->ime_commit_event) {
        if (te->composing && ctx->ime_commit_len > 0) {
            te->cursor = te->composition_start;
            te->sel_anchor = te->composition_end;
            te_push_undo(te, buf);
            changed = te_insert(te, buf, cap, len, ctx->ime_commit,
                                ctx->ime_commit_len, multiline);
            te->composing = false;
        } else if (te->composing) {
            te_restore_before_composition(te);
        } else if (ctx->ime_commit_len > 0) {
            te_push_undo(te, buf);
            changed = te_insert(te, buf, cap, len, ctx->ime_commit,
                                ctx->ime_commit_len, multiline);
        }
        ctx->ime_active = false;
        ctx->ime_preedit_len = 0;
        ctx->ime_preedit[0] = '\0';
        te->blink_t = 0.0f;
    }
    return changed;
}

static size_t te_word_left(const char *s, size_t pos) {
    while (pos > 0 && !vl_is_word_char(s[pos - 1])) pos = vl_utf8_grapheme_prev(s, pos);
    while (pos > 0 && vl_is_word_char(s[pos - 1]))  pos = vl_utf8_grapheme_prev(s, pos);
    return pos;
}

static size_t te_word_right(const char *s, size_t len, size_t pos) {
    while (pos < len && !vl_is_word_char(s[pos])) pos = vl_utf8_grapheme_next(s, len, pos);
    while (pos < len && vl_is_word_char(s[pos]))  pos = vl_utf8_grapheme_next(s, len, pos);
    return pos;
}

static const char *te_mask_str(ui_ctx *ctx, const char *buf, size_t len, bool mask, size_t *out_len) {
    if (!mask) { *out_len = len; return buf; }
    /* Use clean bullet '•' (UTF-8 E2 80 A2) per codepoint */
    size_t cps = 0;
    for (size_t i = 0; i < len; i = vl_utf8_grapheme_next(buf, len, i)) cps++;
    char *m = (char *)vl_arena_alloc(&ctx->arena, cps * 3u + 1u, 1);
    if (!m) { *out_len = 0; return ""; }
    for (size_t k = 0; k < cps; k++) {
        m[k * 3u + 0u] = (char)0xE2;
        m[k * 3u + 1u] = (char)0x80;
        m[k * 3u + 2u] = (char)0xA2;
    }
    m[cps * 3u] = '\0';
    *out_len = cps * 3u;
    return m;
}

/* Measure byte offset [0..byte_pos] handling password masking */
static float te_measure_prefix(ui_ctx *ctx, const char *buf, size_t byte_pos,
                               bool mask, ui_font_family fam, float fsize) {
    if (byte_pos == 0) return 0.0f;
    if (!mask) {
        return vl_measure_text(ctx, buf, byte_pos, fam, fsize, UI_WEIGHT_REGULAR).x;
    }
    size_t mlen = 0;
    const char *ms = te_mask_str(ctx, buf, byte_pos, true, &mlen);
    return vl_measure_text(ctx, ms, mlen, fam, fsize, UI_WEIGHT_REGULAR).x;
}

static size_t te_hit_index_line(ui_ctx *ctx, const char *line, size_t line_len,
                                float rel_x, bool mask, ui_font_family fam, float fsize) {
    if (rel_x <= 0.0f || line_len == 0) return 0;
    size_t pos = 0;
    float prev_x = 0.0f;
    while (pos < line_len) {
        size_t next = vl_utf8_grapheme_next(line, line_len, pos);
        float cur_x = te_measure_prefix(ctx, line, next, mask, fam, fsize);
        float mid = (prev_x + cur_x) * 0.5f;
        if (rel_x < mid) return pos;
        prev_x = cur_x;
        pos = next;
    }
    return line_len;
}

static bool te_handle_keys(ui_ctx *ctx, ui_id id, vl_textedit_state *te, char *buf, size_t cap,
                           bool multiline, bool mask) {
    bool changed = false;
    size_t len = vl_strlen(buf);
    te->cursor = vl_clampf((float)te->cursor, 0.0f, (float)len) >= 0 ? (te->cursor > len ? len : te->cursor) : 0;
    if (te->sel_anchor > len) te->sel_anchor = len;

    changed = te_handle_ime(ctx, te, buf, cap, &len, multiline);

    const char *accessibility_text = vl_accessibility_take_text(ctx, id);
    if (accessibility_text) {
        te->composing = false;
        ctx->ime_active = false;
        ctx->ime_preedit_len = 0;
        ctx->ime_preedit[0] = '\0';
        te_push_undo(te, buf);
        te->cursor = len;
        te->sel_anchor = 0;
        if (te_insert(te, buf, cap, &len, accessibility_text,
                      vl_strlen(accessibility_text), multiline)) changed = true;
    }

    bool ctrl  = (ctx->mods & (UI_MOD_CTRL | UI_MOD_SUPER)) != 0;
    bool shift = (ctx->mods & UI_MOD_SHIFT) != 0;

    /* The IME owns navigation/editing keys while a marked preedit is active. */
    if (te->composing && !ctx->ime_commit_event && ctx->text_input_len == 0) {
        if (ctx->key_pressed[UI_KEY_ESCAPE]) {
            te_restore_before_composition(te);
            ctx->ime_active = false;
            ctx->ime_preedit_len = 0;
            ctx->ime_preedit[0] = '\0';
        }
        return changed;
    }

    /* Ctrl+A: Select all */
    if (ctrl && ctx->key_pressed[UI_KEY_A]) {
        te->sel_anchor = 0;
        te->cursor = len;
        te->blink_t = 0.0f;
        return false;
    }
    /* Ctrl+C / Ctrl+X: Copy / Cut */
    if (ctrl && (ctx->key_pressed[UI_KEY_C] || ctx->key_pressed[UI_KEY_X])) {
        if (te_has_sel(te) && !mask) {
            size_t lo, hi;
            te_sel_range(te, &lo, &hi);
            char *clip = vl_arena_strdup(&ctx->arena, buf + lo, hi - lo);
            ui_set_clipboard(clip);
            if (ctx->key_pressed[UI_KEY_X]) {
                te_push_undo(te, buf);
                changed = te_delete_sel(te, buf, &len);
            }
        }
        te->blink_t = 0.0f;
        return changed;
    }
    /* Ctrl+V: Paste */
    if (ctrl && ctx->key_pressed[UI_KEY_V]) {
        const char *clip = ui_get_clipboard();
        if (clip && clip[0]) {
            te_push_undo(te, buf);
            changed = te_insert(te, buf, cap, &len, clip, vl_strlen(clip), multiline);
        }
        te->blink_t = 0.0f;
        return changed;
    }
    /* Ctrl+Z: Undo */
    if (ctrl && ctx->key_pressed[UI_KEY_Z] && !shift) {
        if (te->undo_count > 0) {
            int prev = (te->undo_head - 1 + VL_MAX_UNDO) % VL_MAX_UNDO;
            if (te->undo[prev].valid) {
                /* Save current state for Ctrl+Y redo in current head */
                vl_strncpy(te->undo[te->undo_head].text, buf, VL_UNDO_BUF_CAP);
                te->undo[te->undo_head].cursor = te->cursor;
                te->undo[te->undo_head].sel_start = te->sel_anchor;
                te->undo[te->undo_head].valid = true;

                te->undo_head = prev;
                te->undo_count--;
                te->redo_count++;
                vl_strncpy(buf, te->undo[prev].text, cap);
                size_t nl = vl_strlen(buf);
                te->cursor = te->undo[prev].cursor <= nl ? te->undo[prev].cursor : nl;
                te->sel_anchor = te->cursor;
                changed = true;
            }
        }
        te->blink_t = 0.0f;
        return changed;
    }
    /* Ctrl+Y or Ctrl+Shift+Z: Redo */
    if ((ctrl && ctx->key_pressed[UI_KEY_Y]) || (ctrl && shift && ctx->key_pressed[UI_KEY_Z])) {
        if (te->redo_count > 0) {
            int next = (te->undo_head + 1) % VL_MAX_UNDO;
            if (te->undo[next].valid) {
                te->undo_head = next;
                te->undo_count++;
                te->redo_count--;
                vl_strncpy(buf, te->undo[next].text, cap);
                size_t nl = vl_strlen(buf);
                te->cursor = te->undo[next].cursor <= nl ? te->undo[next].cursor : nl;
                te->sel_anchor = te->cursor;
                changed = true;
            }
        }
        te->blink_t = 0.0f;
        return changed;
    }

    /* Navigation keys */
    if (ctx->key_pressed[UI_KEY_LEFT]) {
        if (!shift && te_has_sel(te)) {
            size_t lo, hi; te_sel_range(te, &lo, &hi);
            te->cursor = te->sel_anchor = lo;
        } else {
            te->cursor = ctrl ? te_word_left(buf, te->cursor) : vl_utf8_grapheme_prev(buf, te->cursor);
            if (!shift) te->sel_anchor = te->cursor;
        }
        te->blink_t = 0.0f;
    }
    if (ctx->key_pressed[UI_KEY_RIGHT]) {
        if (!shift && te_has_sel(te)) {
            size_t lo, hi; te_sel_range(te, &lo, &hi);
            te->cursor = te->sel_anchor = hi;
        } else {
            te->cursor = ctrl ? te_word_right(buf, len, te->cursor) : vl_utf8_grapheme_next(buf, len, te->cursor);
            if (!shift) te->sel_anchor = te->cursor;
        }
        te->blink_t = 0.0f;
    }
    if (ctx->key_pressed[UI_KEY_HOME]) {
        if (multiline && !ctrl) {
            while (te->cursor > 0 && buf[te->cursor - 1] != '\n') te->cursor--;
        } else {
            te->cursor = 0;
        }
        if (!shift) te->sel_anchor = te->cursor;
        te->blink_t = 0.0f;
    }
    if (ctx->key_pressed[UI_KEY_END]) {
        if (multiline && !ctrl) {
            while (te->cursor < len && buf[te->cursor] != '\n') te->cursor++;
        } else {
            te->cursor = len;
        }
        if (!shift) te->sel_anchor = te->cursor;
        te->blink_t = 0.0f;
    }

    /* Multiline Up / Down line navigation */
    if (multiline && (ctx->key_pressed[UI_KEY_UP] || ctx->key_pressed[UI_KEY_DOWN])) {
        size_t line_start = te->cursor;
        while (line_start > 0 && buf[line_start - 1] != '\n') line_start--;
        size_t col = te->cursor - line_start;
        if (ctx->key_pressed[UI_KEY_UP]) {
            if (line_start > 0) {
                size_t prev_end = line_start - 1;
                size_t prev_start = prev_end;
                while (prev_start > 0 && buf[prev_start - 1] != '\n') prev_start--;
                size_t prev_len = prev_end - prev_start;
                size_t target = prev_start + (col < prev_len ? col : prev_len);
                te->cursor = vl_utf8_grapheme_floor(buf, len, target);
                if (te->cursor < prev_start) te->cursor = prev_start;
            } else {
                te->cursor = 0;
            }
        } else {
            size_t line_end = te->cursor;
            while (line_end < len && buf[line_end] != '\n') line_end++;
            if (line_end < len) {
                size_t next_start = line_end + 1;
                size_t next_end = next_start;
                while (next_end < len && buf[next_end] != '\n') next_end++;
                size_t next_len = next_end - next_start;
                size_t target = next_start + (col < next_len ? col : next_len);
                te->cursor = vl_utf8_grapheme_floor(buf, len, target);
                if (te->cursor < next_start) te->cursor = next_start;
            } else {
                te->cursor = len;
            }
        }
        if (!shift) te->sel_anchor = te->cursor;
        te->blink_t = 0.0f;
    }

    /* Backspace & Delete */
    if (ctx->key_pressed[UI_KEY_BACKSPACE]) {
        te_push_undo(te, buf);
        if (te_has_sel(te)) {
            changed = te_delete_sel(te, buf, &len);
        } else if (te->cursor > 0) {
            size_t target = ctrl ? te_word_left(buf, te->cursor) : vl_utf8_grapheme_prev(buf, te->cursor);
            te->sel_anchor = target;
            changed = te_delete_sel(te, buf, &len);
        }
        te->blink_t = 0.0f;
    }
    if (ctx->key_pressed[UI_KEY_DELETE]) {
        te_push_undo(te, buf);
        if (te_has_sel(te)) {
            changed = te_delete_sel(te, buf, &len);
        } else if (te->cursor < len) {
            size_t target = ctrl ? te_word_right(buf, len, te->cursor) : vl_utf8_grapheme_next(buf, len, te->cursor);
            te->sel_anchor = target;
            changed = te_delete_sel(te, buf, &len);
        }
        te->blink_t = 0.0f;
    }

    /* Enter (newline in textarea; unfocus/submit in single-line) */
    if (ctx->key_pressed[UI_KEY_ENTER]) {
        if (multiline) {
            te_push_undo(te, buf);
            if (te_insert(te, buf, cap, &len, "\n", 1, true)) changed = true;
            te->blink_t = 0.0f;
        }
    }

    /* Escape blurs input */
    if (ctx->key_pressed[UI_KEY_ESCAPE]) {
        ctx->focused_id = 0;
        te->active_id = 0;
    }

    /* Committed text replaces an active IME range; ordinary text inserts at the caret. */
    if (!ctrl && ctx->text_input_len > 0) {
        if (te->composing) {
            te->cursor = te->composition_start;
            te->sel_anchor = te->composition_end;
        }
        te_push_undo(te, buf);
        if (te_insert(te, buf, cap, &len, ctx->text_input, ctx->text_input_len, multiline)) {
            changed = true;
        }
        if (te->composing) {
            te->composing = false;
            ctx->ime_active = false;
            ctx->ime_preedit_len = 0;
            ctx->ime_preedit[0] = '\0';
        }
        te->blink_t = 0.0f;
    }

    return changed;
}

/* ============================================================================
 * DEFERRED PAINTER FOR SINGLE-LINE INPUT
 * ========================================================================= */

typedef struct vl_input_paint {
    const char    *buf;
    size_t         len;
    const char    *placeholder;
    const char    *preedit;
    size_t         preedit_len;
    size_t         preedit_cursor;
    size_t         preedit_selection;
    size_t         composition_start, composition_end;
    ui_font_family fam;
    float          fsize;
    bool           focused;
    bool           mask;
    bool           composing;
    size_t         cursor;
    size_t         sel_lo, sel_hi;
    float          scroll_x;
    bool           caret_vis;
} vl_input_paint;

static void vl_paint_single_input(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_input_paint *p = (const vl_input_paint *)data;
    const ui_theme *t = &ctx->theme;
    ui_rect r = node->rect;
    float ty = r.y + (r.h - p->fsize) * 0.5f;
    float base_x = r.x - p->scroll_x;
    bool composing = p->focused && p->composing && p->preedit_len > 0 &&
                     p->composition_start <= p->composition_end && p->composition_end <= p->len;

    /* Selection highlight */
    if (!composing && p->focused && p->sel_hi > p->sel_lo) {
        float x0 = base_x + te_measure_prefix(ctx, p->buf, p->sel_lo, p->mask, p->fam, p->fsize);
        float x1 = base_x + te_measure_prefix(ctx, p->buf, p->sel_hi, p->mask, p->fam, p->fsize);
        vl_emit_rect(ctx, (ui_rect){ x0, ty - 2.0f, vl_maxf(2.0f, x1 - x0), p->fsize + 4.0f },
                     UI_RADIUS(2.5f), t->selection, NULL);
    }

    if (composing) {
        size_t prefix_len = p->composition_start;
        size_t suffix_start = p->composition_end;
        size_t suffix_len = p->len - suffix_start;
        size_t out_len = 0;
        float prefix_w = te_measure_prefix(ctx, p->buf, prefix_len, p->mask, p->fam, p->fsize);
        float preedit_w = te_measure_prefix(ctx, p->preedit, p->preedit_len,
                                            p->mask, p->fam, p->fsize);
        if (prefix_len > 0) {
            const char *piece = te_mask_str(ctx, p->buf, prefix_len, p->mask, &out_len);
            vl_emit_text(ctx, base_x, ty, piece, (uint32_t)out_len,
                         p->fam, p->fsize, UI_WEIGHT_REGULAR, false, t->text_primary);
        }
        size_t preedit_cursor = p->preedit_cursor <= p->preedit_len
                              ? p->preedit_cursor : p->preedit_len;
        size_t preedit_selection = p->preedit_selection <= p->preedit_len - preedit_cursor
                                 ? p->preedit_selection : p->preedit_len - preedit_cursor;
        if (preedit_selection > 0) {
            float sel_x0 = base_x + prefix_w + te_measure_prefix(ctx, p->preedit,
                preedit_cursor, p->mask, p->fam, p->fsize);
            float sel_x1 = base_x + prefix_w + te_measure_prefix(ctx, p->preedit,
                preedit_cursor + preedit_selection, p->mask, p->fam, p->fsize);
            vl_emit_rect(ctx, (ui_rect){ sel_x0, ty - 2.0f,
                                         vl_maxf(2.0f, sel_x1 - sel_x0), p->fsize + 4.0f },
                         UI_RADIUS(2.0f), t->selection, NULL);
        }
        const char *preedit = te_mask_str(ctx, p->preedit, p->preedit_len, p->mask, &out_len);
        vl_emit_text(ctx, base_x + prefix_w, ty, preedit, (uint32_t)out_len,
                     p->fam, p->fsize, UI_WEIGHT_REGULAR, false, t->text_primary);
        if (suffix_len > 0) {
            const char *piece = te_mask_str(ctx, p->buf + suffix_start, suffix_len, p->mask, &out_len);
            vl_emit_text(ctx, base_x + prefix_w + preedit_w, ty, piece, (uint32_t)out_len,
                         p->fam, p->fsize, UI_WEIGHT_REGULAR, false, t->text_primary);
        }
        /* Marked/preedit text is underlined; the platform owns its candidate-window UI. */
        float underline_y = ty + p->fsize + 1.0f;
        vl_emit_rect(ctx, (ui_rect){ base_x + prefix_w, underline_y,
                                     vl_maxf(1.0f, preedit_w), 1.0f },
                     UI_RADIUS(0), t->text_primary, NULL);
        if (p->caret_vis) {
            float before_caret = te_measure_prefix(ctx, p->preedit, p->preedit_cursor,
                                                   p->mask, p->fam, p->fsize);
            float cx = vl_roundf(base_x + prefix_w + before_caret);
            vl_emit_rect(ctx, (ui_rect){ cx, ty - 1.5f, 1.6f, p->fsize + 3.0f },
                         UI_RADIUS(1.0f), t->accent, NULL);
        }
    } else if (p->len > 0) {
        size_t dlen = 0;
        const char *ds = te_mask_str(ctx, p->buf, p->len, p->mask, &dlen);
        vl_emit_text(ctx, base_x, ty, ds, (uint32_t)dlen,
                     p->fam, p->fsize, UI_WEIGHT_REGULAR, false, t->text_primary);
    } else if (p->placeholder && p->placeholder[0]) {
        vl_emit_text(ctx, r.x, ty, p->placeholder, (uint32_t)vl_strlen(p->placeholder),
                     UI_FONT_SANS, p->fsize, UI_WEIGHT_REGULAR, false, t->text_muted);
    }

    /* Blinking caret */
    if (!composing && p->focused && p->caret_vis) {
        float cx = vl_roundf(base_x + te_measure_prefix(ctx, p->buf, p->cursor, p->mask, p->fam, p->fsize));
        vl_emit_rect(ctx, (ui_rect){ cx, ty - 1.5f, 1.6f, p->fsize + 3.0f },
                     UI_RADIUS(1.0f), t->accent, NULL);
    }
    if (p->focused) {
        float caret_x = composing
            ? base_x + te_measure_prefix(ctx, p->buf, p->composition_start, p->mask, p->fam, p->fsize) +
              te_measure_prefix(ctx, p->preedit, p->preedit_cursor, p->mask, p->fam, p->fsize)
            : base_x + te_measure_prefix(ctx, p->buf, p->cursor, p->mask, p->fam, p->fsize);
        ctx->text_caret_rect = (ui_rect){ caret_x, ty, 1.6f, p->fsize };
        ctx->text_caret_rect_valid = true;
    }
}

ui_response ui_input_opt(const ui_input_desc *desc) {
    ui_response empty;
    vl_memset(&empty, 0, sizeof(empty));
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !desc || !desc->buf || desc->cap == 0) return empty;

    const ui_theme *t = &ctx->theme;
    ui_id id = vl_id(desc->id ? desc->id : "input");
    vl_widget_state *ws = vl_state_get(ctx, id, true);
    bool show_pw = ws ? ws->alt_flag : false;
    bool mask = desc->password && !show_pw;
    ui_font_family fam = desc->monospace ? UI_FONT_MONO : UI_FONT_SANS;
    float fsize = t->font_size_base;

    if (desc->auto_focus && ctx->focused_id == 0) {
        ctx->focused_id = id;
    }

    ui_response res = vl_interact(ctx, id, true, desc->disabled, 0.14f);
    vl_textedit_state *te = &ctx->textedit;
    size_t len = vl_strlen(desc->buf);

    /* Activate text editor when focused */
    bool focused = (ctx->focused_id == id) && !desc->disabled;
    if (focused && te->active_id != id) {
        te->active_id = id;
        te->cursor = len;
        te->sel_anchor = 0; /* Select on Tab focus; mouse click overrides below */
        te->scroll_x = 0.0f;
        te->blink_t = 0.0f;
        te->undo_count = 0;
        te->redo_count = 0;
        te->undo_head = 0;
    } else if (!focused && te->active_id == id) {
        te->active_id = 0;
        te->composing = false;
        ctx->ime_active = false;
        ctx->ime_preedit_len = 0;
        ctx->ime_preedit[0] = '\0';
    }

    /* Compute inner text start X for mouse hit-testing */
    float lead_pad = 11.0f + (desc->icon != UI_ICON_NONE ? 22.0f : 0.0f);
    float trail_pad = 11.0f + ((desc->password || (desc->clearable && len > 0)) ? 24.0f : 0.0f);
    float field_x = res.rect.x + lead_pad;
    float field_w = vl_maxf(20.0f, res.rect.w - lead_pad - trail_pad);

    if (focused) {
        if (res.pressed) {
            if (te->composing) {
                te->composing = false;
                ctx->ime_active = false;
                ctx->ime_preedit_len = 0;
                ctx->ime_preedit[0] = '\0';
            }
            float rel_x = ctx->mouse.x - field_x + te->scroll_x;
            size_t hit = te_hit_index_line(ctx, desc->buf, len, rel_x, mask, fam, fsize);
            if (res.double_clicked) {
                /* Select whole word under cursor */
                size_t a = hit, b = hit;
                while (a > 0 && vl_is_word_char(desc->buf[a - 1])) a = vl_utf8_grapheme_prev(desc->buf, a);
                while (b < len && vl_is_word_char(desc->buf[b])) b = vl_utf8_grapheme_next(desc->buf, len, b);
                te->sel_anchor = a;
                te->cursor = b;
                te->dragging = false;
            } else {
                te->cursor = hit;
                if (!(ctx->mods & UI_MOD_SHIFT)) te->sel_anchor = hit;
                te->dragging = true;
            }
            te->blink_t = 0.0f;
        } else if (te->dragging && res.held) {
            float rel_x = ctx->mouse.x - field_x + te->scroll_x;
            te->cursor = te_hit_index_line(ctx, desc->buf, len, rel_x, mask, fam, fsize);
            te->blink_t = 0.0f;
        } else if (!ctx->mouse_down[UI_MOUSE_LEFT]) {
            te->dragging = false;
        }

        if (te_handle_keys(ctx, id, te, desc->buf, desc->cap, false, mask)) {
            res.changed = true;
            len = vl_strlen(desc->buf);
        }

        /* Keep caret/preedit cursor smoothly visible inside horizontal viewport */
        float cur_px = te->composing
            ? te_measure_prefix(ctx, desc->buf, te->composition_start, mask, fam, fsize) +
              te_measure_prefix(ctx, ctx->ime_preedit, ctx->ime_cursor, mask, fam, fsize)
            : te_measure_prefix(ctx, desc->buf, te->cursor, mask, fam, fsize);
        if (cur_px - te->scroll_x > field_w - 6.0f) {
            te->scroll_x = cur_px - (field_w - 6.0f);
        } else if (cur_px - te->scroll_x < 0.0f) {
            te->scroll_x = vl_maxf(0.0f, cur_px - 6.0f);
        }
        float total_px = te_measure_prefix(ctx, desc->buf, len, mask, fam, fsize);
        if (total_px <= field_w) te->scroll_x = 0.0f;

        te->blink_t += ctx->dt;
        ctx->wants_keyboard = true;
    }

    /* Visual styling with animated border & focus halo */
    ui_color bcol = ui_mix(t->border, t->border_strong, res.hover_t);
    ui_shadow sh = t->shadow_xs;
    if (desc->invalid) {
        bcol = t->danger;
        if (res.focus_t > 0.01f) {
            sh = ui_shadow_glow(ui_alpha(t->danger, 0.24f * res.focus_t), 0.0f, 3.0f * res.focus_t);
        }
    } else if (res.focus_t > 0.01f) {
        bcol = ui_mix(bcol, t->accent, res.focus_t);
        sh = ui_shadow_glow(ui_alpha(t->focus_ring, res.focus_t), 0.0f, 3.0f * res.focus_t);
    }

    ui_size w = (desc->width.kind == UI_SIZE_FIT && desc->width.value == 0.0f) ? UI_FILL : desc->width;

    /* Outer input shell */
    int32_t box_idx = vl_node_push(ctx, VL_NODE_BOX);
    if (box_idx >= 0) {
        vl_node *bn = &ctx->nodes[box_idx];
        bn->id = id;
        bn->debug_id = desc->id ? desc->id : "input";
        bn->state = ws;
        bn->interactive = true;
        bn->focusable = true;
        bn->disabled = desc->disabled;
        bn->cursor = UI_CURSOR_TEXT;
        vl_node_set_accessibility(ctx, bn, &(ui_accessible_semantics){
            .role = UI_A11Y_ROLE_TEXTBOX,
            .name = desc->accessible_name ? desc->accessible_name :
                    (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Text input")),
            .description = desc->accessible_description,
            .value = desc->password ? NULL : desc->buf,
            .state = (desc->invalid ? UI_A11Y_STATE_INVALID : 0u) |
                     (desc->password ? UI_A11Y_STATE_PROTECTED : 0u)
        });
        bn->style.dir = UI_DIR_ROW;
        bn->style.align = UI_ALIGN_CENTER;
        bn->style.width = w;
        bn->style.height = UI_PX(36.0f);
        bn->style.padding = UI_PAD(0.0f, 11.0f);
        bn->style.gap = 8.0f;
        bn->style.bg = desc->disabled ? t->bg_subtle : t->bg_input;
        bn->style.border = UI_BORDER(1.0f, bcol);
        bn->style.radius = UI_RADIUS(t->radius_md);
        bn->style.shadow = sh;

        vl_parent_push(ctx, box_idx);

        if (desc->icon != UI_ICON_NONE) {
            ui_icon(desc->icon, 15.0f, focused ? t->accent : t->text_muted);
        }

        /* Clipped inner text area node with deferred painter */
        int32_t txt_idx = vl_node_push(ctx, VL_NODE_CUSTOM);
        if (txt_idx >= 0) {
            vl_node *tn = &ctx->nodes[txt_idx];
            tn->style.width = UI_FILL;
            tn->style.height = UI_FILL;
            tn->style.clip = true;

            vl_input_paint *pd = (vl_input_paint *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 8);
            if (pd) {
                pd->buf = vl_arena_strdup(&ctx->arena, desc->buf, len);
                pd->len = len;
                pd->placeholder = desc->placeholder ? vl_arena_strdup(&ctx->arena, desc->placeholder, vl_strlen(desc->placeholder)) : NULL;
                pd->preedit = (focused && te->composing && ctx->ime_active) ? ctx->ime_preedit : NULL;
                pd->preedit_len = pd->preedit ? ctx->ime_preedit_len : 0;
                pd->preedit_cursor = ctx->ime_cursor;
                pd->preedit_selection = ctx->ime_selection;
                pd->composition_start = te->composition_start;
                pd->composition_end = te->composition_end;
                pd->fam = fam;
                pd->fsize = fsize;
                pd->focused = focused;
                pd->mask = mask;
                pd->composing = focused && te->composing && ctx->ime_active;
                if (focused) {
                    pd->cursor = te->cursor;
                    te_sel_range(te, &pd->sel_lo, &pd->sel_hi);
                    pd->scroll_x = te->scroll_x;
                    pd->caret_vis = vl_fmodf(te->blink_t, 1.06f) < 0.56f;
                }
                tn->paint_fn = vl_paint_single_input;
                tn->paint_data = pd;
            }
        }

        /* Trailing password eye toggle or clear button */
        if (desc->password && ws) {
            UI_ID_SCOPE(desc->id ? desc->id : "pw") {
                ui_response btn = ui_box_begin(&(ui_box_desc){
                    .id = "_eye", .width = UI_PX(22), .height = UI_PX(22),
                    .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
                    .radius = UI_RADIUS(4), .interactive = true, .cursor = UI_CURSOR_POINTER,
                    .hover = { .bg = t->bg_hover }
                });
                ui_icon(ws->alt_flag ? UI_ICON_EYE_OFF : UI_ICON_EYE, 14.5f, t->text_muted);
                ui_box_end();
                if (btn.clicked) {
                    ws->alt_flag = !ws->alt_flag;
                    ctx->focused_id = id;
                }
            }
        } else if (desc->clearable && len > 0 && !desc->disabled) {
            UI_ID_SCOPE(desc->id ? desc->id : "clr") {
                ui_response btn = ui_box_begin(&(ui_box_desc){
                    .id = "_clr", .width = UI_PX(20), .height = UI_PX(20),
                    .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
                    .radius = UI_RADIUS_FULL, .interactive = true, .cursor = UI_CURSOR_POINTER,
                    .hover = { .bg = t->bg_hover }
                });
                ui_icon(UI_ICON_X, 12.5f, t->text_muted);
                ui_box_end();
                if (btn.clicked) {
                    desc->buf[0] = '\0';
                    if (te->active_id == id) te->cursor = te->sel_anchor = 0;
                    res.changed = true;
                    ctx->focused_id = id;
                }
            }
        }

        vl_parent_pop(ctx);
    }

    res.focused = focused;
    ctx->last_widget_id = id;
    ui_accessibility_set(ctx, id, (ui_accessible_semantics){
        .role = UI_A11Y_ROLE_TEXTBOX,
        .name = desc->accessible_name ? desc->accessible_name :
                (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Text input")),
        .description = desc->accessible_description,
        .value = desc->password ? NULL : desc->buf,
        .state = (desc->invalid ? UI_A11Y_STATE_INVALID : 0u) |
                 (desc->password ? UI_A11Y_STATE_PROTECTED : 0u)
    });
    if (res.changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.45f);
    return res;
}

ui_response ui_input(const char *id, char *buf, size_t cap, const char *placeholder) {
    return ui_input_opt(&(ui_input_desc){
        .id = id, .buf = buf, .cap = cap, .placeholder = placeholder
    });
}

/* ============================================================================
 * MULTI-LINE TEXTAREA
 * ========================================================================= */

typedef struct vl_ta_paint {
    const char    *buf;
    size_t         len;
    const char    *placeholder;
    const char    *preedit;
    size_t         preedit_len;
    size_t         preedit_cursor;
    size_t         preedit_selection;
    size_t         composition_start, composition_end;
    ui_font_family fam;
    float          fsize;
    float          line_h;
    bool           focused;
    bool           composing;
    size_t         cursor;
    size_t         sel_lo, sel_hi;
    float          scroll_y;
    bool           caret_vis;
} vl_ta_paint;

static void vl_paint_textarea(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_ta_paint *p = (const vl_ta_paint *)data;
    const ui_theme *t = &ctx->theme;
    ui_rect inner = vl_rect_inset(node->rect, UI_PAD(9.0f, 11.0f));
    bool composing = p->focused && p->composing && p->preedit_len > 0 &&
                     p->composition_start <= p->composition_end &&
                     p->composition_end <= p->len;

    if (p->len == 0 && !composing && p->placeholder && p->placeholder[0]) {
        vl_emit_text(ctx, inner.x, inner.y + 1.0f, p->placeholder,
                     (uint32_t)vl_strlen(p->placeholder),
                     UI_FONT_SANS, p->fsize, UI_WEIGHT_REGULAR, false, t->text_muted);
    }

    size_t i = 0;
    int line_idx = 0;
    while (i <= p->len) {
        size_t ls = i;
        while (i < p->len && p->buf[i] != '\n') i++;
        size_t le = i;
        float ly = inner.y + (float)line_idx * p->line_h - p->scroll_y;
        bool composition_here = composing && p->composition_start >= ls &&
                                p->composition_start <= le && p->composition_end <= le;

        if (ly + p->line_h >= node->rect.y && ly <= node->rect.y + node->rect.h) {
            /* Line selection highlight */
            if (!composition_here && p->focused && p->sel_hi > p->sel_lo &&
                p->sel_hi > ls && p->sel_lo <= le) {
                size_t slo = p->sel_lo > ls ? p->sel_lo - ls : 0;
                size_t shi = p->sel_hi < le ? p->sel_hi - ls : (le - ls);
                float x0 = inner.x + vl_measure_text(ctx, p->buf + ls, slo, p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                float x1 = inner.x + vl_measure_text(ctx, p->buf + ls, shi, p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                if (p->sel_hi > le) x1 += 5.0f;
                vl_emit_rect(ctx, (ui_rect){ x0, ly, vl_maxf(2.0f, x1 - x0), p->line_h },
                             UI_RADIUS(2.0f), t->selection, NULL);
            }
            if (composition_here) {
                size_t before = p->composition_start - ls;
                size_t after = p->composition_end - ls;
                size_t tail = le - p->composition_end;
                float before_w = vl_measure_text(ctx, p->buf + ls, before,
                                                  p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                float preedit_w = vl_measure_text(ctx, p->preedit, p->preedit_len,
                                                   p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                size_t pre_cursor = p->preedit_cursor <= p->preedit_len
                                  ? p->preedit_cursor : p->preedit_len;
                size_t pre_selection = p->preedit_selection <= p->preedit_len - pre_cursor
                                     ? p->preedit_selection : p->preedit_len - pre_cursor;
                if (pre_selection > 0) {
                    float sel_x0 = inner.x + before_w + vl_measure_text(ctx, p->preedit,
                        pre_cursor, p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                    float sel_x1 = inner.x + before_w + vl_measure_text(ctx, p->preedit,
                        pre_cursor + pre_selection, p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                    vl_emit_rect(ctx, (ui_rect){ sel_x0, ly,
                        vl_maxf(2.0f, sel_x1 - sel_x0), p->line_h },
                        UI_RADIUS(2.0f), t->selection, NULL);
                }
                float text_y = ly + (p->line_h - p->fsize) * 0.5f;
                if (before > 0) {
                    vl_emit_text(ctx, inner.x, text_y, p->buf + ls, (uint32_t)before,
                                 p->fam, p->fsize, UI_WEIGHT_REGULAR, false, t->text_primary);
                }
                vl_emit_text(ctx, inner.x + before_w, text_y, p->preedit,
                             (uint32_t)p->preedit_len, p->fam, p->fsize,
                             UI_WEIGHT_REGULAR, false, t->text_primary);
                if (tail > 0) {
                    vl_emit_text(ctx, inner.x + before_w + preedit_w, text_y,
                                 p->buf + p->composition_end, (uint32_t)tail,
                                 p->fam, p->fsize, UI_WEIGHT_REGULAR, false, t->text_primary);
                }
                vl_emit_rect(ctx, (ui_rect){ inner.x + before_w, ly + p->line_h - 2.0f,
                                             vl_maxf(1.0f, preedit_w), 1.0f },
                             UI_RADIUS(0), t->text_primary, NULL);
                if (p->caret_vis) {
                    size_t pre_cursor = p->preedit_cursor <= p->preedit_len
                                      ? p->preedit_cursor : p->preedit_len;
                    float cx = inner.x + before_w + vl_measure_text(ctx, p->preedit, pre_cursor,
                        p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                    vl_emit_rect(ctx, (ui_rect){ vl_roundf(cx), ly + 1.0f,
                                                 1.6f, p->line_h - 2.0f },
                                 UI_RADIUS(1.0f), t->accent, NULL);
                }
                (void)after;
            } else if (le > ls) {
                vl_emit_text(ctx, inner.x, ly + (p->line_h - p->fsize) * 0.5f,
                             p->buf + ls, (uint32_t)(le - ls),
                             p->fam, p->fsize, UI_WEIGHT_REGULAR, false, t->text_primary);
            }
            if (!composing && p->focused && p->caret_vis && p->cursor >= ls && p->cursor <= le) {
                float cx = inner.x + vl_measure_text(ctx, p->buf + ls, p->cursor - ls,
                                                     p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                vl_emit_rect(ctx, (ui_rect){ vl_roundf(cx), ly + 1.0f, 1.6f, p->line_h - 2.0f },
                             UI_RADIUS(1.0f), t->accent, NULL);
            }
        }

        if (i == p->len) break;
        i++; /* consume '\n' */
        line_idx++;
        if (i == p->len) {
            /* Trailing empty line after final '\n' */
            float tly = inner.y + (float)line_idx * p->line_h - p->scroll_y;
            if (composing && p->composition_start == p->len && p->composition_end == p->len &&
                tly + p->line_h >= node->rect.y && tly <= node->rect.y + node->rect.h) {
                float preedit_w = vl_measure_text(ctx, p->preedit, p->preedit_len,
                                                   p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                size_t pre_cursor = p->preedit_cursor <= p->preedit_len
                                  ? p->preedit_cursor : p->preedit_len;
                size_t pre_selection = p->preedit_selection <= p->preedit_len - pre_cursor
                                     ? p->preedit_selection : p->preedit_len - pre_cursor;
                if (pre_selection > 0) {
                    float sel_x0 = inner.x + vl_measure_text(ctx, p->preedit, pre_cursor,
                        p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                    float sel_x1 = inner.x + vl_measure_text(ctx, p->preedit,
                        pre_cursor + pre_selection, p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                    vl_emit_rect(ctx, (ui_rect){ sel_x0, tly,
                        vl_maxf(2.0f, sel_x1 - sel_x0), p->line_h },
                        UI_RADIUS(2.0f), t->selection, NULL);
                }
                float text_y = tly + (p->line_h - p->fsize) * 0.5f;
                vl_emit_text(ctx, inner.x, text_y, p->preedit, (uint32_t)p->preedit_len,
                             p->fam, p->fsize, UI_WEIGHT_REGULAR, false, t->text_primary);
                vl_emit_rect(ctx, (ui_rect){ inner.x, tly + p->line_h - 2.0f,
                                             vl_maxf(1.0f, preedit_w), 1.0f },
                             UI_RADIUS(0), t->text_primary, NULL);
                if (p->caret_vis) {
                    size_t pre_cursor = p->preedit_cursor <= p->preedit_len
                                      ? p->preedit_cursor : p->preedit_len;
                    float cx = inner.x + vl_measure_text(ctx, p->preedit, pre_cursor,
                        p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
                    vl_emit_rect(ctx, (ui_rect){ vl_roundf(cx), tly + 1.0f,
                                                 1.6f, p->line_h - 2.0f },
                                 UI_RADIUS(1.0f), t->accent, NULL);
                }
            } else if (!composing && p->focused && p->caret_vis && p->cursor == p->len) {
                vl_emit_rect(ctx, (ui_rect){ vl_roundf(inner.x), tly + 1.0f, 1.6f, p->line_h - 2.0f },
                             UI_RADIUS(1.0f), t->accent, NULL);
            }
            break;
        }
    }

    if (p->focused) {
        size_t caret = composing ? p->composition_start : p->cursor;
        if (caret > p->len) caret = p->len;
        size_t line_start = 0;
        int line = 0;
        for (size_t k = 0; k < caret; k++) {
            if (p->buf[k] == '\n') { line++; line_start = k + 1u; }
        }
        float x = inner.x + vl_measure_text(ctx, p->buf + line_start, caret - line_start,
                                            p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
        if (composing) {
            size_t pre_cursor = p->preedit_cursor <= p->preedit_len
                              ? p->preedit_cursor : p->preedit_len;
            x += vl_measure_text(ctx, p->preedit, pre_cursor,
                                 p->fam, p->fsize, UI_WEIGHT_REGULAR).x;
        }
        float y = inner.y + (float)line * p->line_h - p->scroll_y +
                  (p->line_h - p->fsize) * 0.5f;
        ctx->text_caret_rect = (ui_rect){ x, y, 1.6f, p->fsize };
        ctx->text_caret_rect_valid = true;
    }
}

static size_t te_hit_textarea(ui_ctx *ctx, const char *buf, size_t len,
                              ui_rect rect, float scroll_y, float line_h,
                              ui_font_family fam, float fsize) {
    float rx = ctx->mouse.x - (rect.x + 11.0f);
    float ry = ctx->mouse.y - (rect.y + 9.0f) + scroll_y;
    int target_line = vl_maxi(0, (int)vl_floorf(ry / line_h));

    size_t i = 0;
    int ln = 0;
    while (i <= len) {
        size_t ls = i;
        while (i < len && buf[i] != '\n') i++;
        size_t le = i;
        if (ln == target_line || i == len) {
            return ls + te_hit_index_line(ctx, buf + ls, le - ls, rx, false, fam, fsize);
        }
        i++;
        ln++;
    }
    return len;
}

ui_response ui_textarea_opt(const ui_input_desc *desc) {
    ui_response empty;
    vl_memset(&empty, 0, sizeof(empty));
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !desc || !desc->buf || desc->cap == 0) return empty;

    const ui_theme *t = &ctx->theme;
    ui_id id = vl_id(desc->id ? desc->id : "textarea");
    vl_widget_state *ws = vl_state_get(ctx, id, true);
    ui_font_family fam = desc->monospace ? UI_FONT_MONO : UI_FONT_SANS;
    float fsize = t->font_size_base;
    float line_h = vl_ceilf(fsize * 1.48f);
    float box_h = desc->height > 32.0f ? desc->height : 96.0f;

    ui_response res = vl_interact(ctx, id, true, desc->disabled, 0.14f);
    vl_textedit_state *te = &ctx->textedit;
    size_t len = vl_strlen(desc->buf);

    bool focused = (ctx->focused_id == id) && !desc->disabled;
    if (focused && te->active_id != id) {
        te->active_id = id;
        te->cursor = len;
        te->sel_anchor = len;
        te->scroll_y = 0.0f;
        te->blink_t = 0.0f;
        te->undo_count = te->redo_count = te->undo_head = 0;
    } else if (!focused && te->active_id == id) {
        te->active_id = 0;
        te->composing = false;
        ctx->ime_active = false;
        ctx->ime_preedit_len = 0;
        ctx->ime_preedit[0] = '\0';
    }

    if (focused) {
        if (res.pressed) {
            if (te->composing) {
                te->composing = false;
                ctx->ime_active = false;
                ctx->ime_preedit_len = 0;
                ctx->ime_preedit[0] = '\0';
            }
            size_t hit = te_hit_textarea(ctx, desc->buf, len, res.rect, te->scroll_y, line_h, fam, fsize);
            te->cursor = hit;
            if (!(ctx->mods & UI_MOD_SHIFT)) te->sel_anchor = hit;
            te->dragging = true;
            te->blink_t = 0.0f;
        } else if (te->dragging && res.held) {
            te->cursor = te_hit_textarea(ctx, desc->buf, len, res.rect, te->scroll_y, line_h, fam, fsize);
            te->blink_t = 0.0f;
        } else if (!ctx->mouse_down[UI_MOUSE_LEFT]) {
            te->dragging = false;
        }

        if (te_handle_keys(ctx, id, te, desc->buf, desc->cap, true, false)) {
            res.changed = true;
            len = vl_strlen(desc->buf);
        }

        /* Keep cursor line in vertical view */
        int cur_line = 0, total_lines = 1;
        size_t scroll_cursor = te->composing ? te->composition_start : te->cursor;
        for (size_t k = 0; k < len; k++) {
            if (desc->buf[k] == '\n') {
                total_lines++;
                if (k < scroll_cursor) cur_line++;
            }
        }
        float vis_h = vl_maxf(line_h, box_h - 18.0f);
        float cy = (float)cur_line * line_h;
        if (cy - te->scroll_y + line_h > vis_h) te->scroll_y = cy + line_h - vis_h;
        else if (cy < te->scroll_y) te->scroll_y = cy;
        float max_sy = vl_maxf(0.0f, (float)total_lines * line_h - vis_h);
        if (res.hovered && vl_fabsf(ctx->scroll_dy) > 0.01f) {
            te->scroll_y = vl_clampf(te->scroll_y + ctx->scroll_dy, 0.0f, max_sy);
        }
        te->scroll_y = vl_clampf(te->scroll_y, 0.0f, max_sy);

        te->blink_t += ctx->dt;
        ctx->wants_keyboard = true;
    }

    ui_color bcol = ui_mix(t->border, t->border_strong, res.hover_t);
    ui_shadow sh = t->shadow_xs;
    if (res.focus_t > 0.01f) {
        bcol = ui_mix(bcol, t->accent, res.focus_t);
        sh = ui_shadow_glow(ui_alpha(t->focus_ring, res.focus_t), 0.0f, 3.0f * res.focus_t);
    }

    int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
    if (idx >= 0) {
        vl_node *n = &ctx->nodes[idx];
        n->id = id;
        n->debug_id = desc->id ? desc->id : "textarea";
        n->state = ws;
        n->interactive = true;
        n->focusable = true;
        n->disabled = desc->disabled;
        n->cursor = UI_CURSOR_TEXT;
        vl_node_set_accessibility(ctx, n, &(ui_accessible_semantics){
            .role = UI_A11Y_ROLE_TEXTBOX,
            .name = desc->accessible_name ? desc->accessible_name :
                    (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Text area")),
            .description = desc->accessible_description,
            .value = desc->buf,
            .state = UI_A11Y_STATE_MULTI_LINE | (desc->invalid ? UI_A11Y_STATE_INVALID : 0u)
        });
        n->style.width = (desc->width.kind == UI_SIZE_FIT && desc->width.value == 0.0f) ? UI_FILL : desc->width;
        n->style.height = UI_PX(box_h);
        n->style.bg = desc->disabled ? t->bg_subtle : t->bg_input;
        n->style.border = UI_BORDER(1.0f, bcol);
        n->style.radius = UI_RADIUS(t->radius_md);
        n->style.shadow = sh;
        n->style.clip = true;

        vl_ta_paint *pd = (vl_ta_paint *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 8);
        if (pd) {
            pd->buf = vl_arena_strdup(&ctx->arena, desc->buf, len);
            pd->len = len;
            pd->placeholder = desc->placeholder ? vl_arena_strdup(&ctx->arena, desc->placeholder, vl_strlen(desc->placeholder)) : NULL;
            pd->preedit = (focused && te->composing && ctx->ime_active) ? ctx->ime_preedit : NULL;
            pd->preedit_len = pd->preedit ? ctx->ime_preedit_len : 0;
            pd->preedit_cursor = ctx->ime_cursor;
            pd->preedit_selection = ctx->ime_selection;
            pd->composition_start = te->composition_start;
            pd->composition_end = te->composition_end;
            pd->fam = fam;
            pd->fsize = fsize;
            pd->line_h = line_h;
            pd->focused = focused;
            pd->composing = focused && te->composing && ctx->ime_active;
            if (focused) {
                pd->cursor = te->cursor;
                te_sel_range(te, &pd->sel_lo, &pd->sel_hi);
                pd->scroll_y = te->scroll_y;
                pd->caret_vis = vl_fmodf(te->blink_t, 1.06f) < 0.56f;
            }
            n->paint_fn = vl_paint_textarea;
            n->paint_data = pd;
        }
    }

    res.focused = focused;
    ui_accessibility_set(ctx, id, (ui_accessible_semantics){
        .role = UI_A11Y_ROLE_TEXTBOX,
        .name = desc->accessible_name ? desc->accessible_name :
                (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Text area")),
        .description = desc->accessible_description,
        .value = desc->buf,
        .state = UI_A11Y_STATE_MULTI_LINE | (desc->invalid ? UI_A11Y_STATE_INVALID : 0u)
    });
    if (res.changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.45f);
    return res;
}

ui_response ui_textarea(const char *id, char *buf, size_t cap, const char *placeholder, float height) {
    return ui_textarea_opt(&(ui_input_desc){
        .id = id, .buf = buf, .cap = cap, .placeholder = placeholder, .height = height
    });
}
/* ---- End src/vl_textedit.c ---- */


/* ---- Begin src/vl_widgets.c ---- */
/*
 * vl_widgets.c — Full modern declarative & retained widget suite
 */

/* Strip optional "##id_suffix" from displayed text while keeping full string for hashing */
static size_t vl_visible_len(const char *s) {
    if (!s) return 0;
    for (size_t i = 0; s[i]; i++) {
        if (s[i] == '#' && s[i + 1] == '#') return i;
    }
    return vl_strlen(s);
}

static const char *vl_visible_str(ui_ctx *ctx, const char *s) {
    if (!s) return "";
    size_t vlen = vl_visible_len(s);
    if (s[vlen] == '\0') return s;
    return vl_arena_strdup(&ctx->arena, s, vlen);
}

static void vl_variant_colors(const ui_theme *t, ui_variant v,
                              ui_color *fg, ui_color *bg, ui_color *bd, ui_icon_id *icon) {
    switch (v) {
        case UI_VAR_PRIMARY:
            *fg = t->accent; *bg = t->accent_soft; *bd = t->accent_border;
            *icon = UI_ICON_SPARKLES; break;
        case UI_VAR_SUCCESS:
            *fg = t->success; *bg = t->success_soft; *bd = ui_alpha(t->success, 0.30f);
            *icon = UI_ICON_CHECK_CIRCLE; break;
        case UI_VAR_WARNING:
            *fg = t->warning; *bg = t->warning_soft; *bd = ui_alpha(t->warning, 0.32f);
            *icon = UI_ICON_ALERT; break;
        case UI_VAR_DANGER:
            *fg = t->danger; *bg = t->danger_soft; *bd = ui_alpha(t->danger, 0.30f);
            *icon = UI_ICON_X_CIRCLE; break;
        case UI_VAR_INFO:
            *fg = t->info; *bg = t->info_soft; *bd = ui_alpha(t->info, 0.30f);
            *icon = UI_ICON_INFO; break;
        case UI_VAR_OUTLINE:
            *fg = t->text_secondary; *bg = UI_COLOR_NONE; *bd = t->border_strong;
            *icon = UI_ICON_INFO; break;
        case UI_VAR_NEUTRAL:
        default:
            *fg = t->text_secondary; *bg = t->bg_subtle; *bd = t->border;
            *icon = UI_ICON_INFO; break;
    }
}

/* ============================================================================
 * 1. DECLARATIVE CONTAINERS (BOX, ROW, COL, CARD, SCROLL, DIVIDERS)
 * ========================================================================= */

static void vl_merge_box_style(ui_style *out, const ui_box_desc *d, ui_dir default_dir) {
    if (d->cls) {
        *out = *d->cls;
    } else {
        vl_memset(out, 0, sizeof(*out));
        out->dir = default_dir;
    }

    if (d->has_dir) out->dir = d->dir;
    else if (!d->cls) out->dir = default_dir;

    if (d->wrap) out->wrap = true;
    if (d->justify != UI_JUSTIFY_START) out->justify = d->justify;
    if (d->align != UI_ALIGN_AUTO) out->align = d->align;
    if (d->align_self != UI_ALIGN_AUTO) out->align_self = d->align_self;

    if (d->width.kind != UI_SIZE_FIT || d->width.value != 0.0f) out->width = d->width;
    if (d->height.kind != UI_SIZE_FIT || d->height.value != 0.0f) out->height = d->height;
    if (d->min_w > 0.0f) out->min_w = d->min_w;
    if (d->max_w > 0.0f) out->max_w = d->max_w;
    if (d->min_h > 0.0f) out->min_h = d->min_h;
    if (d->max_h > 0.0f) out->max_h = d->max_h;
    if (d->aspect_ratio > 0.0f) out->aspect_ratio = d->aspect_ratio;
    if (d->has_flex_shrink) { out->flex_shrink = d->flex_shrink; out->has_flex_shrink = true; }
    if (d->no_shrink) out->no_shrink = true;

    if (d->grid_col_count > 0) {
        out->grid_col_count = d->grid_col_count > UI_MAX_GRID_COLS ? UI_MAX_GRID_COLS : d->grid_col_count;
        for (uint8_t k = 0; k < out->grid_col_count; k++) out->grid_cols[k] = d->grid_cols[k];
    }
    if (d->grid_row_height > 0.0f) out->grid_row_height = d->grid_row_height;
    if (d->grid_col > 0) out->grid_col = d->grid_col;
    if (d->grid_row > 0) out->grid_row = d->grid_row;
    if (d->col_span > 0) out->col_span = d->col_span;
    if (d->row_span > 0) out->row_span = d->row_span;

    if (d->padding.top != 0 || d->padding.right != 0 || d->padding.bottom != 0 || d->padding.left != 0)
        out->padding = d->padding;
    if (d->margin.top != 0 || d->margin.right != 0 || d->margin.bottom != 0 || d->margin.left != 0)
        out->margin = d->margin;
    if (d->gap != 0.0f) out->gap = d->gap;
    if (d->row_gap != 0.0f) out->row_gap = d->row_gap;

    if (d->position != UI_POS_RELATIVE) out->position = d->position;
    if (d->left != 0.0f) out->left = d->left;
    if (d->top != 0.0f) out->top = d->top;
    if (d->right != 0.0f || d->has_right) { out->right = d->right; out->has_right = true; }
    if (d->bottom != 0.0f || d->has_bottom) { out->bottom = d->bottom; out->has_bottom = true; }
    if (d->z_index != 0) out->z_index = d->z_index;

    if (d->overflow_x != UI_OVERFLOW_VISIBLE) out->overflow_x = d->overflow_x;
    if (d->overflow_y != UI_OVERFLOW_VISIBLE) out->overflow_y = d->overflow_y;
    if (d->clip) out->clip = true;

    if (d->bg.a > 0) out->bg = d->bg;
    if (d->gradient.type != UI_GRAD_NONE) out->gradient = d->gradient;
    if (d->border.color.a > 0) out->border = d->border;
    if (d->border_dash.count > 0) out->border_dash = d->border_dash;
    if (d->radius.tl > 0 || d->radius.tr > 0 || d->radius.br > 0 || d->radius.bl > 0)
        out->radius = d->radius;
    if (d->shadow.color.a > 0 || d->shadow.color2.a > 0) out->shadow = d->shadow;
    if (d->inset_shadow.color.a > 0) out->inset_shadow = d->inset_shadow;
    if (d->backdrop_blur > 0.0f) out->backdrop_blur = d->backdrop_blur;
    if (d->backdrop_saturate > 0.0f) out->backdrop_saturate = d->backdrop_saturate;
    if (d->backdrop_refraction > 0.0f) out->backdrop_refraction = d->backdrop_refraction;
    if (d->backdrop_tint.a > 0) out->backdrop_tint = d->backdrop_tint;
    if (d->blend_mode != UI_BLEND_NORMAL) out->blend_mode = d->blend_mode;
    if (d->translate_x != 0.0f) out->translate_x = d->translate_x;
    if (d->translate_y != 0.0f) out->translate_y = d->translate_y;
    if (d->scale > 0.0f) out->scale = d->scale;
    if (d->rotate_deg != 0.0f) out->rotate_deg = d->rotate_deg;
    if (d->has_opacity) { out->opacity = d->opacity; out->has_opacity = true; }
}

static void vl_apply_state_style(ui_style *st, const ui_state_style *ss, float t) {
    if (t <= 0.001f) return;
    if (ss->bg.a > 0) st->bg = ui_mix(st->bg, ss->bg, t);
    if (ss->border_color.a > 0) {
        st->border.color = ui_mix(st->border.color, ss->border_color, t);
        if (st->border.top <= 0 && st->border.right <= 0 && st->border.bottom <= 0 && st->border.left <= 0) {
            st->border.top = st->border.right = st->border.bottom = st->border.left = 1.0f;
        }
    }
    if (ss->has_translate_y || ss->translate_y != 0.0f) {
        st->translate_y = vl_lerpf(st->translate_y, ss->translate_y, t);
    }
    if ((ss->has_shadow || ss->shadow.color.a > 0) && t > 0.35f) {
        st->shadow = ss->shadow;
    }
}

static ui_response vl_box_begin_impl(const ui_box_desc *desc, ui_dir default_dir) {
    ui_response res;
    vl_memset(&res, 0, sizeof(res));
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return res;

    ui_box_desc empty;
    if (!desc) { vl_memset(&empty, 0, sizeof(empty)); desc = &empty; }

    int32_t idx = vl_node_push(ctx, VL_NODE_BOX);
    if (idx < 0) return res;
    vl_node *n = &ctx->nodes[idx];

    vl_merge_box_style(&n->style, desc, default_dir);
    n->debug_id = (ctx->inspector && desc->id) ? vl_arena_strdup(&ctx->arena, desc->id, vl_strlen(desc->id)) : NULL;
    n->interactive = desc->interactive || desc->focusable;
    n->focusable = desc->focusable;
    n->disabled = desc->disabled;
    n->cursor = desc->cursor;

    ui_accessible_role a11y_role = desc->accessible_role;
    if (a11y_role == UI_A11Y_ROLE_NONE) {
        if (n->focusable) a11y_role = UI_A11Y_ROLE_BUTTON;
        else if (desc->accessible_name || desc->accessible_description || desc->accessible_value ||
                 desc->accessible_state != 0) a11y_role = UI_A11Y_ROLE_GROUP;
    }
    if (a11y_role != UI_A11Y_ROLE_NONE) {
        const char *a11y_name = desc->accessible_name;
        if ((!a11y_name || !a11y_name[0]) && desc->id && desc->id[0]) a11y_name = desc->id;
        vl_node_set_accessibility(ctx, n, &(ui_accessible_semantics){
            .role = a11y_role,
            .name = a11y_name,
            .description = desc->accessible_description,
            .value = desc->accessible_value,
            .state = desc->accessible_state,
            .value_min = desc->accessible_value_min,
            .value_max = desc->accessible_value_max,
            .value_now = desc->accessible_value_now
        });
    }

    bool needs_state = (desc->id && desc->id[0]) ||
                       n->interactive ||
                       n->style.overflow_x == UI_OVERFLOW_SCROLL ||
                       n->style.overflow_x == UI_OVERFLOW_AUTO ||
                       n->style.overflow_y == UI_OVERFLOW_SCROLL ||
                       n->style.overflow_y == UI_OVERFLOW_AUTO;

    if (needs_state && desc->id && desc->id[0]) {
        n->id = vl_id(desc->id);
        if (n->interactive) {
            res = vl_interact(ctx, n->id, n->focusable, n->disabled,
                              desc->transition > 0.0f ? desc->transition : 0.15f);
            vl_apply_state_style(&n->style, &desc->hover, res.hover_t);
            vl_apply_state_style(&n->style, &desc->active, res.active_t);
            vl_apply_state_style(&n->style, &desc->focus, res.focus_t);
        }
        n->state = vl_state_get(ctx, n->id, true);
        if (n->state && !n->interactive) {
            res.id = n->id;
            res.rect = n->state->rect;
        }
    }

    vl_parent_push(ctx, idx);
    return res;
}

ui_response ui_box_begin(const ui_box_desc *desc) {
    return vl_box_begin_impl(desc, desc && desc->has_dir ? desc->dir : UI_DIR_COL);
}

ui_response ui_row_begin(const ui_box_desc *desc) {
    return vl_box_begin_impl(desc, UI_DIR_ROW);
}

ui_response ui_col_begin(const ui_box_desc *desc) {
    return vl_box_begin_impl(desc, UI_DIR_COL);
}

ui_response ui_grid_begin(const ui_box_desc *desc) {
    ui_box_desc d;
    vl_memset(&d, 0, sizeof(d));
    if (desc) d = *desc;
    d.dir = UI_DIR_GRID;
    d.has_dir = true;
    if (d.grid_col_count == 0) {
        d.grid_col_count = 2;
        d.grid_cols[0] = UI_FR(1.0f);
        d.grid_cols[1] = UI_FR(1.0f);
    }
    return vl_box_begin_impl(&d, UI_DIR_GRID);
}

ui_response ui_grid_cols_begin(uint8_t equal_cols, const ui_box_desc *desc) {
    ui_box_desc d;
    vl_memset(&d, 0, sizeof(d));
    if (desc) d = *desc;
    d.dir = UI_DIR_GRID;
    d.has_dir = true;
    uint8_t nc = (uint8_t)vl_clampi(equal_cols > 0 ? (int)equal_cols : 1, 1, UI_MAX_GRID_COLS);
    d.grid_col_count = nc;
    for (uint8_t i = 0; i < nc; i++) d.grid_cols[i] = UI_FR(1.0f);
    return vl_box_begin_impl(&d, UI_DIR_GRID);
}

void ui_box_end(void) {
    ui_ctx *ctx = vl_ctx();
    if (ctx) vl_parent_pop(ctx);
}

ui_response ui_card_begin(const ui_box_desc *overrides) {
    const ui_theme *t = ui_get_theme();
    ui_box_desc d;
    vl_memset(&d, 0, sizeof(d));
    if (overrides) d = *overrides;
    if (d.padding.top == 0 && d.padding.right == 0 && d.padding.bottom == 0 && d.padding.left == 0)
        d.padding = UI_PAD_ALL(20.0f);
    if (d.gap == 0.0f) d.gap = 12.0f;
    if (d.bg.a == 0 && d.gradient.type == UI_GRAD_NONE) d.bg = t->bg_surface;
    if (d.border.color.a == 0) d.border = UI_BORDER(1.0f, t->border);
    if (d.radius.tl == 0 && d.radius.tr == 0 && d.radius.br == 0 && d.radius.bl == 0)
        d.radius = UI_RADIUS(t->radius_lg);
    if (d.shadow.color.a == 0 && d.shadow.color2.a == 0) d.shadow = t->shadow_sm;
    return vl_box_begin_impl(&d, d.has_dir ? d.dir : UI_DIR_COL);
}

ui_response ui_scroll_begin(const char *id, const ui_box_desc *desc) {
    ui_box_desc d;
    vl_memset(&d, 0, sizeof(d));
    if (desc) d = *desc;
    d.id = id ? id : "scroll";
    if (d.overflow_y == UI_OVERFLOW_VISIBLE) d.overflow_y = UI_OVERFLOW_AUTO;
    if (d.width.kind == UI_SIZE_FIT && d.width.value == 0.0f) d.width = UI_FILL;
    if (d.height.kind == UI_SIZE_FIT && d.height.value == 0.0f) d.height = UI_FILL;
    return vl_box_begin_impl(&d, d.has_dir ? d.dir : UI_DIR_COL);
}

void ui_scroll_end(void) {
    ui_box_end();
}

void ui_scroll_set(const char *id, float scroll_y) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    vl_widget_state *s = vl_state_get(ctx, vl_id(id), true);
    if (s) {
        s->scroll_y = vl_maxf(0.0f, scroll_y);
        s->scroll_target_y = s->scroll_y;
    }
}

float ui_scroll_get(const char *id) {
    vl_widget_state *s = vl_state_find(vl_ctx(), vl_id(id));
    return s ? s->scroll_y : 0.0f;
}

static void vl_virtual_spacer(float height) {
    if (height <= 0.0f) return;
    (void)ui_box_begin(&(ui_box_desc){
        .width = UI_FILL, .height = UI_PX(height), .no_shrink = true
    });
    ui_box_end();
}

ui_virtual_range ui_virtual_list_begin(const char *id, int item_count,
                                        float item_height, float viewport_height) {
    ui_virtual_range range = { 0, 0, item_count, item_height, false };
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return range;
    if (item_count < 0) item_count = 0;
    if (item_height < 1.0f) item_height = 1.0f;
    if (viewport_height < 1.0f) viewport_height = 1.0f;

    float scroll = ui_scroll_get(id ? id : "virtual_list");
    if (scroll < 0.0f) scroll = 0.0f;
    const int overscan = 2;
    int first = (int)(scroll / item_height) - overscan;
    if (first < 0) first = 0;
    int visible_end = (int)((scroll + viewport_height) / item_height);
    if ((float)visible_end * item_height < scroll + viewport_height) visible_end++;
    int end = visible_end + overscan;
    if (end > item_count) end = item_count;
    if (end < first) end = first;

    (void)ui_scroll_begin(id ? id : "virtual_list", &(ui_box_desc){
        .width = UI_FILL, .height = UI_PX(viewport_height),
        .overflow_y = UI_OVERFLOW_AUTO, .clip = true
    });
    range.first = first;
    range.end = end;
    range.item_count = item_count;
    range.item_height = item_height;
    range.active = true;
    vl_virtual_spacer((float)first * item_height);
    return range;
}

void ui_virtual_list_end(ui_virtual_range range) {
    if (!range.active) return;
    int remaining = range.item_count - range.end;
    if (remaining < 0) remaining = 0;
    vl_virtual_spacer((float)remaining * range.item_height);
    ui_scroll_end();
}

void ui_spacer(void) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    int32_t idx = vl_node_push(ctx, VL_NODE_BOX);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    if (n->parent >= 0 && ctx->nodes[n->parent].style.dir == UI_DIR_ROW) {
        n->style.width = UI_GROW(1.0f);
        n->style.height = UI_PX(1.0f);
    } else {
        n->style.width = UI_PX(1.0f);
        n->style.height = UI_GROW(1.0f);
    }
}

void ui_gap_box(float px) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    int32_t idx = vl_node_push(ctx, VL_NODE_BOX);
    if (idx < 0) return;
    ctx->nodes[idx].style.width = UI_PX(px);
    ctx->nodes[idx].style.height = UI_PX(px);
    ctx->nodes[idx].style.no_shrink = true;
}

void ui_divider(void) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    int32_t idx = vl_node_push(ctx, VL_NODE_BOX);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    n->style.width = UI_FILL;
    n->style.height = UI_PX(1.0f);
    n->style.no_shrink = true;
    n->style.bg = ctx->theme.border;
}

void ui_vdivider(float height) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    int32_t idx = vl_node_push(ctx, VL_NODE_BOX);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    n->style.width = UI_PX(1.0f);
    n->style.height = height > 0.0f ? UI_PX(height) : UI_FILL;
    n->style.no_shrink = true;
    n->style.bg = ctx->theme.border;
}

void ui_divider_label(const char *label) {
    const ui_theme *t = ui_get_theme();
    UI_ROW(.width = UI_FILL, .align = UI_ALIGN_CENTER, .gap = 10.0f) {
        ui_divider();
        ui_text_ex(label, .size = t->font_size_xs, .weight = UI_WEIGHT_MEDIUM,
                   .color = t->text_muted, .wrap = UI_WRAP_NONE);
        ui_divider();
    }
}

/* ============================================================================
 * 2. TYPOGRAPHY & ICONS
 * ========================================================================= */

void ui_text_opt(const ui_text_desc *desc) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !desc || !desc->text) return;
    const ui_theme *t = &ctx->theme;

    int32_t idx = vl_node_push(ctx, VL_NODE_TEXT);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];

    size_t len = vl_strlen(desc->text);
    n->text = vl_arena_strdup(&ctx->arena, desc->text, len);
    n->text_len = (uint32_t)len;
    vl_node_set_accessibility(ctx, n, &(ui_accessible_semantics){
        .role = UI_A11Y_ROLE_TEXT, .name = n->text
    });
    n->font_family = desc->family;
    float requested_size = desc->size > 0.0f ? desc->size : t->font_size_base;
    float text_scale = ctx->accessibility.text_scale > 0.0f ? ctx->accessibility.text_scale : 1.0f;
    n->font_size = requested_size * text_scale;
    n->font_weight = desc->weight != UI_WEIGHT_DEFAULT ? desc->weight : UI_WEIGHT_REGULAR;
    n->line_height = desc->line_height > 0.1f ? desc->line_height : 1.42f;
    n->letter_spacing = desc->letter_spacing;
    n->text_color = desc->color.a > 0 ? desc->color : t->text_primary;
    n->text_align = desc->align;
    n->text_wrap = desc->wrap;
    n->italic = desc->italic;
    n->style.width = desc->width;
    if (desc->wrap == UI_WRAP_NONE) n->style.no_shrink = true;
}

static size_t vl_selectable_text_hit(ui_ctx *ctx, const char *text, size_t len,
                                     ui_rect rect, float x, float y,
                                     ui_font_family family, float size,
                                     ui_font_weight weight, float line_height) {
    float lh = vl_ceilf(size * (line_height > 0.1f ? line_height : 1.42f));
    int wanted_line = (int)vl_floorf((y - rect.y) / vl_maxf(1.0f, lh));
    if (wanted_line < 0) wanted_line = 0;
    size_t start = 0, end = len;
    int line = 0;
    while (line < wanted_line && start < len) {
        while (start < len && text[start] != '\n') start++;
        if (start < len) start++;
        line++;
    }
    end = start;
    while (end < len && text[end] != '\n') end++;

    float target_x = vl_maxf(0.0f, x - rect.x);
    float prev_width = 0.0f;
    size_t pos = start;
    while (pos < end) {
        size_t next = vl_utf8_grapheme_next(text, end, pos);
        if (next > end) next = end;
        float width = vl_measure_text_ls(ctx, text + start, next - start,
                                         family, size, weight, 0.0f).x;
        if (target_x < (prev_width + width) * 0.5f) return pos;
        prev_width = width;
        pos = next;
    }
    return end;
}

static void vl_paint_selectable_text(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_text_select_state *selection = (const vl_text_select_state *)data;
    if (!ctx || !node || !selection || selection->id != node->id || !node->text || !node->lines)
        return;
    size_t lo = selection->cursor < selection->anchor ? selection->cursor : selection->anchor;
    size_t hi = selection->cursor > selection->anchor ? selection->cursor : selection->anchor;
    if (lo >= hi || hi > node->text_len) return;

    const ui_theme *theme = &ctx->theme;
    float line_h = vl_ceilf(node->font_size *
                             (node->line_height > 0.1f ? node->line_height : 1.42f));
    float baseline_pad = (line_h - node->font_size) * 0.5f;
    for (uint16_t i = 0; i < node->line_count; i++) {
        const vl_text_line *line = &node->lines[i];
        size_t line_offset = (size_t)(line->str - node->text);
        size_t line_end = line_offset + line->len;
        size_t a = lo > line_offset ? lo : line_offset;
        size_t b = hi < line_end ? hi : line_end;
        if (a >= b) continue;

        float tx = node->rect.x;
        if (node->text_align == UI_TEXT_CENTER) tx += (node->rect.w - line->width) * 0.5f;
        else if (node->text_align == UI_TEXT_RIGHT) tx += node->rect.w - line->width;
        float x0 = tx + vl_measure_text_ls(ctx, line->str, (uint32_t)(a - line_offset),
                                           node->font_family, node->font_size,
                                           node->font_weight, node->letter_spacing).x;
        float x1 = tx + vl_measure_text_ls(ctx, line->str, (uint32_t)(b - line_offset),
                                           node->font_family, node->font_size,
                                           node->font_weight, node->letter_spacing).x;
        float y = node->rect.y + (float)i * line_h;
        vl_emit_rect(ctx, (ui_rect){ x0, y, vl_maxf(1.0f, x1 - x0), line_h },
                     (ui_corners){ 0, 0, 0, 0 }, theme->selection, NULL);
        vl_emit_text_ls(ctx, x0, y + baseline_pad, line->str + (a - line_offset),
                        (uint32_t)(b - a), node->font_family, node->font_size,
                        node->font_weight, node->letter_spacing, node->italic,
                        node->text_color);
    }
}

void ui_text_selectable(const char *id, const char *text) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !text) return;
    ui_id widget_id = vl_id((id && id[0]) ? id : "selectable_text");
    ui_response response = vl_interact(ctx, widget_id, true, false, 0.12f);
    vl_text_select_state *selection = &ctx->text_select;

    ui_text_opt(&(ui_text_desc){ .text = text, .wrap = UI_WRAP_NONE });
    if (ctx->last_node < 0 || (uint32_t)ctx->last_node >= ctx->node_count) return;
    vl_node *node = &ctx->nodes[ctx->last_node];
    node->id = widget_id;
    node->debug_id = id;
    node->state = vl_state_get(ctx, widget_id, true);
    node->interactive = true;
    node->focusable = true;
    node->cursor = UI_CURSOR_TEXT;
    node->paint_fn = vl_paint_selectable_text;
    node->paint_data = selection;

    size_t len = node->text_len;
    if (selection->id != widget_id && (ctx->focused_id == widget_id || response.pressed)) {
        selection->id = widget_id;
        selection->cursor = selection->anchor = 0;
        selection->dragging = false;
    }
    if (selection->id == widget_id) {
        if (selection->cursor > len) selection->cursor = len;
        if (selection->anchor > len) selection->anchor = len;

        if (response.pressed) {
            size_t hit = vl_selectable_text_hit(ctx, node->text, len, response.rect,
                                                 ctx->mouse.x, ctx->mouse.y,
                                                 node->font_family, node->font_size,
                                                 node->font_weight, node->line_height);
            if (response.double_clicked && len > 0) {
                size_t a = hit, b = hit;
                while (a > 0 && vl_is_word_char(node->text[a - 1])) a = vl_utf8_grapheme_prev(node->text, a);
                while (b < len && vl_is_word_char(node->text[b])) b = vl_utf8_grapheme_next(node->text, len, b);
                selection->anchor = a;
                selection->cursor = b;
            } else {
                selection->anchor = selection->cursor = hit;
            }
            selection->dragging = true;
        } else if (selection->dragging && response.held) {
            selection->cursor = vl_selectable_text_hit(ctx, node->text, len, response.rect,
                                                        ctx->mouse.x, ctx->mouse.y,
                                                        node->font_family, node->font_size,
                                                        node->font_weight, node->line_height);
        }
        if (!ctx->mouse_down[UI_MOUSE_LEFT]) selection->dragging = false;

        if (ctx->focused_id == widget_id && ctx->textedit.active_id == 0) {
            bool shift = (ctx->mods & UI_MOD_SHIFT) != 0;
            bool command = (ctx->mods & (UI_MOD_CTRL | UI_MOD_SUPER)) != 0;
            if (command && ctx->key_pressed[UI_KEY_A]) {
                selection->anchor = 0;
                selection->cursor = len;
            }
            if (ctx->key_pressed[UI_KEY_LEFT] || ctx->key_pressed[UI_KEY_RIGHT] ||
                ctx->key_pressed[UI_KEY_HOME] || ctx->key_pressed[UI_KEY_END]) {
                ctx->arrow_key_consumed = true;
                if (ctx->key_pressed[UI_KEY_HOME]) selection->cursor = 0;
                else if (ctx->key_pressed[UI_KEY_END]) selection->cursor = len;
                else if (ctx->key_pressed[UI_KEY_LEFT])
                    selection->cursor = vl_utf8_grapheme_prev(node->text, selection->cursor);
                else selection->cursor = vl_utf8_grapheme_next(node->text, len, selection->cursor);
                if (!shift) selection->anchor = selection->cursor;
            }
            if (command && ctx->key_pressed[UI_KEY_C] && selection->cursor != selection->anchor) {
                size_t lo = selection->cursor < selection->anchor ? selection->cursor : selection->anchor;
                size_t hi = selection->cursor > selection->anchor ? selection->cursor : selection->anchor;
                char *copy = (char *)vl_arena_alloc(&ctx->arena, hi - lo + 1u, 1);
                if (copy) {
                    vl_memcpy(copy, node->text + lo, hi - lo);
                    copy[hi - lo] = '\0';
                    ui_set_clipboard(copy);
                }
            }
        }
    }

    size_t lo = selection->cursor < selection->anchor ? selection->cursor : selection->anchor;
    size_t hi = selection->cursor > selection->anchor ? selection->cursor : selection->anchor;
    const char *selected_text = NULL;
    if (selection->id == widget_id && hi > lo) {
        char *copy = (char *)vl_arena_alloc(&ctx->arena, hi - lo + 1u, 1);
        if (copy) {
            vl_memcpy(copy, node->text + lo, hi - lo);
            copy[hi - lo] = '\0';
            selected_text = copy;
        }
    }
    ui_accessibility_set_last((ui_accessible_semantics){
        .role = UI_A11Y_ROLE_TEXT,
        .name = node->text,
        .value = selected_text,
        .state = selected_text ? UI_A11Y_STATE_SELECTED : 0u
    });
    ctx->last_widget_id = widget_id;
}

void ui_text(const char *text) {
    ui_text_opt(&(ui_text_desc){ .text = text });
}

void ui_text_muted(const char *text) {
    const ui_theme *t = ui_get_theme();
    ui_text_opt(&(ui_text_desc){ .text = text, .size = t->font_size_sm + 0.5f, .color = t->text_muted });
}

void ui_text_small(const char *text, ui_color color) {
    const ui_theme *t = ui_get_theme();
    ui_text_opt(&(ui_text_desc){ .text = text, .size = t->font_size_sm, .color = color });
}

void ui_h1(const char *text) {
    const ui_theme *t = ui_get_theme();
    ui_text_opt(&(ui_text_desc){
        .text = text, .size = t->font_size_2xl, .weight = UI_WEIGHT_BOLD, .line_height = 1.22f
    });
    ui_accessibility_set_last((ui_accessible_semantics){ .role = UI_A11Y_ROLE_HEADING, .name = text });
}

void ui_h2(const char *text) {
    const ui_theme *t = ui_get_theme();
    ui_text_opt(&(ui_text_desc){
        .text = text, .size = t->font_size_xl, .weight = UI_WEIGHT_BOLD, .line_height = 1.26f
    });
    ui_accessibility_set_last((ui_accessible_semantics){ .role = UI_A11Y_ROLE_HEADING, .name = text });
}

void ui_h3(const char *text) {
    const ui_theme *t = ui_get_theme();
    ui_text_opt(&(ui_text_desc){
        .text = text, .size = t->font_size_md + 0.5f, .weight = UI_WEIGHT_SEMIBOLD, .line_height = 1.32f
    });
    ui_accessibility_set_last((ui_accessible_semantics){ .role = UI_A11Y_ROLE_HEADING, .name = text });
}

void ui_h4(const char *text) {
    const ui_theme *t = ui_get_theme();
    ui_text_opt(&(ui_text_desc){
        .text = text, .size = t->font_size_base, .weight = UI_WEIGHT_SEMIBOLD, .line_height = 1.35f
    });
    ui_accessibility_set_last((ui_accessible_semantics){ .role = UI_A11Y_ROLE_HEADING, .name = text });
}

void ui_label(const char *text) {
    const ui_theme *t = ui_get_theme();
    ui_text_opt(&(ui_text_desc){
        .text = text, .size = t->font_size_sm + 0.5f, .weight = UI_WEIGHT_MEDIUM,
        .color = t->text_secondary, .line_height = 1.3f, .wrap = UI_WRAP_NONE
    });
}

void ui_code(const char *text) {
    const ui_theme *t = ui_get_theme();
    UI_ROW(.padding = UI_PAD(2.0f, 6.5f), .bg = t->bg_subtle,
           .border = UI_BORDER(1.0f, t->border), .radius = UI_RADIUS(t->radius_xs),
           .align = UI_ALIGN_CENTER, .no_shrink = true) {
        ui_text_opt(&(ui_text_desc){
            .text = text, .family = UI_FONT_MONO, .size = t->font_size_sm,
            .weight = UI_WEIGHT_MEDIUM, .color = t->accent, .line_height = 1.3f, .wrap = UI_WRAP_NONE
        });
    }
}

void ui_kbd(const char *shortcut) {
    const ui_theme *t = ui_get_theme();
    UI_ROW(.padding = UI_PAD(2.0f, 5.5f), .bg = t->bg_subtle,
           .border = UI_BORDER(1.0f, t->border_strong), .radius = UI_RADIUS(4.0f),
           .shadow = t->shadow_xs, .align = UI_ALIGN_CENTER, .no_shrink = true) {
        ui_text_opt(&(ui_text_desc){
            .text = shortcut, .family = UI_FONT_MONO, .size = 10.5f,
            .weight = UI_WEIGHT_MEDIUM, .color = t->text_muted, .line_height = 1.2f, .wrap = UI_WRAP_NONE
        });
    }
}

typedef struct vl_icon_paint_data {
    ui_icon_id icon;
    ui_color   color;
} vl_icon_paint_data;

static void vl_paint_icon_node(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_icon_paint_data *p = (const vl_icon_paint_data *)data;
    vl_draw_icon(ctx, p->icon, node->rect, p->color, 0.0f);
}

void ui_icon(ui_icon_id icon, float size, ui_color color) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || icon == UI_ICON_NONE) return;
    if (size <= 0.0f) size = 16.0f;
    if (color.a == 0) color = ctx->theme.text_secondary;

    int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    n->style.width = UI_PX(size);
    n->style.height = UI_PX(size);
    n->style.no_shrink = true;

    vl_icon_paint_data *pd = (vl_icon_paint_data *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 4);
    if (pd) {
        pd->icon = icon;
        pd->color = color;
        n->paint_fn = vl_paint_icon_node;
        n->paint_data = pd;
    }
}

/* ============================================================================
 * 3. BUTTONS
 * ========================================================================= */

bool ui_button_opt(const ui_button_desc *desc) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !desc) return false;
    const ui_theme *t = &ctx->theme;

    const char *raw_id = desc->id ? desc->id : (desc->label ? desc->label : "btn");
    const char *vis_label = desc->label ? vl_visible_str(ctx, desc->label) : "";
    bool has_label = vis_label[0] != '\0';
    bool disabled = desc->disabled || desc->loading;

    ui_id id = vl_id(raw_id);
    ui_response r = vl_interact(ctx, id, true, disabled, 0.14f);

    float h = 36.0f, px = 14.0f, fsz = t->font_size_base, isz = 15.5f, gap = 7.5f;
    if (desc->size == UI_SZ_SM) { h = 30.0f; px = 11.0f; fsz = t->font_size_sm; isz = 14.0f; gap = 6.0f; }
    else if (desc->size == UI_SZ_LG) { h = 42.0f; px = 18.0f; fsz = t->font_size_md - 0.5f; isz = 17.0f; gap = 8.5f; }
    if (!has_label) px = 0.0f;

    ui_color bg = UI_COLOR_NONE, fg = t->text_primary, bd = UI_COLOR_NONE;
    ui_gradient grad;
    vl_memset(&grad, 0, sizeof(grad));
    ui_shadow sh;
    vl_memset(&sh, 0, sizeof(sh));

    switch (desc->variant) {
        case UI_BTN_PRIMARY: {
            ui_color base = ui_mix(t->accent, t->accent_hover, r.hover_t);
            base = ui_mix(base, t->accent_active, r.active_t);
            bg = base;
            grad = ui_linear_gradient(180.0f, ui_lighten(base, 0.07f), ui_darken(base, 0.03f));
            fg = t->text_on_accent;
            bd = ui_darken(base, 0.12f);
            sh = (r.hover_t > 0.3f && r.active_t < 0.2f) ? t->shadow_sm : t->shadow_xs;
            break;
        }
        case UI_BTN_SECONDARY:
            bg = ui_mix(t->bg_subtle, t->bg_hover, r.hover_t);
            bg = ui_mix(bg, t->bg_active, r.active_t);
            fg = t->text_primary;
            bd = ui_mix(t->border_subtle, t->border, r.hover_t);
            break;
        case UI_BTN_OUTLINE:
            bg = ui_mix(t->bg_surface, t->bg_hover, r.hover_t);
            bg = ui_mix(bg, t->bg_active, r.active_t);
            fg = t->text_primary;
            bd = ui_mix(t->border, t->border_strong, r.hover_t);
            sh = t->shadow_xs;
            break;
        case UI_BTN_GHOST:
            bg = ui_alpha(t->bg_hover, r.hover_t);
            if (r.active_t > 0.01f) bg = ui_mix(bg, t->bg_active, r.active_t);
            fg = ui_mix(t->text_secondary, t->text_primary, r.hover_t);
            break;
        case UI_BTN_SOFT:
            bg = ui_mix(t->accent_soft, ui_alpha(t->accent, t->is_dark ? 0.26f : 0.18f), r.hover_t);
            fg = t->accent;
            bd = ui_alpha(t->accent_border, 0.5f + 0.5f * r.hover_t);
            break;
        case UI_BTN_DANGER: {
            ui_color base = ui_mix(t->danger, ui_darken(t->danger, 0.10f), r.hover_t);
            bg = base;
            grad = ui_linear_gradient(180.0f, ui_lighten(base, 0.06f), ui_darken(base, 0.04f));
            fg = UI_COLOR_WHITE;
            bd = ui_darken(base, 0.14f);
            sh = t->shadow_xs;
            break;
        }
    }

    if (r.focus_t > 0.05f) {
        sh = ui_shadow_glow(ui_alpha(t->focus_ring, r.focus_t), 0.0f, 3.0f * r.focus_t);
    }

    float ty = r.active_t * 0.8f;

    int32_t idx = vl_node_push(ctx, VL_NODE_BOX);
    if (idx >= 0) {
        vl_node *n = &ctx->nodes[idx];
        n->id = id;
        n->debug_id = raw_id;
        n->state = vl_state_get(ctx, id, true);
        n->interactive = true;
        n->focusable = true;
        n->disabled = disabled;
        n->cursor = UI_CURSOR_POINTER;
        vl_node_set_accessibility(ctx, n, &(ui_accessible_semantics){
            .role = UI_A11Y_ROLE_BUTTON,
            .name = has_label ? vis_label : (desc->tooltip ? desc->tooltip : raw_id),
            .description = has_label ? desc->tooltip : NULL,
            .state = desc->loading ? UI_A11Y_STATE_BUSY : 0u
        });
        n->style.dir = UI_DIR_ROW;
        n->style.align = UI_ALIGN_CENTER;
        n->style.justify = UI_JUSTIFY_CENTER;
        n->style.width = desc->full_width ? UI_FILL : (!has_label ? UI_PX(h) : UI_FIT);
        n->style.height = UI_PX(h);
        n->style.no_shrink = !desc->full_width;
        n->style.padding = UI_PAD(0.0f, px);
        n->style.gap = gap;
        n->style.bg = bg;
        n->style.gradient = grad;
        if (bd.a > 0) n->style.border = UI_BORDER(1.0f, bd);
        n->style.radius = UI_RADIUS(desc->size == UI_SZ_SM ? t->radius_sm : t->radius_md);
        n->style.shadow = sh;
        n->style.translate_y = ty;

        vl_parent_push(ctx, idx);
        if (desc->loading) {
            ui_spinner(isz, fg);
        } else if (desc->icon != UI_ICON_NONE) {
            ui_icon(desc->icon, isz, fg);
        }
        if (has_label) {
            ui_text_opt(&(ui_text_desc){
                .text = vis_label, .size = fsz, .weight = UI_WEIGHT_MEDIUM,
                .color = fg, .line_height = 1.2f, .wrap = UI_WRAP_NONE
            });
        }
        if (desc->trailing_icon != UI_ICON_NONE && !desc->loading) {
            ui_icon(desc->trailing_icon, isz - 1.0f, fg);
        }
        vl_parent_pop(ctx);
    }

    ctx->last_widget_id = id;
    if (desc->tooltip && desc->tooltip[0]) ui_tooltip(desc->tooltip);
    return r.clicked;
}

bool ui_button(const char *label) {
    return ui_button_opt(&(ui_button_desc){ .label = label, .variant = UI_BTN_PRIMARY });
}

bool ui_icon_button(const char *id, ui_icon_id icon, ui_btn_variant variant, const char *tooltip) {
    return ui_button_opt(&(ui_button_desc){
        .id = id, .icon = icon, .variant = variant, .size = UI_SZ_SM, .tooltip = tooltip
    });
}

/* ============================================================================
 * 4. BADGES, STATUS PILLS, TAGS, AVATARS & COLOR SWATCHES
 * ========================================================================= */

void ui_badge(const char *text, ui_variant variant) {
    const ui_theme *t = ui_get_theme();
    ui_color fg, bg, bd;
    ui_icon_id unused;
    vl_variant_colors(t, variant, &fg, &bg, &bd, &unused);

    UI_ROW(.padding = UI_PAD(3.0f, 8.5f), .bg = bg,
           .border = UI_BORDER(1.0f, bd), .radius = UI_RADIUS_FULL,
           .align = UI_ALIGN_CENTER, .no_shrink = true) {
        ui_text_opt(&(ui_text_desc){
            .text = text, .size = t->font_size_xs, .weight = UI_WEIGHT_SEMIBOLD,
            .color = fg, .line_height = 1.2f, .wrap = UI_WRAP_NONE
        });
    }
}

void ui_status_badge(const char *text, ui_variant variant) {
    const ui_theme *t = ui_get_theme();
    ui_color fg, bg, bd;
    ui_icon_id unused;
    vl_variant_colors(t, variant, &fg, &bg, &bd, &unused);

    UI_ROW(.padding = UI_PAD(3.5f, 9.0f), .gap = 6.0f, .bg = bg,
           .border = UI_BORDER(1.0f, bd), .radius = UI_RADIUS_FULL,
           .align = UI_ALIGN_CENTER, .no_shrink = true) {
        UI_BOX(.width = UI_PX(6.5f), .height = UI_PX(6.5f), .radius = UI_RADIUS_FULL,
               .bg = fg, .no_shrink = true) {}
        ui_text_opt(&(ui_text_desc){
            .text = text, .size = t->font_size_xs, .weight = UI_WEIGHT_MEDIUM,
            .color = fg, .line_height = 1.2f, .wrap = UI_WRAP_NONE
        });
    }
}

bool ui_tag(const char *id, const char *label, ui_variant variant, bool dismissible) {
    const ui_theme *t = ui_get_theme();
    ui_color fg, bg, bd;
    ui_icon_id unused;
    vl_variant_colors(t, variant, &fg, &bg, &bd, &unused);
    bool dismissed = false;

    UI_ID_SCOPE(id ? id : label) {
        UI_ROW(.padding = UI_PAD4(3.5f, dismissible ? 5.0f : 9.0f, 3.5f, 9.5f),
               .gap = 5.0f, .bg = bg, .border = UI_BORDER(1.0f, bd),
               .radius = UI_RADIUS(t->radius_sm), .align = UI_ALIGN_CENTER, .no_shrink = true) {
            ui_text_opt(&(ui_text_desc){
                .text = label, .size = t->font_size_sm, .weight = UI_WEIGHT_MEDIUM,
                .color = fg, .line_height = 1.2f, .wrap = UI_WRAP_NONE
            });
            if (dismissible) {
                ui_response xb = ui_box_begin(&(ui_box_desc){
                    .id = "_x", .width = UI_PX(16), .height = UI_PX(16),
                    .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
                    .radius = UI_RADIUS_FULL, .interactive = true, .cursor = UI_CURSOR_POINTER,
                    .hover = { .bg = ui_alpha(fg, 0.18f) }
                });
                ui_icon(UI_ICON_X, 11.0f, fg);
                ui_box_end();
                if (xb.clicked) dismissed = true;
            }
        }
    }
    return dismissed;
}

void ui_avatar(const char *initials, float size, ui_color bg, int status) {
    const ui_theme *t = ui_get_theme();
    if (size <= 0.0f) size = 32.0f;
    if (bg.a == 0) bg = t->accent;
    ui_color fg = ui_contrast_text(bg);

    UI_BOX(.width = UI_PX(size), .height = UI_PX(size), .radius = UI_RADIUS_FULL,
           .bg = bg, .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER, .no_shrink = true) {
        ui_text_opt(&(ui_text_desc){
            .text = initials ? initials : "?", .size = vl_roundf(size * 0.37f),
            .weight = UI_WEIGHT_SEMIBOLD, .color = fg, .line_height = 1.0f, .wrap = UI_WRAP_NONE
        });
        if (status > 0) {
            ui_color scol = (status == 1) ? t->success : (status == 2 ? t->danger : t->warning);
            float ds = vl_maxf(8.0f, vl_roundf(size * 0.28f));
            UI_BOX(.position = UI_POS_ABSOLUTE, .right = -1.0f, .bottom = -1.0f,
                   .has_right = true, .has_bottom = true,
                   .width = UI_PX(ds), .height = UI_PX(ds), .radius = UI_RADIUS_FULL,
                   .bg = scol, .border = UI_BORDER(2.0f, t->bg_surface)) {}
        }
    }
}

bool ui_color_swatch(const char *id, ui_color color, float size, bool selected) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return false;
    const ui_theme *t = &ctx->theme;
    if (size <= 0.0f) size = 28.0f;

    ui_response r = ui_box_begin(&(ui_box_desc){
        .id = id, .width = UI_PX(size), .height = UI_PX(size),
        .radius = UI_RADIUS_FULL, .bg = color,
        .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
        .border = UI_BORDER(selected ? 2.5f : 1.0f,
                            selected ? t->bg_surface : UI_RGBA(0, 0, 0, 28)),
        .shadow = selected ? ui_shadow_glow(color, 0.0f, 2.5f) : t->shadow_xs,
        .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER, .no_shrink = true,
        .hover = { .translate_y = -1.5f, .has_translate_y = true },
        .accessible_role = UI_A11Y_ROLE_COLOR_WELL,
        .accessible_name = id ? id : "Color",
        .accessible_value = ui_fmt("RGB %u %u %u", (unsigned)color.r, (unsigned)color.g, (unsigned)color.b),
        .accessible_state = selected ? UI_A11Y_STATE_SELECTED : 0u
    });
    if (selected) {
        ui_icon(UI_ICON_CHECK, size * 0.52f, ui_contrast_text(color));
    }
    ui_box_end();
    return r.clicked;
}

/* ============================================================================
 * 5. CHECKBOX, SPRING SWITCH & RADIO
 * ========================================================================= */

typedef struct vl_check_paint {
    float    t;
    ui_color fg;
} vl_check_paint;

static void vl_paint_checkmark(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_check_paint *p = (const vl_check_paint *)data;
    if (p->t <= 0.02f) return;
    ui_rect r = node->rect;
    float x0 = r.x + r.w * 0.23f, y0 = r.y + r.h * 0.52f;
    float x1 = r.x + r.w * 0.43f, y1 = r.y + r.h * 0.72f;
    float x2 = r.x + r.w * 0.78f, y2 = r.y + r.h * 0.30f;

    ui_path_op ops[3];
    uint32_t cnt = 0;
    ops[cnt++] = (ui_path_op){ UI_PATH_MOVE, x0, y0, 0, 0, 0, 0 };
    if (p->t < 0.4f) {
        float k = p->t / 0.4f;
        ops[cnt++] = (ui_path_op){ UI_PATH_LINE, vl_lerpf(x0, x1, k), vl_lerpf(y0, y1, k), 0, 0, 0, 0 };
    } else {
        ops[cnt++] = (ui_path_op){ UI_PATH_LINE, x1, y1, 0, 0, 0, 0 };
        float k = (p->t - 0.4f) / 0.6f;
        ops[cnt++] = (ui_path_op){ UI_PATH_LINE, vl_lerpf(x1, x2, k), vl_lerpf(y1, y2, k), 0, 0, 0, 0 };
    }
    vl_emit_path(ctx, ops, cnt, 2.0f, p->fg, false, UI_CAP_ROUND);
}

bool ui_checkbox(const char *id, const char *label, bool *checked) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !checked) return false;
    const ui_theme *t = &ctx->theme;

    bool changed = false;
    UI_ID_SCOPE(id ? id : (label ? label : "chk")) {
        ui_response r = ui_row_begin(&(ui_box_desc){
            .id = "_hit", .gap = 9.0f, .align = UI_ALIGN_CENTER,
            .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
            .accessible_role = UI_A11Y_ROLE_CHECKBOX,
            .accessible_name = label ? vl_visible_str(ctx, label) : id,
            .accessible_value = *checked ? "true" : "false",
            .accessible_state = *checked ? UI_A11Y_STATE_CHECKED : 0u
        });
        if (r.clicked) { *checked = !(*checked); changed = true; }

        float anim = ui_animate("_chk_t", *checked ? 1.0f : 0.0f, 0.16f);
        ui_color box_bg = ui_mix(t->bg_input, t->accent, anim);
        ui_color box_bd = ui_mix(ui_mix(t->border_strong, t->accent, r.hover_t * 0.5f), t->accent, anim);
        ui_shadow sh = (r.focus_t > 0.05f)
            ? ui_shadow_glow(ui_alpha(t->focus_ring, r.focus_t), 0.0f, 3.0f * r.focus_t)
            : t->shadow_xs;

        int32_t bi = vl_node_push(ctx, VL_NODE_CUSTOM);
        if (bi >= 0) {
            vl_node *bn = &ctx->nodes[bi];
            bn->style.width = UI_PX(18.0f);
            bn->style.height = UI_PX(18.0f);
            bn->style.no_shrink = true;
            bn->style.bg = box_bg;
            bn->style.border = UI_BORDER(1.5f, box_bd);
            bn->style.radius = UI_RADIUS(vl_minf(5.0f, t->radius_xs + 1.0f));
            bn->style.shadow = sh;

            vl_check_paint *cp = (vl_check_paint *)vl_arena_alloc(&ctx->arena, sizeof(*cp), 4);
            if (cp) {
                cp->t = anim;
                cp->fg = t->text_on_accent;
                bn->paint_fn = vl_paint_checkmark;
                bn->paint_data = cp;
            }
        }
        if (label && label[0]) {
            ui_text_ex(vl_visible_str(ctx, label), .size = t->font_size_base,
                       .color = t->text_primary, .wrap = UI_WRAP_NONE);
        }
        ui_box_end();
        ui_accessibility_set_last((ui_accessible_semantics){
            .role = UI_A11Y_ROLE_CHECKBOX,
            .name = label ? vl_visible_str(ctx, label) : id,
            .value = *checked ? "true" : "false",
            .state = *checked ? UI_A11Y_STATE_CHECKED : 0u
        });
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.5f);
    return changed;
}

typedef struct vl_switch_paint {
    float    pos;      /* Spring 0..1 */
    float    press_t;
    ui_color track;
    ui_color thumb;
} vl_switch_paint;

static void vl_paint_switch(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_switch_paint *p = (const vl_switch_paint *)data;
    ui_rect r = node->rect;
    vl_emit_rect(ctx, r, UI_RADIUS_FULL, p->track, NULL);

    float pad = 2.0f;
    float base_d = r.h - pad * 2.0f;
    float stretch = p->press_t * 3.0f;
    float tw = base_d + stretch;
    float travel = vl_maxf(0.0f, r.w - pad * 2.0f - tw);
    float tx = r.x + pad + vl_clampf(p->pos, -0.06f, 1.06f) * travel;
    ui_rect thumb = { tx, r.y + pad, tw, base_d };

    vl_emit_shadow(ctx, thumb, UI_RADIUS_FULL, ctx->theme.shadow_sm, 1.0f);
    vl_emit_rect(ctx, thumb, UI_RADIUS_FULL, p->thumb, NULL);
}

bool ui_switch(const char *id, const char *label, bool *on) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !on) return false;
    const ui_theme *t = &ctx->theme;
    bool changed = false;

    UI_ID_SCOPE(id ? id : (label ? label : "sw")) {
        ui_response r = ui_row_begin(&(ui_box_desc){
            .id = "_hit", .gap = 10.0f, .align = UI_ALIGN_CENTER,
            .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
            .accessible_role = UI_A11Y_ROLE_SWITCH,
            .accessible_name = label ? vl_visible_str(ctx, label) : id,
            .accessible_value = *on ? "true" : "false",
            .accessible_state = *on ? UI_A11Y_STATE_CHECKED : 0u
        });
        if (r.clicked) { *on = !(*on); changed = true; }

        float sp = ui_spring("_sp", *on ? 1.0f : 0.0f, 440.0f, 27.0f);
        float ct = vl_clampf(sp, 0.0f, 1.0f);
        ui_color off_col = ui_mix(t->border_strong, t->text_muted, r.hover_t * 0.25f);
        ui_color track = ui_mix(off_col, t->accent, ct);

        int32_t si = vl_node_push(ctx, VL_NODE_CUSTOM);
        if (si >= 0) {
            vl_node *sn = &ctx->nodes[si];
            sn->style.width = UI_PX(40.0f);
            sn->style.height = UI_PX(22.0f);
            sn->style.no_shrink = true;
            sn->style.radius = UI_RADIUS_FULL;
            if (r.focus_t > 0.05f) {
                sn->style.shadow = ui_shadow_glow(ui_alpha(t->focus_ring, r.focus_t), 0.0f, 3.0f * r.focus_t);
            }
            vl_switch_paint *pd = (vl_switch_paint *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 4);
            if (pd) {
                pd->pos = sp;
                pd->press_t = r.active_t;
                pd->track = track;
                pd->thumb = UI_COLOR_WHITE;
                sn->paint_fn = vl_paint_switch;
                sn->paint_data = pd;
            }
        }
        if (label && label[0]) {
            ui_text_ex(vl_visible_str(ctx, label), .size = t->font_size_base,
                       .color = t->text_primary, .wrap = UI_WRAP_NONE);
        }
        ui_box_end();
        ui_accessibility_set_last((ui_accessible_semantics){
            .role = UI_A11Y_ROLE_SWITCH,
            .name = label ? vl_visible_str(ctx, label) : id,
            .value = *on ? "true" : "false",
            .state = *on ? UI_A11Y_STATE_CHECKED : 0u
        });
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.5f);
    return changed;
}

bool ui_switch_card(const char *id, const char *title, const char *subtitle, bool *on) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !on) return false;
    const ui_theme *t = &ctx->theme;
    bool changed = false;

    UI_ID_SCOPE(id) {
        ui_response r = ui_row_begin(&(ui_box_desc){
            .id = "_card", .width = UI_FILL, .padding = UI_PAD(12.0f, 14.0f),
            .gap = 14.0f, .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_BETWEEN,
            .bg = t->bg_surface, .border = UI_BORDER(1.0f, *on ? t->accent_border : t->border),
            .radius = UI_RADIUS(t->radius_md),
            .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
            .hover = { .bg = t->bg_hover },
            .accessible_role = UI_A11Y_ROLE_SWITCH,
            .accessible_name = title,
            .accessible_description = subtitle,
            .accessible_value = *on ? "true" : "false",
            .accessible_state = *on ? UI_A11Y_STATE_CHECKED : 0u
        });
        if (r.clicked) { *on = !(*on); changed = true; }

        UI_COL(.width = UI_FILL, .gap = 2.0f) {
            ui_text_ex(title, .size = t->font_size_base, .weight = UI_WEIGHT_MEDIUM);
            if (subtitle && subtitle[0]) ui_text_muted(subtitle);
        }

        float sp = ui_spring("_sp", *on ? 1.0f : 0.0f, 440.0f, 27.0f);
        ui_color track = ui_mix(t->border_strong, t->accent, vl_clampf(sp, 0.0f, 1.0f));
        int32_t si = vl_node_push(ctx, VL_NODE_CUSTOM);
        if (si >= 0) {
            vl_node *sn = &ctx->nodes[si];
            sn->style.width = UI_PX(40.0f);
            sn->style.height = UI_PX(22.0f);
            sn->style.no_shrink = true;
            vl_switch_paint *pd = (vl_switch_paint *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 4);
            if (pd) {
                pd->pos = sp;
                pd->press_t = r.active_t;
                pd->track = track;
                pd->thumb = UI_COLOR_WHITE;
                sn->paint_fn = vl_paint_switch;
                sn->paint_data = pd;
            }
        }
        ui_box_end();
        ui_accessibility_set_last((ui_accessible_semantics){
            .role = UI_A11Y_ROLE_SWITCH,
            .name = title,
            .description = subtitle,
            .value = *on ? "true" : "false",
            .state = *on ? UI_A11Y_STATE_CHECKED : 0u
        });
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.5f);
    return changed;
}

typedef struct vl_radio_paint {
    float    t;
    ui_color ring;
    ui_color fill;
    ui_color dot;
} vl_radio_paint;

static void vl_paint_radio(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_radio_paint *p = (const vl_radio_paint *)data;
    float cx = node->rect.x + node->rect.w * 0.5f;
    float cy = node->rect.y + node->rect.h * 0.5f;
    float r  = vl_minf(node->rect.w, node->rect.h) * 0.5f - 1.0f;
    vl_emit_arc(ctx, cx, cy, r, 0.0f, VL_TAU, 0.0f, p->fill, false);
    vl_emit_arc(ctx, cx, cy, r, 0.0f, VL_TAU, 1.6f, p->ring, false);
    if (p->t > 0.02f) {
        vl_emit_arc(ctx, cx, cy, r * 0.48f * p->t, 0.0f, VL_TAU, 0.0f, p->dot, false);
    }
}

bool ui_radio(const char *id, const char *label, int *value, int option_value) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !value) return false;
    const ui_theme *t = &ctx->theme;
    bool sel = (*value == option_value);
    bool changed = false;

    UI_ID_SCOPE(id ? id : (label ? label : "rad")) {
        ui_response r = ui_row_begin(&(ui_box_desc){
            .id = "_hit", .gap = 9.0f, .align = UI_ALIGN_CENTER,
            .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
            .accessible_role = UI_A11Y_ROLE_RADIO,
            .accessible_name = label ? vl_visible_str(ctx, label) : id,
            .accessible_value = ui_fmt("%d", *value),
            .accessible_state = sel ? (UI_A11Y_STATE_CHECKED | UI_A11Y_STATE_SELECTED) : 0u
        });
        if (r.clicked && !sel) { *value = option_value; sel = true; changed = true; }

        float anim = ui_spring("_rt", sel ? 1.0f : 0.0f, 450.0f, 26.0f);
        int32_t ri = vl_node_push(ctx, VL_NODE_CUSTOM);
        if (ri >= 0) {
            vl_node *rn = &ctx->nodes[ri];
            rn->style.width = UI_PX(18.0f);
            rn->style.height = UI_PX(18.0f);
            rn->style.no_shrink = true;
            vl_radio_paint *pd = (vl_radio_paint *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 4);
            if (pd) {
                pd->t = vl_clampf(anim, 0.0f, 1.15f);
                pd->ring = ui_mix(ui_mix(t->border_strong, t->accent, r.hover_t * 0.5f),
                                  t->accent, vl_clampf(anim, 0.0f, 1.0f));
                pd->fill = t->bg_input;
                pd->dot = t->accent;
                rn->paint_fn = vl_paint_radio;
                rn->paint_data = pd;
            }
        }
        if (label && label[0]) {
            ui_text_ex(vl_visible_str(ctx, label), .size = t->font_size_base, .wrap = UI_WRAP_NONE);
        }
        ui_box_end();
        ui_accessibility_set_last((ui_accessible_semantics){
            .role = UI_A11Y_ROLE_RADIO,
            .name = label ? vl_visible_str(ctx, label) : id,
            .value = ui_fmt("%d", *value),
            .state = (*value == option_value) ? (UI_A11Y_STATE_CHECKED | UI_A11Y_STATE_SELECTED) : 0u
        });
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.5f);
    return changed;
}

/* ============================================================================
 * 6. SLIDER, RANGE SLIDER & NUMERIC STEPPER
 * ========================================================================= */

static float vl_snap_step(float v, float mn, float mx, float step) {
    if (step > 0.00001f) {
        v = mn + vl_roundf((v - mn) / step) * step;
    }
    return vl_clampf(v, mn, mx);
}

typedef struct vl_slider_paint {
    float t0, t1;   /* Normalized 0..1 fill start/end */
    float hover_t;
    float active_t;
    bool  is_range;
} vl_slider_paint;

static void vl_paint_slider_thumb(ui_ctx *ctx, float cx, float cy, float hover_t, float active_t) {
    const ui_theme *t = &ctx->theme;
    float halo = vl_maxf(hover_t * 5.0f, active_t * 7.0f);
    if (halo > 0.3f) {
        vl_emit_arc(ctx, cx, cy, 8.5f + halo * 0.6f, 0.0f, VL_TAU, 0.0f,
                    ui_alpha(t->accent, 0.16f), false);
    }
    float tr = 8.5f + active_t * 1.0f;
    ui_rect trc = { cx - tr, cy - tr, tr * 2.0f, tr * 2.0f };
    vl_emit_shadow(ctx, trc, UI_RADIUS_FULL, t->shadow_sm, 1.0f);
    vl_emit_arc(ctx, cx, cy, tr, 0.0f, VL_TAU, 0.0f, UI_COLOR_WHITE, false);
    vl_emit_arc(ctx, cx, cy, tr - 1.0f, 0.0f, VL_TAU, 2.0f, t->accent, false);
}

static void vl_paint_slider(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_slider_paint *p = (const vl_slider_paint *)data;
    const ui_theme *t = &ctx->theme;
    ui_rect r = node->rect;
    float pad = 9.0f;
    float x0 = r.x + pad;
    float w  = vl_maxf(4.0f, r.w - pad * 2.0f);
    float cy = r.y + r.h * 0.5f;
    float th = 6.0f;

    /* Background rail */
    vl_emit_rect(ctx, (ui_rect){ x0, cy - th * 0.5f, w, th }, UI_RADIUS_FULL, t->bg_hover, NULL);
    vl_emit_border(ctx, (ui_rect){ x0, cy - th * 0.5f, w, th }, UI_RADIUS_FULL, UI_BORDER(1.0f, t->border));

    /* Active accent segment */
    float sx = x0 + w * vl_clampf(p->t0, 0.0f, 1.0f);
    float ex = x0 + w * vl_clampf(p->t1, 0.0f, 1.0f);
    if (ex > sx + 0.5f) {
        vl_emit_rect(ctx, (ui_rect){ sx, cy - th * 0.5f, ex - sx, th }, UI_RADIUS_FULL, t->accent, NULL);
    }

    if (p->is_range) {
        vl_paint_slider_thumb(ctx, sx, cy, p->hover_t, p->active_t);
    }
    vl_paint_slider_thumb(ctx, ex, cy, p->hover_t, p->active_t);
}

bool ui_slider_opt(const ui_slider_desc *desc) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !desc || !desc->value) return false;
    const ui_theme *t = &ctx->theme;
    float mn = desc->min, mx = desc->max > mn ? desc->max : mn + 1.0f;
    bool changed = false;

    ui_size w = (desc->width.kind == UI_SIZE_FIT && desc->width.value == 0.0f) ? UI_FILL : desc->width;

    UI_ID_SCOPE(desc->id ? desc->id : "slider") {
        UI_COL(.width = w, .gap = 5.0f) {
            if ((desc->label && desc->label[0]) || !desc->hide_value) {
                UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                    if (desc->label && desc->label[0]) ui_label(desc->label);
                    else ui_spacer();
                    if (!desc->hide_value) {
                        const char *fmt = desc->fmt ? desc->fmt : "%.1f";
                        ui_text_opt(&(ui_text_desc){
                            .text = ui_fmt(fmt, (double)*desc->value),
                            .family = UI_FONT_MONO, .size = t->font_size_sm,
                            .weight = UI_WEIGHT_MEDIUM, .color = t->text_secondary, .wrap = UI_WRAP_NONE
                        });
                    }
                }
            }

            ui_id tid = vl_id("_track");
            ui_response r = vl_interact(ctx, tid, true, desc->disabled, 0.12f);

            ui_accessible_action a11y_action;
            float a11y_value = 0.0f;
            if (vl_accessibility_take_action(ctx, tid, &a11y_action, &a11y_value) &&
                (a11y_action == UI_A11Y_ACTION_INCREMENT ||
                 a11y_action == UI_A11Y_ACTION_DECREMENT ||
                 a11y_action == UI_A11Y_ACTION_SET_VALUE)) {
                float before = *desc->value;
                float delta = desc->step > 0.0f ? desc->step : (mx - mn) * 0.02f;
                float target = a11y_action == UI_A11Y_ACTION_SET_VALUE ? a11y_value :
                               before + (a11y_action == UI_A11Y_ACTION_INCREMENT ? delta : -delta);
                *desc->value = vl_snap_step(target, mn, mx, desc->step);
                if (vl_fabsf(*desc->value - before) > 0.00001f) changed = true;
            }

            if ((r.pressed || r.held) && r.rect.w > 18.0f) {
                float u = vl_clampf((ctx->mouse.x - (r.rect.x + 9.0f)) / (r.rect.w - 18.0f), 0.0f, 1.0f);
                float nv = vl_snap_step(mn + u * (mx - mn), mn, mx, desc->step);
                if (vl_fabsf(nv - *desc->value) > 0.00001f) {
                    *desc->value = nv;
                    changed = true;
                }
            }
            if (r.focused && !desc->disabled) {
                float delta = desc->step > 0.0f ? desc->step : (mx - mn) * 0.02f;
                if (ctx->key_pressed[UI_KEY_LEFT] || ctx->key_pressed[UI_KEY_RIGHT]) {
                    ctx->arrow_key_consumed = true;
                }
                if (ctx->key_pressed[UI_KEY_LEFT]) {
                    *desc->value = vl_snap_step(*desc->value - delta, mn, mx, desc->step);
                    changed = true;
                } else if (ctx->key_pressed[UI_KEY_RIGHT]) {
                    *desc->value = vl_snap_step(*desc->value + delta, mn, mx, desc->step);
                    changed = true;
                }
            }

            int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
            if (idx >= 0) {
                vl_node *n = &ctx->nodes[idx];
                n->id = tid;
                n->debug_id = desc->id ? desc->id : "slider";
                n->state = vl_state_get(ctx, tid, true);
                n->interactive = true;
                n->focusable = true;
                n->disabled = desc->disabled;
                n->cursor = UI_CURSOR_POINTER;
                n->style.width = UI_FILL;
                n->style.height = UI_PX(24.0f);
                const char *a11y_fmt = desc->fmt ? desc->fmt : "%.3f";
                vl_node_set_accessibility(ctx, n, &(ui_accessible_semantics){
                    .role = UI_A11Y_ROLE_SLIDER,
                    .name = (desc->label && desc->label[0]) ? desc->label : desc->id,
                    .value = ui_fmt(a11y_fmt, (double)*desc->value),
                    .value_min = mn, .value_max = mx, .value_now = *desc->value
                });

                vl_slider_paint *pd = (vl_slider_paint *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 4);
                if (pd) {
                    pd->t0 = 0.0f;
                    pd->t1 = (*desc->value - mn) / (mx - mn);
                    pd->hover_t = r.hover_t;
                    pd->active_t = r.active_t;
                    pd->is_range = false;
                    n->paint_fn = vl_paint_slider;
                    n->paint_data = pd;
                }
            }
        }
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.6f);
    return changed;
}

bool ui_slider(const char *id, float *value, float min, float max) {
    return ui_slider_opt(&(ui_slider_desc){
        .id = id, .value = value, .min = min, .max = max, .hide_value = true
    });
}

bool ui_range_slider(const char *id, float *low, float *high, float min, float max, const char *fmt) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !low || !high) return false;
    const ui_theme *t = &ctx->theme;
    if (max <= min) max = min + 1.0f;
    if (*low > *high) *low = *high;
    bool changed = false;

    UI_ID_SCOPE(id ? id : "range") {
        ui_id tid = vl_id("_rtrack");
        vl_widget_state *ws = vl_state_get(ctx, tid, true);
        ui_response r = vl_interact(ctx, tid, true, false, 0.12f);

        ui_accessible_action a11y_action;
        float a11y_value = 0.0f;
        if (ws && vl_accessibility_take_action(ctx, tid, &a11y_action, &a11y_value) &&
            (a11y_action == UI_A11Y_ACTION_INCREMENT ||
             a11y_action == UI_A11Y_ACTION_DECREMENT ||
             a11y_action == UI_A11Y_ACTION_SET_VALUE)) {
            float *thumb = ws->active_thumb == 0 ? low : high;
            float lower = ws->active_thumb == 0 ? min : *low;
            float upper = ws->active_thumb == 0 ? *high : max;
            float delta = (max - min) * 0.02f;
            float target = a11y_action == UI_A11Y_ACTION_SET_VALUE ? a11y_value :
                           *thumb + (a11y_action == UI_A11Y_ACTION_INCREMENT ? delta : -delta);
            float next = vl_clampf(target, lower, upper);
            if (vl_fabsf(next - *thumb) > 0.00001f) {
                *thumb = next;
                changed = true;
            }
        }

        if ((r.pressed || r.held) && r.rect.w > 18.0f && ws) {
            float u = vl_clampf((ctx->mouse.x - (r.rect.x + 9.0f)) / (r.rect.w - 18.0f), 0.0f, 1.0f);
            float v = min + u * (max - min);
            if (r.pressed) {
                ws->active_thumb = (vl_fabsf(v - *low) <= vl_fabsf(v - *high)) ? 0 : 1;
            }
            if (ws->active_thumb == 0) {
                float nv = vl_clampf(v, min, *high);
                if (vl_fabsf(nv - *low) > 0.001f) { *low = nv; changed = true; }
            } else {
                float nv = vl_clampf(v, *low, max);
                if (vl_fabsf(nv - *high) > 0.001f) { *high = nv; changed = true; }
            }
        }

        UI_COL(.width = UI_FILL, .gap = 4.0f) {
            if (fmt && fmt[0]) {
                UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN) {
                    const char *s0 = ui_fmt(fmt, (double)*low);
                    const char *s1 = ui_fmt(fmt, (double)*high);
                    ui_text_ex(s0, .family = UI_FONT_MONO, .size = t->font_size_xs, .color = t->text_muted);
                    ui_text_ex(s1, .family = UI_FONT_MONO, .size = t->font_size_xs, .color = t->text_muted);
                }
            }
            int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
            if (idx >= 0) {
                vl_node *n = &ctx->nodes[idx];
                n->id = tid;
                n->state = ws;
                n->interactive = true;
                n->focusable = true;
                n->cursor = UI_CURSOR_POINTER;
                n->style.width = UI_FILL;
                n->style.height = UI_PX(24.0f);
                const char *a11y_fmt = fmt && fmt[0] ? fmt : "%.3f";
                const char *a11y_low = ui_fmt(a11y_fmt, (double)*low);
                const char *a11y_high = ui_fmt(a11y_fmt, (double)*high);
                vl_node_set_accessibility(ctx, n, &(ui_accessible_semantics){
                    .role = UI_A11Y_ROLE_SLIDER,
                    .name = id ? id : "Range",
                    .value = ui_fmt("%s to %s", a11y_low, a11y_high),
                    .value_min = min, .value_max = max, .value_now = *low
                });
                vl_slider_paint *pd = (vl_slider_paint *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 4);
                if (pd) {
                    pd->t0 = (*low - min) / (max - min);
                    pd->t1 = (*high - min) / (max - min);
                    pd->hover_t = r.hover_t;
                    pd->active_t = r.active_t;
                    pd->is_range = true;
                    n->paint_fn = vl_paint_slider;
                    n->paint_data = pd;
                }
            }
        }
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.6f);
    return changed;
}

bool ui_stepper(const char *id, int *value, int min, int max, int step) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !value) return false;
    const ui_theme *t = &ctx->theme;
    if (step <= 0) step = 1;
    bool changed = false;

    UI_ID_SCOPE(id ? id : "step") {
        ui_id spin_id = vl_id("_spin");
        UI_ROW(.id = "_spin", .height = UI_PX(34.0f), .align = UI_ALIGN_CENTER, .bg = t->bg_surface,
               .border = UI_BORDER(1.0f, t->border), .radius = UI_RADIUS(t->radius_md),
               .shadow = t->shadow_xs, .clip = true, .no_shrink = true, .focusable = true,
               .accessible_role = UI_A11Y_ROLE_SPIN_BUTTON,
               .accessible_name = id ? id : "Value",
               .accessible_value = ui_fmt("%d", *value),
               .accessible_value_min = (float)min, .accessible_value_max = (float)max,
               .accessible_value_now = (float)*value) {
            ui_accessible_action spin_action;
            float spin_value = 0.0f;
            if (vl_accessibility_take_action(ctx, spin_id, &spin_action, &spin_value)) {
                int before = *value;
                if (spin_action == UI_A11Y_ACTION_INCREMENT) *value = vl_mini(max, *value + step);
                else if (spin_action == UI_A11Y_ACTION_DECREMENT) *value = vl_maxi(min, *value - step);
                else if (spin_action == UI_A11Y_ACTION_SET_VALUE)
                    *value = vl_clampi((int)vl_roundf(spin_value), min, max);
                if (*value != before) changed = true;
            }
            if (ctx->focused_id == spin_id) {
                if (ctx->key_pressed[UI_KEY_LEFT] || ctx->key_pressed[UI_KEY_RIGHT]) {
                    ctx->arrow_key_consumed = true;
                    int before = *value;
                    if (ctx->key_pressed[UI_KEY_LEFT]) *value = vl_maxi(min, *value - step);
                    else *value = vl_mini(max, *value + step);
                    if (*value != before) changed = true;
                }
            }
            ui_response dec = ui_box_begin(&(ui_box_desc){
                .id = "_dec", .width = UI_PX(32), .height = UI_FILL,
                .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
                .interactive = true, .disabled = (*value <= min), .cursor = UI_CURSOR_POINTER,
                .accessible_name = "Decrease value",
                .hover = { .bg = t->bg_hover }, .active = { .bg = t->bg_active }
            });
            ui_icon(UI_ICON_MINUS, 13.5f, t->text_secondary);
            ui_box_end();
            if (dec.clicked && *value > min) { *value = vl_maxi(min, *value - step); changed = true; }

            ui_vdivider(0.0f);
            UI_ROW(.min_w = 46.0f, .padding = UI_PAD(0, 10), .height = UI_FILL,
                   .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER) {
                ui_text_ex(ui_fmt("%d", *value), .family = UI_FONT_MONO,
                           .size = t->font_size_base, .weight = UI_WEIGHT_MEDIUM, .wrap = UI_WRAP_NONE);
            }
            ui_vdivider(0.0f);

            ui_response inc = ui_box_begin(&(ui_box_desc){
                .id = "_inc", .width = UI_PX(32), .height = UI_FILL,
                .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
                .interactive = true, .disabled = (*value >= max), .cursor = UI_CURSOR_POINTER,
                .accessible_name = "Increase value",
                .hover = { .bg = t->bg_hover }, .active = { .bg = t->bg_active }
            });
            ui_icon(UI_ICON_PLUS, 13.5f, t->text_secondary);
            ui_box_end();
            if (inc.clicked && *value < max) { *value = vl_mini(max, *value + step); changed = true; }
        }
        ui_accessibility_set_last((ui_accessible_semantics){
            .role = UI_A11Y_ROLE_SPIN_BUTTON,
            .name = id ? id : "Value",
            .value = ui_fmt("%d", *value),
            .value_min = (float)min, .value_max = (float)max, .value_now = (float)*value
        });
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.6f);
    return changed;
}

/* ============================================================================
 * 7. FLOATING SELECT DROPDOWN (Z-Indexed Popover + Auto-Flip + Keyboard Nav)
 * ========================================================================= */

bool ui_select_opt(const ui_select_desc *desc) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !desc || !desc->selected || !desc->items || desc->count <= 0) return false;
    const ui_theme *t = &ctx->theme;
    bool changed = false;

    ui_id id = vl_id(desc->id ? desc->id : "select");
    vl_widget_state *ws = vl_state_get(ctx, id, true);
    bool is_open = (ctx->open_popup_id == id);

    ui_size w = (desc->width.kind == UI_SIZE_FIT && desc->width.value == 0.0f) ? UI_FILL : desc->width;
    int cur = *desc->selected;
    const char *cur_text = (cur >= 0 && cur < desc->count) ? desc->items[cur]
                           : (desc->placeholder ? desc->placeholder : "Select...");

    ui_response trig = ui_row_begin(&(ui_box_desc){
        .id = desc->id ? desc->id : "select",
        .width = w, .height = UI_PX(36.0f),
        .padding = UI_PAD(0.0f, 11.0f), .gap = 8.0f,
        .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_BETWEEN,
        .bg = desc->disabled ? t->bg_subtle : t->bg_input,
        .border = UI_BORDER(1.0f, is_open ? t->accent : t->border),
        .radius = UI_RADIUS(t->radius_md),
        .shadow = is_open ? ui_shadow_glow(t->focus_ring, 0.0f, 3.0f) : t->shadow_xs,
        .interactive = true, .focusable = true, .disabled = desc->disabled,
        .cursor = UI_CURSOR_POINTER,
        .hover = { .border_color = is_open ? t->accent : t->border_strong },
        .accessible_role = UI_A11Y_ROLE_COMBOBOX,
        .accessible_name = desc->accessible_name ? desc->accessible_name :
                           (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Selection")),
        .accessible_value = cur_text,
        .accessible_state = is_open ? UI_A11Y_STATE_EXPANDED : 0u
    });
    if (desc->icon != UI_ICON_NONE) {
        ui_icon(desc->icon, 15.0f, t->text_muted);
    }
    ui_text_opt(&(ui_text_desc){
        .text = cur_text, .size = t->font_size_base,
        .color = (cur >= 0 && cur < desc->count) ? t->text_primary : t->text_muted,
        .wrap = UI_WRAP_ELLIPSIS, .width = UI_FILL
    });
    ui_icon(is_open ? UI_ICON_CHEVRON_UP : UI_ICON_CHEVRON_DOWN, 14.5f, t->text_muted);
    ui_box_end();

    bool just_opened = false;
    if ((trig.pressed || trig.clicked) && !desc->disabled) {
        if (is_open) {
            ctx->open_popup_id = 0;
            is_open = false;
        } else {
            ctx->open_popup_id = id;
            is_open = true;
            just_opened = true;
            ui_feedback_emit(ctx, UI_FEEDBACK_MENU_OPEN, 0.35f);
            if (ws) ws->highlight_idx = vl_clampi(cur, 0, desc->count - 1);
        }
    }

    ui_accessibility_set(ctx, id, (ui_accessible_semantics){
        .role = UI_A11Y_ROLE_COMBOBOX,
        .name = desc->accessible_name ? desc->accessible_name :
                (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Selection")),
        .value = cur_text,
        .state = is_open ? UI_A11Y_STATE_EXPANDED : 0u
    });

    if (is_open && ws && ws->has_rect) {
        /* Keyboard navigation inside open dropdown */
        if (ctx->key_pressed[UI_KEY_ESCAPE]) {
            ctx->open_popup_id = 0;
            ui_accessibility_set(ctx, id, (ui_accessible_semantics){
                .role = UI_A11Y_ROLE_COMBOBOX,
                .name = desc->accessible_name ? desc->accessible_name :
                        (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Selection")),
                .value = cur_text
            });
            return false;
        }
        if (ctx->key_pressed[UI_KEY_DOWN]) {
            ctx->arrow_key_consumed = true;
            ws->highlight_idx = (ws->highlight_idx + 1) % desc->count;
        } else if (ctx->key_pressed[UI_KEY_UP]) {
            ctx->arrow_key_consumed = true;
            ws->highlight_idx = (ws->highlight_idx - 1 + desc->count) % desc->count;
        } else if (ctx->key_pressed[UI_KEY_ENTER] && !just_opened) {
            int selected = vl_clampi(ws->highlight_idx, 0, desc->count - 1);
            changed = (*desc->selected != selected);
            *desc->selected = selected;
            ctx->open_popup_id = 0;
            ui_accessibility_set(ctx, id, (ui_accessible_semantics){
                .role = UI_A11Y_ROLE_COMBOBOX,
                .name = desc->accessible_name ? desc->accessible_name :
                        (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Selection")),
                .value = desc->items[*desc->selected]
            });
            if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.6f);
            return changed;
        }

        float item_h = 33.0f;
        float menu_h = vl_minf(240.0f, (float)desc->count * item_h + 10.0f);
        float menu_w = vl_maxf(150.0f, ws->rect.w);
        float mx = vl_clampf(ws->rect.x, 8.0f, vl_maxf(8.0f, ctx->viewport_w - menu_w - 8.0f));
        float my = ws->rect.y + ws->rect.h + 5.0f;
        if (my + menu_h > ctx->viewport_h - 8.0f && ws->rect.y - menu_h - 5.0f >= 8.0f) {
            my = ws->rect.y - menu_h - 5.0f; /* Auto-flip above trigger! */
        }

        UI_ID_SCOPE(desc->id ? desc->id : "sel_pop") {
            float open_t = ui_animate("_open", 1.0f, 0.14f);
            UI_COL(.id = "_menu", .position = UI_POS_FIXED, .left = mx, .top = my,
                   .z_index = VL_Z_DROPDOWN,
                   .width = UI_PX(menu_w), .max_h = 240.0f,
                   .overflow_y = UI_OVERFLOW_AUTO,
                   .padding = UI_PAD_ALL(5.0f), .gap = 1.0f,
                   .bg = t->bg_elevated, .border = UI_BORDER(1.0f, t->border),
                   .radius = UI_RADIUS(t->radius_md + 2.0f), .shadow = t->shadow_lg,
                   .translate_y = (1.0f - open_t) * -4.0f,
                   .interactive = true,
                   .accessible_role = UI_A11Y_ROLE_MENU,
                   .accessible_name = desc->id ? desc->id : "Options") {
                for (int i = 0; i < desc->count; i++) {
                    bool is_sel = (i == *desc->selected);
                    UI_ID_INDEX(i) {
                        ui_response opt = ui_row_begin(&(ui_box_desc){
                            .id = "_opt", .width = UI_FILL, .height = UI_PX(item_h),
                            .padding = UI_PAD(0.0f, 9.0f), .gap = 8.0f,
                            .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_BETWEEN,
                            .bg = is_sel ? t->accent_soft : UI_COLOR_NONE,
                            .radius = UI_RADIUS(t->radius_sm),
                            .interactive = true, .cursor = UI_CURSOR_POINTER,
                            .hover = { .bg = is_sel ? t->accent_soft : t->bg_hover },
                            .accessible_role = UI_A11Y_ROLE_OPTION,
                            .accessible_name = desc->items[i],
                            .accessible_state = is_sel ? UI_A11Y_STATE_SELECTED : 0u
                        });
                        ui_text_opt(&(ui_text_desc){
                            .text = desc->items[i], .size = t->font_size_base,
                            .weight = is_sel ? UI_WEIGHT_MEDIUM : UI_WEIGHT_REGULAR,
                            .color = is_sel ? t->accent : t->text_primary,
                            .wrap = UI_WRAP_ELLIPSIS, .width = UI_FILL
                        });
                        if (is_sel) {
                            ui_icon(UI_ICON_CHECK, 14.0f, t->accent);
                        }
                        ui_box_end();

                        if (opt.hovered) ws->highlight_idx = i;
                        if (opt.clicked) {
                            if (*desc->selected != i) { *desc->selected = i; changed = true; }
                            ctx->open_popup_id = 0;
                        }
                    }
                }
            }

            /* Close when user clicks anywhere outside trigger & menu */
            if (!just_opened && ctx->mouse_pressed[UI_MOUSE_LEFT]) {
                ui_rect mrect = { mx, my, menu_w, menu_h };
                if (!vl_rect_contains(mrect, ctx->mouse.x, ctx->mouse.y) &&
                    !vl_rect_contains(ws->rect, ctx->mouse.x, ctx->mouse.y)) {
                    ctx->open_popup_id = 0;
                }
            }
        }
    }
    cur = *desc->selected;
    cur_text = (cur >= 0 && cur < desc->count) ? desc->items[cur]
               : (desc->placeholder ? desc->placeholder : "Select...");
    ui_accessibility_set(ctx, id, (ui_accessible_semantics){
        .role = UI_A11Y_ROLE_COMBOBOX,
        .name = desc->accessible_name ? desc->accessible_name :
                (desc->id ? desc->id : (desc->placeholder ? desc->placeholder : "Selection")),
        .value = cur_text,
        .state = ctx->open_popup_id == id ? UI_A11Y_STATE_EXPANDED : 0u
    });
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.6f);
    return changed;
}

bool ui_select(const char *id, int *selected, const char *const *items, int count) {
    return ui_select_opt(&(ui_select_desc){
        .id = id, .selected = selected, .items = items, .count = count
    });
}

/* ============================================================================
 * 8. NAVIGATION: TABS, SIDEBAR ITEM, BREADCRUMB, ACCORDION, TREE VIEW
 * ========================================================================= */

bool ui_tabs(const char *id, int *active, const char *const *labels, int count, ui_tab_style style) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !active || !labels || count <= 0) return false;
    const ui_theme *t = &ctx->theme;
    bool changed = false;

    UI_ID_SCOPE(id ? id : "tabs") {
        if (style == UI_TABS_SEGMENTED) {
            UI_ROW(.padding = UI_PAD_ALL(3.5f), .gap = 3.0f,
                   .bg = t->bg_subtle, .border = UI_BORDER(1.0f, t->border),
                   .radius = UI_RADIUS(t->radius_md + 1.0f), .align = UI_ALIGN_CENTER,
                   .accessible_role = UI_A11Y_ROLE_TAB_LIST,
                   .accessible_name = id ? id : "Tabs") {
                for (int i = 0; i < count; i++) {
                    bool sel = (*active == i);
                    UI_ID_INDEX(i) {
                        ui_response tr = ui_row_begin(&(ui_box_desc){
                            .id = "_seg", .height = UI_PX(29.0f), .padding = UI_PAD(0.0f, 13.0f),
                            .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
                            .bg = sel ? t->bg_surface : UI_COLOR_NONE,
                            .border = sel ? UI_BORDER(1.0f, t->border_subtle) : (ui_border){ 0,0,0,0,UI_COLOR_NONE },
                            .radius = UI_RADIUS(vl_maxf(0.0f, t->radius_sm)),
                            .shadow = sel ? t->shadow_xs : (ui_shadow){ 0,0,0,0,UI_COLOR_NONE,0,0,UI_COLOR_NONE },
                            .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
                            .hover = { .bg = sel ? t->bg_surface : t->bg_hover },
                            .accessible_role = UI_A11Y_ROLE_TAB,
                            .accessible_name = labels[i],
                            .accessible_state = sel ? UI_A11Y_STATE_SELECTED : 0u
                        });
                        ui_text_opt(&(ui_text_desc){
                            .text = labels[i], .size = t->font_size_sm + 0.5f,
                            .weight = sel ? UI_WEIGHT_SEMIBOLD : UI_WEIGHT_MEDIUM,
                            .color = sel ? t->text_primary : t->text_muted,
                            .line_height = 1.2f, .wrap = UI_WRAP_NONE
                        });
                        ui_box_end();
                        if (tr.clicked && !sel) {
                            *active = i; changed = true;
                            ui_accessibility_set(ctx, tr.id, (ui_accessible_semantics){
                                .role = UI_A11Y_ROLE_TAB, .name = labels[i],
                                .state = UI_A11Y_STATE_SELECTED
                            });
                        }
                    }
                }
            }
        } else {
            /* Clean underline tabs with crisp bottom accent rule */
            UI_ROW(.width = UI_FILL, .gap = 4.0f, .align = UI_ALIGN_CENTER,
                   .border = UI_BORDER_BOTTOM(1.0f, t->border),
                   .accessible_role = UI_A11Y_ROLE_TAB_LIST,
                   .accessible_name = id ? id : "Tabs") {
                for (int i = 0; i < count; i++) {
                    bool sel = (*active == i);
                    UI_ID_INDEX(i) {
                        ui_response tr = ui_row_begin(&(ui_box_desc){
                            .id = "_utab", .height = UI_PX(38.0f), .padding = UI_PAD(0.0f, 14.0f),
                            .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
                            .border = sel ? UI_BORDER_BOTTOM(2.0f, t->accent)
                                          : (ui_border){ 0,0,0,0,UI_COLOR_NONE },
                            .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
                            .hover = { .bg = ui_alpha(t->bg_hover, 0.6f) },
                            .accessible_role = UI_A11Y_ROLE_TAB,
                            .accessible_name = labels[i],
                            .accessible_state = sel ? UI_A11Y_STATE_SELECTED : 0u
                        });
                        ui_text_opt(&(ui_text_desc){
                            .text = labels[i], .size = t->font_size_base,
                            .weight = sel ? UI_WEIGHT_SEMIBOLD : UI_WEIGHT_MEDIUM,
                            .color = sel ? t->accent : t->text_muted,
                            .line_height = 1.2f, .wrap = UI_WRAP_NONE
                        });
                        ui_box_end();
                        if (tr.clicked && !sel) {
                            *active = i; changed = true;
                            ui_accessibility_set(ctx, tr.id, (ui_accessible_semantics){
                                .role = UI_A11Y_ROLE_TAB, .name = labels[i],
                                .state = UI_A11Y_STATE_SELECTED
                            });
                        }
                    }
                }
            }
        }
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.5f);
    return changed;
}

bool ui_sidebar_item(const char *id, ui_icon_id icon, const char *label, bool active, const char *badge) {
    const ui_theme *t = ui_get_theme();
    ui_response r = ui_row_begin(&(ui_box_desc){
        .id = id ? id : label,
        .width = UI_FILL, .height = UI_PX(36.0f),
        .padding = UI_PAD(0.0f, 11.0f), .gap = 10.0f,
        .align = UI_ALIGN_CENTER,
        .bg = active ? t->accent_soft : UI_COLOR_NONE,
        .border = active ? UI_BORDER(1.0f, ui_alpha(t->accent_border, 0.55f))
                         : (ui_border){ 0,0,0,0,UI_COLOR_NONE },
        .radius = UI_RADIUS(t->radius_md),
        .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
        .hover = { .bg = active ? t->accent_soft : t->bg_hover },
        .accessible_role = UI_A11Y_ROLE_LINK,
        .accessible_name = label,
        .accessible_state = active ? UI_A11Y_STATE_SELECTED : 0u
    });
    if (icon != UI_ICON_NONE) {
        ui_icon(icon, 16.5f, active ? t->accent : t->text_muted);
    }
    ui_text_opt(&(ui_text_desc){
        .text = label, .size = t->font_size_base,
        .weight = active ? UI_WEIGHT_SEMIBOLD : UI_WEIGHT_MEDIUM,
        .color = active ? (t->is_dark ? t->text_primary : t->accent) : t->text_secondary,
        .wrap = UI_WRAP_ELLIPSIS, .width = UI_FILL
    });
    if (badge && badge[0]) {
        UI_ROW(.padding = UI_PAD(1.5f, 6.5f), .radius = UI_RADIUS_FULL,
               .bg = active ? t->accent : t->bg_subtle,
               .align = UI_ALIGN_CENTER, .no_shrink = true) {
            ui_text_opt(&(ui_text_desc){
                .text = badge, .size = 10.5f, .weight = UI_WEIGHT_SEMIBOLD,
                .color = active ? t->text_on_accent : t->text_muted,
                .line_height = 1.2f, .wrap = UI_WRAP_NONE
            });
        }
    }
    ui_box_end();
    return r.clicked;
}

int ui_breadcrumb(const char *const *items, int count) {
    const ui_theme *t = ui_get_theme();
    int clicked = -1;
    UI_ID_SCOPE("_bcrumb") {
        UI_ROW(.gap = 6.0f, .align = UI_ALIGN_CENTER) {
            for (int i = 0; i < count; i++) {
                bool last = (i == count - 1);
                if (i > 0) ui_icon(UI_ICON_CHEVRON_RIGHT, 13.0f, t->text_muted);
                UI_ID_INDEX(i) {
                    ui_response r = ui_row_begin(&(ui_box_desc){
                        .id = "_bc", .padding = UI_PAD(3.0f, 5.0f),
                        .radius = UI_RADIUS(t->radius_xs),
                        .interactive = !last, .cursor = last ? UI_CURSOR_DEFAULT : UI_CURSOR_POINTER,
                        .hover = { .bg = t->bg_hover },
                        .accessible_role = last ? UI_A11Y_ROLE_TEXT : UI_A11Y_ROLE_LINK,
                        .accessible_name = items[i],
                        .accessible_state = last ? UI_A11Y_STATE_SELECTED : 0u
                    });
                    ui_text_opt(&(ui_text_desc){
                        .text = items[i], .size = t->font_size_base,
                        .weight = last ? UI_WEIGHT_SEMIBOLD : UI_WEIGHT_MEDIUM,
                        .color = last ? t->text_primary : t->text_muted,
                        .line_height = 1.2f, .wrap = UI_WRAP_NONE
                    });
                    ui_box_end();
                    if (r.clicked) clicked = i;
                }
            }
        }
    }
    return clicked;
}

bool ui_accordion_begin(const char *id, const char *title, bool *open) {
    ui_ctx *ctx = vl_ctx();
    const ui_theme *t = ui_get_theme();
    if (!ctx || !open) return false;

    ui_col_begin(&(ui_box_desc){
        .width = UI_FILL, .bg = t->bg_surface,
        .border = UI_BORDER(1.0f, t->border), .radius = UI_RADIUS(t->radius_md),
        .clip = true
    });

    ui_response hdr = ui_row_begin(&(ui_box_desc){
        .id = id ? id : title,
        .width = UI_FILL, .height = UI_PX(42.0f),
        .padding = UI_PAD(0.0f, 14.0f), .align = UI_ALIGN_CENTER,
        .justify = UI_JUSTIFY_BETWEEN,
        .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
        .hover = { .bg = t->bg_hover },
        .accessible_role = UI_A11Y_ROLE_BUTTON,
        .accessible_name = title,
        .accessible_state = *open ? UI_A11Y_STATE_EXPANDED : 0u
    });
    ui_text_opt(&(ui_text_desc){
        .text = title, .size = t->font_size_base, .weight = UI_WEIGHT_MEDIUM, .wrap = UI_WRAP_NONE
    });
    ui_icon(*open ? UI_ICON_CHEVRON_UP : UI_ICON_CHEVRON_DOWN, 15.0f, t->text_muted);
    ui_box_end();

    if (hdr.clicked) *open = !(*open);
    ui_accessibility_set(ctx, hdr.id, (ui_accessible_semantics){
        .role = UI_A11Y_ROLE_BUTTON, .name = title,
        .state = *open ? UI_A11Y_STATE_EXPANDED : 0u
    });

    if (*open) {
        ui_divider();
        ui_col_begin(&(ui_box_desc){
            .width = UI_FILL, .padding = UI_PAD(12.0f, 14.0f), .gap = 8.0f, .bg = t->bg_surface
        });
        return true;
    }

    ui_box_end();
    return false;
}

void ui_accordion_end(void) {
    ui_box_end(); /* body */
    ui_box_end(); /* accordion container */
}

bool ui_tree_node(const char *id, const char *label, ui_icon_id icon,
                  int depth, bool is_leaf, bool *open, bool selected) {
    ui_ctx *ctx = vl_ctx();
    const ui_theme *t = ui_get_theme();
    if (!ctx) return false;
    float indent = 8.0f + (float)vl_maxi(0, depth) * 16.0f;

    ui_response r = ui_row_begin(&(ui_box_desc){
        .id = id ? id : label,
        .width = UI_FILL, .height = UI_PX(30.0f),
        .padding = UI_PAD4(0.0f, 8.0f, 0.0f, indent),
        .gap = 6.0f, .align = UI_ALIGN_CENTER,
        .bg = selected ? t->accent_soft : UI_COLOR_NONE,
        .radius = UI_RADIUS(t->radius_sm),
        .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
        .hover = { .bg = selected ? t->accent_soft : t->bg_hover },
        .accessible_role = UI_A11Y_ROLE_TREE_ITEM,
        .accessible_name = label,
        .accessible_state = (selected ? UI_A11Y_STATE_SELECTED : 0u) |
                            ((!is_leaf && open && *open) ? UI_A11Y_STATE_EXPANDED : 0u)
    });

    if (!is_leaf && open) {
        ui_icon(*open ? UI_ICON_CHEVRON_DOWN : UI_ICON_CHEVRON_RIGHT, 13.0f, t->text_muted);
    } else {
        ui_gap_box(13.0f);
    }
    if (icon != UI_ICON_NONE) {
        ui_icon(icon, 14.5f, selected ? t->accent : (is_leaf ? t->text_muted : t->warning));
    }
    ui_text_opt(&(ui_text_desc){
        .text = label, .size = t->font_size_sm + 0.5f,
        .weight = selected ? UI_WEIGHT_MEDIUM : UI_WEIGHT_REGULAR,
        .color = selected ? t->accent : t->text_primary,
        .wrap = UI_WRAP_ELLIPSIS, .width = UI_FILL
    });
    ui_box_end();

    if (r.clicked && !is_leaf && open) {
        *open = !(*open);
    }
    ui_accessibility_set(ctx, r.id, (ui_accessible_semantics){
        .role = UI_A11Y_ROLE_TREE_ITEM,
        .name = label,
        .state = (selected ? UI_A11Y_STATE_SELECTED : 0u) |
                 ((!is_leaf && open && *open) ? UI_A11Y_STATE_EXPANDED : 0u)
    });
    return r.clicked;
}

/* ============================================================================
 * 9. PROGRESS BAR, RADIAL GAUGE, SPINNER & ALERT BANNER
 * ========================================================================= */

void ui_progress(const char *id, float value_01, float height, ui_color color) {
    const ui_theme *t = ui_get_theme();
    float v = vl_clampf(value_01, 0.0f, 1.0f);
    float anim = id ? ui_animate(id, v, 0.28f) : v;
    float h = height > 0.0f ? height : 8.0f;
    ui_color c = color.a > 0 ? color : t->accent;

    UI_ROW(.id = id, .width = UI_FILL, .height = UI_PX(h), .bg = t->bg_subtle,
           .border = UI_BORDER(1.0f, t->border_subtle),
           .radius = UI_RADIUS_FULL, .clip = true,
           .accessible_role = UI_A11Y_ROLE_PROGRESS,
           .accessible_name = id ? id : "Progress",
           .accessible_value = ui_fmt("%.0f%%", (double)(v * 100.0f)),
           .accessible_value_min = 0.0f, .accessible_value_max = 1.0f,
           .accessible_value_now = v) {
        if (anim > 0.005f) {
            UI_BOX(.width = UI_PCT(anim * 100.0f), .height = UI_FILL,
                   .bg = c, .radius = UI_RADIUS_FULL) {}
        }
    }
}

typedef struct vl_ring_paint {
    float       val;
    float       thick;
    ui_color    col;
    const char *text;
} vl_ring_paint;

static void vl_paint_ring(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_ring_paint *p = (const vl_ring_paint *)data;
    const ui_theme *t = &ctx->theme;
    float cx = node->rect.x + node->rect.w * 0.5f;
    float cy = node->rect.y + node->rect.h * 0.5f;
    float r  = vl_minf(node->rect.w, node->rect.h) * 0.5f - p->thick * 0.5f - 1.0f;
    if (r <= 2.0f) return;

    vl_emit_arc(ctx, cx, cy, r, 0.0f, VL_TAU, p->thick, t->bg_hover, false);
    if (p->val > 0.005f) {
        float a0 = -VL_HALF_PI;
        float a1 = a0 + VL_TAU * vl_clampf(p->val, 0.0f, 1.0f);
        vl_emit_arc(ctx, cx, cy, r, a0, a1, p->thick, p->col, true);
    }
    if (p->text && p->text[0]) {
        float fsz = vl_clampf(node->rect.w * 0.21f, 10.5f, 18.0f);
        size_t len = vl_strlen(p->text);
        ui_vec2 m = vl_measure_text(ctx, p->text, len, UI_FONT_SANS, fsz, UI_WEIGHT_SEMIBOLD);
        vl_emit_text(ctx, cx - m.x * 0.5f, cy - fsz * 0.52f, p->text, (uint32_t)len,
                     UI_FONT_SANS, fsz, UI_WEIGHT_SEMIBOLD, false, t->text_primary);
    }
}

void ui_progress_ring(const char *id, float value_01, float diameter, float thickness,
                      ui_color color, const char *center_text) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    float d = diameter > 16.0f ? diameter : 64.0f;
    float th = thickness > 1.0f ? thickness : 6.0f;
    float v = id ? ui_animate(id, vl_clampf(value_01, 0.0f, 1.0f), 0.32f) : vl_clampf(value_01, 0.0f, 1.0f);

    int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    n->id = id ? vl_id(id) : 0;
    n->debug_id = id;
    n->style.width = UI_PX(d);
    n->style.height = UI_PX(d);
    n->style.no_shrink = true;
    vl_node_set_accessibility(ctx, n, &(ui_accessible_semantics){
        .role = UI_A11Y_ROLE_PROGRESS,
        .name = id ? id : "Progress",
        .value = center_text ? center_text : ui_fmt("%.0f%%", (double)(v * 100.0f)),
        .value_min = 0.0f, .value_max = 1.0f, .value_now = v
    });

    vl_ring_paint *pd = (vl_ring_paint *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 8);
    if (pd) {
        pd->val = v;
        pd->thick = th;
        pd->col = color.a > 0 ? color : ctx->theme.accent;
        pd->text = center_text ? vl_arena_strdup(&ctx->arena, center_text, vl_strlen(center_text)) : NULL;
        n->paint_fn = vl_paint_ring;
        n->paint_data = pd;
    }
}

static void vl_paint_spinner(ui_ctx *ctx, const vl_node *node, void *data) {
    const ui_color *col = (const ui_color *)data;
    float cx = node->rect.x + node->rect.w * 0.5f;
    float cy = node->rect.y + node->rect.h * 0.5f;
    float sw = vl_clampf(node->rect.w * 0.12f, 1.6f, 3.0f);
    float r  = vl_minf(node->rect.w, node->rect.h) * 0.5f - sw;
    float a0 = ctx->accessibility.reduced_motion ? 0.0f : vl_fmodf(ctx->time * 5.8f, VL_TAU);
    vl_emit_arc(ctx, cx, cy, r, 0.0f, VL_TAU, sw, ui_alpha(*col, 0.22f), false);
    vl_emit_arc(ctx, cx, cy, r, a0, a0 + VL_PI * 1.15f, sw, *col, true);
}

void ui_spinner(float size, ui_color color) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    if (size <= 0.0f) size = 18.0f;
    int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    n->style.width = UI_PX(size);
    n->style.height = UI_PX(size);
    n->style.no_shrink = true;
    vl_node_set_accessibility(ctx, n, &(ui_accessible_semantics){
        .role = UI_A11Y_ROLE_STATUS, .name = "Loading", .state = UI_A11Y_STATE_BUSY
    });
    ui_color *c = (ui_color *)vl_arena_alloc(&ctx->arena, sizeof(ui_color), 4);
    if (c) {
        *c = color.a > 0 ? color : ctx->theme.accent;
        n->paint_fn = vl_paint_spinner;
        n->paint_data = c;
    }
}

void ui_alert(ui_variant variant, const char *title, const char *message) {
    const ui_theme *t = ui_get_theme();
    ui_color fg, bg, bd;
    ui_icon_id ic;
    vl_variant_colors(t, variant, &fg, &bg, &bd, &ic);

    UI_ROW(.width = UI_FILL, .padding = UI_PAD(12.0f, 14.0f), .gap = 11.0f,
           .align = UI_ALIGN_START, .bg = bg,
           .border = UI_BORDER(1.0f, bd), .radius = UI_RADIUS(t->radius_md),
           .accessible_role = UI_A11Y_ROLE_STATUS,
           .accessible_name = title,
           .accessible_description = message) {
        UI_BOX(.padding = UI_PAD_TOP(1.5f), .no_shrink = true) {
            ui_icon(ic, 17.0f, fg);
        }
        UI_COL(.width = UI_FILL, .gap = 3.0f) {
            if (title && title[0]) {
                ui_text_opt(&(ui_text_desc){
                    .text = title, .size = t->font_size_base, .weight = UI_WEIGHT_SEMIBOLD,
                    .color = t->text_primary, .line_height = 1.3f
                });
            }
            if (message && message[0]) {
                ui_text_opt(&(ui_text_desc){
                    .text = message, .size = t->font_size_sm + 0.5f,
                    .color = t->text_secondary, .line_height = 1.42f
                });
            }
        }
    }
}

/* ============================================================================
 * 10. TOOLTIP, MODAL DIALOG, TOASTS & COMMAND PALETTE
 * ========================================================================= */

void ui_tooltip(const char *text) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !text || !text[0] || ctx->last_widget_id == 0) return;
    if (ctx->hovered_id != ctx->last_widget_id) return;
    vl_widget_state *ws = vl_state_find(ctx, ctx->last_widget_id);
    if (!ws || !ws->has_rect || ws->hover_timer < 0.24f) return;

    ctx->tooltip_text = vl_arena_strdup(&ctx->arena, text, vl_strlen(text));
    ctx->tooltip_anchor = ws->rect;
    ctx->tooltip_alpha = vl_clampf((ws->hover_timer - 0.24f) / 0.12f, 0.0f, 1.0f);
    ctx->tooltip_owner = ctx->last_widget_id;
}

bool ui_modal_begin(const ui_modal_desc *desc) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !desc || !desc->open || !(*desc->open)) return false;
    const ui_theme *t = &ctx->theme;

    ctx->modal_open_this_frame = true;
    /* Close any floating select that wasn't inside modal? Keep select above if z > modal! */

    if (ctx->key_pressed[UI_KEY_ESCAPE] && ctx->open_popup_id == 0) {
        *desc->open = false;
        return false;
    }

    ui_push_id(desc->id ? desc->id : "modal");
    float anim = ui_animate("_m_anim", 1.0f, 0.18f);

    /* Full-screen backdrop scrim */
    ui_response scrim = ui_row_begin(&(ui_box_desc){
        .id = "_scrim",
        .position = UI_POS_FIXED, .left = 0, .top = 0,
        .width = UI_PX(ctx->viewport_w), .height = UI_PX(ctx->viewport_h),
        .z_index = VL_Z_MODAL_BACKDROP,
        .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
        .padding = UI_PAD_ALL(20.0f),
        .bg = ui_alpha(t->overlay, anim),
        .interactive = true
    });

    /* Dialog surface card */
    float mw = desc->width > 180.0f ? desc->width : 460.0f;
    ui_col_begin(&(ui_box_desc){
        .id = "_dialog",
        .z_index = VL_Z_MODAL,
        .width = UI_PX(vl_minf(mw, ctx->viewport_w - 40.0f)),
        .max_h = ctx->viewport_h - 48.0f,
        .padding = UI_PAD_ALL(24.0f),
        .gap = 16.0f,
        .bg = t->bg_elevated,
        .border = UI_BORDER(1.0f, t->border),
        .radius = UI_RADIUS(t->radius_xl),
        .shadow = t->shadow_xl,
        .translate_y = (1.0f - anim) * 10.0f,
        .interactive = true,
        .accessible_role = UI_A11Y_ROLE_DIALOG,
        .accessible_name = desc->title ? desc->title : "Dialog",
        .accessible_description = desc->subtitle
    });

    if (desc->title && desc->title[0]) {
        UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_START, .gap = 12.0f) {
            UI_COL(.width = UI_FILL, .gap = 4.0f) {
                ui_h3(desc->title);
                if (desc->subtitle && desc->subtitle[0]) ui_text_muted(desc->subtitle);
            }
            if (ui_icon_button("_close", UI_ICON_X, UI_BTN_GHOST, NULL)) {
                *desc->open = false;
            }
        }
    }

    /* Clicking directly on the backdrop (not the dialog) dismisses modal */
    if (scrim.clicked) {
        *desc->open = false;
    }

    return true;
}

void ui_modal_end(void) {
    ui_box_end(); /* dialog */
    ui_box_end(); /* scrim */
    ui_pop_id();
}

void ui_toast(ui_variant variant, const char *title, const char *message) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;

    /* Shift older toasts down so slot 0 is newest */
    for (int i = VL_MAX_TOASTS - 1; i > 0; i--) {
        ctx->toasts[i] = ctx->toasts[i - 1];
    }
    vl_toast_item *ti = &ctx->toasts[0];
    vl_memset(ti, 0, sizeof(*ti));
    ti->active = true;
    ti->variant = variant;
    vl_strncpy(ti->title, title ? title : "", sizeof(ti->title));
    vl_strncpy(ti->message, message ? message : "", sizeof(ti->message));
    ti->age = 0.0f;
    ti->duration = 4.2f;
    ti->slide_t = 0.0f;
}

int ui_command_palette(const char *id, bool *open, const ui_cmd_action *actions, int count) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !open) return -1;

    /* Global Ctrl+K / Cmd+K shortcut */
    if ((ctx->mods & (UI_MOD_CTRL | UI_MOD_SUPER)) && ctx->key_pressed[UI_KEY_K]) {
        *open = !(*open);
        if (*open) {
            ctx->focused_id = 0; /* Let palette input grab auto_focus */
        }
    }
    if (!(*open)) return -1;

    /* Persistent search query kept inside context per palette session */
    static char query[128];
    static bool was_open = false;
    if (!was_open) {
        query[0] = '\0';
        ctx->focused_id = 0;
        was_open = true;
    }

    if (ctx->key_pressed[UI_KEY_ESCAPE]) {
        *open = false;
        was_open = false;
        ctx->focused_id = 0;
        ctx->textedit.active_id = 0;
        return -1;
    }

    /* Filter matching actions */
    int matches[64];
    int mcount = 0;
    for (int i = 0; i < count && mcount < 64; i++) {
        if (vl_str_icontains(actions[i].label, query) ||
            vl_str_icontains(actions[i].category, query)) {
            matches[mcount++] = i;
        }
    }

    const ui_theme *t = &ctx->theme;
    int triggered = -1;

    UI_ID_SCOPE(id ? id : "cmd_palette") {
        vl_widget_state *ps = vl_state_get(ctx, vl_id("_pstate"), true);
        int hi = ps ? ps->highlight_idx : 0;
        if (mcount > 0) {
            if (ctx->key_pressed[UI_KEY_DOWN]) {
                ctx->arrow_key_consumed = true;
                hi = (hi + 1) % mcount;
            }
            if (ctx->key_pressed[UI_KEY_UP]) {
                ctx->arrow_key_consumed = true;
                hi = (hi - 1 + mcount) % mcount;
            }
            hi = vl_clampi(hi, 0, mcount - 1);
            if (ctx->key_pressed[UI_KEY_ENTER]) {
                triggered = matches[hi];
            }
        } else {
            hi = 0;
        }
        if (ps) ps->highlight_idx = hi;

        float pw = vl_minf(540.0f, ctx->viewport_w - 32.0f);
        float px = (ctx->viewport_w - pw) * 0.5f;
        float py = vl_maxf(40.0f, ctx->viewport_h * 0.14f);

        ui_response scrim = ui_box_begin(&(ui_box_desc){
            .id = "_cmd_scrim",
            .position = UI_POS_FIXED, .left = 0, .top = 0,
            .width = UI_PX(ctx->viewport_w), .height = UI_PX(ctx->viewport_h),
            .z_index = VL_Z_CMD_BACKDROP,
            .bg = t->overlay, .interactive = true
        });
        ui_box_end();

        UI_COL(.id = "_cmd_card",
               .position = UI_POS_FIXED, .left = px, .top = py,
               .z_index = VL_Z_CMD_PALETTE,
               .width = UI_PX(pw), .bg = t->bg_elevated,
               .border = UI_BORDER(1.0f, t->border),
               .radius = UI_RADIUS(t->radius_xl),
               .shadow = t->shadow_xl, .clip = true, .interactive = true) {

            UI_ROW(.width = UI_FILL, .padding = UI_PAD(10.0f, 14.0f), .gap = 10.0f,
                   .align = UI_ALIGN_CENTER, .border = UI_BORDER_BOTTOM(1.0f, t->border)) {
                ui_input_opt(&(ui_input_desc){
                    .id = "_cmd_q", .buf = query, .cap = sizeof(query),
                    .placeholder = "Type a command or jump to page...",
                    .icon = UI_ICON_SEARCH, .clearable = true, .auto_focus = true
                });
                ui_kbd("ESC");
            }

            UI_SCROLL("_cmd_list", .width = UI_FILL, .height = UI_PX(vl_minf(280.0f, vl_maxf(64.0f, (float)mcount * 40.0f + 14.0f))),
                      .padding = UI_PAD_ALL(7.0f), .gap = 2.0f) {
                if (mcount == 0) {
                    UI_ROW(.width = UI_FILL, .height = UI_PX(50.0f),
                           .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER) {
                        ui_text_muted("No matching commands found.");
                    }
                }
                for (int m = 0; m < mcount; m++) {
                    int ai = matches[m];
                    bool is_hi = (m == hi);
                    UI_ID_INDEX(ai) {
                        ui_response row = ui_row_begin(&(ui_box_desc){
                            .id = "_act", .width = UI_FILL, .height = UI_PX(38.0f),
                            .padding = UI_PAD(0.0f, 11.0f), .gap = 10.0f,
                            .align = UI_ALIGN_CENTER,
                            .bg = is_hi ? t->accent_soft : UI_COLOR_NONE,
                            .radius = UI_RADIUS(t->radius_md),
                            .interactive = true, .cursor = UI_CURSOR_POINTER
                        });
                        if (actions[ai].icon != UI_ICON_NONE) {
                            ui_icon(actions[ai].icon, 16.0f, is_hi ? t->accent : t->text_muted);
                        }
                        ui_text_opt(&(ui_text_desc){
                            .text = actions[ai].label, .size = t->font_size_base,
                            .weight = is_hi ? UI_WEIGHT_MEDIUM : UI_WEIGHT_REGULAR,
                            .color = t->text_primary, .wrap = UI_WRAP_ELLIPSIS, .width = UI_FILL
                        });
                        if (actions[ai].category && actions[ai].category[0]) {
                            ui_text_small(actions[ai].category, t->text_muted);
                        }
                        if (actions[ai].shortcut && actions[ai].shortcut[0]) {
                            ui_kbd(actions[ai].shortcut);
                        }
                        ui_box_end();

                        if (row.hovered && ps) ps->highlight_idx = m;
                        if (row.clicked) triggered = ai;
                    }
                }
            }
        }

        if (scrim.clicked || triggered >= 0) {
            *open = false;
            was_open = false;
            ctx->focused_id = 0;
            ctx->textedit.active_id = 0;
        }
    }
    return triggered;
}

/* Emit stacked toast notifications & floating tooltips at end of frame */
void vl_overlays_emit(ui_ctx *ctx) {
    const ui_theme *t = &ctx->theme;

    /* 1. Stacked bottom-right Toast notifications */
    int active_toasts = 0;
    for (int i = 0; i < VL_MAX_TOASTS; i++) {
        vl_toast_item *ti = &ctx->toasts[i];
        if (!ti->active) continue;
        ti->age += ctx->dt;
        if (ti->age >= ti->duration) {
            ti->active = false;
            continue;
        }
        active_toasts++;
    }

    if (active_toasts > 0) {
        UI_ID_SCOPE("_vl_toasts") {
            UI_COL(.position = UI_POS_FIXED, .right = 20.0f, .bottom = 20.0f,
                   .has_right = true, .has_bottom = true,
                   .z_index = VL_Z_TOAST,
                   .width = UI_PX(vl_minf(340.0f, ctx->viewport_w - 40.0f)),
                   .gap = 10.0f) {
                for (int i = VL_MAX_TOASTS - 1; i >= 0; i--) {
                    vl_toast_item *ti = &ctx->toasts[i];
                    if (!ti->active) continue;
                    ti->slide_t = vl_smooth_damp(ti->slide_t, 1.0f, ctx->dt, 14.0f);
                    float rem_t = vl_clampf((ti->duration - ti->age) / 0.30f, 0.0f, 1.0f);
                    float alpha = vl_minf(ti->slide_t, rem_t);
                    float life = 1.0f - vl_clampf(ti->age / ti->duration, 0.0f, 1.0f);

                    ui_color fg, bg, bd;
                    ui_icon_id ic;
                    vl_variant_colors(t, ti->variant, &fg, &bg, &bd, &ic);

                    UI_ID_INDEX(i) {
                        UI_COL(.width = UI_FILL, .bg = t->bg_elevated,
                               .border = UI_BORDER(1.0f, t->border),
                               .radius = UI_RADIUS(t->radius_lg), .shadow = t->shadow_lg,
                               .translate_x = (1.0f - ti->slide_t) * 32.0f,
                               .opacity = alpha, .has_opacity = true,
                               .clip = true, .interactive = true) {
                            UI_ROW(.width = UI_FILL, .padding = UI_PAD(12.0f, 14.0f),
                                   .gap = 10.0f, .align = UI_ALIGN_START) {
                                UI_BOX(.padding = UI_PAD_TOP(1.5f), .no_shrink = true) {
                                    ui_icon(ic, 17.0f, fg);
                                }
                                UI_COL(.width = UI_FILL, .gap = 2.5f) {
                                    ui_text_opt(&(ui_text_desc){
                                        .text = ti->title, .size = t->font_size_base,
                                        .weight = UI_WEIGHT_SEMIBOLD, .color = t->text_primary
                                    });
                                    if (ti->message[0]) {
                                        ui_text_opt(&(ui_text_desc){
                                            .text = ti->message, .size = t->font_size_sm,
                                            .color = t->text_muted
                                        });
                                    }
                                }
                                if (ui_icon_button("_tx", UI_ICON_X, UI_BTN_GHOST, NULL)) {
                                    ti->active = false;
                                }
                            }
                            UI_BOX(.width = UI_PCT(life * 100.0f), .height = UI_PX(2.5f), .bg = fg) {}
                        }
                    }
                }
            }
        }
    }

    /* 2. Floating Tooltip */
    if (ctx->tooltip_text && ctx->tooltip_text[0] && !ctx->inspector) {
        size_t len = vl_strlen(ctx->tooltip_text);
        ui_vec2 tm = vl_measure_text(ctx, ctx->tooltip_text, len,
                                     UI_FONT_SANS, t->font_size_xs + 0.5f, UI_WEIGHT_MEDIUM);
        float tw = tm.x + 18.0f;
        float th = 27.0f;
        float tx = ctx->tooltip_anchor.x + (ctx->tooltip_anchor.w - tw) * 0.5f;
        tx = vl_clampf(tx, 8.0f, vl_maxf(8.0f, ctx->viewport_w - tw - 8.0f));
        float ty = ctx->tooltip_anchor.y - th - 6.0f;
        if (ty < 8.0f) ty = ctx->tooltip_anchor.y + ctx->tooltip_anchor.h + 6.0f;

        UI_ROW(.position = UI_POS_FIXED, .left = tx, .top = ty,
               .z_index = VL_Z_TOOLTIP,
               .padding = UI_PAD(5.5f, 9.0f),
               .bg = t->tooltip_bg, .radius = UI_RADIUS(t->radius_sm),
               .shadow = t->shadow_md,
               .opacity = ctx->tooltip_alpha, .has_opacity = true) {
            ui_text_opt(&(ui_text_desc){
                .text = ctx->tooltip_text, .size = t->font_size_xs + 0.5f,
                .weight = UI_WEIGHT_MEDIUM, .color = t->tooltip_text,
                .line_height = 1.2f, .wrap = UI_WRAP_NONE
            });
        }
    }
}

/* ============================================================================
 * 11. STRUCTURED SORTABLE DATA TABLE
 * ========================================================================= */

void ui_table_begin(const char *id, const ui_table_col *cols, int col_count) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !cols || col_count <= 0) return;
    const ui_theme *t = &ctx->theme;

    ctx->table.active = true;
    ctx->table.id = vl_id(id ? id : "table");
    ctx->table.col_count = vl_mini(col_count, VL_MAX_TABLE_COLS);
    for (int i = 0; i < ctx->table.col_count; i++) ctx->table.cols[i] = cols[i];
    ctx->table.cur_row = 0;

    ui_push_id(id ? id : "table");
    ui_col_begin(&(ui_box_desc){
        .width = UI_FILL, .bg = t->bg_surface,
        .border = UI_BORDER(1.0f, t->border),
        .radius = UI_RADIUS(t->radius_lg),
        .shadow = t->shadow_xs,
        .clip = true,
        .accessible_role = UI_A11Y_ROLE_TABLE,
        .accessible_name = id ? id : "Table"
    });
}

bool ui_table_header(int *sort_col, bool *sort_asc) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !ctx->table.active) return false;
    const ui_theme *t = &ctx->theme;
    bool changed = false;

    UI_ROW(.width = UI_FILL, .height = UI_PX(40.0f), .bg = t->bg_subtle,
           .border = UI_BORDER_BOTTOM(1.0f, t->border), .align = UI_ALIGN_CENTER,
           .accessible_role = UI_A11Y_ROLE_ROW, .accessible_name = "Column headers") {
        for (int i = 0; i < ctx->table.col_count; i++) {
            const ui_table_col *c = &ctx->table.cols[i];
            bool can_sort = c->sortable && sort_col && sort_asc;
            bool is_sorted = can_sort && (*sort_col == i);
            ui_justify just = (c->align == UI_ALIGN_END) ? UI_JUSTIFY_END :
                              (c->align == UI_ALIGN_CENTER ? UI_JUSTIFY_CENTER : UI_JUSTIFY_START);

            UI_ID_INDEX(i) {
                ui_response hr = ui_row_begin(&(ui_box_desc){
                    .id = "_th", .width = c->width, .height = UI_FILL,
                    .padding = UI_PAD(0.0f, 14.0f), .gap = 5.0f,
                    .align = UI_ALIGN_CENTER, .justify = just,
                    .interactive = can_sort, .focusable = can_sort,
                    .cursor = can_sort ? UI_CURSOR_POINTER : UI_CURSOR_DEFAULT,
                    .hover = { .bg = can_sort ? t->bg_hover : UI_COLOR_NONE },
                    .accessible_role = UI_A11Y_ROLE_COLUMN_HEADER,
                    .accessible_name = c->title,
                    .accessible_value = is_sorted ? (*sort_asc ? "ascending" : "descending") : NULL,
                    .accessible_state = is_sorted ? UI_A11Y_STATE_SELECTED : 0u
                });
                if (c->title && c->title[0]) {
                    ui_text_opt(&(ui_text_desc){
                        .text = c->title, .size = t->font_size_xs + 0.5f,
                        .weight = UI_WEIGHT_SEMIBOLD,
                        .color = is_sorted ? t->text_primary : t->text_muted,
                        .line_height = 1.2f, .wrap = UI_WRAP_NONE
                    });
                }
                if (is_sorted) {
                    ui_icon(*sort_asc ? UI_ICON_CHEVRON_UP : UI_ICON_CHEVRON_DOWN, 13.0f, t->accent);
                }
                ui_box_end();

                if (hr.clicked && can_sort) {
                    if (*sort_col == i) *sort_asc = !(*sort_asc);
                    else { *sort_col = i; *sort_asc = true; }
                    changed = true;
                    ui_accessibility_set(ctx, hr.id, (ui_accessible_semantics){
                        .role = UI_A11Y_ROLE_COLUMN_HEADER, .name = c->title,
                        .value = *sort_asc ? "ascending" : "descending",
                        .state = UI_A11Y_STATE_SELECTED
                    });
                }
            }
        }
    }
    if (changed) ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 0.45f);
    return changed;
}

bool ui_table_row_begin(int row_index, bool selected) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !ctx->table.active) return false;
    const ui_theme *t = &ctx->theme;

    ctx->table.cur_row = row_index;
    ctx->table.row_selected = selected;
    ui_push_id_int(row_index);

    ui_response r = ui_row_begin(&(ui_box_desc){
        .id = "_tr", .width = UI_FILL, .min_h = 48.0f,
        .align = UI_ALIGN_CENTER,
        .bg = selected ? t->accent_soft : UI_COLOR_NONE,
        .border = UI_BORDER_BOTTOM(1.0f, t->border_subtle),
        .interactive = true,
        .hover = { .bg = selected ? t->accent_soft : ui_alpha(t->bg_hover, 0.65f) },
        .accessible_role = UI_A11Y_ROLE_ROW,
        .accessible_name = ui_fmt("Row %d", row_index),
        .accessible_state = selected ? UI_A11Y_STATE_SELECTED : 0u
    });
    ctx->table.row_hovered = r.hovered;
    return r.clicked;
}

void ui_table_cell_begin(int col_index) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !ctx->table.active) return;
    int ci = vl_clampi(col_index, 0, ctx->table.col_count - 1);
    const ui_table_col *c = &ctx->table.cols[ci];
    ui_justify just = (c->align == UI_ALIGN_END) ? UI_JUSTIFY_END :
                      (c->align == UI_ALIGN_CENTER ? UI_JUSTIFY_CENTER : UI_JUSTIFY_START);

    ui_row_begin(&(ui_box_desc){
        .width = c->width, .padding = UI_PAD(8.0f, 14.0f),
        .gap = 8.0f, .align = UI_ALIGN_CENTER, .justify = just,
        .clip = true,
        .accessible_role = UI_A11Y_ROLE_CELL,
        .accessible_name = c->title
    });
}

void ui_table_cell_end(void) {
    ui_box_end();
}

void ui_table_row_end(void) {
    ui_box_end();
    ui_pop_id();
}

void ui_table_end(void) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !ctx->table.active) return;
    ctx->table.active = false;
    ui_box_end();
    ui_pop_id();
}

/* ============================================================================
 * 12. IMAGES, SPRITE ATLAS WIDGETS, NINE-SLICE PANELS & OS DROP ZONES
 * ========================================================================= */

typedef struct vl_image_paint {
    ui_image_id   image;
    ui_object_fit fit;
    ui_uv_rect    uv;
    ui_corners    radius;
    ui_color      tint;
    ui_9slice     nine;
    bool          is_9slice;
} vl_image_paint;

static void vl_paint_image_node(ui_ctx *ctx, const vl_node *n, void *data) {
    const vl_image_paint *p = (const vl_image_paint *)data;
    if (!ctx || !n || !p || p->image == 0) return;
    ui_image_info_t info;
    if (!ui_image_info(ctx, p->image, &info)) return;

    ui_rect box = n->rect;
    if (box.w <= 0.5f || box.h <= 0.5f) return;

    if (p->is_9slice) {
        vl_emit_image(ctx, p->image, box, p->uv, p->radius, p->tint, &p->nine);
        return;
    }

    ui_uv_rect uv = p->uv;
    if (uv.u1 <= uv.u0 && uv.v1 <= uv.v0) uv = UI_UV_FULL;
    float src_w = vl_maxf(1.0f, (float)info.width  * (uv.u1 - uv.u0));
    float src_h = vl_maxf(1.0f, (float)info.height * (uv.v1 - uv.v0));

    ui_rect dst = box;
    ui_uv_rect out_uv = uv;
    bool need_clip = false;

    switch (p->fit) {
        case UI_FIT_FILL:
            break;
        case UI_FIT_CONTAIN:
        case UI_FIT_SCALE_DOWN: {
            float sc = vl_minf(box.w / src_w, box.h / src_h);
            if (p->fit == UI_FIT_SCALE_DOWN && sc > 1.0f) sc = 1.0f;
            float dw = src_w * sc, dh = src_h * sc;
            dst = (ui_rect){ box.x + (box.w - dw) * 0.5f, box.y + (box.h - dh) * 0.5f, dw, dh };
            break;
        }
        case UI_FIT_COVER: {
            /* Adjust UV sub-rect to crop symmetrically around center — zero overdraw! */
            float box_ar = box.w / box.h;
            float src_ar = src_w / src_h;
            if (box_ar > src_ar) {
                /* Box wider than image: crop top/bottom UVs */
                float keep = src_ar / box_ar;
                float dv = (uv.v1 - uv.v0) * (1.0f - keep) * 0.5f;
                out_uv.v0 += dv; out_uv.v1 -= dv;
            } else if (src_ar > box_ar) {
                /* Box taller than image: crop left/right UVs */
                float keep = box_ar / src_ar;
                float du = (uv.u1 - uv.u0) * (1.0f - keep) * 0.5f;
                out_uv.u0 += du; out_uv.u1 -= du;
            }
            break;
        }
        case UI_FIT_NONE: {
            dst = (ui_rect){ box.x + (box.w - src_w) * 0.5f, box.y + (box.h - src_h) * 0.5f, src_w, src_h };
            need_clip = (src_w > box.w || src_h > box.h);
            break;
        }
    }

    if (need_clip) vl_emit_clip_push(ctx, box, p->radius);
    vl_emit_image(ctx, p->image, dst, out_uv, p->radius, p->tint, NULL);
    if (need_clip) vl_emit_clip_pop(ctx);
}

ui_response ui_image_opt(const ui_image_desc *desc) {
    ui_response empty; vl_memset(&empty, 0, sizeof(empty));
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !desc || desc->image == 0) return empty;

    ui_image_info_t info;
    if (!ui_image_info(ctx, desc->image, &info)) return empty;

    ui_uv_rect uv = desc->uv;
    if (uv.u1 <= uv.u0 && uv.v1 <= uv.v0) uv = UI_UV_FULL;
    float nat_w = vl_maxf(1.0f, (float)info.width  * (uv.u1 - uv.u0));
    float nat_h = vl_maxf(1.0f, (float)info.height * (uv.v1 - uv.v0));

    ui_size w = desc->width;
    ui_size h = desc->height;
    float ar  = desc->aspect_ratio;
    if (w.kind == UI_SIZE_FIT && w.value == 0.0f && h.kind == UI_SIZE_FIT && h.value == 0.0f) {
        w = UI_PX(nat_w);
        h = UI_PX(nat_h);
    } else if (ar <= 0.0f && (w.kind == UI_SIZE_FIT || h.kind == UI_SIZE_FIT)) {
        ar = nat_w / nat_h;
    }

    vl_image_paint *pd = (vl_image_paint *)vl_arena_alloc(&ctx->arena, sizeof(vl_image_paint), 4);
    if (!pd) return empty;
    pd->image     = desc->image;
    pd->fit       = desc->fit;
    pd->uv        = uv;
    pd->radius    = desc->radius;
    pd->tint      = (desc->tint.r || desc->tint.g || desc->tint.b || desc->tint.a) ? desc->tint : UI_COLOR_WHITE;
    pd->is_9slice = false;

    ui_response res = ui_box_begin(&(ui_box_desc){
        .id           = desc->id,
        .width        = w,
        .height       = h,
        .aspect_ratio = ar,
        .radius       = desc->radius,
        .border       = desc->border,
        .shadow       = desc->shadow,
        .blend_mode   = desc->blend_mode,
        .rotate_deg   = desc->rotate_deg,
        .scale        = desc->scale,
        .interactive  = (desc->id != NULL || desc->tooltip != NULL),
        .accessible_role = UI_A11Y_ROLE_IMAGE,
        .accessible_name = desc->alt,
        .accessible_description = desc->tooltip
    });
    int32_t idx = ctx->parent_stack[ctx->parent_top - 1];
    ctx->nodes[idx].paint_fn   = vl_paint_image_node;
    ctx->nodes[idx].paint_data = pd;
    ui_box_end();
    ctx->last_node = idx;
    if (desc->tooltip) ui_tooltip(desc->tooltip);
    return res;
}

ui_response ui_image(ui_image_id image, ui_size width, ui_size height, ui_object_fit fit) {
    return ui_image_opt(&(ui_image_desc){
        .image = image, .width = width, .height = height, .fit = fit
    });
}

ui_response ui_image_9slice(ui_image_id image, ui_9slice nine, ui_size width, ui_size height, ui_color tint) {
    ui_response empty; vl_memset(&empty, 0, sizeof(empty));
    ui_ctx *ctx = vl_ctx();
    if (!ctx || image == 0) return empty;
    vl_image_paint *pd = (vl_image_paint *)vl_arena_alloc(&ctx->arena, sizeof(vl_image_paint), 4);
    if (!pd) return empty;
    pd->image     = image;
    pd->uv        = UI_UV_FULL;
    pd->tint      = (tint.r || tint.g || tint.b || tint.a) ? tint : UI_COLOR_WHITE;
    pd->nine      = nine;
    pd->is_9slice = true;

    ui_response res = ui_box_begin(&(ui_box_desc){ .width = width, .height = height });
    int32_t idx = ctx->parent_stack[ctx->parent_top - 1];
    ctx->nodes[idx].paint_fn   = vl_paint_image_node;
    ctx->nodes[idx].paint_data = pd;
    ui_box_end();
    return res;
}

#ifndef VELLUM_FREESTANDING
ui_response ui_sprite(const ui_atlas *atlas, ui_sprite_id sprite, ui_size width, ui_size height, ui_color tint) {
    ui_response empty; vl_memset(&empty, 0, sizeof(empty));
    if (!atlas || sprite < 0) return empty;
    ui_image_id img = ui_atlas_image(atlas);
    ui_uv_rect  uv  = ui_atlas_uv(atlas, sprite);
    ui_vec2     sz  = ui_atlas_sprite_size(atlas, sprite);
    if (width.kind == UI_SIZE_FIT && width.value == 0.0f)   width  = UI_PX(sz.x);
    if (height.kind == UI_SIZE_FIT && height.value == 0.0f) height = UI_PX(sz.y);
    return ui_image_opt(&(ui_image_desc){
        .image = img, .width = width, .height = height,
        .uv = uv, .fit = UI_FIT_FILL, .tint = tint
    });
}
#endif

int ui_drop_zone(const char *id, ui_size width, ui_size height,
                 const char *title, const char *subtitle, const char *const **out_files) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) { if (out_files) *out_files = NULL; return 0; }
    const ui_theme *t = &ctx->theme;

    ui_rect prev = ui_lookup_rect_str(id ? id : "drop_zone");
    bool drag_over = ctx->drag_hovering && vl_rect_contains(prev, ctx->drag_pos.x, ctx->drag_pos.y);
    float phase = (drag_over && !ctx->accessibility.reduced_motion) ? (-ctx->time * 36.0f) : 0.0f;

    ui_response r = ui_col_begin(&(ui_box_desc){
        .id          = id ? id : "drop_zone",
        .width       = width,
        .height      = height,
        .padding     = UI_PAD_ALL(16.0f),
        .gap         = 5.0f,
        .align       = UI_ALIGN_CENTER,
        .justify     = UI_JUSTIFY_CENTER,
        .bg          = drag_over ? t->accent_soft : ui_alpha(t->bg_subtle, 0.65f),
        .border      = UI_BORDER(1.5f, drag_over ? t->accent : t->border_strong),
        .border_dash = UI_DASH(7.0f, 5.0f, phase),
        .radius      = UI_RADIUS(t->radius_lg),
        .interactive = true,
        .cursor      = UI_CURSOR_POINTER,
        .transition  = 0.14f,
        .hover       = { .bg = ui_alpha(t->accent_soft, 0.55f), .border_color = t->accent },
        .accessible_role = UI_A11Y_ROLE_GROUP,
        .accessible_name = title ? title : "File drop target",
        .accessible_description = subtitle
    });
    ui_icon(UI_ICON_UPLOAD, 22.0f, drag_over ? t->accent : t->text_muted);
    if (title && title[0]) {
        ui_text_ex(title, .size = t->font_size_sm, .weight = UI_WEIGHT_SEMIBOLD,
                   .color = drag_over ? t->accent : t->text_primary);
    }
    if (subtitle && subtitle[0]) {
        ui_text_ex(subtitle, .size = t->font_size_xs, .color = t->text_muted);
    }
    ui_box_end();

    int n = 0;
    const char *const *files = ui_dropped_files_in_rect(r.rect, &n);
    if (out_files) *out_files = files;
    return n;
}
/* ---- End src/vl_widgets.c ---- */


/* ---- Begin src/vl_charts.c ---- */
/*
 * vl_charts.c — Custom 2D Vector Canvas & Interactive Data-Viz Suite
 */

/* ============================================================================
 * 1. USER 2D VECTOR CANVAS API
 * ========================================================================= */

static void vl_canvas_record(ui_ctx *ctx, const ui_cmd *cmd) {
    if (!ctx || ctx->active_canvas_node < 0) return;
    vl_node *n = &ctx->nodes[ctx->active_canvas_node];
    vl_canvas_op *op = (vl_canvas_op *)vl_arena_alloc(&ctx->arena, sizeof(*op), 8);
    if (!op) return;
    op->cmd = *cmd;
    op->next = NULL;
    if (!n->canvas_tail) {
        n->canvas_head = n->canvas_tail = op;
    } else {
        n->canvas_tail->next = op;
        n->canvas_tail = op;
    }
}

ui_canvas ui_canvas_begin_ex(const char *id, ui_size width, ui_size height, bool clip, ui_cursor cursor) {
    ui_canvas cv;
    vl_memset(&cv, 0, sizeof(cv));
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return cv;

    ui_id cid = vl_id(id ? id : "canvas");
    ui_response r = vl_interact(ctx, cid, false, false, 0.16f);
    vl_widget_state *ws = vl_state_get(ctx, cid, true);

    int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
    if (idx < 0) return cv;
    vl_node *n = &ctx->nodes[idx];
    n->id = cid;
    n->debug_id = (ctx->inspector && id) ? vl_arena_strdup(&ctx->arena, id, vl_strlen(id)) : NULL;
    n->state = ws;
    n->interactive = true;
    n->cursor = cursor;
    n->style.width = width;
    n->style.height = height;
    n->style.clip = clip;

    ui_rect rc = r.rect;
    if (rc.w <= 0.0f && width.kind == UI_SIZE_PX)  rc.w = width.value;
    if (rc.h <= 0.0f && height.kind == UI_SIZE_PX) rc.h = height.value;
    /* Local (0,0)..(w,h) coordinate space — auto-translated to resolved n->rect! */
    n->canvas_origin = (ui_vec2){ 0.0f, 0.0f };

    ctx->active_canvas_node = idx;

    cv.id       = cid;
    cv.rect     = rc;
    cv.mouse    = ctx->mouse;
    cv.hovered  = r.hovered;
    cv.held     = r.held;
    cv.pressed  = r.pressed;
    cv.clicked  = r.clicked;
    cv.hover_t  = r.hover_t;
    cv.active_t = r.active_t;
    return cv;
}

ui_canvas ui_canvas_begin(const char *id, ui_size width, ui_size height) {
    ui_canvas cv = ui_canvas_begin_ex(id, width, height, true, UI_CURSOR_AUTO);
    ui_ctx *ctx = vl_ctx();
    if (ctx && ctx->active_canvas_node >= 0) {
        /* Screen-space coordinates (cv.rect.x, cv.rect.y) */
        ctx->nodes[ctx->active_canvas_node].canvas_origin = (ui_vec2){ cv.rect.x, cv.rect.y };
    }
    return cv;
}

void ui_canvas_end(void) {
    ui_ctx *ctx = vl_ctx();
    if (ctx) ctx->active_canvas_node = -1;
}

void ui_canvas_rect(ui_rect rect, ui_corners radius, ui_color color) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || color.a == 0) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_RECT; c.rect = rect; c.radius = radius; c.color = color;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_rect_grad(ui_rect rect, ui_corners radius, ui_gradient grad) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || grad.type == UI_GRAD_NONE) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_RECT; c.rect = rect; c.radius = radius;
    c.color = grad.stops[0].color;
    c.u.rect_fill.gradient = grad;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_border_dashed(ui_rect rect, ui_corners radius, float width, ui_color color, ui_dash dash) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || color.a == 0 || width <= 0.0f) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_BORDER; c.rect = rect; c.radius = radius;
    c.color = color; c.u.border.border = UI_BORDER(width, color);
    c.u.border.dash = dash;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_border(ui_rect rect, ui_corners radius, float width, ui_color color) {
    ui_canvas_border_dashed(rect, radius, width, color, UI_DASH_NONE);
}

void ui_canvas_line_dashed(float x0, float y0, float x1, float y1, float width, ui_color color, ui_dash dash) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || color.a == 0 || width <= 0.0f) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_LINE; c.color = color;
    c.u.line.x0 = x0; c.u.line.y0 = y0; c.u.line.x1 = x1; c.u.line.y1 = y1;
    c.u.line.width = width; c.u.line.cap = UI_CAP_ROUND; c.u.line.dash = dash;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_line(float x0, float y0, float x1, float y1, float width, ui_color color) {
    ui_canvas_line_dashed(x0, y0, x1, y1, width, color, UI_DASH_NONE);
}

void ui_canvas_circle(float cx, float cy, float r, ui_color fill, float stroke_w, ui_color stroke) {
    if (fill.a > 0) ui_canvas_arc(cx, cy, r, 0.0f, VL_TAU, 0.0f, fill, false);
    if (stroke_w > 0.0f && stroke.a > 0) ui_canvas_arc(cx, cy, r, 0.0f, VL_TAU, stroke_w, stroke, false);
}

void ui_canvas_arc_dashed(float cx, float cy, float r, float a0, float a1, float width,
                          ui_color color, bool round_cap, ui_dash dash) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || color.a == 0 || r <= 0.0f) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_ARC; c.color = color;
    c.u.arc.cx = cx; c.u.arc.cy = cy; c.u.arc.r = r;
    c.u.arc.a0 = a0; c.u.arc.a1 = a1; c.u.arc.width = width;
    c.u.arc.round_cap = round_cap; c.u.arc.dash = dash;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_arc(float cx, float cy, float r, float a0, float a1, float width, ui_color color, bool round_cap) {
    ui_canvas_arc_dashed(cx, cy, r, a0, a1, width, color, round_cap, UI_DASH_NONE);
}

void ui_canvas_path(const ui_path_op *ops, uint32_t count, float stroke_w, ui_color color, bool filled) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !ops || count == 0 || color.a == 0) return;
    ui_path_op *cp = (ui_path_op *)vl_arena_alloc(&ctx->arena, sizeof(ui_path_op) * count, 4);
    if (!cp) return;
    vl_memcpy(cp, ops, sizeof(ui_path_op) * count);
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_PATH; c.color = color;
    c.u.path.ops = cp; c.u.path.op_count = count;
    c.u.path.stroke_width = stroke_w; c.u.path.filled = filled; c.u.path.cap = UI_CAP_ROUND;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_path_dashed(const ui_path_op *ops, uint32_t count, float stroke_w,
                           ui_color color, ui_line_cap cap, ui_dash dash) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !ops || count == 0 || color.a == 0 || stroke_w <= 0.0f) return;
    ui_path_op *cp = (ui_path_op *)vl_arena_alloc(&ctx->arena, sizeof(ui_path_op) * count, 4);
    if (!cp) return;
    vl_memcpy(cp, ops, sizeof(ui_path_op) * count);
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_PATH; c.color = color;
    c.u.path.ops = cp; c.u.path.op_count = count;
    c.u.path.stroke_width = stroke_w; c.u.path.filled = false;
    c.u.path.cap = cap; c.u.path.dash = dash;
    vl_canvas_record(ctx, &c);
}

float ui_path_length(const ui_path_op *ops, uint32_t count) {
    if (!ops || count == 0) return 0.0f;
    float total = 0.0f;
    float cx = 0.0f, cy = 0.0f, sx = 0.0f, sy = 0.0f;
    bool has_pt = false;
    for (uint32_t i = 0; i < count; i++) {
        const ui_path_op *op = &ops[i];
        if (op->op == UI_PATH_MOVE) {
            cx = sx = op->x1; cy = sy = op->y1; has_pt = true;
        } else if (op->op == UI_PATH_LINE && has_pt) {
            float dx = op->x1 - cx, dy = op->y1 - cy;
            total += vl_sqrtf(dx * dx + dy * dy);
            cx = op->x1; cy = op->y1;
        } else if (op->op == UI_PATH_CUBIC && has_pt) {
            /* 16-segment chord quadrature along cubic Bezier (accurate within 0.05%) */
            float px = cx, py = cy;
            for (int s = 1; s <= 16; s++) {
                float t = (float)s * (1.0f / 16.0f), u = 1.0f - t;
                float u2 = u * u, t2 = t * t;
                float nx = u2*u*cx + 3.0f*u2*t*op->x1 + 3.0f*u*t2*op->x2 + t2*t*op->x;
                float ny = u2*u*cy + 3.0f*u2*t*op->y1 + 3.0f*u*t2*op->y2 + t2*t*op->y;
                float dx = nx - px, dy = ny - py;
                total += vl_sqrtf(dx * dx + dy * dy);
                px = nx; py = ny;
            }
            cx = op->x; cy = op->y;
        } else if (op->op == UI_PATH_CLOSE && has_pt) {
            float dx = sx - cx, dy = sy - cy;
            total += vl_sqrtf(dx * dx + dy * dy);
            cx = sx; cy = sy;
        }
    }
    return total;
}

void ui_canvas_inset_shadow(ui_rect rect, ui_corners radius, ui_inset_shadow sh) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || rect.w <= 0.0f || rect.h <= 0.0f || sh.color.a == 0) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_INSET_SHADOW; c.rect = rect; c.radius = radius; c.color = sh.color;
    c.u.shadow.offset_x = sh.offset_x; c.u.shadow.offset_y = sh.offset_y;
    c.u.shadow.blur = sh.blur; c.u.shadow.spread = sh.spread;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_backdrop_blur(ui_rect rect, ui_corners radius, float blur_px,
                             float saturate, ui_color tint) {
    ui_canvas_backdrop_blur_ex(rect, radius, blur_px, saturate, 0.0f, tint);
}

void ui_canvas_backdrop_blur_ex(ui_rect rect, ui_corners radius, float blur_px,
                                float saturate, float refraction_px, ui_color tint) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || rect.w <= 0.0f || rect.h <= 0.0f || blur_px <= 0.1f) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_BACKDROP_BLUR; c.rect = rect; c.radius = radius; c.color = tint;
    c.u.backdrop.blur = blur_px;
    c.u.backdrop.saturate = saturate > 0.01f ? saturate : 1.18f;
    c.u.backdrop.refraction = refraction_px > 0.0f ? refraction_px : 0.0f;
    if (c.u.backdrop.refraction > 32.0f) c.u.backdrop.refraction = 32.0f;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_blend_push(ui_blend_mode mode) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_BLEND_MODE;
    c.u.blend.mode = mode;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_blend_pop(void) {
    ui_canvas_blend_push(UI_BLEND_NORMAL);
}

void ui_canvas_image_uv(ui_image_id image, ui_rect rect, ui_uv_rect uv, ui_corners radius, ui_color tint) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || image == 0 || image > ctx->image_cap || rect.w <= 0.0f || rect.h <= 0.0f) return;
    const vl_image_slot *sl = &ctx->images[image - 1u];
    if (!sl->used || !sl->const_pixels) return;
    ui_color t = (tint.r || tint.g || tint.b || tint.a) ? tint : UI_COLOR_WHITE;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_IMAGE; c.rect = rect; c.radius = radius; c.color = t;
    c.u.image.image_id = image; c.u.image.pixels = sl->const_pixels;
    c.u.image.tex_w = sl->width; c.u.image.tex_h = sl->height;
    c.u.image.generation = sl->generation; c.u.image.flags = sl->flags;
    c.u.image.uv = (uv.u1 <= uv.u0 && uv.v1 <= uv.v0) ? UI_UV_FULL : uv;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_image(ui_image_id image, ui_rect rect, ui_corners radius, ui_color tint) {
    ui_canvas_image_uv(image, rect, UI_UV_FULL, radius, tint);
}

void ui_canvas_image_9slice(ui_image_id image, ui_rect rect, ui_9slice nine, ui_color tint) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || image == 0 || image > ctx->image_cap || rect.w <= 0.0f || rect.h <= 0.0f) return;
    const vl_image_slot *sl = &ctx->images[image - 1u];
    if (!sl->used || !sl->const_pixels) return;
    ui_color t = (tint.r || tint.g || tint.b || tint.a) ? tint : UI_COLOR_WHITE;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_IMAGE; c.rect = rect; c.color = t;
    c.u.image.image_id = image; c.u.image.pixels = sl->const_pixels;
    c.u.image.tex_w = sl->width; c.u.image.tex_h = sl->height;
    c.u.image.generation = sl->generation; c.u.image.flags = sl->flags;
    c.u.image.uv = UI_UV_FULL;
    c.u.image.nine = nine; c.u.image.is_9slice = true;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_path_grad(const ui_path_op *ops, uint32_t count, ui_gradient grad, ui_rect bounds) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !ops || count == 0) return;
    ui_path_op *cp = (ui_path_op *)vl_arena_alloc(&ctx->arena, sizeof(ui_path_op) * count, 4);
    if (!cp) return;
    vl_memcpy(cp, ops, sizeof(ui_path_op) * count);
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_PATH; c.color = grad.stops[0].color;
    c.u.path.ops = cp; c.u.path.op_count = count;
    c.u.path.filled = true; c.u.path.gradient = grad; c.u.path.grad_bounds = bounds;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_shadow(ui_rect rect, ui_corners radius, ui_shadow sh) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || rect.w <= 0.0f || rect.h <= 0.0f) return;
    if (sh.color2.a > 0 && (sh.blur2 > 0.0f || sh.offset_y2 != 0.0f)) {
        ui_cmd c; vl_memset(&c, 0, sizeof(c));
        c.type = UI_CMD_SHADOW; c.rect = rect; c.radius = radius; c.color = sh.color2;
        c.u.shadow.offset_y = sh.offset_y2; c.u.shadow.blur = sh.blur2;
        vl_canvas_record(ctx, &c);
    }
    if (sh.color.a > 0 && (sh.blur > 0.0f || sh.spread != 0.0f || sh.offset_x != 0.0f || sh.offset_y != 0.0f)) {
        ui_cmd c; vl_memset(&c, 0, sizeof(c));
        c.type = UI_CMD_SHADOW; c.rect = rect; c.radius = radius; c.color = sh.color;
        c.u.shadow.offset_x = sh.offset_x; c.u.shadow.offset_y = sh.offset_y;
        c.u.shadow.blur = sh.blur; c.u.shadow.spread = sh.spread;
        vl_canvas_record(ctx, &c);
    }
}

/* Smooth volumetric Gaussian-profile radial glow bloom (zero blur cost!) */
void ui_canvas_glow(float cx, float cy, float radius, ui_color color) {
    if (radius <= 0.5f || color.a == 0) return;
    ui_gradient g;
    vl_memset(&g, 0, sizeof(g));
    g.type = UI_GRAD_RADIAL;
    g.stop_count = 4;
    g.stops[0] = (ui_gradient_stop){ 0.00f, color };
    g.stops[1] = (ui_gradient_stop){ 0.28f, ui_alpha(color, 0.56f) };
    g.stops[2] = (ui_gradient_stop){ 0.58f, ui_alpha(color, 0.17f) };
    g.stops[3] = (ui_gradient_stop){ 0.88f, ui_alpha(color, 0.00f) };
    /* Backends map UI_GRAD_RADIAL radius to max(w,h)*0.55; 0.88 guarantees alpha==0 inside circle */
    ui_rect box = { cx - radius, cy - radius, radius * 2.0f, radius * 2.0f };
    ui_canvas_rect_grad(box, UI_RADIUS(radius), g);
}

void ui_canvas_clip_rect(ui_rect rect, ui_corners radius) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_CLIP_PUSH; c.rect = rect; c.radius = radius;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_clip_path(const ui_path_op *ops, uint32_t count) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !ops || count == 0) return;
    ui_path_op *cp = (ui_path_op *)vl_arena_alloc(&ctx->arena, sizeof(ui_path_op) * count, 4);
    if (!cp) return;
    vl_memcpy(cp, ops, sizeof(ui_path_op) * count);
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_CLIP_PATH;
    c.u.path.ops = cp;
    c.u.path.op_count = count;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_clip_pop(void) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_CLIP_POP;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_transform_push(float origin_x, float origin_y, float scale, float rotate_deg) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_TRANSFORM_PUSH;
    c.u.xform.origin_x   = origin_x;
    c.u.xform.origin_y   = origin_y;
    c.u.xform.scale      = scale > 0.001f ? scale : 1.0f;
    c.u.xform.rotate_rad = rotate_deg * (VL_PI / 180.0f);
    vl_canvas_record(ctx, &c);
}

void ui_canvas_transform_pop(void) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return;
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_TRANSFORM_POP;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_text_ex(float x, float y, const char *text, ui_font_family family,
                       float size, ui_font_weight weight, float letter_spacing, ui_color color) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !text || !text[0] || color.a == 0) return;
    size_t len = vl_strlen(text);
    ui_cmd c; vl_memset(&c, 0, sizeof(c));
    c.type = UI_CMD_TEXT;
    c.rect = (ui_rect){ x, y, 0.0f, size };
    c.color = color;
    c.u.text.str = vl_arena_strdup(&ctx->arena, text, len);
    c.u.text.len = (uint32_t)len;
    c.u.text.family = family;
    c.u.text.size = size > 0.0f ? size : ctx->theme.font_size_sm;
    c.u.text.weight = weight ? weight : UI_WEIGHT_REGULAR;
    c.u.text.letter_spacing = letter_spacing;
    vl_canvas_record(ctx, &c);
}

void ui_canvas_text(float x, float y, const char *text, float size, ui_font_weight weight, ui_color color) {
    ui_canvas_text_ex(x, y, text, UI_FONT_SANS, size, weight, 0.0f, color);
}

void ui_canvas_text_centered(float cx, float cy, const char *text, ui_font_family family,
                             float size, ui_font_weight weight, float letter_spacing, ui_color color) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !text || !text[0] || color.a == 0) return;
    ui_vec2 m = vl_measure_text_ls(ctx, text, vl_strlen(text), family, size, weight, letter_spacing);
    ui_canvas_text_ex(cx - m.x * 0.5f, cy - size * 0.52f, text, family, size, weight, letter_spacing, color);
}

uint32_t ui_build_ring_segment(ui_path_op *out, uint32_t max_ops,
                               float cx, float cy, float r_inner, float r_outer,
                               float a0, float a1, float corner_r) {
    if (!out || max_ops < 32 || r_outer <= r_inner + 0.5f || a1 <= a0 + 0.005f) return 0;
    float span = a1 - a0;
    float dr = r_outer - r_inner;
    float cr = corner_r;
    if (cr < 0.0f) cr = 0.0f;
    float max_cr = vl_minf(dr * 0.45f, vl_maxf(1.0f, r_inner) * span * 0.40f);
    if (cr > max_cr) cr = max_cr;

    float da_out = (r_outer > 1.0f) ? (cr / r_outer) : 0.0f;
    float da_in  = (r_inner > 1.0f) ? (cr / r_inner) : 0.0f;
    float k = 0.58f; /* Smooth corner fillet handle weight */

    float c0 = vl_cosf(a0), s0 = vl_sinf(a0);
    float c1 = vl_cosf(a1), s1 = vl_sinf(a1);
    float ao0 = a0 + da_out, ao1 = a1 - da_out;
    float ai0 = a0 + da_in,  ai1 = a1 - da_in;

    uint32_t n = 0;
    /* Start on left radial wall just below outer-left corner */
    float sx = cx + c0 * (r_outer - cr);
    float sy = cy + s0 * (r_outer - cr);
    out[n++] = (ui_path_op){ UI_PATH_MOVE, sx, sy, 0, 0, 0, 0 };

    /* Outer-left fillet */
    if (cr > 0.05f) {
        float ex = cx + vl_cosf(ao0) * r_outer;
        float ey = cy + vl_sinf(ao0) * r_outer;
        float vx = cx + c0 * r_outer, vy = cy + s0 * r_outer;
        out[n++] = (ui_path_op){ UI_PATH_CUBIC,
            sx + (vx - sx) * k, sy + (vy - sy) * k,
            ex + (vx - ex) * k, ey + (vy - ey) * k, ex, ey };
    }

    /* Outer arc */
    int osteps = 12;
    for (int i = 1; i <= osteps && n + 16 < max_ops; i++) {
        float a = ao0 + (ao1 - ao0) * ((float)i / (float)osteps);
        out[n++] = (ui_path_op){ UI_PATH_LINE, cx + vl_cosf(a) * r_outer, cy + vl_sinf(a) * r_outer, 0, 0, 0, 0 };
    }

    /* Outer-right fillet */
    float r1x = cx + c1 * (r_outer - cr);
    float r1y = cy + s1 * (r_outer - cr);
    if (cr > 0.05f) {
        float px = cx + vl_cosf(ao1) * r_outer, py = cy + vl_sinf(ao1) * r_outer;
        float vx = cx + c1 * r_outer, vy = cy + s1 * r_outer;
        out[n++] = (ui_path_op){ UI_PATH_CUBIC,
            px + (vx - px) * k, py + (vy - py) * k,
            r1x + (vx - r1x) * k, r1y + (vy - r1y) * k, r1x, r1y };
    }

    /* Right radial wall down to inner-right corner */
    float r2x = cx + c1 * (r_inner + cr);
    float r2y = cy + s1 * (r_inner + cr);
    out[n++] = (ui_path_op){ UI_PATH_LINE, r2x, r2y, 0, 0, 0, 0 };

    /* Inner-right fillet */
    if (cr > 0.05f) {
        float ex = cx + vl_cosf(ai1) * r_inner, ey = cy + vl_sinf(ai1) * r_inner;
        float vx = cx + c1 * r_inner, vy = cy + s1 * r_inner;
        out[n++] = (ui_path_op){ UI_PATH_CUBIC,
            r2x + (vx - r2x) * k, r2y + (vy - r2y) * k,
            ex + (vx - ex) * k, ey + (vy - ey) * k, ex, ey };
    }

    /* Inner arc (reverse: ai1 -> ai0) */
    int isteps = 10;
    for (int i = 1; i <= isteps && n + 4 < max_ops; i++) {
        float a = ai1 + (ai0 - ai1) * ((float)i / (float)isteps);
        out[n++] = (ui_path_op){ UI_PATH_LINE, cx + vl_cosf(a) * r_inner, cy + vl_sinf(a) * r_inner, 0, 0, 0, 0 };
    }

    /* Inner-left fillet */
    float l2x = cx + c0 * (r_inner + cr);
    float l2y = cy + s0 * (r_inner + cr);
    if (cr > 0.05f) {
        float px = cx + vl_cosf(ai0) * r_inner, py = cy + vl_sinf(ai0) * r_inner;
        float vx = cx + c0 * r_inner, vy = cy + s0 * r_inner;
        out[n++] = (ui_path_op){ UI_PATH_CUBIC,
            px + (vx - px) * k, py + (vy - py) * k,
            l2x + (vx - l2x) * k, l2y + (vy - l2y) * k, l2x, l2y };
    }

    out[n++] = (ui_path_op){ UI_PATH_CLOSE, 0, 0, 0, 0, 0, 0 };
    return n;
}

void ui_canvas_ring_segment(float cx, float cy, float r_inner, float r_outer,
                            float a0, float a1, float corner_r,
                            ui_color fill, float stroke_w, ui_color stroke) {
    ui_path_op ops[40];
    uint32_t n = ui_build_ring_segment(ops, 40, cx, cy, r_inner, r_outer, a0, a1, corner_r);
    if (n == 0) return;
    if (fill.a > 0) ui_canvas_path(ops, n, 0.0f, fill, true);
    if (stroke_w > 0.0f && stroke.a > 0) ui_canvas_path(ops, n, stroke_w, stroke, false);
}

/* ============================================================================
 * SPLINE HELPER: Smooth Catmull-Rom cubic Bezier with Y-clamping (no overshoot)
 * ========================================================================= */

static uint32_t vl_build_spline(const ui_vec2 *pts, int count, float min_y, float max_y,
                                ui_path_op *out, uint32_t max_ops) {
    if (count < 2 || max_ops < (uint32_t)count) return 0;
    uint32_t n = 0;
    out[n++] = (ui_path_op){ UI_PATH_MOVE, pts[0].x, pts[0].y, 0, 0, 0, 0 };
    const float tension = 0.30f;

    for (int i = 0; i < count - 1 && n < max_ops; i++) {
        ui_vec2 p0 = (i > 0) ? pts[i - 1] : pts[i];
        ui_vec2 p1 = pts[i];
        ui_vec2 p2 = pts[i + 1];
        ui_vec2 p3 = (i + 2 < count) ? pts[i + 2] : pts[i + 1];

        float c1x = p1.x + (p2.x - p0.x) * (tension * 0.5f);
        float c1y = vl_clampf(p1.y + (p2.y - p0.y) * (tension * 0.5f), min_y, max_y);
        float c2x = p2.x - (p3.x - p1.x) * (tension * 0.5f);
        float c2y = vl_clampf(p2.y - (p3.y - p1.y) * (tension * 0.5f), min_y, max_y);

        out[n++] = (ui_path_op){ UI_PATH_CUBIC, c1x, c1y, c2x, c2y, p2.x, p2.y };
    }
    return n;
}

static float vl_nice_ceil(float max_v) {
    if (max_v <= 0.0f) return 10.0f;
    float mag = 1.0f;
    while (max_v / mag > 10.0f) mag *= 10.0f;
    while (max_v / mag < 1.0f)  mag *= 0.1f;
    float norm = max_v / mag;
    float nice = 10.0f;
    if (norm <= 1.2f) nice = 1.2f;
    else if (norm <= 1.5f) nice = 1.5f;
    else if (norm <= 2.0f) nice = 2.0f;
    else if (norm <= 2.5f) nice = 2.5f;
    else if (norm <= 3.0f) nice = 3.0f;
    else if (norm <= 4.0f) nice = 4.0f;
    else if (norm <= 5.0f) nice = 5.0f;
    else if (norm <= 6.0f) nice = 6.0f;
    else if (norm <= 8.0f) nice = 8.0f;
    return nice * mag;
}

static const char *vl_fmt_axis_val(ui_ctx *ctx, float v, const char *pre, const char *suf) {
    const char *p = pre ? pre : "";
    const char *s = suf ? suf : "";
    if (vl_fabsf(v) >= 1000.0f) {
        return vl_arena_fmt(&ctx->arena, "%s%.1fk%s", p, (double)(v * 0.001f), s);
    }
    if (vl_fabsf(v - vl_roundf(v)) < 0.05f) {
        return vl_arena_fmt(&ctx->arena, "%s%.0f%s", p, (double)v, s);
    }
    return vl_arena_fmt(&ctx->arena, "%s%.1f%s", p, (double)v, s);
}

/* ============================================================================
 * 2. INTERACTIVE MULTI-SERIES SPLINE LINE / AREA CHART
 * ========================================================================= */

typedef struct vl_line_chart_data {
    ui_chart_series    series[6];
    int                scount;
    const char *const *labels;
    int                pcount;
    const char        *prefix;
    const char        *suffix;
    bool               hovered;
} vl_line_chart_data;

static void vl_paint_line_chart(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_line_chart_data *d = (const vl_line_chart_data *)data;
    const ui_theme *t = &ctx->theme;
    ui_rect r = node->rect;
    if (r.w < 60.0f || r.h < 50.0f || d->pcount < 2 || d->scount < 1) return;

    float max_v = 0.0f;
    for (int s = 0; s < d->scount; s++) {
        for (int i = 0; i < d->pcount; i++) {
            if (d->series[s].values[i] > max_v) max_v = d->series[s].values[i];
        }
    }
    float y_max = vl_nice_ceil(max_v * 1.06f);

    float pad_l = 48.0f, pad_r = 12.0f, pad_t = 10.0f, pad_b = 24.0f;
    ui_rect plot = {
        r.x + pad_l, r.y + pad_t,
        vl_maxf(10.0f, r.w - pad_l - pad_r),
        vl_maxf(10.0f, r.h - pad_t - pad_b)
    };

    /* Horizontal hairline grid & Y-axis labels */
    const int ticks = 4;
    for (int k = 0; k <= ticks; k++) {
        float frac = (float)k / (float)ticks;
        float gy = vl_roundf(plot.y + plot.h - frac * plot.h);
        ui_color gcol = (k == 0) ? t->border : t->border_subtle;
        vl_emit_line(ctx, plot.x, gy, plot.x + plot.w, gy, 1.0f, gcol, UI_CAP_BUTT);

        const char *ylbl = vl_fmt_axis_val(ctx, frac * y_max, d->prefix, d->suffix);
        size_t ylen = vl_strlen(ylbl);
        ui_vec2 ym = vl_measure_text(ctx, ylbl, ylen, UI_FONT_MONO, 10.5f, UI_WEIGHT_REGULAR);
        vl_emit_text(ctx, plot.x - ym.x - 8.0f, gy - 5.5f, ylbl, (uint32_t)ylen,
                     UI_FONT_MONO, 10.5f, UI_WEIGHT_REGULAR, false, t->text_muted);
    }

    /* X-axis labels */
    int npts = vl_mini(d->pcount, 64);
    if (d->labels) {
        int stride = vl_maxi(1, npts / vl_maxi(2, (int)(plot.w / 52.0f)));
        for (int i = 0; i < npts; i += stride) {
            if (!d->labels[i]) continue;
            float px = plot.x + ((float)i / (float)(npts - 1)) * plot.w;
            size_t ll = vl_strlen(d->labels[i]);
            ui_vec2 lm = vl_measure_text(ctx, d->labels[i], ll, UI_FONT_SANS, 11.0f, UI_WEIGHT_REGULAR);
            float lx = vl_clampf(px - lm.x * 0.5f, plot.x, plot.x + plot.w - lm.x);
            vl_emit_text(ctx, lx, plot.y + plot.h + 8.0f, d->labels[i], (uint32_t)ll,
                         UI_FONT_SANS, 11.0f, UI_WEIGHT_REGULAR, false, t->text_muted);
        }
    }

    /* Plot area fills first, then strokes on top */
    ui_vec2 pts[64];
    ui_path_op ops[72];

    for (int pass = 0; pass < 2; pass++) {
        for (int s = 0; s < d->scount; s++) {
            ui_color scol = d->series[s].color.a > 0 ? d->series[s].color : t->chart[s % 6];
            for (int i = 0; i < npts; i++) {
                float u = (float)i / (float)(npts - 1);
                float v = vl_clampf(d->series[s].values[i] / y_max, 0.0f, 1.0f);
                pts[i] = (ui_vec2){ plot.x + u * plot.w, plot.y + plot.h - v * plot.h };
            }
            uint32_t cnt = vl_build_spline(pts, npts, plot.y, plot.y + plot.h, ops, 68);
            if (pass == 0 && d->series[s].area_fill && cnt > 0) {
                ops[cnt++] = (ui_path_op){ UI_PATH_LINE, pts[npts - 1].x, plot.y + plot.h, 0, 0, 0, 0 };
                ops[cnt++] = (ui_path_op){ UI_PATH_LINE, pts[0].x, plot.y + plot.h, 0, 0, 0, 0 };
                ops[cnt++] = (ui_path_op){ UI_PATH_CLOSE, 0, 0, 0, 0, 0, 0 };
                ui_gradient g = ui_linear_gradient(
                    180.0f,
                    ui_alpha(scol, t->is_dark ? 0.28f : 0.20f),
                    ui_alpha(scol, 0.0f)
                );
                vl_emit_path_grad(ctx, ops, cnt, g, plot);
            } else if (pass == 1 && cnt > 0) {
                vl_emit_path(ctx, ops, cnt, 2.25f, scol, false, UI_CAP_ROUND);
            }
        }
    }

    /* Interactive hover crosshair + point markers + floating tooltip card */
    if (d->hovered && ctx->hovered_z <= node->eff_z &&
        ctx->mouse.x >= plot.x - 6.0f && ctx->mouse.x <= plot.x + plot.w + 6.0f &&
        ctx->mouse.y >= plot.y && ctx->mouse.y <= plot.y + plot.h) {
        float u = vl_clampf((ctx->mouse.x - plot.x) / plot.w, 0.0f, 1.0f);
        int idx = vl_clampi((int)vl_roundf(u * (float)(npts - 1)), 0, npts - 1);
        float hx = plot.x + ((float)idx / (float)(npts - 1)) * plot.w;

        vl_emit_line(ctx, hx, plot.y, hx, plot.y + plot.h, 1.0f, t->border_strong, UI_CAP_BUTT);

        for (int s = 0; s < d->scount; s++) {
            ui_color scol = d->series[s].color.a > 0 ? d->series[s].color : t->chart[s % 6];
            float v = vl_clampf(d->series[s].values[idx] / y_max, 0.0f, 1.0f);
            float hy = plot.y + plot.h - v * plot.h;
            vl_emit_arc(ctx, hx, hy, 7.5f, 0.0f, VL_TAU, 0.0f, ui_alpha(scol, 0.22f), false);
            vl_emit_arc(ctx, hx, hy, 4.5f, 0.0f, VL_TAU, 0.0f, scol, false);
            vl_emit_arc(ctx, hx, hy, 2.2f, 0.0f, VL_TAU, 0.0f, t->bg_surface, false);
        }

        /* Floating data tooltip card */
        float card_w = 158.0f;
        float row_h = 19.0f;
        bool has_hdr = (d->labels && d->labels[idx] && d->labels[idx][0]);
        float card_h = 14.0f + (has_hdr ? 19.0f : 0.0f) + (float)d->scount * row_h;
        float cx = (hx + 14.0f + card_w <= r.x + r.w) ? (hx + 14.0f) : (hx - card_w - 14.0f);
        float cy = vl_clampf(ctx->mouse.y - card_h * 0.5f, plot.y + 4.0f, plot.y + plot.h - card_h - 4.0f);
        ui_rect card = { cx, cy, card_w, card_h };

        vl_emit_shadow(ctx, card, UI_RADIUS(t->radius_md), t->shadow_md, 1.0f);
        vl_emit_rect(ctx, card, UI_RADIUS(t->radius_md), t->bg_elevated, NULL);
        vl_emit_border(ctx, card, UI_RADIUS(t->radius_md), UI_BORDER(1.0f, t->border));

        float ty = cy + 7.0f;
        if (has_hdr) {
            vl_emit_text(ctx, cx + 10.0f, ty, d->labels[idx], (uint32_t)vl_strlen(d->labels[idx]),
                         UI_FONT_SANS, 11.5f, UI_WEIGHT_SEMIBOLD, false, t->text_primary);
            ty += 19.0f;
        }
        for (int s = 0; s < d->scount; s++) {
            ui_color scol = d->series[s].color.a > 0 ? d->series[s].color : t->chart[s % 6];
            const char *sname = d->series[s].name ? d->series[s].name : "Series";
            const char *vstr = vl_fmt_axis_val(ctx, d->series[s].values[idx], d->prefix, d->suffix);
            size_t vlen = vl_strlen(vstr);
            ui_vec2 vm = vl_measure_text(ctx, vstr, vlen, UI_FONT_MONO, 11.0f, UI_WEIGHT_SEMIBOLD);

            vl_emit_arc(ctx, cx + 14.0f, ty + 6.0f, 3.8f, 0.0f, VL_TAU, 0.0f, scol, false);
            vl_emit_text(ctx, cx + 23.0f, ty, sname, (uint32_t)vl_strlen(sname),
                         UI_FONT_SANS, 11.0f, UI_WEIGHT_REGULAR, false, t->text_muted);
            vl_emit_text(ctx, cx + card_w - 10.0f - vm.x, ty, vstr, (uint32_t)vlen,
                         UI_FONT_MONO, 11.0f, UI_WEIGHT_SEMIBOLD, false, t->text_primary);
            ty += row_h;
        }
    }
}

void ui_line_chart(const char *id, const ui_chart_series *series, int series_count,
                   const char *const *labels, int point_count, float height,
                   const char *value_prefix, const char *value_suffix) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !series || series_count <= 0 || point_count < 2) return;
    const ui_theme *t = &ctx->theme;

    UI_ID_SCOPE(id ? id : "lchart") {
        UI_COL(.width = UI_FILL, .gap = 8.0f) {
            /* Legend row when multiple series are shown */
            if (series_count > 1) {
                UI_ROW(.width = UI_FILL, .gap = 16.0f, .justify = UI_JUSTIFY_END, .align = UI_ALIGN_CENTER) {
                    for (int s = 0; s < vl_mini(series_count, 6); s++) {
                        if (!series[s].name) continue;
                        ui_color sc = series[s].color.a > 0 ? series[s].color : t->chart[s % 6];
                        UI_ROW(.gap = 6.0f, .align = UI_ALIGN_CENTER) {
                            UI_BOX(.width = UI_PX(8.5f), .height = UI_PX(8.5f),
                                   .radius = UI_RADIUS_FULL, .bg = sc) {}
                            ui_text_small(series[s].name, t->text_secondary);
                        }
                    }
                }
            }

            ui_id cid = vl_id("_plot");
            ui_response r = vl_interact(ctx, cid, false, false, 0.1f);
            int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
            if (idx >= 0) {
                vl_node *n = &ctx->nodes[idx];
                n->id = cid;
                n->debug_id = id ? id : "line_chart";
                n->state = vl_state_get(ctx, cid, true);
                n->interactive = true;
                n->style.width = UI_FILL;
                n->style.height = UI_PX(height > 60.0f ? height : 210.0f);

                vl_line_chart_data *pd = (vl_line_chart_data *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 8);
                if (pd) {
                    int npts = vl_mini(point_count, 64);
                    pd->scount = vl_mini(series_count, 6);
                    for (int s = 0; s < pd->scount; s++) {
                        pd->series[s] = series[s];
                        if (series[s].name) {
                            pd->series[s].name = vl_arena_strdup(&ctx->arena, series[s].name, vl_strlen(series[s].name));
                        }
                        float *vcopy = (float *)vl_arena_alloc(&ctx->arena, sizeof(float) * (size_t)npts, 4);
                        if (vcopy && series[s].values) {
                            vl_memcpy(vcopy, series[s].values, sizeof(float) * (size_t)npts);
                        }
                        pd->series[s].values = vcopy;
                    }
                    if (labels) {
                        const char **lcopy = (const char **)vl_arena_alloc(&ctx->arena, sizeof(char *) * (size_t)npts, 8);
                        if (lcopy) {
                            for (int i = 0; i < npts; i++) {
                                lcopy[i] = labels[i] ? vl_arena_strdup(&ctx->arena, labels[i], vl_strlen(labels[i])) : NULL;
                            }
                        }
                        pd->labels = lcopy;
                    }
                    pd->pcount = npts;
                    pd->prefix = value_prefix ? vl_arena_strdup(&ctx->arena, value_prefix, vl_strlen(value_prefix)) : NULL;
                    pd->suffix = value_suffix ? vl_arena_strdup(&ctx->arena, value_suffix, vl_strlen(value_suffix)) : NULL;
                    pd->hovered = r.hovered;
                    n->paint_fn = vl_paint_line_chart;
                    n->paint_data = pd;
                }
            }
        }
    }
}

/* ============================================================================
 * 3. INTERACTIVE ROUNDED BAR CHART
 * ========================================================================= */

typedef struct vl_bar_chart_data {
    const float       *values;
    const char *const *labels;
    int                count;
    ui_color           color;
    const char        *suffix;
    bool               hovered;
} vl_bar_chart_data;

static void vl_paint_bar_chart(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_bar_chart_data *d = (const vl_bar_chart_data *)data;
    const ui_theme *t = &ctx->theme;
    ui_rect r = node->rect;
    if (r.w < 40.0f || r.h < 40.0f || d->count <= 0) return;

    float max_v = 0.0f;
    for (int i = 0; i < d->count; i++) if (d->values[i] > max_v) max_v = d->values[i];
    float y_max = vl_nice_ceil(max_v * 1.1f);

    float pad_l = 38.0f, pad_r = 8.0f, pad_t = 14.0f, pad_b = 24.0f;
    ui_rect plot = {
        r.x + pad_l, r.y + pad_t,
        vl_maxf(10.0f, r.w - pad_l - pad_r),
        vl_maxf(10.0f, r.h - pad_t - pad_b)
    };

    for (int k = 0; k <= 4; k++) {
        float frac = (float)k / 4.0f;
        float gy = vl_roundf(plot.y + plot.h - frac * plot.h);
        vl_emit_line(ctx, plot.x, gy, plot.x + plot.w, gy, 1.0f,
                     k == 0 ? t->border : t->border_subtle, UI_CAP_BUTT);
        const char *yl = vl_fmt_axis_val(ctx, frac * y_max, "", d->suffix);
        size_t ylen = vl_strlen(yl);
        ui_vec2 ym = vl_measure_text(ctx, yl, ylen, UI_FONT_MONO, 10.0f, UI_WEIGHT_REGULAR);
        vl_emit_text(ctx, plot.x - ym.x - 6.0f, gy - 5.0f, yl, (uint32_t)ylen,
                     UI_FONT_MONO, 10.0f, UI_WEIGHT_REGULAR, false, t->text_muted);
    }

    float slot_w = plot.w / (float)d->count;
    float bar_w = vl_clampf(slot_w * 0.58f, 6.0f, 38.0f);
    ui_color base = d->color.a > 0 ? d->color : t->accent;
    int hov_idx = -1;

    for (int i = 0; i < d->count; i++) {
        float cx = plot.x + ((float)i + 0.5f) * slot_w;
        float frac = vl_clampf(d->values[i] / y_max, 0.0f, 1.0f);
        float bh = vl_maxf(2.0f, frac * plot.h);
        ui_rect br = { cx - bar_w * 0.5f, plot.y + plot.h - bh, bar_w, bh };

        bool is_h = d->hovered && ctx->hovered_z <= node->eff_z &&
                    ctx->mouse.x >= plot.x + (float)i * slot_w &&
                    ctx->mouse.x < plot.x + (float)(i + 1) * slot_w &&
                    ctx->mouse.y >= plot.y && ctx->mouse.y <= plot.y + plot.h;
        if (is_h) hov_idx = i;

        ui_color bc = is_h ? ui_lighten(base, 0.12f) : base;
        ui_gradient g = ui_linear_gradient(180.0f, ui_lighten(bc, 0.08f), ui_alpha(bc, 0.85f));
        vl_emit_rect(ctx, br, UI_RADIUS_TOP(vl_minf(6.0f, t->radius_sm)), bc, &g);

        if (d->labels && d->labels[i]) {
            size_t ll = vl_strlen(d->labels[i]);
            ui_vec2 lm = vl_measure_text(ctx, d->labels[i], ll, UI_FONT_SANS, 10.5f, UI_WEIGHT_REGULAR);
            vl_emit_text(ctx, cx - lm.x * 0.5f, plot.y + plot.h + 7.0f, d->labels[i], (uint32_t)ll,
                         UI_FONT_SANS, 10.5f, is_h ? UI_WEIGHT_SEMIBOLD : UI_WEIGHT_REGULAR,
                         false, is_h ? t->text_primary : t->text_muted);
        }
    }

    if (hov_idx >= 0) {
        float cx = plot.x + ((float)hov_idx + 0.5f) * slot_w;
        float bh = vl_clampf(d->values[hov_idx] / y_max, 0.0f, 1.0f) * plot.h;
        const char *vs = vl_fmt_axis_val(ctx, d->values[hov_idx], "", d->suffix);
        size_t vl = vl_strlen(vs);
        ui_vec2 vm = vl_measure_text(ctx, vs, vl, UI_FONT_MONO, 11.0f, UI_WEIGHT_SEMIBOLD);
        float pw = vm.x + 14.0f, ph = 22.0f;
        ui_rect pill = {
            vl_clampf(cx - pw * 0.5f, r.x + 2.0f, r.x + r.w - pw - 2.0f),
            vl_maxf(r.y, plot.y + plot.h - bh - ph - 6.0f),
            pw, ph
        };
        vl_emit_shadow(ctx, pill, UI_RADIUS(5.0f), t->shadow_sm, 1.0f);
        vl_emit_rect(ctx, pill, UI_RADIUS(5.0f), t->tooltip_bg, NULL);
        vl_emit_text(ctx, pill.x + 7.0f, pill.y + 5.5f, vs, (uint32_t)vl,
                     UI_FONT_MONO, 11.0f, UI_WEIGHT_SEMIBOLD, false, t->tooltip_text);
    }
}

void ui_bar_chart(const char *id, const float *values, const char *const *labels,
                  int count, float height, ui_color bar_color, const char *value_suffix) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !values || count <= 0) return;

    ui_id cid = vl_id(id ? id : "bchart");
    ui_response r = vl_interact(ctx, cid, false, false, 0.1f);
    int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    n->id = cid;
    n->debug_id = id ? id : "bar_chart";
    n->state = vl_state_get(ctx, cid, true);
    n->interactive = true;
    n->style.width = UI_FILL;
    n->style.height = UI_PX(height > 60.0f ? height : 180.0f);

    vl_bar_chart_data *pd = (vl_bar_chart_data *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 8);
    if (pd) {
        float *vcopy = (float *)vl_arena_alloc(&ctx->arena, sizeof(float) * (size_t)count, 4);
        if (vcopy) vl_memcpy(vcopy, values, sizeof(float) * (size_t)count);
        pd->values = vcopy;
        if (labels) {
            const char **lcopy = (const char **)vl_arena_alloc(&ctx->arena, sizeof(char *) * (size_t)count, 8);
            if (lcopy) {
                for (int i = 0; i < count; i++) {
                    lcopy[i] = labels[i] ? vl_arena_strdup(&ctx->arena, labels[i], vl_strlen(labels[i])) : NULL;
                }
            }
            pd->labels = lcopy;
        }
        pd->count = count;
        pd->color = bar_color;
        pd->suffix = value_suffix ? vl_arena_strdup(&ctx->arena, value_suffix, vl_strlen(value_suffix)) : NULL;
        pd->hovered = r.hovered;
        n->paint_fn = vl_paint_bar_chart;
        n->paint_data = pd;
    }
}

/* ============================================================================
 * 4. INTERACTIVE DONUT / RING CHART
 * ========================================================================= */

typedef struct vl_donut_data {
    const ui_donut_slice *slices;
    int                   count;
    float                 thickness;
    const char           *title;
    const char           *sub;
    bool                  hovered;
} vl_donut_data;

static void vl_paint_donut(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_donut_data *d = (const vl_donut_data *)data;
    const ui_theme *t = &ctx->theme;
    float cx = node->rect.x + node->rect.w * 0.5f;
    float cy = node->rect.y + node->rect.h * 0.5f;
    float th = d->thickness;
    float r  = vl_minf(node->rect.w, node->rect.h) * 0.5f - th * 0.5f - 4.0f;
    if (r <= 6.0f) return;

    float total = 0.0f;
    for (int i = 0; i < d->count; i++) if (d->slices[i].value > 0.0f) total += d->slices[i].value;
    if (total <= 0.0001f) return;

    /* Detect hovered slice by polar angle & radius */
    int hov = -1;
    float m_ang = 0.0f;
    if (d->hovered && ctx->hovered_z <= node->eff_z) {
        float dx = ctx->mouse.x - cx, dy = ctx->mouse.y - cy;
        float dist = vl_sqrtf(dx * dx + dy * dy);
        if (dist >= r - th * 0.7f && dist <= r + th * 0.7f) {
            m_ang = vl_atan2f(dy, dx) + VL_HALF_PI;
            if (m_ang < 0.0f) m_ang += VL_TAU;
            hov = -2;
        }
    }

    float a = -VL_HALF_PI;
    float gap = (d->count > 1) ? 0.032f : 0.0f;
    for (int i = 0; i < d->count; i++) {
        if (d->slices[i].value <= 0.0f) continue;
        float sweep = (d->slices[i].value / total) * VL_TAU;
        float rel_s = a + VL_HALF_PI;
        if (hov == -2 && m_ang >= rel_s && m_ang < rel_s + sweep) hov = i;

        bool is_h = (hov == i);
        ui_color col = d->slices[i].color.a > 0 ? d->slices[i].color : t->chart[i % 6];
        float a0 = a + gap * 0.5f;
        float a1 = a + vl_maxf(0.01f, sweep - gap * 0.5f);
        vl_emit_arc(ctx, cx, cy, is_h ? r + 2.0f : r, a0, a1,
                    is_h ? th + 3.5f : th, is_h ? ui_lighten(col, 0.08f) : col, false);
        a += sweep;
    }

    /* Center label (updates dynamically to hovered slice!) */
    const char *ct = d->title;
    const char *cs = d->sub;
    if (hov >= 0) {
        float pct = (d->slices[hov].value / total) * 100.0f;
        ct = vl_arena_fmt(&ctx->arena, "%.0f%%", (double)pct);
        cs = d->slices[hov].label;
    }
    if (ct && ct[0]) {
        size_t cl = vl_strlen(ct);
        ui_vec2 cm = vl_measure_text(ctx, ct, cl, UI_FONT_SANS, t->font_size_lg, UI_WEIGHT_BOLD);
        float y_off = (cs && cs[0]) ? -12.0f : -8.0f;
        vl_emit_text(ctx, cx - cm.x * 0.5f, cy + y_off, ct, (uint32_t)cl,
                     UI_FONT_SANS, t->font_size_lg, UI_WEIGHT_BOLD, false, t->text_primary);
    }
    if (cs && cs[0]) {
        size_t sl = vl_strlen(cs);
        ui_vec2 sm = vl_measure_text(ctx, cs, sl, UI_FONT_SANS, t->font_size_xs, UI_WEIGHT_MEDIUM);
        vl_emit_text(ctx, cx - sm.x * 0.5f, cy + 9.0f, cs, (uint32_t)sl,
                     UI_FONT_SANS, t->font_size_xs, UI_WEIGHT_MEDIUM, false, t->text_muted);
    }
}

void ui_donut_chart(const char *id, const ui_donut_slice *slices, int count,
                    float diameter, float thickness,
                    const char *center_title, const char *center_subtitle) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !slices || count <= 0) return;

    float dia = diameter > 60.0f ? diameter : 156.0f;
    ui_id cid = vl_id(id ? id : "donut");
    ui_response r = vl_interact(ctx, cid, false, false, 0.1f);

    int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    n->id = cid;
    n->debug_id = id ? id : "donut_chart";
    n->state = vl_state_get(ctx, cid, true);
    n->interactive = true;
    n->style.width = UI_PX(dia);
    n->style.height = UI_PX(dia);
    n->style.no_shrink = true;

    vl_donut_data *pd = (vl_donut_data *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 8);
    if (pd) {
        ui_donut_slice *scopy = (ui_donut_slice *)vl_arena_alloc(
            &ctx->arena, sizeof(ui_donut_slice) * (size_t)count, 8);
        if (scopy) {
            for (int i = 0; i < count; i++) {
                scopy[i] = slices[i];
                if (slices[i].label) {
                    scopy[i].label = vl_arena_strdup(&ctx->arena, slices[i].label, vl_strlen(slices[i].label));
                }
            }
        }
        pd->slices = scopy;
        pd->count = count;
        pd->thickness = thickness > 4.0f ? thickness : 20.0f;
        pd->title = center_title ? vl_arena_strdup(&ctx->arena, center_title, vl_strlen(center_title)) : NULL;
        pd->sub = center_subtitle ? vl_arena_strdup(&ctx->arena, center_subtitle, vl_strlen(center_subtitle)) : NULL;
        pd->hovered = r.hovered;
        n->paint_fn = vl_paint_donut;
        n->paint_data = pd;
    }
}

/* ============================================================================
 * 5. INLINE SPARKLINE
 * ========================================================================= */

typedef struct vl_spark_data {
    const float *values;
    int          count;
    ui_color     color;
} vl_spark_data;

static void vl_paint_sparkline(ui_ctx *ctx, const vl_node *node, void *data) {
    const vl_spark_data *d = (const vl_spark_data *)data;
    ui_rect r = vl_rect_inset(node->rect, UI_PAD(3.0f, 3.0f));
    int n = vl_mini(d->count, 48);
    if (n < 2 || r.w < 8.0f || r.h < 6.0f) return;

    float mn = d->values[0], mx = d->values[0];
    for (int i = 1; i < n; i++) {
        if (d->values[i] < mn) mn = d->values[i];
        if (d->values[i] > mx) mx = d->values[i];
    }
    float span = (mx - mn) > 0.0001f ? (mx - mn) : 1.0f;

    ui_vec2 pts[48];
    for (int i = 0; i < n; i++) {
        float u = (float)i / (float)(n - 1);
        float v = (d->values[i] - mn) / span;
        pts[i] = (ui_vec2){ r.x + u * r.w, r.y + r.h - v * r.h };
    }

    ui_path_op ops[54];
    uint32_t cnt = vl_build_spline(pts, n, r.y, r.y + r.h, ops, 50);
    if (cnt > 0) {
        uint32_t line_cnt = cnt;
        ops[cnt++] = (ui_path_op){ UI_PATH_LINE, pts[n - 1].x, node->rect.y + node->rect.h, 0, 0, 0, 0 };
        ops[cnt++] = (ui_path_op){ UI_PATH_LINE, pts[0].x, node->rect.y + node->rect.h, 0, 0, 0, 0 };
        ops[cnt++] = (ui_path_op){ UI_PATH_CLOSE, 0, 0, 0, 0, 0, 0 };
        ui_gradient g = ui_linear_gradient(180.0f, ui_alpha(d->color, 0.24f), ui_alpha(d->color, 0.0f));
        vl_emit_path_grad(ctx, ops, cnt, g, node->rect);
        vl_emit_path(ctx, ops, line_cnt, 1.85f, d->color, false, UI_CAP_ROUND);
        vl_emit_arc(ctx, pts[n - 1].x, pts[n - 1].y, 2.6f, 0.0f, VL_TAU, 0.0f, d->color, false);
    }
}

void ui_sparkline(const char *id, const float *values, int count, float width, float height, ui_color color) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx || !values || count < 2) return;
    (void)id;

    int32_t idx = vl_node_push(ctx, VL_NODE_CUSTOM);
    if (idx < 0) return;
    vl_node *n = &ctx->nodes[idx];
    n->style.width = width > 0.0f ? UI_PX(width) : UI_FILL;
    n->style.height = UI_PX(height > 0.0f ? height : 30.0f);
    n->style.no_shrink = (width > 0.0f);

    vl_spark_data *pd = (vl_spark_data *)vl_arena_alloc(&ctx->arena, sizeof(*pd), 8);
    if (pd) {
        int npts = vl_mini(count, 48);
        float *vcopy = (float *)vl_arena_alloc(&ctx->arena, sizeof(float) * (size_t)npts, 4);
        if (vcopy) vl_memcpy(vcopy, values, sizeof(float) * (size_t)npts);
        pd->values = vcopy;
        pd->count = npts;
        pd->color = color.a > 0 ? color : ctx->theme.accent;
        n->paint_fn = vl_paint_sparkline;
        n->paint_data = pd;
    }
}
/* ---- End src/vl_charts.c ---- */


#endif /* VELLUM_IMPL_GUARD_ */
#endif /* VELLUM_IMPLEMENTATION */
