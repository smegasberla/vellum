/*
 * showcase_app.c — Vellum UI Interactive Studio & Component Showcase (Pure C99)
 *
 * Notice how clean, readable, and HTML/CSS-like every component below is:
 * zero malloc per frame, zero external dependencies, 100% compiled C99.
 */

#include "showcase_app.h"

/* Small portable string helpers so showcase_app.c works in both hosted & freestanding WASM */
static void sc_copy(char *dst, const char *src, size_t cap) {
    size_t i = 0;
    if (!dst || cap == 0) return;
    if (src) while (i + 1 < cap && src[i]) { dst[i] = src[i]; i++; }
    dst[i] = '\0';
}

static size_t sc_len(const char *s) {
    size_t n = 0;
    if (s) while (s[n]) n++;
    return n;
}

static int sc_tolower(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }

static int sc_icmp(const char *a, const char *b) {
    while (*a && *b) {
        int d = sc_tolower((unsigned char)*a) - sc_tolower((unsigned char)*b);
        if (d != 0) return d;
        a++; b++;
    }
    return sc_tolower((unsigned char)*a) - sc_tolower((unsigned char)*b);
}

static bool sc_icontains(const char *hay, const char *ndl) {
    if (!ndl || !ndl[0]) return true;
    size_t nl = sc_len(ndl);
    for (size_t i = 0; hay[i]; i++) {
        size_t j = 0;
        while (j < nl && hay[i + j] &&
               sc_tolower((unsigned char)hay[i + j]) == sc_tolower((unsigned char)ndl[j])) j++;
        if (j == nl) return true;
    }
    return false;
}

static bool sc_has_char(const char *s, char c) {
    if (!s) return false;
    while (*s) { if (*s == c) return true; s++; }
    return false;
}

static float sc_sin(float x) {
    const float pi = 3.14159265f, tau = 6.28318530f, hpi = 1.57079632f;
    float q = (float)(int)((x + pi) / tau);
    x = (x + pi) - q * tau;
    if (x < 0.0f) x += tau;
    x -= pi;
    if (x > hpi) x = pi - x;
    else if (x < -hpi) x = -pi - x;
    float x2 = x * x;
    return x * (1.0f - x2 * (0.16666667f - x2 * 0.00833333f));
}

/* ============================================================================
 * STATIC DATASETS & OPTIONS
 * ========================================================================= */

static const char *const k_regions[] = {
    "eu-central-1 (Frankfurt)",
    "eu-south-1 (Milan)",
    "us-east-1 (Virginia)",
    "us-west-2 (Oregon)",
    "ap-northeast-1 (Tokyo)"
};

static const char *const k_region_codes[] = {
    "eu-central-1", "eu-south-1", "us-east-1", "us-west-2", "ap-northeast-1"
};

static const char *const k_tiers[] = {
    "Starter  -  2 vCPU / 4 GB",
    "Pro  -  4 vCPU / 16 GB",
    "Performance  -  8 vCPU / 32 GB",
    "Dedicated  -  16 vCPU / 64 GB"
};

static const char *const k_months[] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};

static const float k_rev_data[4][12] = {
    { 31, 34, 32, 39, 42, 41, 47, 52, 49, 58, 63, 68 },
    { 24, 29, 35, 38, 44, 48, 53, 59, 62, 69, 76, 84 },
    { 19, 24, 28, 36, 41, 49, 55, 61, 68, 74, 83, 92 },
    { 14, 22, 31, 39, 46, 54, 62, 71, 79, 88, 96, 108 }
};

static const float k_usr_data[4][12] = {
    { 18, 20, 21, 23, 26, 25, 29, 31, 30, 35, 38, 42 },
    { 15, 18, 21, 24, 27, 31, 34, 37, 40, 44, 49, 54 },
    { 12, 16, 19, 23, 28, 32, 37, 41, 45, 50, 56, 61 },
    { 10, 15, 20, 25, 30, 35, 41, 46, 52, 58, 65, 72 }
};

static const float k_spark_mrr[]     = { 38, 42, 40, 46, 49, 53, 51, 58, 64, 69, 74, 84 };
static const float k_spark_nodes[]   = { 24, 26, 28, 27, 32, 35, 36, 38, 40, 42, 45, 48 };
static const float k_spark_latency[] = { 34, 31, 32, 28, 26, 27, 23, 22, 20, 19, 19, 18 };
static const float k_spark_uptime[]  = { 96, 97, 98, 97, 99, 99, 98, 99, 100, 99, 100, 100 };

static const char *const k_weekdays[] = { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };
static const float       k_builds[]   = { 42, 68, 57, 84, 76, 31, 26 };

typedef struct sc_accent_opt {
    const char *name;
    uint32_t    hex;
} sc_accent_opt;

static const sc_accent_opt k_accents[] = {
    { "Indigo",     0x4F46E5 },
    { "Violet",     0x7C3AED },
    { "Sky",        0x0284C7 },
    { "Emerald",    0x10B981 },
    { "Amber",      0xD97706 },
    { "Rose",       0xE11D48 },
    { "Terracotta", 0xC2512A }
};
#define K_ACCENT_COUNT 7

/* ============================================================================
 * INITIALIZATION
 * ========================================================================= */

void showcase_init(showcase_app *app, ui_theme_preset initial_theme) {
    unsigned char *p = (unsigned char *)app;
    for (size_t i = 0; i < sizeof(*app); i++) p[i] = 0;

    app->page          = SC_PAGE_OVERVIEW;
    app->comp_tab      = 0;
    app->period_tab    = 1;
    app->theme_idx     = (int)initial_theme;
    app->accent_idx    = 0;
    app->radius_scale  = 1.0f;

    app->edge_cache    = true;
    app->auto_failover = true;
    app->canary_mode   = false;

    app->chk_a         = true;
    app->chk_b         = true;
    app->chk_c         = false;
    app->sw_a          = true;
    app->sw_b          = false;
    app->sw_c          = true;
    app->radio_plan    = 1;
    app->slider_cpu    = 68.0f;
    app->slider_mem    = 16.0f;
    app->range_lo      = 24.0f;
    app->range_hi      = 78.0f;
    app->replicas      = 4;
    for (int i = 0; i < 5; i++) app->tag_visible[i] = true;
    app->gauge_val     = 76.0f;
    app->acc_open[0]   = true;

    sc_copy(app->inp_service, "vellum-edge-api", sizeof(app->inp_service));
    sc_copy(app->inp_domain,  "api.vellum-ui.dev", sizeof(app->inp_domain));
    sc_copy(app->inp_email,   "elena@vellum.dev", sizeof(app->inp_email));
    sc_copy(app->inp_secret,  "vl_live_98a4f2c1e0", sizeof(app->inp_secret));
    sc_copy(app->inp_notes,
            "Zero-dependency C99 UI engine.\n"
            "Supports CSS Flexbox, spring physics, and crisp HiDPI typography.",
            sizeof(app->inp_notes));
    app->sel_region    = 1;
    app->sel_tier      = 1;

    app->tree_inc      = true;
    app->tree_src      = true;
    app->tree_back     = false;
    app->tree_selected = 0;
    app->wave_freq     = 2.4f;
    app->wave_amp      = 0.65f;

    sc_copy(app->modal_branch, "main", sizeof(app->modal_branch));
    app->modal_env     = 0;
    app->modal_zero_downtime = true;

    /* Populate initial service registry rows */
    const sc_service_row seed[] = {
        { "auth-gateway",     "Elena Rossi",    "ER", { 79, 70, 229, 255 },  "eu-south-1",   0, 34.0f, 12480, false },
        { "billing-engine",   "Marcus Chen",    "MC", { 14, 165, 233, 255 }, "us-east-1",    0, 52.0f,  8920, true  },
        { "realtime-sync",    "Sofia Lindqvist","SL", { 16, 185, 129, 255 }, "eu-central-1", 1, 78.0f, 24150, false },
        { "vector-indexer",   "Liam O'Connor",  "LO", { 217, 119, 6, 255 },  "us-west-2",    2, 89.0f,  6340, false },
        { "media-transcoder", "Aya Takahashi",  "AT", { 225, 29, 72, 255 },  "ap-northeast-1",0, 41.0f, 4190, false },
        { "analytics-ingest", "Noah Becker",    "NB", { 124, 58, 237, 255 }, "eu-central-1", 0, 63.0f, 31800, false },
        { "webhook-worker",   "Clara Moreau",   "CM", { 13, 148, 136, 255 }, "eu-south-1",   3,  8.0f,   420, false },
    };
    app->row_count = (int)(sizeof(seed) / sizeof(seed[0]));
    for (int i = 0; i < app->row_count; i++) app->rows[i] = seed[i];
    app->sort_col = -1;
    app->sort_asc = true;
    app->new_srv_region = 1;

    /* Flexbox Lab defaults */
    app->flex_dir      = 0;
    app->flex_justify  = 3; /* space-between */
    app->flex_align    = 1; /* center */
    app->flex_wrap     = true;
    app->flex_grow_mid = false;
    app->flex_gap      = 12.0f;
    app->flex_pad      = 20.0f;
    app->flex_items    = 5;

    /* Phase 1 GPU, CSS Grid, Assets & Visual FX Studio defaults */
    app->p1_blur_radius   = 14.0f;
    app->p1_glass_alpha   = 0.34f;
    app->p1_blend_idx     = 0; /* Screen */
    app->p1_dash_progress = 0.78f;
    app->p1_dash_anim     = true;
    app->p1_rot_deg       = -11.0f;
    app->p1_rot_clicks    = 0;
    app->p1_pinch_zoom    = 1.0f;
    app->p1_grid_cols     = 3;
    sc_copy(app->p1_last_drop, "Drop any PNG, WebP, SVG, or data file from your OS file manager", sizeof(app->p1_last_drop));
}

/* ============================================================================
 * PAGE 1: EXECUTIVE OVERVIEW & LIVE ANALYTICS
 * ========================================================================= */

static void draw_kpi_card(const char *id, const char *title, const char *value,
                          const char *delta, ui_variant delta_var,
                          const float *spark, int spark_n, ui_color spark_col) {
    const ui_theme *t = ui_get_theme();
    UI_CARD(.id = id, .width = UI_GROW(1), .min_w = 205.0f, .padding = UI_PAD_ALL(18.0f),
            .gap = 10.0f, .interactive = true, .transition = 0.16f,
            .hover = { .border_color = t->border_strong, .translate_y = -1.5f, .has_translate_y = true,
                       .shadow = t->shadow_md, .has_shadow = true }) {
        UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
            ui_text_ex(title, .size = t->font_size_sm + 0.5f, .weight = UI_WEIGHT_MEDIUM,
                       .color = t->text_muted, .wrap = UI_WRAP_NONE);
            ui_badge(delta, delta_var);
        }
        UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_END, .gap = 12.0f) {
            ui_text_ex(value, .size = 24.0f, .weight = UI_WEIGHT_BOLD,
                       .line_height = 1.15f, .wrap = UI_WRAP_NONE);
            ui_sparkline(id, spark, spark_n, 78.0f, 30.0f, spark_col);
        }
    }
}

