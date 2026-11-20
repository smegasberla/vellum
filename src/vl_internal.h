/*
 * vl_internal.h — Internal structures & portable freestanding C99 helpers
 */

#ifndef VL_INTERNAL_H
#define VL_INTERNAL_H

#include "vellum.h"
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
