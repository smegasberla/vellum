/*
 * showcase_app.h — Vellum UI Interactive Studio & Component Showcase
 *
 * Portable pure C99 application code shared identically across:
 *   - Native Desktop (SDL2 + Cairo/Pango)
 *   - WebAssembly Live Preview (HTML5 Canvas2D)
 *   - Headless HiDPI PNG & SVG Snapshot Generator
 */

#ifndef SHOWCASE_APP_H
#define SHOWCASE_APP_H

#include "vellum.h"

typedef enum sc_page {
    SC_PAGE_OVERVIEW = 0,
    SC_PAGE_COMPONENTS,
    SC_PAGE_TABLE,
    SC_PAGE_FLEXLAB,
    SC_PAGE_PHASE1,
    SC_PAGE_THEMES,
    SC_PAGE_COUNT
} sc_page;

typedef struct sc_service_row {
    char     name[40];
    char     owner[40];
    char     initials[4];
    ui_color avatar_col;
    char     region[20];
    int      status;     /* 0=Healthy, 1=Deploying, 2=Warning, 3=Paused */
    float    cpu;        /* 0..100 */
    int      rps;
    bool     selected;
} sc_service_row;

typedef struct showcase_app {
    /* Navigation & global overlays */
    int            page;
    int            comp_tab;
    int            period_tab;
    bool           cmd_palette_open;
    bool           deploy_modal_open;
    bool           confirm_modal_open;
    bool           add_row_modal_open;

    /* Theme Studio state */
    int            theme_idx;
    int            accent_idx;
    float          radius_scale;

    /* Overview interactive controls */
    bool           edge_cache;
    bool           auto_failover;
    bool           canary_mode;

    /* Components showcase state */
    bool           btn_loading;
    bool           chk_a, chk_b, chk_c;
    bool           sw_a, sw_b, sw_c;
    int            radio_plan;
    float          slider_cpu;
    float          slider_mem;
    float          range_lo, range_hi;
    int            replicas;
    bool           tag_visible[5];
    float          gauge_val;
    bool           acc_open[3];

    /* Form inputs */
    char           inp_service[64];
    char           inp_domain[96];
    char           inp_email[96];
    char           inp_secret[64];
    char           inp_notes[512];
    int            sel_region;
    int            sel_tier;

    /* Tree view & interactive canvas */
    bool           tree_inc, tree_src, tree_back;
    int            tree_selected;
    float          wave_freq;
    float          wave_amp;

    /* Deploy modal form */
    char           modal_branch[64];
    int            modal_env;
    bool           modal_zero_downtime;

    /* Data Table state */
    sc_service_row rows[16];
    int            row_count;
    char           table_search[64];
    int            table_filter_status;
    int            sort_col;
    bool           sort_asc;
    char           new_srv_name[40];
    char           new_srv_owner[40];
    int            new_srv_region;

    /* Flexbox Lab state */
    int            flex_dir;       /* 0=Row, 1=Col */
    int            flex_justify;   /* 0..5 */
    int            flex_align;     /* 0..3 */
    bool           flex_wrap;
    bool           flex_grow_mid;
    float          flex_gap;
    float          flex_pad;
    int            flex_items;

    /* Phase 1 GPU, Grid, Assets & FX Studio state */
    float          p1_blur_radius;
    float          p1_glass_alpha;
    int            p1_blend_idx;
    float          p1_dash_progress;
    bool           p1_dash_anim;
    float          p1_rot_deg;
    int            p1_rot_clicks;
    float          p1_pinch_zoom;
    int            p1_grid_cols;
    ui_image_id    p1_tex_aurora;
    ui_image_id    p1_tex_9slice;
    ui_image_id    p1_tex_atlas;
    char           p1_last_drop[160];
    int            p1_drop_count;
} showcase_app;

void showcase_init(showcase_app *app, ui_theme_preset initial_theme);
void showcase_frame(ui_ctx *ctx, showcase_app *app);

#endif /* SHOWCASE_APP_H */