static void draw_page_overview(showcase_app *app) {
    const ui_theme *t = ui_get_theme();
    static const char *const periods[] = { "7D", "30D", "90D", "1Y" };
    static const char *const mrr_vals[] = { "$68.4k", "$84.2k", "$92.6k", "$108.9k" };
    static const char *const mrr_dlt[]  = { "+8.2%",  "+18.4%", "+24.1%", "+41.6%"  };
    static const char *const lat_vals[] = { "19.4ms", "18.1ms", "17.6ms", "16.8ms"  };
    int p = app->period_tab;

    /* Page title & timeframe segmented control */
    UI_ROW(.width = UI_FILL, .wrap = true, .gap = 12.0f,
           .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        UI_COL(.gap = 3.0f) {
            ui_h2("Workspace Overview");
            ui_text_muted("Real-time telemetry, revenue growth, and cluster health rendered natively in C99.");
        }
        ui_tabs("period_tabs", &app->period_tab, periods, 4, UI_TABS_SEGMENTED);
    }

    /* 4 Responsive KPI Metric Cards */
    UI_ROW(.width = UI_FILL, .wrap = true, .gap = 14.0f) {
        draw_kpi_card("kpi_mrr", "Monthly Revenue", mrr_vals[p], mrr_dlt[p],
                      UI_VAR_SUCCESS, k_spark_mrr, 12, t->accent);
        draw_kpi_card("kpi_nodes", "Active Edge Nodes", "48 / 50", "+4 online",
                      UI_VAR_PRIMARY, k_spark_nodes, 12, t->chart[1]);
        draw_kpi_card("kpi_lat", "Global P99 Latency", lat_vals[p], "-6.2ms",
                      UI_VAR_INFO, k_spark_latency, 12, t->success);
        draw_kpi_card("kpi_sla", "Availability SLA", "99.98%", "Healthy",
                      UI_VAR_SUCCESS, k_spark_uptime, 12, t->chart[3]);
    }

    /* Main Charts Row: Spline Area Chart + Regional Donut Chart */
    UI_ROW(.width = UI_FILL, .wrap = true, .gap = 16.0f, .align = UI_ALIGN_STRETCH) {
        UI_CARD(.id = "rev_chart_card", .width = UI_GROW(2.0f), .min_w = 420.0f, .gap = 8.0f) {
            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_START) {
                UI_COL(.gap = 2.0f) {
                    ui_h3("Revenue & Active Workloads");
                    ui_text_muted("Hover over the chart to inspect monthly data points.");
                }
                ui_status_badge("Live stream", UI_VAR_SUCCESS);
            }
            const ui_chart_series series[2] = {
                { "Revenue",   k_rev_data[p], t->accent,   true },
                { "Workloads", k_usr_data[p], t->chart[1], true }
            };
            ui_line_chart("main_spline", series, 2, k_months, 12, 215.0f, "$", "k");
        }

        UI_CARD(.id = "donut_card", .width = UI_GROW(1.0f), .min_w = 270.0f,
                .gap = 14.0f, .justify = UI_JUSTIFY_BETWEEN) {
            UI_COL(.gap = 2.0f) {
                ui_h3("Traffic by Region");
                ui_text_muted("Hover any ring segment for share.");
            }
            const ui_donut_slice slices[4] = {
                { "Europe",   42.0f, t->chart[0] },
                { "Americas", 31.0f, t->chart[1] },
                { "Asia-Pac", 19.0f, t->chart[2] },
                { "Other",     8.0f, t->chart[3] }
            };
            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_CENTER) {
                ui_donut_chart("region_donut", slices, 4, 152.0f, 20.0f, "84.2M", "req / day");
            }
            UI_COL(.width = UI_FILL, .gap = 6.0f) {
                for (int i = 0; i < 4; i++) {
                    UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                        UI_ROW(.gap = 8.0f, .align = UI_ALIGN_CENTER) {
                            UI_BOX(.width = UI_PX(8.5f), .height = UI_PX(8.5f),
                                   .radius = UI_RADIUS_FULL, .bg = slices[i].color) {}
                            ui_text_small(slices[i].label, t->text_secondary);
                        }
                        ui_text_ex(ui_fmt("%.0f%%", (double)slices[i].value),
                                   .family = UI_FONT_MONO, .size = t->font_size_xs,
                                   .weight = UI_WEIGHT_SEMIBOLD, .color = t->text_primary);
                    }
                }
            }
        }
    }

    /* Bottom Row: Weekly Bar Chart + Interactive Runtime Controls */
    UI_ROW(.width = UI_FILL, .wrap = true, .gap = 16.0f, .align = UI_ALIGN_STRETCH) {
        UI_CARD(.id = "bar_card", .width = UI_GROW(1.1f), .min_w = 340.0f, .gap = 12.0f) {
            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                UI_COL(.gap = 2.0f) {
                    ui_h3("Weekly Deployments");
                    ui_text_muted("Automated CI/CD production releases per day.");
                }
                ui_badge("384 total", UI_VAR_NEUTRAL);
            }
            ui_bar_chart("weekly_bars", k_builds, k_weekdays, 7, 185.0f, t->accent, "");
        }

        UI_CARD(.id = "ops_card", .width = UI_GROW(1.0f), .min_w = 320.0f, .gap = 10.0f) {
            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                UI_COL(.gap = 2.0f) {
                    ui_h3("Cluster Policy");
                    ui_text_muted("Spring-animated retained switches with instant state.");
                }
                if (ui_button_ex("Deploy", .id = "ov_deploy", .size = UI_SZ_SM,
                                 .variant = UI_BTN_SOFT, .icon = UI_ICON_ROCKET)) {
                    app->deploy_modal_open = true;
                }
            }
            if (ui_switch_card("sw_edge", "Global Edge Caching",
                               "Serve static assets from 48 PoP edge locations.", &app->edge_cache)) {
                ui_toast(app->edge_cache ? UI_VAR_SUCCESS : UI_VAR_NEUTRAL,
                         "Edge Caching updated",
                         app->edge_cache ? "Global edge cache is now active." : "Edge cache bypassed.");
            }
            if (ui_switch_card("sw_fail", "Automatic Multi-AZ Failover",
                               "Reroute unhealthy nodes in under 250ms.", &app->auto_failover)) {
                ui_toast(UI_VAR_INFO, "Failover policy saved",
                         app->auto_failover ? "Multi-AZ protection enabled." : "Manual failover mode.");
            }
            if (ui_switch_card("sw_can", "Canary Traffic Splitting (10%)",
                               "Gradually shift production traffic to new builds.", &app->canary_mode)) {
                ui_toast(app->canary_mode ? UI_VAR_WARNING : UI_VAR_NEUTRAL,
                         "Canary routing changed",
                         app->canary_mode ? "10% traffic routed to canary pool." : "100% traffic on stable.");
            }
        }
    }
}

/* ============================================================================
 * PAGE 2: FULL COMPONENT GALLERY
 * ========================================================================= */

static void draw_comp_controls(showcase_app *app) {

    UI_ROW(.width = UI_FILL, .wrap = true, .gap = 16.0f, .align = UI_ALIGN_STRETCH) {
        /* Buttons showcase */
        UI_CARD(.width = UI_GROW(1), .min_w = 360.0f, .gap = 14.0f) {
            ui_h3("Buttons & Icon Actions");
            ui_text_muted("Six semantic variants, three density sizes, icons, loading spinners, and tooltips.");

            ui_label("Variants");
            UI_ROW(.width = UI_FILL, .wrap = true, .gap = 8.0f, .align = UI_ALIGN_CENTER) {
                if (ui_button_ex("Primary", .variant = UI_BTN_PRIMARY, .icon = UI_ICON_SPARKLES))
                    ui_toast(UI_VAR_PRIMARY, "Primary clicked", "Gradient accent button with crisp elevation.");
                if (ui_button_ex("Secondary", .variant = UI_BTN_SECONDARY))
                    ui_toast(UI_VAR_NEUTRAL, "Secondary clicked", "Subtle surface fill button.");
                if (ui_button_ex("Outline", .variant = UI_BTN_OUTLINE, .icon = UI_ICON_DOWNLOAD))
                    ui_toast(UI_VAR_INFO, "Export started", "Downloading report bundle...");
                if (ui_button_ex("Soft", .variant = UI_BTN_SOFT, .icon = UI_ICON_ZAP))
                    ui_toast(UI_VAR_PRIMARY, "Quick boost", "Soft accent-tinted button.");
                if (ui_button_ex("Ghost", .variant = UI_BTN_GHOST))
                    ui_toast(UI_VAR_NEUTRAL, "Ghost action", "Zero-chrome button with smooth hover.");
                if (ui_button_ex("Danger", .variant = UI_BTN_DANGER, .icon = UI_ICON_TRASH))
                    app->confirm_modal_open = true;
            }

            ui_label("Sizes, States & Icon Tooltips");
            UI_ROW(.width = UI_FILL, .wrap = true, .gap = 8.0f, .align = UI_ALIGN_CENTER) {
                ui_button_ex("Small", .size = UI_SZ_SM, .variant = UI_BTN_OUTLINE);
                ui_button_ex("Medium", .size = UI_SZ_MD, .variant = UI_BTN_OUTLINE);
                ui_button_ex("Large CTA", .size = UI_SZ_LG, .variant = UI_BTN_PRIMARY,
                             .trailing_icon = UI_ICON_ARROW_UP_RIGHT);
                ui_button_ex(app->btn_loading ? "Syncing..." : "Sync",
                             .id = "btn_sync_demo", .variant = UI_BTN_SECONDARY,
                             .loading = app->btn_loading, .icon = UI_ICON_REFRESH);
                if (ui_button_ex(app->btn_loading ? "Stop" : "Test Loader",
                                 .size = UI_SZ_SM, .variant = UI_BTN_GHOST)) {
                    app->btn_loading = !app->btn_loading;
                }
                ui_button_ex("Disabled", .variant = UI_BTN_OUTLINE, .disabled = true);
            }

            UI_ROW(.gap = 8.0f, .align = UI_ALIGN_CENTER) {
                ui_icon_button("ib_copy", UI_ICON_COPY, UI_BTN_OUTLINE, "Copy to clipboard");
                ui_icon_button("ib_edit", UI_ICON_EDIT, UI_BTN_OUTLINE, "Edit configuration");
                ui_icon_button("ib_star", UI_ICON_STAR, UI_BTN_SOFT, "Star repository");
                ui_icon_button("ib_bell", UI_ICON_BELL, UI_BTN_GHOST, "Notifications");
                ui_icon_button("ib_heart", UI_ICON_HEART, UI_BTN_GHOST, "Add to favorites");
            }
        }

        /* Badges, Dismissible Tags & Avatars */
        UI_CARD(.width = UI_GROW(1), .min_w = 340.0f, .gap = 14.0f) {
            ui_h3("Badges, Chips & Avatars");
            ui_text_muted("Status indicators, dismissible filter chips, and presence avatars.");

            ui_label("Status & Semantic Badges");
            UI_ROW(.width = UI_FILL, .wrap = true, .gap = 8.0f, .align = UI_ALIGN_CENTER) {
                ui_status_badge("Operational", UI_VAR_SUCCESS);
                ui_status_badge("Deploying", UI_VAR_INFO);
                ui_status_badge("Degraded", UI_VAR_WARNING);
                ui_status_badge("Incident", UI_VAR_DANGER);
                ui_badge("v1.1 C99", UI_VAR_PRIMARY);
                ui_badge("MIT License", UI_VAR_OUTLINE);
            }

            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                ui_label("Dismissible Tags (click x)");
                if (ui_button_ex("Reset tags", .size = UI_SZ_SM, .variant = UI_BTN_GHOST)) {
                    for (int i = 0; i < 5; i++) app->tag_visible[i] = true;
                }
            }
            UI_ROW(.width = UI_FILL, .wrap = true, .gap = 7.0f, .min_h = 28.0f) {
                static const char *const tnames[] = { "C99 Core", "Flexbox", "Zero-Malloc", "HiDPI", "WASM" };
                static const ui_variant tvars[] = {
                    UI_VAR_PRIMARY, UI_VAR_INFO, UI_VAR_SUCCESS, UI_VAR_WARNING, UI_VAR_NEUTRAL
                };
                for (int i = 0; i < 5; i++) {
                    if (app->tag_visible[i]) {
                        if (ui_tag(tnames[i], tnames[i], tvars[i], true)) {
                            app->tag_visible[i] = false;
                        }
                    }
                }
            }

            ui_label("Avatars with Live Status Dots");
            UI_ROW(.gap = 12.0f, .align = UI_ALIGN_CENTER) {
                ui_avatar("ER", 38.0f, ui_hex(0x4F46E5), 1);
                ui_avatar("MC", 38.0f, ui_hex(0x0EA5E9), 1);
                ui_avatar("SL", 38.0f, ui_hex(0x10B981), 3);
                ui_avatar("AT", 38.0f, ui_hex(0xE11D48), 2);
                ui_avatar("NB", 38.0f, ui_hex(0x7C3AED), 0);
                ui_spacer();
                ui_code("ui_avatar()");
            }
        }
    }

    /* Selection controls + Sliders row */
    UI_ROW(.width = UI_FILL, .wrap = true, .gap = 16.0f, .align = UI_ALIGN_STRETCH) {
        UI_CARD(.width = UI_GROW(1), .min_w = 340.0f, .gap = 14.0f) {
            ui_h3("Checkboxes, Switches & Radios");
            UI_ROW(.width = UI_FILL, .wrap = true, .gap = 28.0f) {
                UI_COL(.gap = 10.0f) {
                    ui_label("Checkboxes");
                    ui_checkbox("c1", "Subpixel font hinting", &app->chk_a);
                    ui_checkbox("c2", "Hardware VSync", &app->chk_b);
                    ui_checkbox("c3", "Verbose layout trace", &app->chk_c);
                }
                UI_COL(.gap = 10.0f) {
                    ui_label("Spring Switches");
                    ui_switch("s1", "Smooth animations", &app->sw_a);
                    ui_switch("s2", "Compact density", &app->sw_b);
                    ui_switch("s3", "Keyboard focus rings", &app->sw_c);
                }
                UI_COL(.gap = 10.0f) {
                    ui_label("Radio Group");
                    ui_radio("r0", "Hobby (Free)", &app->radio_plan, 0);
                    ui_radio("r1", "Pro Studio ($29)", &app->radio_plan, 1);
                    ui_radio("r2", "Enterprise", &app->radio_plan, 2);
                }
            }
        }

        UI_CARD(.width = UI_GROW(1), .min_w = 340.0f, .gap = 13.0f) {
            ui_h3("Sliders, Range & Stepper");
            ui_slider_ex("sl_cpu", &app->slider_cpu, 0.0f, 100.0f,
                         .label = "CPU Autoscale Threshold", .step = 1.0f, .fmt = "%.0f%%");
            ui_slider_ex("sl_mem", &app->slider_mem, 2.0f, 64.0f,
                         .label = "Memory Allocation", .step = 2.0f, .fmt = "%.0f GB");
            ui_label("Target Latency Window (Dual-Thumb Range)");
            ui_range_slider("sl_rng", &app->range_lo, &app->range_hi, 0.0f, 120.0f, "%.0f ms");
            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                ui_label("Replica Instances");
                ui_stepper("st_rep", &app->replicas, 1, 32, 1);
            }
        }
    }
}

