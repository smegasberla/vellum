/*
 * hello_world.c — Minimal 50-line Vellum UI Starter Application
 *
 * Demonstrates how effortlessly easy it is to build a gorgeous, responsive,
 * themed native desktop app in pure C99 with Vellum.
 *
 * Build & run:  make hello && ./bin/hello_world
 */

#include "vellum_backends.h"

typedef struct app_state {
    char  name[64];
    float volume;
    bool  dark_mode;
    int   clicks;
} app_state;

static void my_ui(ui_ctx *ctx, void *ud) {
    (void)ctx;
    app_state *s = (app_state *)ud;

    /* Full-viewport centered layout — reads just like HTML + CSS Flexbox */
    UI_COL(.width = UI_FILL, .height = UI_FILL,
           .align = UI_ALIGN_CENTER, .justify = UI_JUSTIFY_CENTER, .padding = UI_PAD_ALL(24)) {

        UI_CARD(.width = UI_PX(400), .padding = UI_PAD_ALL(26), .gap = 16) {
            UI_ROW(.width = UI_FILL, .justify = UI_JUSTIFY_BETWEEN, .align = UI_ALIGN_CENTER) {
                ui_h2("Hello, Vellum!");
                ui_badge(ui_fmt("%d clicks", s->clicks), UI_VAR_PRIMARY);
            }
            ui_text_muted("Build portable, HTML/CSS-grade interfaces in pure ISO C99.");

            ui_label("Your name");
            ui_input_ex("name", s->name, sizeof(s->name),
                        .placeholder = "Ada Lovelace", .icon = UI_ICON_USERS, .clearable = true);

            ui_slider_ex("vol", &s->volume, 0.0f, 100.0f,
                         .label = "Master volume", .step = 1.0f, .fmt = "%.0f%%");

            if (ui_switch("dark", "Obsidian dark theme", &s->dark_mode)) {
                ui_set_theme_preset(s->dark_mode ? UI_THEME_DARK : UI_THEME_LIGHT);
            }

            if (ui_button_ex("Greet me", .full_width = true, .icon = UI_ICON_SPARKLES)) {
                s->clicks++;
                ui_toast(UI_VAR_SUCCESS,
                         ui_fmt("Welcome, %s!", s->name[0] ? s->name : "friend"),
                         "Rendered natively from pure C99.");
            }
        }
    }
}

int main(void) {
    app_state state = { .name = "Ada Lovelace", .volume = 72.0f, .dark_mode = false, .clicks = 0 };
    return vl_sdl2_run(&(vl_sdl2_app_desc){
        .title = "Hello Vellum", .width = 760, .height = 560, .on_frame = my_ui, .user_data = &state
    });
}
