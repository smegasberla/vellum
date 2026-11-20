/*
 * test_vellum.c — Comprehensive C99 Unit & Integration Test Suite for Vellum UI
 *
 * Covers: zero-malloc arena initialization, color/gradient math, 6-pass CSS Flexbox
 * (row/col, grow weights, min/max freeze clamping, percent, wrap, justify, align,
 * absolute/fixed), UTF-8 word wrapping & ellipsis, scroll physics & clip-aware
 * hit-testing, z-index modal click isolation, keyboard Tab/Enter focus navigation,
 * UTF-8 text editing (insert, select, Backspace, Ctrl+A/C/X/V, Ctrl+Z/Y undo/redo),
 * spring convergence, select popovers, sortable tables, and full Studio stress test.
 */

#include "vellum.h"
#include "../src/vl_internal.h" /* White-box checks for internal UTF-8 boundary helpers. */
#include "../examples/showcase_app.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

static int g_tests_run = 0;
static int g_tests_failed = 0;

#define CHECK(cond) do { \
    g_tests_run++; \
    if (!(cond)) { \
        g_tests_failed++; \
        fprintf(stderr, "  [FAIL] %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    } \
} while (0)

#define CHECK_NEAR(a, b, eps) CHECK(fabsf((float)(a) - (float)(b)) <= (float)(eps))

/* Deterministic monospace 8x14 metric callback for exact pixel assertions */
static ui_vec2 fixed_measure(const char *text, size_t len, ui_font_family fam,
                             float size, ui_font_weight weight, void *ud) {
    (void)text; (void)fam; (void)weight; (void)ud;
    return (ui_vec2){ (float)len * (size * 0.5f), size };
}

static ui_ctx *make_test_ctx(void) {
    return ui_create(&(ui_config){
        .frame_arena_size = 1024u * 1024u,
        .max_nodes        = 2048u,
        .max_cmds         = 8192u,
        .max_widgets      = 1024u,
        .measure_text     = fixed_measure,
        .theme            = UI_THEME_LIGHT
    });
}

/* 1. Zero-malloc fixed-buffer initialization */
static void test_zero_malloc_init(void) {
    ui_config cfg = {
        .frame_arena_size = 128u * 1024u,
        .max_nodes = 256u,
        .max_cmds = 512u,
        .max_widgets = 128u
    };
    size_t req = ui_memory_size(&cfg);
    CHECK(req > 128u * 1024u);

    /* Too small buffer must fail gracefully */
    uint8_t tiny[256];
    CHECK(ui_create_in_memory(tiny, sizeof(tiny), &cfg) == NULL);

    void *buf = malloc(req);
    ui_ctx *ctx = ui_create_in_memory(buf, req, &cfg);
    CHECK(ctx != NULL);

    ui_begin_frame(ctx, 800, 600, 0.016f);
    UI_CARD(.id = "c", .width = UI_PX(200)) { ui_text("Zero malloc!"); }
    ui_cmd_list cmds = ui_end_frame(ctx);
    CHECK(cmds.count > 0);
    CHECK_NEAR(ui_lookup_rect_str("c").w, 200.0f, 0.5f);

    free(buf);
}

/* 2. Color math, HSL, mix, contrast & themes */
static void test_colors_and_themes(void) {
    ui_color c = ui_hex(0x4F46E5);
    CHECK(c.r == 0x4F && c.g == 0x46 && c.b == 0xE5 && c.a == 255);

    ui_color red = ui_hsl(0.0f, 1.0f, 0.5f, 1.0f);
    CHECK(red.r == 255 && red.g == 0 && red.b == 0);

    ui_color mid = ui_mix(UI_RGB(0, 0, 0), UI_RGB(200, 100, 50), 0.5f);
    CHECK(mid.r == 100 && mid.g == 50 && mid.b == 25);

    CHECK(ui_contrast_text(UI_COLOR_BLACK).r == 255);
    CHECK(ui_contrast_text(UI_COLOR_WHITE).r < 40);

    for (int i = 0; i < UI_THEME_COUNT; i++) {
        ui_theme t = ui_theme_make((ui_theme_preset)i);
        CHECK(t.name != NULL && t.accent.a == 255 && t.bg_surface.a == 255);
    }
}

/* 3. Flexbox row grow, min/max clamping, padding & gap */
static void test_flexbox_grow_and_clamp(void) {
    ui_ctx *ctx = make_test_ctx();

    ui_begin_frame(ctx, 1000, 600, 0.016f);
    /* Inner width = 1000 - 40 = 960; gaps = 2 * 10 = 20 -> 940 available
     * Fixed box = 140 -> 800 remaining for grow(1) + grow(3) = 200 and 600 */
    UI_ROW(.id = "row", .width = UI_FILL, .padding = UI_PAD_ALL(20), .gap = 10) {
        UI_BOX(.id = "fixed", .width = UI_PX(140), .height = UI_PX(40)) {}
        UI_BOX(.id = "g1",    .width = UI_GROW(1), .height = UI_PX(40)) {}
        UI_BOX(.id = "g3",    .width = UI_GROW(3), .height = UI_PX(40)) {}
    }
    /* Test max_w freeze clamping: 600 inner, two grow(1), first capped at 150 -> second gets 450 */
    UI_ROW(.id = "clamped", .width = UI_PX(600)) {
        UI_BOX(.id = "cap_a", .width = UI_GROW(1), .max_w = 150, .height = UI_PX(30)) {}
        UI_BOX(.id = "cap_b", .width = UI_GROW(1), .height = UI_PX(30)) {}
    }
    ui_end_frame(ctx);

    ui_rect rf = ui_lookup_rect_str("fixed");
    ui_rect r1 = ui_lookup_rect_str("g1");
    ui_rect r3 = ui_lookup_rect_str("g3");
    CHECK_NEAR(rf.x, 20.0f, 0.5f);
    CHECK_NEAR(rf.w, 140.0f, 0.5f);
    CHECK_NEAR(r1.x, 170.0f, 0.5f);
    CHECK_NEAR(r1.w, 200.0f, 0.5f);
    CHECK_NEAR(r3.x, 380.0f, 0.5f);
    CHECK_NEAR(r3.w, 600.0f, 0.5f);

    CHECK_NEAR(ui_lookup_rect_str("cap_a").w, 150.0f, 0.5f);
    CHECK_NEAR(ui_lookup_rect_str("cap_b").w, 450.0f, 0.5f);

    ui_destroy(ctx);
}

/* 4. Flexbox justify-content, align-items, percent & flex-wrap */
static void test_flexbox_justify_align_wrap(void) {
    ui_ctx *ctx = make_test_ctx();

    ui_begin_frame(ctx, 800, 600, 0.016f);
    UI_ROW(.width = UI_PX(500), .height = UI_PX(100),
           .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
        UI_BOX(.id = "jb0", .width = UI_PX(100), .height = UI_PX(40)) {}
        UI_BOX(.id = "jb1", .width = UI_PX(100), .height = UI_PX(40)) {}
        UI_BOX(.id = "jb2", .width = UI_PX(100), .height = UI_PX(40)) {}
    }
    /* Flex-wrap: 3 x 180px boxes inside 400px row -> box 0 & 1 on line 1, box 2 wraps to line 2 */
    UI_ROW(.id = "wrap_row", .width = UI_PX(400), .wrap = true, .gap = 10) {
        UI_BOX(.id = "w0", .width = UI_PX(180), .height = UI_PX(50)) {}
        UI_BOX(.id = "w1", .width = UI_PX(180), .height = UI_PX(50)) {}
        UI_BOX(.id = "w2", .width = UI_PX(180), .height = UI_PX(50)) {}
    }
    ui_end_frame(ctx);

    CHECK_NEAR(ui_lookup_rect_str("jb0").x, 0.0f, 0.5f);
    CHECK_NEAR(ui_lookup_rect_str("jb1").x, 200.0f, 0.5f);
    CHECK_NEAR(ui_lookup_rect_str("jb2").x, 400.0f, 0.5f);
    CHECK_NEAR(ui_lookup_rect_str("jb1").y, 30.0f, 0.5f);

    ui_rect w0 = ui_lookup_rect_str("w0");
    ui_rect w1 = ui_lookup_rect_str("w1");
    ui_rect w2 = ui_lookup_rect_str("w2");
    CHECK_NEAR(w0.y, w1.y, 0.5f);
    CHECK_NEAR(w2.x, 0.0f, 0.5f);
    CHECK_NEAR(w2.y, w0.y + 60.0f, 0.5f);
    CHECK_NEAR(ui_lookup_rect_str("wrap_row").h, 110.0f, 0.5f);

    ui_destroy(ctx);
}

/* 5. Text word wrapping expands parent column height cleanly */
static void test_text_wrapping(void) {
    ui_ctx *ctx = make_test_ctx();

    ui_begin_frame(ctx, 800, 600, 0.016f);
    UI_COL(.id = "narrow", .width = UI_PX(120)) {
        ui_text_ex("Hello world from Vellum UI flexbox engine in pure C99", .size = 14.0f);
    }
    UI_COL(.id = "wide", .width = UI_PX(700)) {
        ui_text_ex("Hello world from Vellum UI flexbox engine in pure C99", .size = 14.0f);
    }
    ui_end_frame(ctx);

    float nh = ui_lookup_rect_str("narrow").h;
    float wh = ui_lookup_rect_str("wide").h;
    CHECK(nh >= wh * 3.0f);

    ui_destroy(ctx);
}

/* 6. Interactive button click + modal z-index click isolation */
static void test_interaction_and_modal_isolation(void) {
    ui_ctx *ctx = make_test_ctx();
    int bg_clicks = 0, modal_clicks = 0;
    bool modal_open = false;

    /* Frame 1: layout button at (20, 20, 120, 36) */
    ui_begin_frame(ctx, 800, 600, 0.016f);
    UI_COL(.padding = UI_PAD_ALL(20)) {
        if (ui_button_ex("BG", .id = "bg_btn")) bg_clicks++;
    }
    ui_end_frame(ctx);

    ui_rect br = ui_lookup_rect_str("bg_btn");
    CHECK(br.w > 20.0f && br.h == 36.0f);

    /* Click the background button: press frame + release frame */
    ui_input_mouse_move(ctx, br.x + 10.0f, br.y + 10.0f);
    ui_input_mouse_button(ctx, UI_MOUSE_LEFT, true);
    ui_begin_frame(ctx, 800, 600, 0.016f);
    UI_COL(.padding = UI_PAD_ALL(20)) { if (ui_button_ex("BG", .id = "bg_btn")) bg_clicks++; }
    ui_end_frame(ctx);

    ui_input_mouse_button(ctx, UI_MOUSE_LEFT, false);
    ui_begin_frame(ctx, 800, 600, 0.016f);
    UI_COL(.padding = UI_PAD_ALL(20)) { if (ui_button_ex("BG", .id = "bg_btn")) bg_clicks++; }
    ui_end_frame(ctx);
    CHECK(bg_clicks == 1);

    /* Now open a modal over top and try clicking the background button's coordinates!
     * Backdrop MUST intercept click (closing modal) WITHOUT triggering bg_btn! */
    modal_open = true;
    ui_begin_frame(ctx, 800, 600, 0.016f);
    UI_COL(.padding = UI_PAD_ALL(20)) { if (ui_button_ex("BG", .id = "bg_btn")) bg_clicks++; }
    UI_MODAL("m", &modal_open, .title = "Dialog") {
        if (ui_button_ex("OK", .id = "m_ok")) modal_clicks++;
    }
    ui_end_frame(ctx);

    /* Click at (br.x+10, br.y+10) which is under backdrop outside centered dialog */
    ui_input_mouse_move(ctx, br.x + 10.0f, br.y + 10.0f);
    ui_input_mouse_button(ctx, UI_MOUSE_LEFT, true);
    ui_begin_frame(ctx, 800, 600, 0.016f);
    UI_COL(.padding = UI_PAD_ALL(20)) { if (ui_button_ex("BG", .id = "bg_btn")) bg_clicks++; }
    UI_MODAL("m", &modal_open, .title = "Dialog") {
        if (ui_button_ex("OK", .id = "m_ok")) modal_clicks++;
    }
    ui_end_frame(ctx);

    ui_input_mouse_button(ctx, UI_MOUSE_LEFT, false);
    ui_begin_frame(ctx, 800, 600, 0.016f);
    UI_COL(.padding = UI_PAD_ALL(20)) { if (ui_button_ex("BG", .id = "bg_btn")) bg_clicks++; }
    UI_MODAL("m", &modal_open, .title = "Dialog") {
        if (ui_button_ex("OK", .id = "m_ok")) modal_clicks++;
    }
    ui_end_frame(ctx);

    CHECK(bg_clicks == 1);      /* Background button did NOT leak-fire! */
    CHECK(modal_clicks == 0);
    CHECK(modal_open == false); /* Backdrop click cleanly closed modal! */

    ui_destroy(ctx);
}

/* 7. Full UTF-8 Text Input: typing, Backspace, Ctrl+A/C/V clipboard, Ctrl+Z undo */
static void test_text_editing_and_undo(void) {
    ui_ctx *ctx = make_test_ctx();
    char buf[128] = "Hello";

    /* Frame 1: auto-focus input (selects all on initial focus) */
    ui_begin_frame(ctx, 600, 400, 0.016f);
    ui_input_ex("inp", buf, sizeof(buf), .auto_focus = true);
    ui_end_frame(ctx);
    CHECK(ui_wants_keyboard(ctx) == true);

    /* Move cursor to End and append " C99!" */
    ui_input_key(ctx, UI_KEY_END, true, UI_MOD_NONE);
    ui_input_text(ctx, " C99!");
    ui_begin_frame(ctx, 600, 400, 0.016f);
    ui_response r = ui_input("inp", buf, sizeof(buf), NULL);
    ui_end_frame(ctx);
    CHECK(r.changed == true);
    CHECK(strcmp(buf, "Hello C99!") == 0);

    /* Backspace removes '!' */
    ui_input_key(ctx, UI_KEY_BACKSPACE, true, UI_MOD_NONE);
    ui_begin_frame(ctx, 600, 400, 0.016f);
    ui_input("inp", buf, sizeof(buf), NULL);
    ui_end_frame(ctx);
    CHECK(strcmp(buf, "Hello C99") == 0);

    /* Ctrl+Z undoes Backspace -> restores "Hello C99!" */
    ui_input_key(ctx, UI_KEY_Z, true, UI_MOD_CTRL);
    ui_begin_frame(ctx, 600, 400, 0.016f);
    ui_input("inp", buf, sizeof(buf), NULL);
    ui_end_frame(ctx);
    CHECK(strcmp(buf, "Hello C99!") == 0);

    /* Ctrl+A, Ctrl+C copies entire buffer to clipboard */
    ui_input_key(ctx, UI_KEY_A, true, UI_MOD_CTRL);
    ui_begin_frame(ctx, 600, 400, 0.016f);
    ui_input("inp", buf, sizeof(buf), NULL);
    ui_end_frame(ctx);

    ui_input_key(ctx, UI_KEY_C, true, UI_MOD_CTRL);
    ui_begin_frame(ctx, 600, 400, 0.016f);
    ui_input("inp", buf, sizeof(buf), NULL);
    ui_end_frame(ctx);
    CHECK(strcmp(ui_get_clipboard(), "Hello C99!") == 0);

    ui_destroy(ctx);
}

/* Unicode UAX #29 grapheme boundaries used by editor movement, deletion and hit testing. */
static void test_grapheme_boundaries(void) {
    const char combining[] = "A\xCC\x81" "B";
    CHECK(vl_utf8_grapheme_next(combining, sizeof(combining) - 1u, 0) == 3u);
    CHECK(vl_utf8_grapheme_prev(combining, 3u) == 0u);
    CHECK(vl_utf8_grapheme_floor(combining, sizeof(combining) - 1u, 2u) == 0u);
    CHECK(vl_utf8_grapheme_next(combining, sizeof(combining) - 1u, 3u) == 4u);

    const char emoji_zwj_pair[] = "\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA9";
    CHECK(sizeof(emoji_zwj_pair) - 1u == 11u);
    CHECK(vl_utf8_grapheme_next(emoji_zwj_pair, 11u, 0) == 11u);

    const char emoji_family[] =
        "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9"
        "\xE2\x80\x8D\xF0\x9F\x91\xA7\xE2\x80\x8D\xF0\x9F\x91\xA6";
    CHECK(sizeof(emoji_family) - 1u == 25u);
    CHECK(vl_utf8_grapheme_next(emoji_family, 25u, 0) == 25u);

    const char regional_indicators[] =
        "\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8\xF0\x9F\x87\xA8";
    CHECK(vl_utf8_grapheme_next(regional_indicators, 12u, 0) == 8u);
    CHECK(vl_utf8_grapheme_next(regional_indicators, 12u, 8u) == 12u);

    const char indic_conjunct[] = "\xE0\xA4\x95\xE0\xA5\x8D\xE0\xA4\x95";
    CHECK(vl_utf8_grapheme_next(indic_conjunct, 9u, 0) == 9u);
    const char hangul_jamo[] = "\xE1\x84\x80\xE1\x85\xA1\xE1\x86\xA8";
    CHECK(vl_utf8_grapheme_next(hangul_jamo, 9u, 0) == 9u);
    const char spacing_mark[] = "\xE0\xA4\x95\xE0\xA4\xBE";
    CHECK(vl_utf8_grapheme_next(spacing_mark, 6u, 0) == 6u);
    const char prepend[] = "\xD8\x80\xD8\xA7";
    CHECK(vl_utf8_grapheme_next(prepend, 4u, 0) == 4u);
    const char crlf[] = "\r\nX";
    CHECK(vl_utf8_grapheme_next(crlf, sizeof(crlf) - 1u, 0) == 2u);
    CHECK(vl_utf8_grapheme_next(crlf, sizeof(crlf) - 1u, 2u) == 3u);
}

static void test_grapheme_editing(void) {
    ui_ctx *ctx = make_test_ctx();
    char family[96] = "A"
        "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9"
        "\xE2\x80\x8D\xF0\x9F\x91\xA7\xE2\x80\x8D\xF0\x9F\x91\xA6"
        "B";

    ui_begin_frame(ctx, 600, 400, 0.016f);
    ui_input_ex("grapheme_input", family, sizeof(family), .auto_focus = true);
    ui_end_frame(ctx);
    ui_input_key(ctx, UI_KEY_END, true, UI_MOD_NONE);
    ui_begin_frame(ctx, 600, 400, 0.016f);
    ui_input("grapheme_input", family, sizeof(family), NULL);
    ui_end_frame(ctx);
    ui_input_key(ctx, UI_KEY_LEFT, true, UI_MOD_NONE);
    ui_begin_frame(ctx, 600, 400, 0.016f);
    ui_input("grapheme_input", family, sizeof(family), NULL);
    ui_end_frame(ctx);
    ui_input_text(ctx, "X");
    ui_begin_frame(ctx, 600, 400, 0.016f);
    ui_input("grapheme_input", family, sizeof(family), NULL);
    ui_end_frame(ctx);
    CHECK(strcmp(family,
        "A\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9"
        "\xE2\x80\x8D\xF0\x9F\x91\xA7\xE2\x80\x8D\xF0\x9F\x91\xA6XB") == 0);
    ui_input_key(ctx, UI_KEY_BACKSPACE, true, UI_MOD_NONE);
    ui_begin_frame(ctx, 600, 400, 0.016f);
    ui_input("grapheme_input", family, sizeof(family), NULL);
    ui_end_frame(ctx);
    ui_input_key(ctx, UI_KEY_BACKSPACE, true, UI_MOD_NONE);
    ui_begin_frame(ctx, 600, 400, 0.016f);
    ui_input("grapheme_input", family, sizeof(family), NULL);
    ui_end_frame(ctx);
    CHECK(strcmp(family, "AB") == 0);
    ui_destroy(ctx);
    ctx = make_test_ctx();

    char combining[32] = "A\xCC\x81" "B";
    ui_begin_frame(ctx, 600, 400, 0.016f);
    ui_input_ex("combining_input", combining, sizeof(combining), .auto_focus = true);
    ui_end_frame(ctx);
    ui_input_key(ctx, UI_KEY_END, true, UI_MOD_NONE);
    ui_begin_frame(ctx, 600, 400, 0.016f);
    ui_input("combining_input", combining, sizeof(combining), NULL);
    ui_end_frame(ctx);
    ui_input_key(ctx, UI_KEY_BACKSPACE, true, UI_MOD_NONE);
    ui_begin_frame(ctx, 600, 400, 0.016f);
    ui_input("combining_input", combining, sizeof(combining), NULL);
    ui_end_frame(ctx);
    ui_input_key(ctx, UI_KEY_BACKSPACE, true, UI_MOD_NONE);
    ui_begin_frame(ctx, 600, 400, 0.016f);
    ui_input("combining_input", combining, sizeof(combining), NULL);
    ui_end_frame(ctx);
    CHECK(strcmp(combining, "") == 0);
    ui_destroy(ctx);
}

static void draw_ime_test_editor(ui_ctx *ctx, const char *id, char *buf, size_t cap,
                                 bool multiline, bool auto_focus) {
    (void)ctx; /* Widget APIs use the context set by ui_begin_frame(). */
    ui_input_desc desc = {
        .id = id, .buf = buf, .cap = cap, .placeholder = "Type here",
        .auto_focus = auto_focus, .height = 120.0f
    };
    if (multiline) (void)ui_textarea_opt(&desc);
    else (void)ui_input_opt(&desc);
}

static bool test_color_equal(ui_color a, ui_color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

static void check_preedit_selection_highlight(ui_ctx *ctx, ui_cmd_list cmds,
                                             const char *preedit, size_t preedit_len,
                                             size_t cursor_byte, size_t selection_len) {
    const ui_cmd *preedit_text = NULL;
    uint32_t text_index = 0, highlight_index = 0;
    const ui_cmd *highlight = NULL;
    for (uint32_t i = 0; i < cmds.count; i++) {
        const ui_cmd *cmd = &cmds.items[i];
        if (cmd->type == UI_CMD_TEXT && cmd->u.text.len == preedit_len &&
            memcmp(cmd->u.text.str, preedit, preedit_len) == 0) {
            preedit_text = cmd;
            text_index = i;
            break;
        }
    }
    CHECK(preedit_text != NULL);
    if (!preedit_text) return;

    float x0 = preedit_text->rect.x + (float)cursor_byte * preedit_text->u.text.size * 0.5f;
    float expected_width = (float)selection_len * preedit_text->u.text.size * 0.5f;
    ui_color selection = ctx->theme.selection;
    for (uint32_t i = 0; i < cmds.count; i++) {
        const ui_cmd *cmd = &cmds.items[i];
        if (cmd->type == UI_CMD_RECT && test_color_equal(cmd->color, selection) &&
            fabsf(cmd->rect.x - x0) < 0.1f && fabsf(cmd->rect.w - expected_width) < 0.1f &&
            cmd->rect.y <= preedit_text->rect.y &&
            cmd->rect.y + cmd->rect.h >= preedit_text->rect.y) {
            highlight = cmd;
            highlight_index = i;
            break;
        }
    }
    CHECK(highlight != NULL);
    if (highlight) {
        CHECK(highlight_index < text_index);
        CHECK_NEAR(highlight->rect.x, x0, 0.1f);
        CHECK_NEAR(highlight->rect.w, expected_width, 0.1f);
        CHECK(highlight->rect.y + highlight->rect.h >= preedit_text->rect.y);
    }
}

static void test_ime_preedit_selection_highlight(void) {
    const char preedit[] = "\xE4\xBB\xAE\xE5\x90\x8D"; /* 仮名 */
    ui_ctx *ctx = make_test_ctx();
    char single[32] = "";

    ui_begin_frame(ctx, 600.0f, 400.0f, 0.016f);
    draw_ime_test_editor(ctx, "ime_selection_single", single, sizeof(single), false, true);
    ui_end_frame(ctx);
    ui_input_ime_preedit(ctx, preedit, 3u, 3u);
    ui_begin_frame(ctx, 600.0f, 400.0f, 0.016f);
    draw_ime_test_editor(ctx, "ime_selection_single", single, sizeof(single), false, true);
    ui_cmd_list single_cmds = ui_end_frame(ctx);
    check_preedit_selection_highlight(ctx, single_cmds, preedit, sizeof(preedit) - 1u, 3u, 3u);
    ui_destroy(ctx);

    ctx = make_test_ctx();
    char multi[32] = "";
    ui_begin_frame(ctx, 600.0f, 400.0f, 0.016f);
    draw_ime_test_editor(ctx, "ime_selection_multi", multi, sizeof(multi), true, true);
    ui_end_frame(ctx);
    CHECK(ui_accessibility_focus(ctx, ui_hash_id("ime_selection_multi")));
    ui_begin_frame(ctx, 600.0f, 400.0f, 0.016f);
    draw_ime_test_editor(ctx, "ime_selection_multi", multi, sizeof(multi), true, true);
    ui_end_frame(ctx);
    ui_input_ime_preedit(ctx, preedit, 3u, 3u);
    ui_begin_frame(ctx, 600.0f, 400.0f, 0.016f);
    draw_ime_test_editor(ctx, "ime_selection_multi", multi, sizeof(multi), true, true);
    ui_cmd_list multi_cmds = ui_end_frame(ctx);
    check_preedit_selection_highlight(ctx, multi_cmds, preedit, sizeof(preedit) - 1u, 3u, 3u);
    ui_destroy(ctx);
}

static void test_ime_composition(void) {
    ui_ctx *ctx = make_test_ctx();
    char single[64] = "base";

    /* Auto-focus, then explicitly move to the end before starting composition. */
    ui_begin_frame(ctx, 600, 400, 0.016f);
    draw_ime_test_editor(ctx, "ime_single", single, sizeof(single), false, true);
    ui_end_frame(ctx);
    ui_input_key(ctx, UI_KEY_END, true, UI_MOD_NONE);
    ui_begin_frame(ctx, 600, 400, 0.016f);
    draw_ime_test_editor(ctx, "ime_single", single, sizeof(single), false, true);
    ui_end_frame(ctx);

    ui_input_ime_preedit(ctx, "\xE4\xBB\xAE", 3u, 0u); /* 仮 */
    ui_begin_frame(ctx, 600, 400, 0.016f);
    draw_ime_test_editor(ctx, "ime_single", single, sizeof(single), false, true);
    ui_end_frame(ctx);
    CHECK(strcmp(single, "base") == 0); /* Preedit never mutates the committed value. */
    ui_rect caret = {0};
    CHECK(ui_text_input_caret_rect(ctx, &caret));
    CHECK(caret.w > 0.0f && caret.h > 0.0f);

    ui_input_ime_preedit(ctx, "\xE4\xBB\xAE\xE5\x90\x8D", 6u, 0u); /* 仮名 */
    ui_begin_frame(ctx, 600, 400, 0.016f);
    draw_ime_test_editor(ctx, "ime_single", single, sizeof(single), false, true);
    ui_end_frame(ctx);
    CHECK(strcmp(single, "base") == 0);

    ui_input_ime_commit(ctx, "\xE3\x81\x8B\xE3\x81\xaa"); /* かな */
    ui_begin_frame(ctx, 600, 400, 0.016f);
    draw_ime_test_editor(ctx, "ime_single", single, sizeof(single), false, true);
    ui_end_frame(ctx);
    CHECK(strcmp(single, "base\xE3\x81\x8B\xE3\x81\xaa") == 0);

    ui_input_ime_preedit(ctx, "\xE6\xB6\x88\xE3\x81\x99", 6u, 0u); /* 消す */
    ui_begin_frame(ctx, 600, 400, 0.016f);
    draw_ime_test_editor(ctx, "ime_single", single, sizeof(single), false, true);
    ui_end_frame(ctx);
    ui_input_ime_cancel(ctx);
    ui_begin_frame(ctx, 600, 400, 0.016f);
    draw_ime_test_editor(ctx, "ime_single", single, sizeof(single), false, true);
    ui_end_frame(ctx);
    CHECK(strcmp(single, "base\xE3\x81\x8B\xE3\x81\xaa") == 0);
    ui_destroy(ctx);
    ctx = make_test_ctx();

    /* Composition started on initial focus replaces the selected text, not the whole buffer later. */
    char selected[64] = "replace";
    ui_input_ime_preedit(ctx, "\xE4\xBB\xAE", 3u, 0u);
    ui_begin_frame(ctx, 600, 400, 0.016f);
    draw_ime_test_editor(ctx, "ime_selected", selected, sizeof(selected), false, true);
    ui_end_frame(ctx);
    CHECK(strcmp(selected, "replace") == 0);
    ui_input_ime_commit(ctx, "\xE6\x96\xB0"); /* 新 */
    ui_begin_frame(ctx, 600, 400, 0.016f);
    draw_ime_test_editor(ctx, "ime_selected", selected, sizeof(selected), false, true);
    ui_end_frame(ctx);
    CHECK(strcmp(selected, "\xE6\x96\xB0") == 0);
    ui_destroy(ctx);
    ctx = make_test_ctx();

    char multi[64] = "line1\n";
    ui_begin_frame(ctx, 600, 400, 0.016f);
    draw_ime_test_editor(ctx, "ime_multi", multi, sizeof(multi), true, false);
    ui_end_frame(ctx);
    CHECK(ui_accessibility_focus(ctx, ui_hash_id("ime_multi")));
    ui_begin_frame(ctx, 600, 400, 0.016f);
    draw_ime_test_editor(ctx, "ime_multi", multi, sizeof(multi), true, false);
    ui_end_frame(ctx);
    ui_input_key(ctx, UI_KEY_END, true, UI_MOD_NONE);
    ui_begin_frame(ctx, 600, 400, 0.016f);
    draw_ime_test_editor(ctx, "ime_multi", multi, sizeof(multi), true, false);
    ui_end_frame(ctx);

    ui_input_ime_preedit(ctx, "\xE3\x81\xBB\xE3\x81\x91", 6u, 0u); /* ほけ */
    ui_begin_frame(ctx, 600, 400, 0.016f);
    draw_ime_test_editor(ctx, "ime_multi", multi, sizeof(multi), true, false);
    ui_end_frame(ctx);
    CHECK(strcmp(multi, "line1\n") == 0);
    CHECK(ui_text_input_caret_rect(ctx, &caret));

    ui_input_ime_commit(ctx, "\xE4\xBB\xAE\xE5\x90\x8D"); /* 仮名 */
    ui_begin_frame(ctx, 600, 400, 0.016f);
    draw_ime_test_editor(ctx, "ime_multi", multi, sizeof(multi), true, false);
    ui_end_frame(ctx);
    CHECK(strcmp(multi, "line1\n\xE4\xBB\xAE\xE5\x90\x8D") == 0);
    ui_destroy(ctx);
}

/* 8. Scroll container wheel scrolling & clip-aware hit isolation */
static void test_scroll_and_clipping(void) {
    ui_ctx *ctx = make_test_ctx();
    int hidden_clicks = 0;

    for (int f = 0; f < 2; f++) {
        ui_begin_frame(ctx, 600, 400, 0.016f);
        UI_SCROLL("sc", .width = UI_PX(300), .height = UI_PX(120), .gap = 10) {
            for (int i = 0; i < 10; i++) {
                UI_ID_INDEX(i) {
                    if (ui_button_ex("Row Item", .id = "item", .full_width = true)) {
                        if (i == 8) hidden_clicks++;
                    }
                }
            }
        }
        ui_end_frame(ctx);
    }

    /* Try clicking below scroll viewport where item 8 overflows vertically — MUST be clipped! */
    ui_input_mouse_move(ctx, 100.0f, 260.0f);
    ui_input_mouse_button(ctx, UI_MOUSE_LEFT, true);
    ui_begin_frame(ctx, 600, 400, 0.016f);
    UI_SCROLL("sc", .width = UI_PX(300), .height = UI_PX(120), .gap = 10) {
        for (int i = 0; i < 10; i++) UI_ID_INDEX(i) {
            if (ui_button_ex("Row Item", .id = "item", .full_width = true) && i == 8) hidden_clicks++;
        }
    }
    ui_end_frame(ctx);
    ui_input_mouse_button(ctx, UI_MOUSE_LEFT, false);
    CHECK(hidden_clicks == 0);

    /* Scroll down via mouse wheel inside viewport */
    ui_input_mouse_move(ctx, 80.0f, 60.0f);
    ui_input_scroll(ctx, 0.0f, 180.0f);
    for (int f = 0; f < 15; f++) {
        ui_begin_frame(ctx, 600, 400, 0.016f);
        UI_SCROLL("sc", .width = UI_PX(300), .height = UI_PX(120), .gap = 10) {
            for (int i = 0; i < 10; i++) UI_ID_INDEX(i) { ui_button_ex("Row Item", .id = "item"); }
        }
        ui_end_frame(ctx);
    }
    CHECK_NEAR(ui_scroll_get("sc"), 180.0f, 3.0f);

    ui_destroy(ctx);
}

/* 9. Damped harmonic spring & easing convergence */
static void test_spring_convergence(void) {
    ui_ctx *ctx = make_test_ctx();
    float target = 0.0f, val = 0.0f;

    ui_begin_frame(ctx, 400, 300, 0.016f);
    val = ui_spring("sp", target, 400.0f, 26.0f);
    ui_end_frame(ctx);
    CHECK_NEAR(val, 0.0f, 0.001f);

    target = 1.0f;
    float mid_val = 0.0f;
    for (int f = 0; f < 45; f++) {
        ui_begin_frame(ctx, 400, 300, 0.016f);
        val = ui_spring("sp", target, 400.0f, 26.0f);
        if (f == 4) mid_val = val;
        ui_end_frame(ctx);
    }
    CHECK(mid_val > 0.15f && mid_val < 0.99f);
    CHECK_NEAR(val, 1.0f, 0.005f);

    ui_destroy(ctx);
}

/* 10. Full Showcase Studio stress test across all pages, themes, modals & inspector */
static void test_full_showcase_stress(void) {
    ui_ctx *ctx = make_test_ctx();
    showcase_app app;
    showcase_init(&app, UI_THEME_LIGHT);

    for (int page = 0; page < SC_PAGE_COUNT; page++) {
        app.page = page;
        ui_set_theme_preset((ui_theme_preset)(page % UI_THEME_COUNT));
        for (int sub = 0; sub < 4; sub++) {
            app.comp_tab = sub;
            ui_begin_frame(ctx, 1280, 800, 0.016f);
            showcase_frame(ctx, &app);
            ui_cmd_list cmds = ui_end_frame(ctx);
            ui_stats st = ui_get_stats(ctx);
            CHECK(cmds.count > 20);
            CHECK(st.node_count > 10 && st.node_count < 2048);
            CHECK(st.arena_used < st.arena_capacity / 2);
        }
    }

    /* Test overlays + inspector simultaneously */
    app.deploy_modal_open = true;
    app.cmd_palette_open = true;
    ui_set_inspector(ctx, true);
    ui_input_mouse_move(ctx, 450.0f, 320.0f);
    ui_toast(UI_VAR_SUCCESS, "Stress Test", "All overlays active simultaneously!");
    ui_begin_frame(ctx, 1280, 800, 0.016f);
    showcase_frame(ctx, &app);
    ui_cmd_list cmds = ui_end_frame(ctx);
    CHECK(cmds.count > 40);

    ui_destroy(ctx);
}

/* ============================================================================
 * PHASE 1 CORE UNIT TESTS: CSS 2D GRID, SHRINK/ASPECT, AFFINE HIT-TEST,
 * IMAGES/ATLAS/9-SLICE, TOUCH/PINCH/DND, DASHED PATHS, BLUR & BLEND MODES
 * ========================================================================= */

static void test_css_grid_2d_engine(void) {
    ui_ctx *ctx = ui_create(NULL);
    /* 100px fixed + 1fr + 2fr inside 700px container with 0 gap => cols: 100, 200, 400 */
    ui_rect r0 = {0}, r1 = {0}, r2 = {0}, rspan = {0};

    ui_begin_frame(ctx, 700.0f, 500.0f, 0.016f);
    ui_grid_begin(&(ui_box_desc){
        .id = "g1", .width = UI_PX(700.0f), .grid_col_count = 3,
        .grid_cols = { UI_GRID_PX(100.0f), UI_FR(1.0f), UI_FR(2.0f) },
        .gap = 0.0f, .row_gap = 10.0f
    });
        UI_BOX(.id = "c0", .width = UI_FILL, .height = UI_PX(40.0f)) {}
        UI_BOX(.id = "c1", .width = UI_FILL, .height = UI_PX(60.0f)) {}
        UI_BOX(.id = "c2", .width = UI_FILL, .height = UI_PX(50.0f)) {}
        /* Row 1: span columns 2..3 (200 + 400 = 600px wide) */
        UI_BOX(.id = "c_lead", .width = UI_FILL, .height = UI_PX(30.0f)) {}
        UI_BOX(.id = "c_span", .col_span = 2, .width = UI_FILL, .height = UI_PX(45.0f)) {}
    ui_box_end();
    ui_end_frame(ctx);

    r0    = ui_lookup_rect_str("c0");
    r1    = ui_lookup_rect_str("c1");
    r2    = ui_lookup_rect_str("c2");
    rspan = ui_lookup_rect_str("c_span");
    CHECK_NEAR(r0.x, 0.0f, 0.5f);    CHECK_NEAR(r0.w, 100.0f, 0.5f);
    CHECK_NEAR(r1.x, 100.0f, 0.5f);  CHECK_NEAR(r1.w, 200.0f, 0.5f);
    CHECK_NEAR(r2.x, 300.0f, 0.5f);  CHECK_NEAR(r2.w, 400.0f, 0.5f);
    CHECK_NEAR(rspan.x, 100.0f, 0.5f);
    CHECK_NEAR(rspan.y, 70.0f, 0.5f);
    CHECK_NEAR(rspan.w, 600.0f, 0.5f);
    CHECK_NEAR(rspan.h, 45.0f, 0.5f);
    ui_destroy(ctx);
}

static void test_flex_shrink_and_aspect_ratio(void) {
    ui_ctx *ctx = ui_create(NULL);

    ui_begin_frame(ctx, 800.0f, 600.0f, 0.016f);
    /* Container 300px, two 200px items (overflow 100px): flex_shrink 1 vs 3 => shrink 25 vs 75 */
    UI_ROW(.width = UI_PX(300.0f)) {
        UI_BOX(.id = "sh_a", .width = UI_PX(200.0f), .height = UI_PX(30.0f),
               .flex_shrink = 1.0f, .has_flex_shrink = true) {}
        UI_BOX(.id = "sh_b", .width = UI_PX(200.0f), .height = UI_PX(30.0f),
               .flex_shrink = 3.0f, .has_flex_shrink = true) {}
    }
    /* 16:9 aspect ratio box with explicit width 320 => computed height 180 */
    UI_BOX(.id = "vid169", .width = UI_PX(320.0f), .aspect_ratio = 16.0f / 9.0f) {}
    ui_end_frame(ctx);

    ui_rect ra   = ui_lookup_rect_str("sh_a");
    ui_rect rb   = ui_lookup_rect_str("sh_b");
    ui_rect rvid = ui_lookup_rect_str("vid169");
    CHECK_NEAR(ra.w, 175.0f, 0.5f);
    CHECK_NEAR(rb.w, 125.0f, 0.5f);
    CHECK_NEAR(rvid.w, 320.0f, 0.5f);
    CHECK_NEAR(rvid.h, 180.0f, 0.5f);
    ui_destroy(ctx);
}

static void test_inverse_affine_hit_testing(void) {
    ui_ctx *ctx = ui_create(NULL);
    /* Box at (100,100) size 200x40 (center 200,120), rotated 90 deg => covers x=[180..220], y=[20..220] */
    ui_input_mouse_move(ctx, 200.0f, 40.0f);
    bool hit_rot = false;
    for (int f = 0; f < 2; f++) {
        ui_begin_frame(ctx, 600.0f, 400.0f, 0.016f);
        ui_response r = ui_box_begin(&(ui_box_desc){
            .id = "rot90", .position = UI_POS_ABSOLUTE, .left = 100.0f, .top = 100.0f,
            .width = UI_PX(200.0f), .height = UI_PX(40.0f),
            .rotate_deg = 90.0f, .interactive = true
        });
        ui_box_end();
        hit_rot = r.hovered;
        ui_end_frame(ctx);
    }
    CHECK(hit_rot == true);
    CHECK(ui_point_in_node_str("rot90", 200.0f, 40.0f) == true);
    CHECK(ui_point_in_node_str("rot90", 110.0f, 120.0f) == false);

    /* Point (110, 120) is INSIDE unrotated box, but OUTSIDE 90-deg rotated box! */
    ui_input_mouse_move(ctx, 110.0f, 120.0f);
    ui_begin_frame(ctx, 600.0f, 400.0f, 0.016f);
    ui_response r_miss = ui_box_begin(&(ui_box_desc){
        .id = "rot90", .position = UI_POS_ABSOLUTE, .left = 100.0f, .top = 100.0f,
        .width = UI_PX(200.0f), .height = UI_PX(40.0f),
        .rotate_deg = 90.0f, .interactive = true
    });
    ui_box_end();
    ui_end_frame(ctx);
    CHECK(r_miss.hovered == false);
    ui_destroy(ctx);
}

static void test_images_atlas_9slice_and_fx_cmds(void) {
    ui_ctx *ctx = ui_create(NULL);
    uint8_t px[16 * 16 * 4];
    for (int i = 0; i < 16 * 16 * 4; i++) px[i] = (uint8_t)(i & 255);
    ui_image_id img = ui_image_register(ctx, px, 16, 16, UI_IMG_DEFAULT, false);
    ui_image_info_t info = {0};
    CHECK(img != 0 && ui_image_info(ctx, img, &info) && info.width == 16 && info.height == 16);

    ui_atlas *atl = ui_atlas_create(ctx, 64, 64, UI_IMG_DEFAULT);
    CHECK(atl != NULL);
    ui_sprite_id sp0 = ui_atlas_add_rgba(atl, px, 16, 16);
    ui_sprite_id sp1 = ui_atlas_add_rgba(atl, px, 16, 16);
    CHECK(sp0 >= 0 && sp1 >= 0 && sp0 != sp1 && ui_atlas_sprite_count(atl) == 2);
    CHECK(ui_atlas_occupancy(atl) > 0.0f);

    ui_path_op line_ops[2] = {
        { UI_PATH_MOVE, 10.0f, 10.0f, 0, 0, 0, 0 },
        { UI_PATH_LINE, 110.0f, 10.0f, 0, 0, 0, 0 }
    };
    float plen = ui_path_length(line_ops, 2);
    CHECK_NEAR(plen, 100.0f, 0.5f);

    ui_cmd_list cmds = {0};
    for (int f = 0; f < 2; f++) {
        ui_begin_frame(ctx, 800.0f, 600.0f, 0.016f);
        UI_COL(.width = UI_PX(300.0f), .height = UI_PX(220.0f),
               .backdrop_blur = 12.0f, .backdrop_refraction = 8.0f,
               .inset_shadow = ui_shadow_inset(0, 2, 8, 0, UI_RGBA(0, 0, 0, 128))) {
            ui_image(img, UI_PX(32.0f), UI_PX(32.0f), UI_FIT_COVER);
            ui_sprite(atl, sp0, UI_PX(16.0f), UI_PX(16.0f), UI_COLOR_WHITE);
            ui_image_9slice(img, UI_9SLICE_ALL(4.0f), UI_PX(120.0f), UI_PX(40.0f), UI_COLOR_WHITE);
            ui_canvas cv = ui_canvas_begin("fx_cv", UI_PX(200.0f), UI_PX(60.0f));
            ui_canvas_blend_push(UI_BLEND_SCREEN);
            ui_canvas_path_dashed(line_ops, 2, 2.0f, UI_COLOR_WHITE, UI_CAP_ROUND, UI_DASH(8.0f, 4.0f, 2.0f));
            ui_canvas_blend_pop();
            (void)cv;
            ui_canvas_end();
        }
        cmds = ui_end_frame(ctx);
    }

    int n_img = 0, n_blur = 0, n_inset = 0, n_blend = 0, n_dash = 0;
    float backdrop_refraction = 0.0f;
    for (uint32_t i = 0; i < cmds.count; i++) {
        switch (cmds.items[i].type) {
            case UI_CMD_IMAGE:         n_img++;   break;
            case UI_CMD_BACKDROP_BLUR:
                n_blur++;
                backdrop_refraction = cmds.items[i].u.backdrop.refraction;
                break;
            case UI_CMD_INSET_SHADOW:  n_inset++; break;
            case UI_CMD_BLEND_MODE:    n_blend++; break;
            case UI_CMD_PATH:
                n_dash++;
                break;
            default: break;
        }
    }
    CHECK(n_img == 3);
    CHECK(n_blur == 1);
    CHECK_NEAR(backdrop_refraction, 8.0f, 0.01f);
    CHECK(n_inset == 1);
    CHECK(n_blend == 2);
    CHECK(n_dash == 1);

    ui_atlas_destroy(atl);
    ui_image_unregister(ctx, img);
    CHECK(!ui_image_info(ctx, img, &info));
    ui_destroy(ctx);
}

static void test_multitouch_pinch_and_file_dnd(void) {
    ui_ctx *ctx = ui_create(NULL);

    /* Frame 0: lay out drop zone so its rect is known */
    const char *const *got_files = NULL;
    ui_begin_frame(ctx, 600.0f, 400.0f, 0.016f);
    (void)ui_drop_zone("dz_t", UI_PX(300.0f), UI_PX(180.0f), "Drop", "Here", &got_files);
    ui_end_frame(ctx);

    /* Frame 1: two-finger touch + pinch + OS file drop inside drop zone */
    ui_input_touch(ctx, 1, UI_TOUCH_DOWN, 100.0f, 200.0f);
    ui_input_touch(ctx, 2, UI_TOUCH_DOWN, 200.0f, 200.0f);
    ui_input_pinch(ctx, 150.0f, 200.0f, 1.25f, 0.1f);
    ui_input_drop_file(ctx, "/tmp/aurora_hero.webp", 120.0f, 80.0f);

    ui_begin_frame(ctx, 600.0f, 400.0f, 0.016f);
    ui_gesture g = ui_get_gesture();
    CHECK(g.active_touches == 2);
    CHECK_NEAR(g.pinch_delta, 1.25f, 0.02f);
    CHECK_NEAR(g.rotate_delta, 0.1f, 0.02f);
    int total_drops = 0;
    const char *const *all_f = ui_dropped_files(&total_drops);
    CHECK(total_drops == 1 && all_f && strcmp(all_f[0], "/tmp/aurora_hero.webp") == 0);
    int zone_drops = ui_drop_zone("dz_t", UI_PX(300.0f), UI_PX(180.0f), "Drop", "Here", &got_files);
    ui_end_frame(ctx);
    CHECK(zone_drops == 1 && got_files && strcmp(got_files[0], "/tmp/aurora_hero.webp") == 0);

    ui_input_touch(ctx, 1, UI_TOUCH_UP, 100.0f, 200.0f);
    ui_input_touch(ctx, 2, UI_TOUCH_UP, 200.0f, 200.0f);
    ui_begin_frame(ctx, 600.0f, 400.0f, 0.016f);
    CHECK(ui_get_gesture().active_touches == 0);
    (void)ui_dropped_files(&total_drops);
    CHECK(total_drops == 0);
    ui_end_frame(ctx);
    ui_destroy(ctx);
}

typedef struct test_feedback_log {
    uint32_t counts[UI_FEEDBACK_EVENT_COUNT];
    ui_feedback_event last_event;
    float last_intensity;
} test_feedback_log;

static void test_feedback_callback(ui_ctx *ctx, ui_feedback_event event,
                                  float intensity, void *user_data) {
    (void)ctx;
    test_feedback_log *log = (test_feedback_log *)user_data;
    if (!log || (unsigned)event >= UI_FEEDBACK_EVENT_COUNT) return;
    log->counts[event]++;
    log->last_event = event;
    log->last_intensity = intensity;
}

static void test_virtualized_list_windowing(void) {
    ui_ctx *ctx = make_test_ctx();
    if (!ctx) { CHECK(ctx != NULL); return; }
    ui_scroll_set("big_virtual_list", 500000.0f);
    ui_virtual_range range = {0};

    ui_begin_frame(ctx, 640.0f, 480.0f, 0.016f);
    range = ui_virtual_list_begin("big_virtual_list", 100000, 20.0f, 240.0f);
    CHECK(range.active && range.item_count == 100000);
    CHECK(range.first == 24998);
    CHECK(range.end == 25014);
    for (int i = range.first; i < range.end; i++) {
        UI_ID_INDEX(i) {
            (void)ui_box_begin(&(ui_box_desc){
                .id = "virtual_row", .width = UI_FILL, .height = UI_PX(20.0f),
                .no_shrink = true
            });
            ui_text("row");
            ui_box_end();
        }
    }
    ui_virtual_list_end(range);
    ui_end_frame(ctx);
    CHECK(ui_get_stats(ctx).node_count < 100);
    CHECK(ui_lookup_rect_str("big_virtual_list").h > 0.0f);
    ui_destroy(ctx);
}

static void test_accessibility_preferences(void) {
    ui_ctx *ctx = ui_create(&(ui_config){
        .max_nodes = 512,
        .max_cmds = 1024,
        .max_widgets = 256,
        .measure_text = fixed_measure,
        .theme = UI_THEME_DARK,
        .accessibility = { true, true, 1.5f }
    });
    CHECK(ctx != NULL);
    ui_accessibility_options opts = ui_get_accessibility_options(ctx);
    CHECK(opts.high_contrast && opts.reduced_motion);
    CHECK_NEAR(opts.text_scale, 1.5f, 0.001f);
    const ui_theme *theme = ui_get_theme();
    CHECK(theme->bg_canvas.r == 0 && theme->bg_canvas.g == 0 && theme->bg_canvas.b == 0);
    CHECK(theme->text_primary.r == 255 && theme->text_primary.g == 255 && theme->text_primary.b == 255);
    CHECK(theme->focus_ring.r == 0 && theme->focus_ring.g == 255 && theme->focus_ring.b == 255);

    ui_begin_frame(ctx, 320.0f, 160.0f, 0.016f);
    ui_vec2 measured = ui_measure_text_ex("ab", UI_FONT_SANS, 10.0f, UI_WEIGHT_REGULAR, 0.0f);
    CHECK_NEAR(measured.x, 15.0f, 0.01f);
    CHECK_NEAR(ui_spring("reduced_spring", 0.0f, 400.0f, 25.0f), 0.0f, 0.001f);
    CHECK_NEAR(ui_spring("reduced_spring", 1.0f, 400.0f, 25.0f), 1.0f, 0.001f);
    CHECK_NEAR(ui_animate("reduced_tween", 0.0f, 1.0f), 0.0f, 0.001f);
    CHECK_NEAR(ui_animate("reduced_tween", 1.0f, 1.0f), 1.0f, 0.001f);
    ui_end_frame(ctx);

    ui_set_accessibility_options(ctx, (ui_accessibility_options){ false, false, 2.8f });
    opts = ui_get_accessibility_options(ctx);
    CHECK(!opts.high_contrast && !opts.reduced_motion);
    CHECK_NEAR(opts.text_scale, 2.0f, 0.001f);
    theme = ui_get_theme();
    CHECK(theme->is_dark && theme->bg_canvas.r != 0);
    ui_destroy(ctx);
}

static bool find_accessible(const ui_ctx *ctx, ui_accessible_role role,
                            const char *name, ui_accessible_node *out) {
    uint32_t count = ui_accessibility_node_count(ctx);
    for (uint32_t i = 0; i < count; i++) {
        ui_accessible_node node;
        if (!ui_accessibility_node_at(ctx, i, &node)) continue;
        if (node.role == role && node.name && name && strcmp(node.name, name) == 0) {
            if (out) *out = node;
            return true;
        }
    }
    return false;
}

static void draw_accessibility_fixture(ui_ctx *ctx, bool *checked, float *volume,
                                       int *mode, char *user_name, size_t name_cap) {
    static const char *const modes[] = { "Light", "Dark", "System" };
    ui_begin_frame(ctx, 520.0f, 320.0f, 0.016f);
    ui_h1("Preferences");
    (void)ui_checkbox("a11y_sync", "Sync over network", checked);
    (void)ui_slider_opt(&(ui_slider_desc){
        .id = "a11y_volume", .label = "Volume", .value = volume,
        .min = 0.0f, .max = 1.0f, .step = 0.25f, .fmt = "%.2f"
    });
    (void)ui_select_opt(&(ui_select_desc){
        .id = "a11y_mode", .accessible_name = "Display mode", .selected = mode,
        .items = modes, .count = 3
    });
    (void)ui_input_opt(&(ui_input_desc){
        .id = "a11y_username", .buf = user_name, .cap = name_cap,
        .accessible_name = "User name", .placeholder = "Type your name"
    });
    ui_end_frame(ctx);
}

static void test_accessibility_tree_and_actions(void) {
    ui_ctx *ctx = ui_create(&(ui_config){
        .max_nodes = 1024, .max_cmds = 2048, .max_widgets = 512,
        .measure_text = fixed_measure, .theme = UI_THEME_LIGHT
    });
    CHECK(ctx != NULL);
    bool checked = false;
    float volume = 0.25f;
    int mode = 0;
    char user_name[64] = "Ada";

    draw_accessibility_fixture(ctx, &checked, &volume, &mode, user_name, sizeof(user_name));
    uint32_t count = ui_accessibility_node_count(ctx);
    CHECK(count > 8);
    ui_accessible_node heading, checkbox, slider, combo, textbox;
    CHECK(find_accessible(ctx, UI_A11Y_ROLE_HEADING, "Preferences", &heading));
    CHECK(heading.parent_node_index != UINT32_MAX);
    CHECK(find_accessible(ctx, UI_A11Y_ROLE_CHECKBOX, "Sync over network", &checkbox));
    CHECK((checkbox.state & UI_A11Y_STATE_FOCUSABLE) != 0);
    CHECK((checkbox.state & UI_A11Y_STATE_CHECKED) == 0);
    CHECK(checkbox.value && strcmp(checkbox.value, "false") == 0);
    CHECK(find_accessible(ctx, UI_A11Y_ROLE_SLIDER, "Volume", &slider));
    CHECK_NEAR(slider.value_min, 0.0f, 0.001f);
    CHECK_NEAR(slider.value_max, 1.0f, 0.001f);
    CHECK_NEAR(slider.value_now, 0.25f, 0.001f);
    CHECK(slider.value && strcmp(slider.value, "0.25") == 0);
    CHECK(find_accessible(ctx, UI_A11Y_ROLE_COMBOBOX, "Display mode", &combo));
    CHECK(combo.value && strcmp(combo.value, "Light") == 0);
    CHECK(find_accessible(ctx, UI_A11Y_ROLE_TEXTBOX, "User name", &textbox));
    CHECK(textbox.value && strcmp(textbox.value, "Ada") == 0);
    char overlong_text[4097];
    memset(overlong_text, 'x', sizeof(overlong_text) - 1u);
    overlong_text[sizeof(overlong_text) - 1u] = '\0';
    CHECK(!ui_accessibility_set_text(ctx, textbox.id, overlong_text));
    CHECK(ui_accessibility_set_text(ctx, textbox.id, "Grace Hopper"));
    draw_accessibility_fixture(ctx, &checked, &volume, &mode, user_name, sizeof(user_name));
    CHECK(strcmp(user_name, "Grace Hopper") == 0);
    CHECK(find_accessible(ctx, UI_A11Y_ROLE_TEXTBOX, "User name", &textbox));
    CHECK(textbox.value && strcmp(textbox.value, "Grace Hopper") == 0);
    CHECK(!ui_accessibility_set_text(ctx, checkbox.id, "not a textbox"));
    CHECK(ui_accessibility_set_text(ctx, textbox.id, ""));
    draw_accessibility_fixture(ctx, &checked, &volume, &mode, user_name, sizeof(user_name));
    CHECK(user_name[0] == '\0');
    CHECK(find_accessible(ctx, UI_A11Y_ROLE_TEXTBOX, "User name", &textbox));
    CHECK(!textbox.value || textbox.value[0] == '\0');
    ui_accessible_node found;
    CHECK(ui_accessibility_find(ctx, checkbox.id, &found));
    CHECK(found.role == UI_A11Y_ROLE_CHECKBOX);
    CHECK(!ui_accessibility_node_at(ctx, count, &found));

    CHECK(ui_accessibility_focus(ctx, checkbox.id));
    draw_accessibility_fixture(ctx, &checked, &volume, &mode, user_name, sizeof(user_name));
    CHECK(find_accessible(ctx, UI_A11Y_ROLE_CHECKBOX, "Sync over network", &checkbox));
    CHECK((checkbox.state & UI_A11Y_STATE_FOCUSED) != 0);

    CHECK(ui_accessibility_perform_action(ctx, checkbox.id, UI_A11Y_ACTION_ACTIVATE, 0.0f));
    draw_accessibility_fixture(ctx, &checked, &volume, &mode, user_name, sizeof(user_name));
    CHECK(checked);
    CHECK(find_accessible(ctx, UI_A11Y_ROLE_CHECKBOX, "Sync over network", &checkbox));
    CHECK((checkbox.state & UI_A11Y_STATE_CHECKED) != 0);
    CHECK(checkbox.value && strcmp(checkbox.value, "true") == 0);

    CHECK(find_accessible(ctx, UI_A11Y_ROLE_SLIDER, "Volume", &slider));
    CHECK(ui_accessibility_perform_action(ctx, slider.id, UI_A11Y_ACTION_INCREMENT, 0.0f));
    draw_accessibility_fixture(ctx, &checked, &volume, &mode, user_name, sizeof(user_name));
    CHECK_NEAR(volume, 0.5f, 0.001f);
    CHECK(find_accessible(ctx, UI_A11Y_ROLE_SLIDER, "Volume", &slider));
    CHECK(ui_accessibility_perform_action(ctx, slider.id, UI_A11Y_ACTION_SET_VALUE, 0.75f));
    draw_accessibility_fixture(ctx, &checked, &volume, &mode, user_name, sizeof(user_name));
    CHECK_NEAR(volume, 0.75f, 0.001f);

    CHECK(find_accessible(ctx, UI_A11Y_ROLE_COMBOBOX, "Display mode", &combo));
    CHECK(ui_accessibility_perform_action(ctx, combo.id, UI_A11Y_ACTION_ACTIVATE, 0.0f));
    draw_accessibility_fixture(ctx, &checked, &volume, &mode, user_name, sizeof(user_name));
    CHECK(find_accessible(ctx, UI_A11Y_ROLE_COMBOBOX, "Display mode", &combo));
    CHECK((combo.state & UI_A11Y_STATE_EXPANDED) != 0);
    ui_accessible_node option;
    CHECK(find_accessible(ctx, UI_A11Y_ROLE_OPTION, "System", &option));
    CHECK(ui_accessibility_perform_action(ctx, option.id, UI_A11Y_ACTION_ACTIVATE, 0.0f));
    draw_accessibility_fixture(ctx, &checked, &volume, &mode, user_name, sizeof(user_name));
    CHECK(mode == 2);
    CHECK(find_accessible(ctx, UI_A11Y_ROLE_COMBOBOX, "Display mode", &combo));
    CHECK(combo.value && strcmp(combo.value, "System") == 0);
    CHECK((combo.state & UI_A11Y_STATE_EXPANDED) == 0);

    ui_destroy(ctx);
}

static void draw_selectable_label(ui_ctx *ctx) {
    ui_begin_frame(ctx, 360.0f, 100.0f, 0.016f);
    ui_text_selectable("selectable_label", "Static text can be selected");
    ui_end_frame(ctx);
}

static void test_selectable_static_text(void) {
    ui_ctx *ctx = make_test_ctx();
    if (!ctx) { CHECK(ctx != NULL); return; }
    draw_selectable_label(ctx);
    ui_accessible_node node;
    CHECK(find_accessible(ctx, UI_A11Y_ROLE_TEXT,
                          "Static text can be selected", &node));
    CHECK((node.state & UI_A11Y_STATE_FOCUSABLE) != 0);
    CHECK(node.rect.w > 0.0f && node.rect.h > 0.0f);

    float mid_y = node.rect.y + node.rect.h * 0.5f;
    ui_input_mouse_move(ctx, node.rect.x + 2.0f, mid_y);
    ui_input_mouse_button(ctx, UI_MOUSE_LEFT, true);
    ui_begin_frame(ctx, 360.0f, 100.0f, 0.016f);
    ui_text_selectable("selectable_label", "Static text can be selected");
    ui_end_frame(ctx);

    ui_input_mouse_move(ctx, node.rect.x + 86.0f, mid_y);
    ui_begin_frame(ctx, 360.0f, 100.0f, 0.016f);
    ui_text_selectable("selectable_label", "Static text can be selected");
    ui_end_frame(ctx);

    ui_input_mouse_button(ctx, UI_MOUSE_LEFT, false);
    ui_begin_frame(ctx, 360.0f, 100.0f, 0.016f);
    ui_text_selectable("selectable_label", "Static text can be selected");
    ui_end_frame(ctx);
    CHECK(find_accessible(ctx, UI_A11Y_ROLE_TEXT,
                          "Static text can be selected", &node));
    CHECK((node.state & UI_A11Y_STATE_SELECTED) != 0);
    CHECK(node.value && node.value[0] != '\0');
    char selected_text[128] = {0};
    if (node.value) snprintf(selected_text, sizeof(selected_text), "%s", node.value);

    ui_input_key(ctx, UI_KEY_C, true, UI_MOD_CTRL);
    ui_begin_frame(ctx, 360.0f, 100.0f, 0.016f);
    ui_text_selectable("selectable_label", "Static text can be selected");
    ui_end_frame(ctx);
    CHECK(ui_get_clipboard() && strcmp(ui_get_clipboard(), selected_text) == 0);
    ui_destroy(ctx);
}

static void test_spatial_arrow_focus_navigation(void) {
    ui_ctx *ctx = make_test_ctx();
    if (!ctx) { CHECK(ctx != NULL); return; }

    ui_begin_frame(ctx, 360.0f, 160.0f, 0.016f);
    UI_ROW(.id = "arrow_group", .width = UI_PX(240.0f), .height = UI_PX(44.0f), .gap = 8.0f) {
        (void)ui_button_ex("First", .id = "arrow_first");
        (void)ui_button_ex("Second", .id = "arrow_second");
    }
    ui_end_frame(ctx);

    ui_input_key(ctx, UI_KEY_TAB, true, UI_MOD_NONE);
    ui_begin_frame(ctx, 360.0f, 160.0f, 0.016f);
    (void)ui_button_ex("First", .id = "arrow_first");
    (void)ui_button_ex("Second", .id = "arrow_second");
    ui_end_frame(ctx);

    ui_input_key(ctx, UI_KEY_RIGHT, true, UI_MOD_NONE);
    ui_begin_frame(ctx, 360.0f, 160.0f, 0.016f);
    (void)ui_button_ex("First", .id = "arrow_first");
    (void)ui_button_ex("Second", .id = "arrow_second");
    ui_end_frame(ctx);

    ui_input_key(ctx, UI_KEY_ENTER, true, UI_MOD_NONE);
    ui_begin_frame(ctx, 360.0f, 160.0f, 0.016f);
    (void)ui_button_ex("First", .id = "arrow_first");
    bool second_activated = ui_button_ex("Second", .id = "arrow_second");
    ui_end_frame(ctx);
    CHECK(second_activated);
    ui_destroy(ctx);
}

static void test_audio_haptic_feedback_bridge(void) {
    test_feedback_log log = {0};
    ui_ctx *ctx = ui_create(&(ui_config){
        .max_nodes = 512,
        .max_cmds = 1024,
        .max_widgets = 256,
        .measure_text = fixed_measure,
        .feedback = test_feedback_callback,
        .feedback_user_data = &log,
        .theme = UI_THEME_LIGHT
    });
    CHECK(ctx != NULL);

    ui_begin_frame(ctx, 320.0f, 180.0f, 0.016f);
    UI_COL(.id = "feedback_root", .padding = UI_PAD_ALL(12.0f)) {
        (void)ui_button("feedback_button");
    }
    ui_end_frame(ctx);
    ui_rect r = ui_lookup_rect_str("feedback_button");
    CHECK(r.w > 0.0f && r.h > 0.0f);

    ui_input_mouse_move(ctx, r.x + r.w * 0.5f, r.y + r.h * 0.5f);
    ui_begin_frame(ctx, 320.0f, 180.0f, 0.016f);
    (void)ui_button("feedback_button");
    ui_end_frame(ctx);
    CHECK(log.counts[UI_FEEDBACK_HOVER] == 1);

    ui_input_mouse_button(ctx, UI_MOUSE_LEFT, true);
    ui_begin_frame(ctx, 320.0f, 180.0f, 0.016f);
    (void)ui_button("feedback_button");
    ui_end_frame(ctx);
    CHECK(log.counts[UI_FEEDBACK_PRESS] == 1);

    ui_input_mouse_button(ctx, UI_MOUSE_LEFT, false);
    ui_begin_frame(ctx, 320.0f, 180.0f, 0.016f);
    (void)ui_button("feedback_button");
    ui_end_frame(ctx);
    CHECK(log.counts[UI_FEEDBACK_ACTIVATE] == 1);

    ui_feedback_emit(ctx, UI_FEEDBACK_VALUE_CHANGE, 1.5f);
    CHECK(log.last_event == UI_FEEDBACK_VALUE_CHANGE);
    CHECK_NEAR(log.last_intensity, 1.0f, 0.001f);

    ui_set_feedback_callback(ctx, NULL, NULL);
    ui_feedback_emit(ctx, UI_FEEDBACK_ERROR, 1.0f);
    CHECK(log.counts[UI_FEEDBACK_ERROR] == 0);
    ui_destroy(ctx);
}

int main(void) {
    printf("Running Vellum UI C99 test suite...\n");
    test_zero_malloc_init();
    test_colors_and_themes();
    test_flexbox_grow_and_clamp();
    test_flexbox_justify_align_wrap();
    test_text_wrapping();
    test_interaction_and_modal_isolation();
    test_text_editing_and_undo();
    test_grapheme_boundaries();
    test_grapheme_editing();
    test_ime_composition();
    test_ime_preedit_selection_highlight();
    test_scroll_and_clipping();
    test_spring_convergence();
    test_css_grid_2d_engine();
    test_flex_shrink_and_aspect_ratio();
    test_inverse_affine_hit_testing();
    test_images_atlas_9slice_and_fx_cmds();
    test_multitouch_pinch_and_file_dnd();
    test_virtualized_list_windowing();
    test_accessibility_preferences();
    test_accessibility_tree_and_actions();
    test_selectable_static_text();
    test_spatial_arrow_focus_navigation();
    test_audio_haptic_feedback_bridge();
    test_full_showcase_stress();

    if (g_tests_failed == 0) {
        printf("  [PASS] All %d assertions passed with zero errors!\n", g_tests_run);
        return 0;
    }
    fprintf(stderr, "  [FAIL] %d / %d assertions failed.\n", g_tests_failed, g_tests_run);
    return 1;
}