static void draw_comp_forms(showcase_app *app) {
    const ui_theme *t = ui_get_theme();
    bool email_bad = (app->inp_email[0] != '\0') &&
                     (!sc_has_char(app->inp_email, '@') || !sc_has_char(app->inp_email, '.'));

    UI_ROW(.width = UI_FILL, .wrap = true, .gap = 16.0f, .align = UI_ALIGN_START) {
        UI_CARD(.width = UI_GROW(1.3f), .min_w = 380.0f, .gap = 14.0f) {
            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                UI_COL(.gap = 2.0f) {
                    ui_h3("Create Cloud Service");
                    ui_text_muted("Full UTF-8 cursor, drag select, double-click word, Ctrl+A/C/X/V & Ctrl+Z undo.");
                }
                ui_badge("Interactive Form", UI_VAR_PRIMARY);
            }

            UI_ROW(.width = UI_FILL, .wrap = true, .gap = 12.0f) {
                UI_COL(.width = UI_GROW(1), .min_w = 180.0f, .gap = 6.0f) {
                    ui_label("Service Name");
                    ui_input_ex("f_srv", app->inp_service, sizeof(app->inp_service),
                                .placeholder = "my-service", .icon = UI_ICON_TERMINAL, .clearable = true);
                }
                UI_COL(.width = UI_GROW(1), .min_w = 180.0f, .gap = 6.0f) {
                    ui_label("Custom Domain");
                    ui_input_ex("f_dom", app->inp_domain, sizeof(app->inp_domain),
                                .placeholder = "app.example.com", .icon = UI_ICON_GLOBE, .clearable = true);
                }
            }

            UI_ROW(.width = UI_FILL, .wrap = true, .gap = 12.0f) {
                UI_COL(.width = UI_GROW(1), .min_w = 180.0f, .gap = 6.0f) {
                    ui_label("Primary Region (Floating Select)");
                    ui_select_ex("f_reg", &app->sel_region, k_regions, 5, .icon = UI_ICON_GLOBE);
                }
                UI_COL(.width = UI_GROW(1), .min_w = 180.0f, .gap = 6.0f) {
                    ui_label("Compute Tier");
                    ui_select_ex("f_tier", &app->sel_tier, k_tiers, 4, .icon = UI_ICON_ZAP);
                }
            }

            UI_ROW(.width = UI_FILL, .wrap = true, .gap = 12.0f) {
                UI_COL(.width = UI_GROW(1), .min_w = 180.0f, .gap = 6.0f) {
                    ui_label("Alert Email (Live Validation)");
                    ui_input_ex("f_mail", app->inp_email, sizeof(app->inp_email),
                                .placeholder = "you@company.com", .icon = UI_ICON_MAIL,
                                .invalid = email_bad, .clearable = true);
                    if (email_bad) {
                        ui_text_small("Please enter a valid email address containing '@' and '.'.", t->danger);
                    }
                }
                UI_COL(.width = UI_GROW(1), .min_w = 180.0f, .gap = 6.0f) {
                    ui_label("API Signing Secret (Click Eye)");
                    ui_input_ex("f_sec", app->inp_secret, sizeof(app->inp_secret),
                                .placeholder = "Secret key...", .icon = UI_ICON_LOCK,
                                .password = true, .monospace = true);
                }
            }

            UI_COL(.width = UI_FILL, .gap = 6.0f) {
                UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN) {
                    ui_label("Deployment Notes (Multi-line Textarea)");
                    ui_text_small(ui_fmt("%zu / %zu chars", sc_len(app->inp_notes), sizeof(app->inp_notes) - 1),
                                  t->text_muted);
                }
                ui_textarea("f_notes", app->inp_notes, sizeof(app->inp_notes),
                            "Write release notes...", 92.0f);
            }

            ui_divider();
            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_END, .gap = 10.0f) {
                if (ui_button_ex("Reset", .variant = UI_BTN_OUTLINE)) {
                    sc_copy(app->inp_service, "vellum-edge-api", sizeof(app->inp_service));
                    sc_copy(app->inp_email, "elena@vellum.dev", sizeof(app->inp_email));
                    ui_toast(UI_VAR_NEUTRAL, "Form reset", "Restored default service settings.");
                }
                if (ui_button_ex("Save & Provision", .variant = UI_BTN_PRIMARY,
                                 .icon = UI_ICON_CHECK, .disabled = email_bad || !app->inp_service[0])) {
                    ui_toast(UI_VAR_SUCCESS, "Service provisioned",
                             ui_fmt("%s deployed to %s.", app->inp_service, k_region_codes[app->sel_region]));
                }
            }
        }

        /* Live Summary Preview Card */
        UI_CARD(.width = UI_GROW(0.75f), .min_w = 270.0f, .gap = 12.0f) {
            ui_h3("Live State Binding");
            ui_text_muted("Vellum binds directly to your plain C structs with zero observers or boilerplate.");
            UI_COL(.width = UI_FILL, .padding = UI_PAD_ALL(14.0f), .gap = 8.0f,
                   .bg = t->bg_subtle, .border = UI_BORDER(1.0f, t->border),
                   .radius = UI_RADIUS(t->radius_md)) {
                ui_text_ex(ui_fmt("service = \"%s\"", app->inp_service),
                           .family = UI_FONT_MONO, .size = t->font_size_sm, .color = t->accent);
                ui_text_ex(ui_fmt("domain  = \"%s\"", app->inp_domain),
                           .family = UI_FONT_MONO, .size = t->font_size_sm);
                ui_text_ex(ui_fmt("region  = \"%s\"", k_region_codes[app->sel_region]),
                           .family = UI_FONT_MONO, .size = t->font_size_sm);
                ui_text_ex(ui_fmt("tier    = %d", app->sel_tier),
                           .family = UI_FONT_MONO, .size = t->font_size_sm);
                ui_text_ex(ui_fmt("valid   = %s", email_bad ? "false" : "true"),
                           .family = UI_FONT_MONO, .size = t->font_size_sm,
                           .color = email_bad ? t->danger : t->success);
            }
            ui_divider_label("SHORTCUTS");
            UI_COL(.width = UI_FILL, .gap = 7.0f) {
                UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN) {
                    ui_text_small("Command Palette", t->text_secondary); ui_kbd("Ctrl+K");
                }
                UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN) {
                    ui_text_small("Box-Model Inspector", t->text_secondary); ui_kbd("F12");
                }
                UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN) {
                    ui_text_small("Undo / Redo Edit", t->text_secondary); ui_kbd("Ctrl+Z / Y");
                }
                UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN) {
                    ui_text_small("Focus Navigation", t->text_secondary); ui_kbd("Tab");
                }
            }
        }
    }
}

static void draw_comp_overlays(showcase_app *app) {
    const ui_theme *t = ui_get_theme();

    UI_ROW(.width = UI_FILL, .wrap = true, .gap = 16.0f, .align = UI_ALIGN_STRETCH) {
        UI_CARD(.width = UI_GROW(1), .min_w = 340.0f, .gap = 14.0f) {
            ui_h3("Modals, Command Palette & Toasts");
            ui_text_muted("True z-indexed stacking contexts with backdrop scrims, focus trapping & Escape dismiss.");

            ui_label("Modal Dialogs & Fuzzy Command Palette");
            UI_ROW(.width = UI_FILL, .wrap = true, .gap = 8.0f) {
                if (ui_button_ex("Launch Deploy Modal", .variant = UI_BTN_PRIMARY, .icon = UI_ICON_ROCKET))
                    app->deploy_modal_open = true;
                if (ui_button_ex("Confirm Dialog", .variant = UI_BTN_OUTLINE, .icon = UI_ICON_SHIELD))
                    app->confirm_modal_open = true;
                if (ui_button_ex("Command Palette", .variant = UI_BTN_SOFT, .icon = UI_ICON_COMMAND))
                    app->cmd_palette_open = true;
            }

            ui_label("Stacked Toast Notifications");
            UI_ROW(.width = UI_FILL, .wrap = true, .gap = 8.0f) {
                if (ui_button_ex("Success Toast", .size = UI_SZ_SM, .variant = UI_BTN_OUTLINE, .icon = UI_ICON_CHECK_CIRCLE))
                    ui_toast(UI_VAR_SUCCESS, "Build succeeded", "Compiled 8 modules in 140ms with zero warnings.");
                if (ui_button_ex("Info Toast", .size = UI_SZ_SM, .variant = UI_BTN_OUTLINE, .icon = UI_ICON_INFO))
                    ui_toast(UI_VAR_INFO, "Snapshot saved", "Exported 2x HiDPI PNG via Cairo backend.");
                if (ui_button_ex("Warning Toast", .size = UI_SZ_SM, .variant = UI_BTN_OUTLINE, .icon = UI_ICON_ALERT))
                    ui_toast(UI_VAR_WARNING, "High memory pressure", "Node eu-west-2 reached 86% allocation.");
                if (ui_button_ex("Error Toast", .size = UI_SZ_SM, .variant = UI_BTN_OUTLINE, .icon = UI_ICON_X_CIRCLE))
                    ui_toast(UI_VAR_DANGER, "Connection refused", "Retrying upstream TLS handshake in 2s...");
            }

            ui_label("Progress Bars & Radial Gauges");
            ui_slider_ex("sl_gauge", &app->gauge_val, 0.0f, 100.0f,
                         .label = "Drive Live Progress", .step = 1.0f, .fmt = "%.0f%%");
            ui_progress("pg_main", app->gauge_val * 0.01f, 8.0f, t->accent);
            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_AROUND, .align = UI_ALIGN_CENTER,
                   .padding = UI_PAD_TOP(6.0f)) {
                ui_progress_ring("rg1", app->gauge_val * 0.01f, 68.0f, 6.5f, t->accent,
                                 ui_fmt("%.0f%%", (double)app->gauge_val));
                ui_progress_ring("rg2", 0.92f, 68.0f, 6.5f, t->success, "92%");
                ui_progress_ring("rg3", 0.44f, 68.0f, 6.5f, t->warning, "44%");
                ui_spinner(28.0f, t->info);
            }
        }

        UI_CARD(.width = UI_GROW(1), .min_w = 340.0f, .gap = 12.0f) {
            ui_h3("Semantic Alerts & Accordions");
            ui_alert(UI_VAR_INFO, "Zero External Core Dependencies",
                     "Vellum's C99 core uses a deterministic frame arena and emits portable 2D commands.");
            ui_alert(UI_VAR_SUCCESS, "All 42 Unit Tests Passing",
                     "Verified with GCC, Clang, AddressSanitizer, UndefinedBehaviorSanitizer, and wasm-ld.");
            ui_alert(UI_VAR_WARNING, "Approaching Soft Rate Limit",
                     "84% of monthly included edge requests consumed on the Pro plan.");

            if (ui_accordion_begin("acc0", "How does Vellum's hybrid architecture work?", &app->acc_open[0])) {
                ui_text_muted("You declare UI trees each frame using clean C99 compound-literal macros, while Vellum retains smooth animations, scroll inertia, focus, and text selection automatically.");
                ui_accordion_end();
            }
            if (ui_accordion_begin("acc1", "How easy is writing a custom GPU backend?", &app->acc_open[1])) {
                ui_text_muted("Implement a single measure_text callback and a ~200-line switch over ui_cmd_list (rect, border, shadow, text, line, arc, path, clip).");
                ui_accordion_end();
            }
            if (ui_accordion_begin("acc2", "Can Vellum run without malloc?", &app->acc_open[2])) {
                ui_text_muted("Yes! Call ui_create_in_memory() with a static byte array and compile with -DVELLUM_FREESTANDING for embedded or bare-metal WASM.");
                ui_accordion_end();
            }
        }
    }
}

