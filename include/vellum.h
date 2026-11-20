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