static void draw_comp_nav_canvas(showcase_app *app) {
    const ui_theme *t = ui_get_theme();
    static const char *const file_snippets[] = {
        "/* include/vellum.h */\nUI_CARD(.width = UI_PX(360), .gap = 12) {\n    ui_h3(\"Hello Vellum\");\n    if (ui_button(\"Click me\")) {\n        ui_toast(UI_VAR_SUCCESS, \"Hi!\", \"From C99\");\n    }\n}",
        "/* src/vl_layout.c — 6-Pass CSS Flexbox */\nvl_pass_fit_width(ctx);\nvl_pass_resolve_width(ctx);\nvl_pass_wrap_text(ctx);\nvl_pass_fit_height(ctx);\nvl_pass_resolve_height(ctx);\nvl_position_node(ctx, 0, vp, 0);",
        "/* src/vl_anim.c — Damped Harmonic Spring */\nfloat disp  = s->val - target;\nfloat accel = -stiffness * disp - damping * s->vel;\ns->vel += accel * h;\ns->val += s->vel * h;",
        "/* backends/vellum_sdl2_cairo.c */\nvl_sdl2_run(&(vl_sdl2_app_desc){\n    .title    = \"My Native App\",\n    .width    = 1280, .height = 800,\n    .on_frame = my_app_frame,\n});"
    };

    UI_ROW(.width = UI_FILL, .wrap = true, .gap = 16.0f, .align = UI_ALIGN_STRETCH) {
        /* Hierarchical Tree View + Source Preview */
        UI_CARD(.width = UI_GROW(1), .min_w = 340.0f, .gap = 12.0f) {
            ui_h3("Project Tree View");
            ui_text_muted("Click folders to expand/collapse or select a C source file to inspect.");

            UI_COL(.width = UI_FILL, .padding = UI_PAD_ALL(6.0f), .gap = 2.0f,
                   .bg = t->bg_subtle, .border = UI_BORDER(1.0f, t->border),
                   .radius = UI_RADIUS(t->radius_md)) {
                ui_tree_node("t_inc", "include/", UI_ICON_FOLDER, 0, false, &app->tree_inc, false);
                if (app->tree_inc) {
                    if (ui_tree_node("t_f0", "vellum.h", UI_ICON_CODE, 1, true, NULL, app->tree_selected == 0))
                        app->tree_selected = 0;
                }
                ui_tree_node("t_src", "src/", UI_ICON_FOLDER, 0, false, &app->tree_src, false);
                if (app->tree_src) {
                    if (ui_tree_node("t_f1", "vl_layout.c", UI_ICON_FILE, 1, true, NULL, app->tree_selected == 1))
                        app->tree_selected = 1;
                    if (ui_tree_node("t_f2", "vl_anim.c", UI_ICON_FILE, 1, true, NULL, app->tree_selected == 2))
                        app->tree_selected = 2;
                }
                ui_tree_node("t_bk", "backends/", UI_ICON_FOLDER, 0, false, &app->tree_back, false);
                if (app->tree_back) {
                    if (ui_tree_node("t_f3", "vellum_sdl2_cairo.c", UI_ICON_TERMINAL, 1, true, NULL, app->tree_selected == 3))
                        app->tree_selected = 3;
                }
            }

            UI_COL(.width = UI_FILL, .padding = UI_PAD_ALL(14.0f),
                   .bg = t->is_dark ? ui_hex(0x090C12) : ui_hex(0x0F172A),
                   .radius = UI_RADIUS(t->radius_md)) {
                ui_text_opt(&(ui_text_desc){
                    .text = file_snippets[app->tree_selected % 4],
                    .family = UI_FONT_MONO, .size = 12.0f, .line_height = 1.55f,
                    .color = ui_hex(0xE2E8F0), .wrap = UI_WRAP_NONE
                });
            }
        }

        /* Live 60fps Custom 2D Vector Canvas */
        UI_CARD(.width = UI_GROW(1.15f), .min_w = 360.0f, .gap = 12.0f) {
            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                UI_COL(.gap = 2.0f) {
                    ui_h3("Custom 2D Vector Canvas");
                    ui_text_muted("Real-time 60fps harmonic synthesizer using ui_canvas_* primitives.");
                }
                ui_code("ui_canvas_begin()");
            }

            ui_canvas cv = ui_canvas_begin("synth_canvas", UI_FILL, UI_PX(195.0f));
            if (cv.rect.w > 10.0f && cv.rect.h > 10.0f) {
                ui_color cbg = t->is_dark ? ui_darken(t->bg_input, 0.2f) : t->bg_subtle;
                ui_canvas_rect(cv.rect, UI_RADIUS(t->radius_md), cbg);

                /* Subtle oscilloscope grid */
                float cy = cv.rect.y + cv.rect.h * 0.5f;
                for (int g = 1; g < 4; g++) {
                    float gy = cv.rect.y + cv.rect.h * ((float)g * 0.25f);
                    ui_canvas_line(cv.rect.x, gy, cv.rect.x + cv.rect.w, gy, 1.0f, t->border_subtle);
                }
                for (int g = 1; g < 8; g++) {
                    float gx = cv.rect.x + cv.rect.w * ((float)g * 0.125f);
                    ui_canvas_line(gx, cv.rect.y, gx, cv.rect.y + cv.rect.h, 1.0f, t->border_subtle);
                }

                float tm = ui_time();
                const int segs = 48;
                for (int layer = 0; layer < 3; layer++) {
                    ui_path_op ops[50];
                    float freq = app->wave_freq * (1.0f + (float)layer * 0.35f);
                    float amp = (cv.rect.h * 0.36f) * app->wave_amp * (1.0f - (float)layer * 0.22f);
                    float phase = tm * (2.2f + (float)layer * 0.7f) + (float)layer * 1.1f;
                    for (int k = 0; k <= segs; k++) {
                        float u = (float)k / (float)segs;
                        float env = sc_sin(u * 3.14159265f);
                        float px = cv.rect.x + u * cv.rect.w;
                        float py = cy + sc_sin(u * freq * 6.28318f + phase) * amp * env;
                        ops[k] = (ui_path_op){ k == 0 ? UI_PATH_MOVE : UI_PATH_LINE, px, py, 0, 0, 0, 0 };
                    }
                    ui_color wc = t->chart[layer];
                    ui_canvas_path(ops, segs + 1, layer == 0 ? 2.5f : 1.7f,
                                   layer == 0 ? wc : ui_alpha(wc, 0.7f), false);
                }

                if (cv.hovered) {
                    ui_canvas_line(cv.mouse.x, cv.rect.y, cv.mouse.x, cv.rect.y + cv.rect.h,
                                   1.0f, ui_alpha(t->accent, 0.5f));
                    ui_canvas_circle(cv.mouse.x, cv.mouse.y, 6.0f,
                                     ui_alpha(t->accent, 0.25f), 2.0f, t->accent);
                }
                ui_canvas_border(cv.rect, UI_RADIUS(t->radius_md), 1.0f, t->border);
            }
            ui_canvas_end();

            UI_ROW(.width = UI_FILL, .gap = 16.0f) {
                ui_slider_ex("w_freq", &app->wave_freq, 0.8f, 5.0f, .label = "Frequency", .fmt = "%.1f Hz");
                ui_slider_ex("w_amp",  &app->wave_amp,  0.1f, 1.0f, .label = "Amplitude", .fmt = "%.0f%%");
            }
        }
    }
}

static void draw_page_components(showcase_app *app) {
    static const char *const sub_tabs[] = {
        "Controls & Buttons",
        "Forms & Text Editing",
        "Feedback & Overlays",
        "Tree & Vector Canvas"
    };

    UI_COL(.gap = 3.0f) {
        ui_h2("Component Library");
        ui_text_muted("30+ accessible, theme-aware, smoothly animated widgets built on Vellum's declarative C99 core.");
    }

    ui_tabs("comp_subtabs", &app->comp_tab, sub_tabs, 4, UI_TABS_UNDERLINE);

    switch (app->comp_tab) {
        case 0: draw_comp_controls(app); break;
        case 1: draw_comp_forms(app); break;
        case 2: draw_comp_overlays(app); break;
        case 3: draw_comp_nav_canvas(app); break;
    }
}

/* ============================================================================
 * PAGE 3: INTERACTIVE SORTABLE & FILTERABLE DATA TABLE
 * ========================================================================= */

static int sc_compare_rows(const sc_service_row *a, const sc_service_row *b, int col) {
    switch (col) {
        case 1: return sc_icmp(a->name, b->name);
        case 2: return sc_icmp(a->region, b->region);
        case 3: return a->status - b->status;
        case 4: return (a->cpu < b->cpu) ? -1 : (a->cpu > b->cpu ? 1 : 0);
        case 5: return a->rps - b->rps;
        default: return 0;
    }
}

static void draw_page_table(showcase_app *app) {
    const ui_theme *t = ui_get_theme();
    static const char *const status_filter[] = {
        "All Statuses", "Healthy", "Deploying", "Warning", "Paused"
    };
    static const char *const status_names[] = {
        "Healthy", "Deploying", "Warning", "Paused"
    };
    static const ui_variant status_vars[] = {
        UI_VAR_SUCCESS, UI_VAR_INFO, UI_VAR_WARNING, UI_VAR_NEUTRAL
    };

    UI_ROW(.width = UI_FILL, .wrap = true, .gap = 12.0f,
           .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        UI_COL(.gap = 3.0f) {
            ui_h2("Service Registry");
            ui_text_muted("Sortable columns, instant search filtering, bulk selection, and rich custom cells.");
        }
        if (ui_button_ex("Add Service", .variant = UI_BTN_PRIMARY, .icon = UI_ICON_PLUS)) {
            app->new_srv_name[0] = '\0';
            app->new_srv_owner[0] = '\0';
            app->add_row_modal_open = true;
        }
    }

    /* Filter toolbar */
    int sel_count = 0;
    for (int i = 0; i < app->row_count; i++) if (app->rows[i].selected) sel_count++;

    UI_ROW(.width = UI_FILL, .wrap = true, .gap = 10.0f, .align = UI_ALIGN_CENTER) {
        ui_input_ex("tbl_search", app->table_search, sizeof(app->table_search),
                    .placeholder = "Filter by service, owner, or region...",
                    .icon = UI_ICON_SEARCH, .clearable = true, .width = UI_PX(300.0f));
        ui_select_ex("tbl_fstat", &app->table_filter_status, status_filter, 5,
                     .icon = UI_ICON_FILTER, .width = UI_PX(185.0f));
        ui_spacer();
        if (sel_count > 0) {
            ui_badge(ui_fmt("%d selected", sel_count), UI_VAR_PRIMARY);
            if (ui_button_ex("Restart", .size = UI_SZ_SM, .variant = UI_BTN_OUTLINE, .icon = UI_ICON_REFRESH)) {
                ui_toast(UI_VAR_SUCCESS, "Rolling restart triggered",
                         ui_fmt("Restarting %d selected service(s).", sel_count));
            }
            if (ui_button_ex("Clear", .size = UI_SZ_SM, .variant = UI_BTN_GHOST)) {
                for (int i = 0; i < app->row_count; i++) app->rows[i].selected = false;
            }
        }
    }

    /* Build filtered & sorted index array */
    int order[16];
    int shown = 0;
    for (int i = 0; i < app->row_count; i++) {
        const sc_service_row *r = &app->rows[i];
        if (app->table_filter_status > 0 && r->status != app->table_filter_status - 1) continue;
        if (app->table_search[0] &&
            !sc_icontains(r->name, app->table_search) &&
            !sc_icontains(r->owner, app->table_search) &&
            !sc_icontains(r->region, app->table_search)) continue;
        order[shown++] = i;
    }
    if (app->sort_col >= 1) {
        for (int i = 1; i < shown; i++) {
            int key = order[i];
            int j = i - 1;
            while (j >= 0) {
                int cmp = sc_compare_rows(&app->rows[order[j]], &app->rows[key], app->sort_col);
                if (!app->sort_asc) cmp = -cmp;
                if (cmp <= 0) break;
                order[j + 1] = order[j];
                j--;
            }
            order[j + 1] = key;
        }
    }

    const ui_table_col cols[] = {
        { "",                UI_PX(46.0f),   false, UI_ALIGN_CENTER },
        { "Service / Owner", UI_GROW(1.8f),  true,  UI_ALIGN_START  },
        { "Region",          UI_GROW(1.0f),  true,  UI_ALIGN_START  },
        { "Status",          UI_PX(126.0f),  true,  UI_ALIGN_START  },
        { "CPU Load",        UI_GROW(1.1f),  true,  UI_ALIGN_START  },
        { "Throughput",      UI_PX(118.0f),  true,  UI_ALIGN_END    },
        { "Action",          UI_PX(76.0f),   false, UI_ALIGN_CENTER },
    };

    ui_table_begin("services_tbl", cols, 7);
    ui_table_header(&app->sort_col, &app->sort_asc);

    if (shown == 0) {
        UI_ROW(.width = UI_FILL, .padding = UI_PAD_ALL(32.0f),
               .justify = UI_JUSTIFY_CENTER, .align = UI_ALIGN_CENTER) {
            ui_text_muted("No services match your current search and filter criteria.");
        }
    }

    for (int k = 0; k < shown; k++) {
        sc_service_row *r = &app->rows[order[k]];
        ui_table_row_begin(order[k], r->selected);

        UI_TABLE_CELL(0) { ui_checkbox("_rc", NULL, &r->selected); }
        UI_TABLE_CELL(1) {
            ui_avatar(r->initials, 30.0f, r->avatar_col, r->status == 0 ? 1 : 0);
            UI_COL(.width = UI_FILL, .gap = 1.0f) {
                ui_text_ex(r->name, .weight = UI_WEIGHT_SEMIBOLD, .wrap = UI_WRAP_ELLIPSIS, .width = UI_FILL);
                ui_text_small(r->owner, t->text_muted);
            }
        }
        UI_TABLE_CELL(2) { ui_code(r->region); }
        UI_TABLE_CELL(3) { ui_status_badge(status_names[r->status % 4], status_vars[r->status % 4]); }
        UI_TABLE_CELL(4) {
            ui_color pcol = r->cpu > 80.0f ? t->danger : (r->cpu > 65.0f ? t->warning : t->accent);
            UI_ROW(.width = UI_FILL, .gap = 8.0f, .align = UI_ALIGN_CENTER) {
                ui_progress("_cpu", r->cpu * 0.01f, 6.5f, pcol);
                ui_text_ex(ui_fmt("%.0f%%", (double)r->cpu), .family = UI_FONT_MONO,
                           .size = t->font_size_xs, .color = t->text_muted, .wrap = UI_WRAP_NONE);
            }
        }
        UI_TABLE_CELL(5) {
            ui_text_ex(ui_fmt("%d/s", r->rps), .family = UI_FONT_MONO,
                       .size = t->font_size_sm, .weight = UI_WEIGHT_MEDIUM, .wrap = UI_WRAP_NONE);
        }
        UI_TABLE_CELL(6) {
            if (ui_icon_button("_redep", UI_ICON_ROCKET, UI_BTN_GHOST, "Trigger deploy")) {
                r->status = (r->status == 1) ? 0 : 1;
                ui_toast(UI_VAR_INFO, r->name,
                         r->status == 1 ? "Rolling deployment started." : "Deployment marked healthy.");
            }
        }

        ui_table_row_end();
    }

    UI_ROW(.width = UI_FILL, .padding = UI_PAD(10.0f, 16.0f), .bg = t->bg_subtle,
           .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        ui_text_small(ui_fmt("Showing %d of %d services  (click column headers to sort)",
                             shown, app->row_count), t->text_muted);
        ui_text_small("0 heap allocations per frame", t->text_muted);
    }
    ui_table_end();
}

/* ============================================================================
 * PAGE 4: INTERACTIVE CSS FLEXBOX PLAYGROUND + LIVE C99 CODE GENERATOR
 * ========================================================================= */

static void draw_page_flexlab(showcase_app *app) {
    const ui_theme *t = ui_get_theme();
    static const char *const dirs[] = { "Row", "Column" };
    static const char *const just_names[] = {
        "JUSTIFY_START", "JUSTIFY_CENTER", "JUSTIFY_END",
        "JUSTIFY_BETWEEN", "JUSTIFY_AROUND", "JUSTIFY_EVENLY"
    };
    static const char *const just_short[] = {
        "Start", "Center", "End", "Between", "Around", "Evenly"
    };
    static const char *const align_names[] = {
        "ALIGN_START", "ALIGN_CENTER", "ALIGN_END", "ALIGN_STRETCH"
    };
    static const char *const align_short[] = { "Start", "Center", "End", "Stretch" };
    static const ui_align align_vals[] = {
        UI_ALIGN_START, UI_ALIGN_CENTER, UI_ALIGN_END, UI_ALIGN_STRETCH
    };

    UI_ROW(.width = UI_FILL, .wrap = true, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        UI_COL(.gap = 3.0f) {
            ui_h2("Interactive CSS Flexbox Lab");
            ui_text_muted("Experiment with Vellum's 6-pass flexbox engine and copy the exact C99 code.");
        }
        if (ui_button_ex(ui_get_inspector(ui_get_context()) ? "Disable Inspector" : "Toggle Box Inspector",
                         .variant = UI_BTN_SOFT, .icon = UI_ICON_INSPECT)) {
            ui_toggle_inspector(ui_get_context());
        }
    }

    UI_ROW(.width = UI_FILL, .wrap = true, .gap = 16.0f, .align = UI_ALIGN_START) {
        /* Left controls panel */
        UI_CARD(.width = UI_PX(320.0f), .gap = 13.0f) {
            ui_h3("Container Properties");

            ui_label("flex-direction");
            ui_tabs("fl_dir", &app->flex_dir, dirs, 2, UI_TABS_SEGMENTED);

            ui_label("justify-content");
            ui_select("fl_just", &app->flex_justify, just_short, 6);

            ui_label("align-items");
            ui_tabs("fl_aln", &app->flex_align, align_short, 4, UI_TABS_SEGMENTED);

            ui_slider_ex("fl_gap", &app->flex_gap, 0.0f, 32.0f,
                         .label = "gap", .step = 2.0f, .fmt = "%.0fpx");
            ui_slider_ex("fl_pad", &app->flex_pad, 8.0f, 36.0f,
                         .label = "padding", .step = 2.0f, .fmt = "%.0fpx");

            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                ui_label("Child boxes");
                ui_stepper("fl_cnt", &app->flex_items, 2, 8, 1);
            }
            ui_switch("fl_wrap", "flex-wrap: wrap", &app->flex_wrap);
            ui_switch("fl_grow", "Item #2 flex-grow: 1", &app->flex_grow_mid);
        }

        /* Right live flexbox stage + live generated C99 code */
        UI_COL(.width = UI_GROW(1), .min_w = 380.0f, .gap = 16.0f) {
            UI_CARD(.width = UI_FILL, .gap = 12.0f) {
                UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                    ui_h4("Live Flexbox Stage");
                    ui_badge(app->flex_dir == 0 ? "UI_ROW" : "UI_COL", UI_VAR_PRIMARY);
                }

                UI_BOX(.id = "flexbox_stage",
                       .dir = app->flex_dir == 0 ? UI_DIR_ROW : UI_DIR_COL,
                       .has_dir = true,
                       .wrap = app->flex_wrap && app->flex_dir == 0,
                       .justify = (ui_justify)app->flex_justify,
                       .align = align_vals[app->flex_align],
                       .width = UI_FILL,
                       .height = UI_PX(240.0f),
                       .padding = UI_PAD_ALL(app->flex_pad),
                       .gap = app->flex_gap,
                       .bg = t->bg_subtle,
                       .border = UI_BORDER(1.0f, t->border_strong),
                       .radius = UI_RADIUS(t->radius_lg),
                       .overflow_y = UI_OVERFLOW_AUTO) {

                    static const float item_heights[] = { 54, 74, 48, 66, 58, 72, 50, 62 };
                    static const float item_widths[]  = { 86, 102, 78, 94, 88, 84, 92, 80 };
                    bool stretch = (align_vals[app->flex_align] == UI_ALIGN_STRETCH);

                    for (int i = 0; i < app->flex_items; i++) {
                        bool grow_this = (i == 1 && app->flex_grow_mid);
                        ui_color col = t->chart[i % 6];
                        ui_size iw = (app->flex_dir == 0)
                                     ? (grow_this ? UI_GROW(1) : UI_PX(item_widths[i]))
                                     : (stretch ? UI_FIT : UI_PX(item_widths[i] + 40.0f));
                        ui_size ih = (app->flex_dir == 1)
                                     ? (grow_this ? UI_GROW(1) : UI_PX(34.0f))
                                     : (stretch ? UI_FIT : UI_PX(item_heights[i]));

                        UI_ID_INDEX(i) {
                            UI_COL(.id = ui_fmt("item_%d", i + 1),
                                   .width = iw, .height = ih, .min_w = 64.0f, .min_h = 30.0f,
                                   .padding = UI_PAD(6.0f, 12.0f),
                                   .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER,
                                   .bg = col,
                                   .gradient = ui_linear_gradient(145.0f, ui_lighten(col, 0.10f), ui_darken(col, 0.06f)),
                                   .radius = UI_RADIUS(t->radius_md),
                                   .shadow = t->shadow_sm) {
                                ui_text_ex(grow_this ? ui_fmt("#%d (grow)", i + 1) : ui_fmt("#%d", i + 1),
                                           .weight = UI_WEIGHT_BOLD, .color = ui_contrast_text(col),
                                           .wrap = UI_WRAP_NONE);
                            }
                        }
                    }
                }
            }

            /* Auto-generated copyable C99 snippet */
            const char *snippet = ui_fmt(
                "%s(.width = UI_FILL, .height = UI_PX(240),\n"
                "       .justify = UI_%s, .align = UI_%s,\n"
                "       .padding = UI_PAD_ALL(%.0f), .gap = %.0f%s) {\n"
                "    for (int i = 0; i < %d; i++) {\n"
                "        ui_item_card(i%s);\n"
                "    }\n"
                "}",
                app->flex_dir == 0 ? "UI_ROW" : "UI_COL",
                just_names[app->flex_justify],
                align_names[app->flex_align],
                (double)app->flex_pad,
                (double)app->flex_gap,
                (app->flex_wrap && app->flex_dir == 0) ? ", .wrap = true" : "",
                app->flex_items,
                app->flex_grow_mid ? ", i == 1 ? UI_GROW(1) : UI_PX(90)" : ""
            );

            UI_CARD(.width = UI_FILL, .padding = UI_PAD_ALL(16.0f), .gap = 10.0f) {
                UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                    ui_label("Generated C99 Code");
                    if (ui_button_ex("Copy C99", .size = UI_SZ_SM, .variant = UI_BTN_OUTLINE, .icon = UI_ICON_COPY)) {
                        ui_set_clipboard(snippet);
                        ui_toast(UI_VAR_SUCCESS, "Copied to clipboard", "Paste directly into your C99 source file.");
                    }
                }
                UI_COL(.width = UI_FILL, .padding = UI_PAD_ALL(14.0f),
                       .bg = ui_hex(0x0F172A), .radius = UI_RADIUS(t->radius_md)) {
                    ui_text_opt(&(ui_text_desc){
                        .text = snippet, .family = UI_FONT_MONO, .size = 12.0f,
                        .line_height = 1.55f, .color = ui_hex(0xE2E8F0), .wrap = UI_WRAP_NONE
                    });
                }
            }
        }
    }
}

/* ============================================================================
 * PAGE 5: PHASE 1 STUDIO — GPU FX, CSS 2D GRID, TEXTURES/9-SLICE, DASH & DND
 * ========================================================================= */

/* Lazily register zero-malloc procedural RGBA textures + 9-slice + sprite sheet per ui_ctx */
static void sc_ensure_phase1_assets(ui_ctx *ctx, showcase_app *app) {
    ui_image_info_t info;
    if (app->p1_tex_aurora != 0 && ui_image_info(ctx, app->p1_tex_aurora, &info)) return;

    /* 1. 96x64 vivid HDR-style Aurora Mesh texture */
    static uint8_t s_aurora[96 * 64 * 4];
    for (int y = 0; y < 64; y++) {
        float fy = (float)y / 63.0f;
        for (int x = 0; x < 96; x++) {
            float fx = (float)x / 95.0f;
            float w1 = 0.5f + 0.5f * sc_sin(fx * 5.2f + fy * 2.8f);
            float w2 = 0.5f + 0.5f * sc_sin(fx * 3.4f - fy * 4.6f + 1.4f);
            float dy_rib = fy - (0.48f + 0.22f * sc_sin(fx * 6.0f));
            float ribbon = 1.0f - dy_rib * dy_rib * 14.0f;
            if (ribbon < 0.0f) ribbon = 0.0f;
            int r = (int)(18.0f + 185.0f * w1 * (1.0f - fy * 0.4f) + 52.0f * ribbon);
            int g = (int)(26.0f + 168.0f * ribbon + 68.0f * w2);
            int b = (int)(74.0f + 172.0f * w2 + 45.0f * (1.0f - fx));
            uint8_t *p = &s_aurora[(y * 96 + x) * 4];
            p[0] = (uint8_t)(r > 255 ? 255 : r);
            p[1] = (uint8_t)(g > 255 ? 255 : g);
            p[2] = (uint8_t)(b > 255 ? 255 : b);
            p[3] = 255;
        }
    }
    app->p1_tex_aurora = ui_image_register(ctx, s_aurora, 96, 64, UI_IMG_DEFAULT, true);

    /* 2. 48x48 precision 9-slice sculpted cyber-frame (14px unstretched emerald corner rivets) */
    static uint8_t s_frame[48 * 48 * 4];
    for (int y = 0; y < 48; y++) {
        for (int x = 0; x < 48; x++) {
            int dx = x < 24 ? x : (47 - x);
            int dy = y < 24 ? y : (47 - y);
            int edge = dx < dy ? dx : dy;
            uint8_t *p = &s_frame[(y * 48 + x) * 4];
            uint8_t r = 22, g = 28, b = 44, a = 248;
            if (dx + dy < 5) { a = 0; }
            else if (edge <= 1 || dx + dy == 5) { r = 99; g = 102; b = 241; a = 255; }
            else if (edge == 2) { r = 56; g = 189; b = 248; a = 215; }
            else if (edge == 4) { r = 42; g = 50; b = 74; a = 255; }
            if (dx >= 6 && dx <= 9 && dy >= 6 && dy <= 9) { r = 52; g = 211; b = 153; a = 255; }
            p[0] = r; p[1] = g; p[2] = b; p[3] = a;
        }
    }
    app->p1_tex_9slice = ui_image_register(ctx, s_frame, 48, 48, UI_IMG_DEFAULT, true);

    /* 3. 128x32 Zero-malloc Sprite Atlas Strip (4 procedural 32x32 glossy vector gems) */
    static uint8_t s_atlas_mem[128 * 32 * 4];
    static const uint8_t gem_cols[4][3] = {
        { 99, 102, 241 }, { 16, 185, 129 }, { 245, 158, 11 }, { 244, 63, 94 }
    };
    for (int gi = 0; gi < 4; gi++) {
        for (int y = 0; y < 32; y++) {
            for (int x = 0; x < 32; x++) {
                float nx = ((float)x - 15.5f) / 13.5f;
                float ny = ((float)y - 15.5f) / 13.5f;
                float d = (gi % 2 == 0) ? (nx * nx + ny * ny)
                                        : ((nx < 0 ? -nx : nx) + (ny < 0 ? -ny : ny));
                uint8_t *p = &s_atlas_mem[(y * 128 + gi * 32 + x) * 4];
                if (d > 1.0f) { p[0] = p[1] = p[2] = p[3] = 0; }
                else {
                    float hi = 1.0f - d * 0.42f + (nx < 0 && ny < 0 ? 0.25f : 0.0f);
                    int rr = (int)((float)gem_cols[gi][0] * hi);
                    int gg = (int)((float)gem_cols[gi][1] * hi);
                    int bb = (int)((float)gem_cols[gi][2] * hi);
                    p[0] = (uint8_t)(rr > 255 ? 255 : rr);
                    p[1] = (uint8_t)(gg > 255 ? 255 : gg);
                    p[2] = (uint8_t)(bb > 255 ? 255 : bb);
                    p[3] = (d > 0.88f) ? (uint8_t)((1.0f - d) / 0.12f * 255.0f) : 255;
                }
            }
        }
    }
    app->p1_tex_atlas = ui_image_register(ctx, s_atlas_mem, 128, 32, UI_IMG_DEFAULT, true);
}

static void draw_page_phase1(showcase_app *app) {
    ui_ctx *ctx = ui_get_context();
    const ui_theme *t = ui_get_theme();
    sc_ensure_phase1_assets(ctx, app);

    ui_gesture gest = ui_get_gesture();
    if (gest.pinch_delta > 0.01f && (gest.pinch_delta < 0.999f || gest.pinch_delta > 1.001f)) {
        app->p1_pinch_zoom *= gest.pinch_delta;
        if (app->p1_pinch_zoom < 0.5f) app->p1_pinch_zoom = 0.5f;
        if (app->p1_pinch_zoom > 3.0f) app->p1_pinch_zoom = 3.0f;
    }

    UI_ROW(.width = UI_FILL, .wrap = true, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        UI_COL(.gap = 3.0f) {
            UI_ROW(.gap = 8.0f, .align = UI_ALIGN_CENTER) {
                ui_h2("GPU Shaders, CSS Grid & Visual FX Lab");
                ui_badge("GL 3.3 / WebGPU / Wayland", UI_VAR_SUCCESS);
            }
            ui_text_muted("Dual-Kawase frosted glass, W3C blend modes, inset shadows, CSS 2D Grid, 9-slice & atlas textures, dashed paths, and OS file drop.");
        }
    }

    /* Row 1: Real-Time Frosted-Glass Backdrop Blur + W3C Mix Blend Modes & Inset Shadow */
    UI_ROW(.width = UI_FILL, .wrap = true, .gap = 16.0f, .align = UI_ALIGN_STRETCH) {
        UI_CARD(.width = UI_GROW(3), .min_w = 360.0f, .gap = 12.0f) {
            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                ui_h4("Real-Time Backdrop Blur (Glassmorphism)");
                ui_badge(ui_fmt("blur(%.0fpx)", (double)app->p1_blur_radius), UI_VAR_PRIMARY);
            }
            ui_canvas gc = ui_canvas_begin("p1_glass_stage", UI_FILL, UI_PX(188.0f));
            if (gc.rect.w > 4.0f && gc.rect.h > 4.0f) {
                ui_rect r = gc.rect;
                float tm = ui_time();
                ui_canvas_rect_grad(r, UI_RADIUS(t->radius_lg),
                                    ui_linear_gradient(125.0f, ui_hex(0x0F172A), ui_hex(0x1E1B4B)));
                /* Vivid neon color orbs + crisp diagonal grid lines underneath the glass */
                ui_canvas_circle(r.x + r.w * (0.28f + 0.08f * sc_sin(tm * 0.9f)),
                                 r.y + r.h * 0.44f, 56.0f, ui_hex(0x6366F1), 0.0f, UI_COLOR_NONE);
                ui_canvas_circle(r.x + r.w * (0.66f - 0.07f * sc_sin(tm * 0.7f)),
                                 r.y + r.h * 0.56f, 60.0f, ui_hex(0xEC4899), 0.0f, UI_COLOR_NONE);
                ui_canvas_circle(r.x + r.w * 0.48f,
                                 r.y + r.h * (0.35f + 0.09f * sc_sin(tm * 1.1f)), 44.0f,
                                 ui_hex(0x06B6D4), 0.0f, UI_COLOR_NONE);
                ui_canvas_circle(r.x + r.w * 0.79f, r.y + r.h * 0.30f, 32.0f,
                                 ui_hex(0xF59E0B), 0.0f, UI_COLOR_NONE);
                for (int i = 0; i < 8; i++) {
                    float lx = r.x + 24.0f + (float)i * (r.w - 48.0f) / 7.0f;
                    ui_canvas_line(lx, r.y + 10.0f, lx + 22.0f, r.y + r.h - 10.0f,
                                   1.5f, UI_RGBA(255, 255, 255, 58));
                }
                /* Frosted-glass panel: Dual-Kawase blur + specular inset rim + drop shadow! */
                ui_rect gr = { r.x + r.w * 0.09f, r.y + r.h * 0.23f, r.w * 0.82f, r.h * 0.54f };
                ui_canvas_shadow(gr, UI_RADIUS(14.0f),
                                 ui_shadow_make(0.0f, 12.0f, 28.0f, 0.0f, UI_RGBA(0, 0, 0, 125)));
                ui_canvas_backdrop_blur(gr, UI_RADIUS(14.0f), app->p1_blur_radius, 1.25f,
                                        UI_RGBA(255, 255, 255, (uint8_t)(app->p1_glass_alpha * 115.0f)));
                ui_canvas_inset_shadow(gr, UI_RADIUS(14.0f),
                                       ui_shadow_inset(0.0f, 1.5f, 4.0f, 0.0f, UI_RGBA(255, 255, 255, 78)));
                ui_canvas_border(gr, UI_RADIUS(14.0f), 1.0f, UI_RGBA(255, 255, 255, 110));
                ui_canvas_text(gr.x + 20.0f, gr.y + 22.0f, "Frosted Glass HUD  ·  Dual-Kawase",
                               15.0f, UI_WEIGHT_BOLD, ui_hex(0xF8FAFC));
                ui_canvas_text(gr.x + 20.0f, gr.y + 48.0f,
                               "Live multi-pass FBO blur, SDF rounded mask & specular inset rim.",
                               11.5f, UI_WEIGHT_REGULAR, UI_RGBA(241, 245, 249, 224));
                ui_canvas_border(r, UI_RADIUS(t->radius_lg), 1.0f, t->border_strong);
            }
            ui_canvas_end();

            UI_ROW(.width = UI_FILL, .gap = 14.0f) {
                UI_BOX(.width = UI_GROW(1)) {
                    ui_slider_ex("p1_blur", &app->p1_blur_radius, 0.0f, 24.0f,
                                 .label = "Backdrop Blur", .step = 1.0f, .fmt = "%.0f px");
                }
                UI_BOX(.width = UI_GROW(1)) {
                    ui_slider_ex("p1_galpha", &app->p1_glass_alpha, 0.08f, 0.85f,
                                 .label = "Glass Tint", .step = 0.02f, .fmt = "%.2f");
                }
            }
        }

        UI_CARD(.width = UI_GROW(2), .min_w = 300.0f, .gap = 12.0f) {
            static const char *const blend_lbls[] = { "Screen", "Add", "Overlay", "Lighten", "Multiply" };
            static const ui_blend_mode blend_modes[] = {
                UI_BLEND_SCREEN, UI_BLEND_ADD, UI_BLEND_OVERLAY, UI_BLEND_LIGHTEN, UI_BLEND_MULTIPLY
            };
            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                ui_h4("W3C Blend Modes & Inset Well");
                ui_badge(blend_lbls[app->p1_blend_idx % 5], UI_VAR_WARNING);
            }
            ui_canvas bc = ui_canvas_begin("p1_blend_well", UI_FILL, UI_PX(188.0f));
            if (bc.rect.w > 4.0f && bc.rect.h > 4.0f) {
                ui_rect r = bc.rect;
                ui_canvas_rect(r, UI_RADIUS(t->radius_lg),
                               (app->p1_blend_idx == 4) ? ui_hex(0xF1F5F9) : ui_hex(0x0B0F19));
                float cx = r.x + r.w * 0.5f, cy = r.y + r.h * 0.54f;
                float rad = (r.h < r.w ? r.h : r.w) * 0.30f, off = rad * 0.55f;
                ui_canvas_blend_push(blend_modes[app->p1_blend_idx % 5]);
                ui_canvas_circle(cx - off, cy + off * 0.42f, rad, UI_RGBA(244,  63,  94, 235), 0.0f, UI_COLOR_NONE);
                ui_canvas_circle(cx + off, cy + off * 0.42f, rad, UI_RGBA( 59, 130, 246, 235), 0.0f, UI_COLOR_NONE);
                ui_canvas_circle(cx,       cy - off * 0.62f, rad, UI_RGBA( 16, 185, 129, 235), 0.0f, UI_COLOR_NONE);
                ui_canvas_blend_pop();
                /* Deep concave sculpted cavity rim via inset box-shadow */
                ui_canvas_inset_shadow(r, UI_RADIUS(t->radius_lg),
                                       ui_shadow_inset(0.0f, 4.0f, 16.0f, 2.0f, UI_RGBA(0, 0, 0, 155)));
                ui_canvas_border(r, UI_RADIUS(t->radius_lg), 1.0f, t->border);
            }
            ui_canvas_end();
            ui_tabs("p1_blend_tabs", &app->p1_blend_idx, blend_lbls, 5, UI_TABS_SEGMENTED);
        }
    }

    /* Row 2: CSS 2D Grid Bento Layout + GPU Texture + Sprite Atlas + Crisp 9-Slice + Rotated Hit-Test */
    UI_CARD(.width = UI_FILL, .gap = 14.0f) {
        UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
            UI_COL(.gap = 2.0f) {
                ui_h4("CSS 2D Grid Layout + Raster Texture, Sprite Atlas & 9-Slice Engine");
                ui_text_small("UI_GRID(3) — repeat(3, 1fr) with col_span = 2 hero cells & zero-distortion 9-slice skin",
                              t->text_muted);
            }
            ui_badge("UI_GRID(3)", UI_VAR_PRIMARY);
        }

        UI_GRID(3, .id = "p1_bento_grid", .width = UI_FILL, .gap = 14.0f, .row_gap = 14.0f) {
            /* Cell [0..1, span 2]: GPU-sampled RGBA Aurora Mesh texture with COVER fit & rounded corners */
            UI_COL(.col_span = 2, .width = UI_FILL, .padding = UI_PAD_ALL(14.0f), .gap = 10.0f,
                   .bg = t->bg_subtle, .border = UI_BORDER(1.0f, t->border),
                   .radius = UI_RADIUS(t->radius_md)) {
                UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                    ui_text_ex("GPU-Sampled RGBA Texture (col_span = 2)", .weight = UI_WEIGHT_SEMIBOLD);
                    ui_badge("PNG / JPEG / WebP / SVG", UI_VAR_SUCCESS);
                }
                ui_image_ex(app->p1_tex_aurora, .width = UI_FILL, .height = UI_PX(96.0f),
                            .fit = UI_FIT_COVER, .radius = UI_RADIUS(10.0f));
            }

            /* Cell [2]: Sprite Atlas sub-UV rendering */
            UI_COL(.width = UI_FILL, .padding = UI_PAD_ALL(14.0f), .gap = 10.0f,
                   .bg = t->bg_subtle, .border = UI_BORDER(1.0f, t->border),
                   .radius = UI_RADIUS(t->radius_md), .justify = UI_JUSTIFY_BETWEEN) {
                UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                    ui_text_ex("Sprite Atlas", .weight = UI_WEIGHT_SEMIBOLD);
                    ui_badge("UV Batch", UI_VAR_INFO);
                }
                UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_EVENLY, .align = UI_ALIGN_CENTER,
                       .padding = UI_PAD(8.0f, 0.0f)) {
                    for (int gi = 0; gi < 4; gi++) {
                        ui_uv_rect uv = { (float)gi * 0.25f, 0.0f, (float)(gi + 1) * 0.25f, 1.0f };
                        ui_image_ex(app->p1_tex_atlas, .width = UI_PX(38.0f), .height = UI_PX(38.0f),
                                    .uv = uv, .tint = UI_COLOR_WHITE);
                    }
                }
                ui_text_small("4 UV sub-rects in 1 texture", t->text_muted);
            }

            /* Cell [row 1, 0..1, span 2]: Crisp 9-Slice Cyber Panel (48x48 -> Full Width) */
            UI_BOX(.col_span = 2, .width = UI_FILL, .height = UI_PX(86.0f)) {
                ui_canvas c9 = ui_canvas_begin("p1_9slice_cv", UI_FILL, UI_FILL);
                if (c9.rect.w > 4.0f && c9.rect.h > 4.0f) {
                    ui_canvas_image_9slice(app->p1_tex_9slice, c9.rect,
                                           UI_9SLICE_ALL(14.0f), UI_COLOR_WHITE);
                    ui_canvas_text(c9.rect.x + 22.0f, c9.rect.y + 20.0f,
                                   "Crisp 9-Slice Scalable Frame  (48x48 tex -> Full Column Span)",
                                   13.5f, UI_WEIGHT_SEMIBOLD, ui_hex(0xF8FAFC));
                    ui_canvas_text(c9.rect.x + 22.0f, c9.rect.y + 44.0f,
                                   "Emerald corner pins stay razor-sharp 1:1 while beveled borders stretch seamlessly.",
                                   12.0f, UI_WEIGHT_REGULAR, ui_hex(0x94A3B8));
                }
                ui_canvas_end();
            }

            /* Cell [row 1, 2]: Exact Inverse-Affine 2D Transform Hit-Testing */
            UI_COL(.width = UI_FILL, .height = UI_PX(86.0f), .padding = UI_PAD_ALL(12.0f), .gap = 8.0f,
                   .bg = t->bg_subtle, .border = UI_BORDER(1.0f, t->border),
                   .radius = UI_RADIUS(t->radius_md), .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER) {
                ui_response rot_btn = ui_box_begin(&(ui_box_desc){
                    .id = "p1_rot_hit", .padding = UI_PAD(8.0f, 16.0f),
                    .bg = t->accent, .radius = UI_RADIUS(t->radius_md),
                    .rotate_deg = app->p1_rot_deg,
                    .interactive = true, .cursor = UI_CURSOR_POINTER,
                    .hover = { .bg = t->accent_hover },
                    .transition = 0.14f
                });
                ui_text_ex(ui_fmt("Rotated Hit (%d)", app->p1_rot_clicks),
                           .size = 12.0f, .weight = UI_WEIGHT_SEMIBOLD, .color = t->text_on_accent);
                ui_box_end();
                if (rot_btn.clicked) {
                    app->p1_rot_clicks++;
                    app->p1_rot_deg = (app->p1_rot_deg < 0.0f) ? 11.0f : -11.0f;
                }
            }
        }
    }

    /* Row 3: SVG Dashed Strokes & Path-Length Reveal + OS File Drag-and-Drop Zone */
    UI_ROW(.width = UI_FILL, .wrap = true, .gap = 16.0f, .align = UI_ALIGN_STRETCH) {
        UI_CARD(.width = UI_GROW(3), .min_w = 340.0f, .gap = 12.0f) {
            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                ui_h4("SVG Dashed Strokes & Path-Length Reveal");
                ui_badge(ui_fmt("%.0f%% drawn", (double)(app->p1_dash_progress * 100.0f)), UI_VAR_SUCCESS);
            }
            ui_canvas dc = ui_canvas_begin("p1_dash_cv", UI_FILL, UI_PX(136.0f));
            if (dc.rect.w > 4.0f && dc.rect.h > 4.0f) {
                ui_rect r = dc.rect;
                float tm = ui_time();
                ui_canvas_rect(r, UI_RADIUS(t->radius_md), t->bg_subtle);
                for (int g = 1; g <= 3; g++) {
                    float gy = r.y + r.h * ((float)g * 0.25f);
                    ui_canvas_line_dashed(r.x + 14.0f, gy, r.x + r.w - 14.0f, gy, 1.0f,
                                          ui_alpha(t->border_strong, 0.55f), UI_DASH(5.0f, 5.0f, -tm * 12.0f));
                }
                float x0 = r.x + 20.0f, x3 = r.x + r.w - 20.0f, sp = x3 - x0, ym = r.y + r.h * 0.52f;
                ui_path_op curve1[3] = {
                    { UI_PATH_MOVE,  x0, ym + 32.0f, 0, 0, 0, 0 },
                    { UI_PATH_CUBIC, x0 + sp*0.22f, ym - 64.0f, x0 + sp*0.38f, ym + 58.0f, x0 + sp*0.54f, ym - 12.0f },
                    { UI_PATH_CUBIC, x0 + sp*0.70f, ym - 70.0f, x0 + sp*0.84f, ym + 40.0f, x3, ym - 32.0f }
                };
                float len = ui_path_length(curve1, 3);
                float vis = len * app->p1_dash_progress;
                ui_canvas_path_dashed(curve1, 3, 3.2f, t->accent, UI_CAP_ROUND,
                                      UI_DASH(vis > 1.0f ? vis : 1.0f, len + 32.0f, 0.0f));
                ui_path_op curve2[2] = {
                    { UI_PATH_MOVE,  x0, ym + 16.0f, 0, 0, 0, 0 },
                    { UI_PATH_CUBIC, x0 + sp*0.30f, ym + 58.0f, x0 + sp*0.65f, ym - 54.0f, x3, ym + 10.0f }
                };
                ui_canvas_path_dashed(curve2, 2, 2.2f, t->success, UI_CAP_ROUND,
                                      UI_DASH4(10.0f, 6.0f, 2.5f, 6.0f, -tm * 28.0f));
                ui_canvas_border(r, UI_RADIUS(t->radius_md), 1.0f, t->border);
            }
            ui_canvas_end();
            ui_slider_ex("p1_dash", &app->p1_dash_progress, 0.05f, 1.0f,
                         .label = "stroke-dashoffset reveal", .step = 0.01f, .fmt = "%.2f");
        }

        UI_CARD(.width = UI_GROW(2), .min_w = 290.0f, .gap = 12.0f) {
            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                ui_h4("OS File Drop & Touch Pinch");
                ui_badge(ui_fmt("Zoom %.0f%%", (double)(app->p1_pinch_zoom * 100.0f)), UI_VAR_INFO);
            }
            const char *const *files = NULL;
            int nd = ui_drop_zone("p1_dropzone", UI_FILL, UI_PX(112.0f),
                                  "Drop files here", "Wayland · XDND v5 · Win32 · Cocoa · Web", &files);
            if (nd > 0 && files && files[0]) {
                app->p1_drop_count += nd;
                sc_copy(app->p1_last_drop, files[0], sizeof(app->p1_last_drop));
                ui_toast(UI_VAR_SUCCESS, "File dropped", app->p1_last_drop);
            }
            ui_text_ex(app->p1_drop_count > 0
                       ? ui_fmt("Drops (%d): %s", app->p1_drop_count, app->p1_last_drop)
                       : app->p1_last_drop,
                       .family = UI_FONT_MONO, .size = 11.0f, .color = t->text_muted,
                       .wrap = UI_WRAP_ELLIPSIS);
        }
    }
}

/* ============================================================================
 * PAGE 6: LIVE DESIGN SYSTEM & THEME STUDIO
 * ========================================================================= */

static void draw_page_themes(showcase_app *app) {
    const ui_theme *t = ui_get_theme();

    UI_COL(.gap = 3.0f) {
        ui_h2("Theme Studio & Design Tokens");
        ui_text_muted("Switch themes, brand accents, and corner geometry live — every widget adapts instantaneously.");
    }

    /* 5 Curated Theme Preset Cards */
    UI_CARD(.width = UI_FILL, .gap = 14.0f) {
        ui_h3("Curated Theme Presets");
        UI_ROW(.width = UI_FILL, .wrap = true, .gap = 12.0f) {
            for (int i = 0; i < UI_THEME_COUNT; i++) {
                ui_theme preview = ui_theme_make((ui_theme_preset)i);
                bool active = (app->theme_idx == i);
                UI_ID_INDEX(i) {
                    ui_response r = ui_col_begin(&(ui_box_desc){
                        .id = "_tcard", .width = UI_GROW(1), .min_w = 155.0f,
                        .padding = UI_PAD_ALL(14.0f), .gap = 10.0f,
                        .bg = preview.bg_canvas,
                        .border = UI_BORDER(active ? 2.0f : 1.0f, active ? t->accent : t->border),
                        .radius = UI_RADIUS(t->radius_lg),
                        .shadow = active ? t->shadow_md : t->shadow_xs,
                        .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
                        .hover = { .translate_y = -2.0f, .has_translate_y = true }
                    });
                    /* Mini preview window inside preset card */
                    UI_COL(.width = UI_FILL, .padding = UI_PAD_ALL(9.0f), .gap = 6.0f,
                           .bg = preview.bg_surface, .border = UI_BORDER(1.0f, preview.border),
                           .radius = UI_RADIUS(6.0f)) {
                        UI_ROW(.gap = 5.0f, .align = UI_ALIGN_CENTER) {
                            UI_BOX(.width = UI_PX(8), .height = UI_PX(8), .radius = UI_RADIUS_FULL, .bg = preview.accent) {}
                            UI_BOX(.width = UI_PX(46), .height = UI_PX(5), .radius = UI_RADIUS_FULL, .bg = preview.text_primary) {}
                        }
                        UI_BOX(.width = UI_PCT(80), .height = UI_PX(4), .radius = UI_RADIUS_FULL, .bg = preview.text_muted) {}
                        UI_ROW(.gap = 5.0f) {
                            UI_BOX(.width = UI_PX(28), .height = UI_PX(10), .radius = UI_RADIUS(3), .bg = preview.accent) {}
                            UI_BOX(.width = UI_PX(28), .height = UI_PX(10), .radius = UI_RADIUS(3), .bg = preview.bg_subtle) {}
                        }
                    }
                    UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                        ui_text_ex(preview.name, .size = t->font_size_sm + 0.5f,
                                   .weight = UI_WEIGHT_SEMIBOLD, .color = preview.text_primary);
                        if (active) ui_icon(UI_ICON_CHECK_CIRCLE, 15.0f, preview.accent);
                    }
                    ui_box_end();

                    if (r.clicked) {
                        app->theme_idx = i;
                        ui_set_theme_preset((ui_theme_preset)i);
                        ui_theme_apply_radius(ui_get_theme_mut(), app->radius_scale);
                        t = ui_get_theme();
                    }
                }
            }
        }
    }

    /* Accent Swatches + Border Radius Geometry */
    UI_ROW(.width = UI_FILL, .wrap = true, .gap = 16.0f, .align = UI_ALIGN_STRETCH) {
        UI_CARD(.width = UI_GROW(1), .min_w = 320.0f, .gap = 14.0f) {
            ui_h3("Brand Accent & Corner Radius");

            ui_label("Primary Accent Color");
            UI_ROW(.width = UI_FILL, .wrap = true, .gap = 12.0f, .align = UI_ALIGN_CENTER) {
                for (int i = 0; i < K_ACCENT_COUNT; i++) {
                    ui_color c = ui_hex(k_accents[i].hex);
                    bool sel = ui_color_eq(t->accent, c);
                    if (ui_color_swatch(k_accents[i].name, c, 30.0f, sel)) {
                        app->accent_idx = i;
                        ui_theme_apply_accent(ui_get_theme_mut(), c);
                        t = ui_get_theme();
                    }
                    ui_tooltip(k_accents[i].name);
                }
            }

            if (ui_slider_ex("th_rad", &app->radius_scale, 0.0f, 1.75f,
                             .label = "Global Border Radius Scale", .step = 0.05f, .fmt = "%.2fx")) {
                ui_theme_apply_radius(ui_get_theme_mut(), app->radius_scale);
                t = ui_get_theme();
            }

            UI_ROW(.gap = 8.0f, .wrap = true) {
                if (ui_button_ex("Sharp (0x)", .size = UI_SZ_SM, .variant = UI_BTN_OUTLINE)) {
                    app->radius_scale = 0.0f;
                    ui_theme_apply_radius(ui_get_theme_mut(), 0.0f);
                }
                if (ui_button_ex("Subtle (0.6x)", .size = UI_SZ_SM, .variant = UI_BTN_OUTLINE)) {
                    app->radius_scale = 0.6f;
                    ui_theme_apply_radius(ui_get_theme_mut(), 0.6f);
                }
                if (ui_button_ex("Default (1.0x)", .size = UI_SZ_SM, .variant = UI_BTN_SOFT)) {
                    app->radius_scale = 1.0f;
                    ui_theme_apply_radius(ui_get_theme_mut(), 1.0f);
                }
                if (ui_button_ex("Rounded (1.6x)", .size = UI_SZ_SM, .variant = UI_BTN_OUTLINE)) {
                    app->radius_scale = 1.6f;
                    ui_theme_apply_radius(ui_get_theme_mut(), 1.6f);
                }
            }
        }

        /* Shadow Elevation Scale */
        UI_CARD(.width = UI_GROW(1), .min_w = 340.0f, .gap = 14.0f) {
            ui_h3("CSS Dual-Layer Box Shadows");
            ui_text_muted("Ambient + key drop-shadow tokens rendered natively across Cairo & Canvas2D.");
            UI_ROW(.width = UI_FILL, .wrap = true, .gap = 14.0f, .padding = UI_PAD(8.0f, 4.0f)) {
                const ui_shadow shs[5] = {
                    t->shadow_xs, t->shadow_sm, t->shadow_md, t->shadow_lg, t->shadow_xl
                };
                static const char *const sh_names[5] = { "XS", "SM", "MD", "LG", "XL" };
                for (int i = 0; i < 5; i++) {
                    UI_COL(.width = UI_GROW(1), .min_w = 64.0f, .height = UI_PX(76.0f),
                           .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER, .gap = 3.0f,
                           .bg = t->bg_elevated, .border = UI_BORDER(1.0f, t->border_subtle),
                           .radius = UI_RADIUS(t->radius_md), .shadow = shs[i]) {
                        ui_text_ex(sh_names[i], .weight = UI_WEIGHT_BOLD, .size = t->font_size_sm);
                        ui_text_ex("shadow", .size = 10.0f, .color = t->text_muted);
                    }
                }
            }
        }
    }

    /* Typography Specimen Card */
    UI_CARD(.width = UI_FILL, .gap = 10.0f) {
        UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
            ui_h3("Typography Scale");
            UI_ROW(.gap = 8.0f, .align = UI_ALIGN_CENTER) {
                ui_code("Inter + JetBrains Mono");
                ui_kbd("UTF-8");
            }
        }
        ui_divider();
        ui_h1("Heading 1  -  Beautiful Native UIs in Pure C");
        ui_h2("Heading 2  -  Declarative Flexbox Without Browser Bloat");
        ui_h3("Heading 3  -  Subpixel Typography, Springs & Design Tokens");
        ui_text("Body copy wraps naturally across container boundaries using Vellum's multi-pass line-breaking engine, maintaining comfortable line-height, clean hierarchy, and effortless readability on both standard and Retina/HiDPI screens.");
    }
}

/* ============================================================================
 * MODALS & COMMAND PALETTE OVERLAYS
 * ========================================================================= */

static void draw_modals_and_palette(ui_ctx *ctx, showcase_app *app) {
    static const char *const envs[] = { "Production (Global)", "Staging (EU)", "Preview Branch" };

    /* 1. Deploy Modal */
    UI_MODAL("deploy_modal", &app->deploy_modal_open,
             .title = "Deploy Release",
             .subtitle = "Configure target environment and rollout strategy.",
             .width = 450.0f) {
        UI_COL(.width = UI_FILL, .gap = 6.0f) {
            ui_label("Git Branch or Tag");
            ui_input_ex("m_branch", app->modal_branch, sizeof(app->modal_branch),
                        .icon = UI_ICON_CODE, .monospace = true, .clearable = true);
        }
        UI_COL(.width = UI_FILL, .gap = 6.0f) {
            ui_label("Environment");
            ui_select("m_env", &app->modal_env, envs, 3);
        }
        ui_switch_card("m_zd", "Zero-Downtime Blue/Green",
                       "Keep previous pods warm for instant rollback.", &app->modal_zero_downtime);
        ui_divider();
        UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_END, .gap = 10.0f) {
            if (ui_button_ex("Cancel", .variant = UI_BTN_OUTLINE)) {
                app->deploy_modal_open = false;
            }
            if (ui_button_ex("Deploy Now", .variant = UI_BTN_PRIMARY, .icon = UI_ICON_ROCKET)) {
                app->deploy_modal_open = false;
                ui_toast(UI_VAR_SUCCESS, "Deployment started",
                         ui_fmt("Shipping '%s' to %s.", app->modal_branch, envs[app->modal_env]));
            }
        }
    }

    /* 2. Destructive Confirm Modal */
    UI_MODAL("confirm_modal", &app->confirm_modal_open,
             .title = "Purge Edge Cache?",
             .subtitle = "Cached objects across all 48 PoPs will be revalidated on next request.",
             .width = 420.0f) {
        ui_alert(UI_VAR_WARNING, "Temporary origin spike expected",
                 "Origin traffic may increase for 30-60 seconds while caches warm back up.");
        UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_END, .gap = 10.0f) {
            if (ui_button_ex("Keep Cache", .variant = UI_BTN_OUTLINE))
                app->confirm_modal_open = false;
            if (ui_button_ex("Purge Globally", .variant = UI_BTN_DANGER, .icon = UI_ICON_TRASH)) {
                app->confirm_modal_open = false;
                ui_toast(UI_VAR_DANGER, "Edge cache purged", "Invalidated 14,820 keys in 92ms.");
            }
        }
    }

    /* 3. Add Table Row Modal */
    UI_MODAL("add_srv_modal", &app->add_row_modal_open,
             .title = "Register New Service",
             .subtitle = "Adds a live entry directly to the Service Registry C struct array.",
             .width = 440.0f) {
        UI_COL(.width = UI_FILL, .gap = 6.0f) {
            ui_label("Service Name");
            ui_input_ex("ns_name", app->new_srv_name, sizeof(app->new_srv_name),
                        .placeholder = "e.g. search-api", .icon = UI_ICON_TERMINAL, .auto_focus = true);
        }
        UI_COL(.width = UI_FILL, .gap = 6.0f) {
            ui_label("Owner");
            ui_input_ex("ns_own", app->new_srv_owner, sizeof(app->new_srv_owner),
                        .placeholder = "e.g. Giulia Conti", .icon = UI_ICON_USERS);
        }
        UI_COL(.width = UI_FILL, .gap = 6.0f) {
            ui_label("Region");
            ui_select("ns_reg", &app->new_srv_region, k_regions, 5);
        }
        UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_END, .gap = 10.0f) {
            if (ui_button_ex("Cancel", .variant = UI_BTN_OUTLINE))
                app->add_row_modal_open = false;
            bool can_add = (app->new_srv_name[0] != '\0') && (app->row_count < 16);
            if (ui_button_ex("Add to Table", .variant = UI_BTN_PRIMARY,
                             .icon = UI_ICON_PLUS, .disabled = !can_add)) {
                sc_service_row *nr = &app->rows[app->row_count++];
                sc_copy(nr->name, app->new_srv_name, sizeof(nr->name));
                sc_copy(nr->owner, app->new_srv_owner[0] ? app->new_srv_owner : "DevOps Bot", sizeof(nr->owner));
                char c0 = nr->owner[0] ? (char)(sc_tolower(nr->owner[0]) - 32) : 'V';
                nr->initials[0] = (c0 >= 'A' && c0 <= 'Z') ? c0 : 'S';
                nr->initials[1] = 'V';
                nr->initials[2] = '\0';
                nr->avatar_col = ui_get_theme()->accent;
                sc_copy(nr->region, k_region_codes[app->new_srv_region % 5], sizeof(nr->region));
                nr->status = 1;
                nr->cpu = 22.0f;
                nr->rps = 1850;
                nr->selected = false;
                app->add_row_modal_open = false;
                ui_toast(UI_VAR_SUCCESS, "Service added", ui_fmt("Registered '%s' in table.", nr->name));
            }
        }
    }

    /* 4. Global Ctrl+K Fuzzy Command Palette */
    static const ui_cmd_action actions[] = {
        { "Go to Overview Dashboard",    "Navigation", "1",   UI_ICON_HOME     },
        { "Go to Component Library",     "Navigation", "2",   UI_ICON_LAYERS   },
        { "Go to Service Data Table",    "Navigation", "3",   UI_ICON_TABLE    },
        { "Go to CSS Flexbox Lab",       "Navigation", "4",   UI_ICON_LAYOUT   },
        { "Go to Theme Studio",          "Navigation", "5",   UI_ICON_PALETTE  },
        { "Deploy New Release...",       "Actions",    "",    UI_ICON_ROCKET   },
        { "Register New Service...",     "Actions",    "",    UI_ICON_PLUS     },
        { "Toggle Light / Dark Theme",   "Theme",      "",    UI_ICON_MOON     },
        { "Switch to Atelier Paper",     "Theme",      "",    UI_ICON_SUN      },
        { "Switch to Fjord Nordic",      "Theme",      "",    UI_ICON_SPARKLES },
        { "Toggle Box-Model Inspector",  "DevTools",   "F12", UI_ICON_INSPECT  },
    };
    int act = ui_command_palette("global_cmd", &app->cmd_palette_open, actions,
                                 (int)(sizeof(actions) / sizeof(actions[0])));
    if (act >= 0) {
        switch (act) {
            case 0: case 1: case 2: case 3: case 4:
                app->page = act;
                ui_scroll_set("main_scroll", 0.0f);
                break;
            case 5: app->deploy_modal_open = true; break;
            case 6: app->page = SC_PAGE_TABLE; app->add_row_modal_open = true; break;
            case 7:
                app->theme_idx = ui_get_theme()->is_dark ? UI_THEME_LIGHT : UI_THEME_DARK;
                ui_set_theme_preset((ui_theme_preset)app->theme_idx);
                break;
            case 8:
                app->theme_idx = UI_THEME_PAPER;
                ui_set_theme_preset(UI_THEME_PAPER);
                break;
            case 9:
                app->theme_idx = UI_THEME_NORDIC;
                ui_set_theme_preset(UI_THEME_NORDIC);
                break;
            case 10:
                ui_toggle_inspector(ctx);
                break;
        }
    }
}

/* ============================================================================
 * ROOT APPLICATION SHELL (Sidebar + Top Header Bar + Scrollable Workspace)
 * ========================================================================= */

void showcase_frame(ui_ctx *ctx, showcase_app *app) {
    const ui_theme *t = ui_get_theme();
    ui_stats st = ui_get_stats(ctx);
    bool compact_sidebar = (st.viewport_w < 860.0f);

    static const char *const page_names[SC_PAGE_COUNT] = {
        "Overview", "Components", "Data Table", "Flexbox Lab", "GPU & FX Lab", "Theme Studio"
    };
    static const ui_icon_id page_icons[SC_PAGE_COUNT] = {
        UI_ICON_HOME, UI_ICON_LAYERS, UI_ICON_TABLE, UI_ICON_LAYOUT, UI_ICON_SPARKLES, UI_ICON_PALETTE
    };

    UI_ROW(.id = "app_shell", .width = UI_FILL, .height = UI_FILL) {
        /* ---- Left Sidebar Navigation ---- */
        if (!compact_sidebar) {
            UI_COL(.id = "sidebar", .width = UI_PX(232.0f), .height = UI_FILL, .no_shrink = true,
                   .padding = UI_PAD_ALL(14.0f), .gap = 12.0f,
                   .bg = t->bg_sidebar, .border = UI_BORDER_RIGHT(1.0f, t->border)) {

                /* Brand mark */
                UI_ROW(.width = UI_FILL, .padding = UI_PAD(4.0f, 4.0f),
                       .gap = 10.0f, .align = UI_ALIGN_CENTER) {
                    UI_BOX(.width = UI_PX(30.0f), .height = UI_PX(30.0f),
                           .radius = UI_RADIUS(8.0f),
                           .gradient = ui_linear_gradient(135.0f, ui_lighten(t->accent, 0.14f), ui_darken(t->accent, 0.10f)),
                           .shadow = t->shadow_sm,
                           .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER, .no_shrink = true) {
                        ui_icon(UI_ICON_LAYERS, 16.5f, t->text_on_accent);
                    }
                    UI_COL(.gap = 0.0f) {
                        ui_text_ex("Vellum UI", .size = 15.0f, .weight = UI_WEIGHT_BOLD,
                                   .line_height = 1.15f, .wrap = UI_WRAP_NONE);
                        ui_text_ex("C99 Framework", .size = 11.0f, .color = t->text_muted,
                                   .line_height = 1.2f, .wrap = UI_WRAP_NONE);
                    }
                    ui_spacer();
                    ui_badge("1.1", UI_VAR_PRIMARY);
                }

                /* Quick Command Palette Search Trigger */
                ui_response srch = ui_row_begin(&(ui_box_desc){
                    .id = "sb_search", .width = UI_FILL, .height = UI_PX(34.0f),
                    .padding = UI_PAD(0.0f, 10.0f), .gap = 8.0f,
                    .align = UI_ALIGN_CENTER,
                    .bg = t->bg_subtle, .border = UI_BORDER(1.0f, t->border),
                    .radius = UI_RADIUS(t->radius_md),
                    .interactive = true, .focusable = true, .cursor = UI_CURSOR_POINTER,
                    .hover = { .border_color = t->border_strong, .bg = t->bg_hover }
                });
                ui_icon(UI_ICON_SEARCH, 14.0f, t->text_muted);
                ui_text_ex("Quick search...", .size = t->font_size_sm,
                           .color = t->text_muted, .width = UI_FILL, .wrap = UI_WRAP_NONE);
                ui_kbd("Ctrl K");
                ui_box_end();
                if (srch.clicked) app->cmd_palette_open = true;

                /* Navigation Section */
                UI_COL(.width = UI_FILL, .gap = 3.0f, .padding = UI_PAD_TOP(2.0f)) {
                    UI_BOX(.padding = UI_PAD4(0, 0, 4, 10)) {
                        ui_text_ex("WORKSPACE", .size = 10.5f, .weight = UI_WEIGHT_SEMIBOLD,
                                   .color = t->text_muted, .wrap = UI_WRAP_NONE);
                    }
                    for (int i = 0; i < SC_PAGE_COUNT; i++) {
                        const char *bdg = (i == SC_PAGE_TABLE) ? ui_fmt("%d", app->row_count) : NULL;
                        if (ui_sidebar_item(ui_fmt("nav_%d", i), page_icons[i],
                                            page_names[i], app->page == i, bdg)) {
                            app->page = i;
                            ui_scroll_set("main_scroll", 0.0f);
                        }
                    }
                }

                ui_spacer();

                /* Live Engine Telemetry Card in Sidebar Footer */
                UI_COL(.width = UI_FILL, .padding = UI_PAD_ALL(11.0f), .gap = 5.0f,
                       .bg = t->bg_subtle, .border = UI_BORDER(1.0f, t->border),
                       .radius = UI_RADIUS(t->radius_md)) {
                    UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                        ui_text_ex("C99 Runtime", .size = 11.0f, .weight = UI_WEIGHT_SEMIBOLD,
                                   .color = t->text_secondary, .wrap = UI_WRAP_NONE);
                        UI_BOX(.width = UI_PX(6.5f), .height = UI_PX(6.5f),
                               .radius = UI_RADIUS_FULL, .bg = t->success) {}
                    }
                    ui_text_ex(ui_fmt("Theme: %s", t->name),
                               .family = UI_FONT_MONO, .size = 10.5f, .color = t->text_muted, .wrap = UI_WRAP_NONE);
                    ui_text_ex("Alloc: 0 malloc / frame",
                               .family = UI_FONT_MONO, .size = 10.5f, .color = t->text_muted, .wrap = UI_WRAP_NONE);
                }
            }
        }

        /* ---- Right Column: Top Bar + Scrollable Main Content ---- */
        UI_COL(.id = "main_area", .width = UI_FILL, .height = UI_FILL, .clip = true) {
            /* Top Header Bar */
            UI_ROW(.id = "topbar", .width = UI_FILL, .height = UI_PX(54.0f), .no_shrink = true,
                   .padding = UI_PAD(0.0f, 22.0f), .gap = 10.0f,
                   .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_BETWEEN,
                   .bg = t->bg_surface, .border = UI_BORDER_BOTTOM(1.0f, t->border)) {

                if (compact_sidebar) {
                    ui_tabs("mobile_nav", &app->page, page_names, SC_PAGE_COUNT, UI_TABS_SEGMENTED);
                } else {
                    const char *crumbs[2] = { "Vellum Studio", page_names[app->page] };
                    if (ui_breadcrumb(crumbs, 2) == 0) {
                        app->page = SC_PAGE_OVERVIEW;
                        ui_scroll_set("main_scroll", 0.0f);
                    }
                }

                UI_ROW(.gap = 8.0f, .align = UI_ALIGN_CENTER) {
                    bool insp = ui_get_inspector(ctx);
                    if (ui_button_ex("Inspect", .id = "hdr_inspect", .size = UI_SZ_SM,
                                     .variant = insp ? UI_BTN_SOFT : UI_BTN_GHOST,
                                     .icon = UI_ICON_INSPECT,
                                     .tooltip = "Inspect CSS Flexbox box model (F12)")) {
                        ui_toggle_inspector(ctx);
                    }
                    if (ui_icon_button("hdr_theme", t->is_dark ? UI_ICON_SUN : UI_ICON_MOON,
                                       UI_BTN_OUTLINE,
                                       t->is_dark ? "Switch to Daylight theme" : "Switch to Obsidian dark theme")) {
                        app->theme_idx = t->is_dark ? UI_THEME_LIGHT : UI_THEME_DARK;
                        ui_set_theme_preset((ui_theme_preset)app->theme_idx);
                        ui_theme_apply_radius(ui_get_theme_mut(), app->radius_scale);
                    }
                    if (ui_button_ex("New Deploy", .id = "hdr_deploy", .size = UI_SZ_SM,
                                     .variant = UI_BTN_PRIMARY, .icon = UI_ICON_ROCKET)) {
                        app->deploy_modal_open = true;
                    }
                }
            }

            /* Scrollable Page Viewport */
            UI_SCROLL("main_scroll", .width = UI_FILL, .height = UI_FILL,
                      .padding = UI_PAD(24.0f, 28.0f), .gap = 20.0f, .align = UI_ALIGN_CENTER) {
                UI_COL(.id = "page_container", .width = UI_FILL, .max_w = 1180.0f, .gap = 18.0f) {
                    switch (app->page) {
                        case SC_PAGE_OVERVIEW:   draw_page_overview(app);   break;
                        case SC_PAGE_COMPONENTS: draw_page_components(app); break;
                        case SC_PAGE_TABLE:      draw_page_table(app);      break;
                        case SC_PAGE_FLEXLAB:    draw_page_flexlab(app);    break;
                        case SC_PAGE_PHASE1:     draw_page_phase1(app);     break;
                        case SC_PAGE_THEMES:     draw_page_themes(app);     break;
                    }
                    ui_gap_box(12.0f);
                }
            }
        }
    }

    draw_modals_and_palette(ctx, app);
}
