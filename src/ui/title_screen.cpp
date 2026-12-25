// Title page: shown when the board starts, and from Settings > Device.
// Resume (only with a game in progress), start a new game, link boards, or the settings.
#include "ui.h"
#include "theme.h"
#include "../game/session.h"
#include "../net/link.h"
#include <stdio.h>
#include <string.h>

using namespace game;

static constexpr const char *TITLE_TOP = "ESP32", *TITLE_BOTTOM = "Life Counter";   // placeholder name

static lv_obj_t *s_title = nullptr, *s_details = nullptr;
static int       s_players = 0;       // picked in Settings > Game for the next start, 0 = as many as last time
static bool      s_entered = false;   // a game was opened since the board started

// Something happened in the game, or it was on the screen before.
static bool in_progress()
{
    const Game &g = session_game();
    if (s_entered || link_is_client() || link_started() || g.history_count() || g.turn()) return true;
    for (int i = 0; i < g.num_players(); i++)
        if (g.player(i).life != g.state().start_life) return true;
    return false;
}

// "4 players - Commander - Turn 6"
static void details(char *t, size_t size)
{
    const Game &g = session_game();
    const int n = g.num_players();
    int k = snprintf(t, size, "%d player%s  " LV_SYMBOL_BULLET "  %s", n, n == 1 ? "" : "s", g.is_commander() ? "Commander" : "Standard");
    if ((session_settings().turns & TURNS_ON) && g.turn()) snprintf(t + k, size - k, "  " LV_SYMBOL_BULLET "  Turn %d", g.round());
}

static void resume_cb(lv_event_t *)
{
    ui_sound_up();
    ui_title_close();
}

int ui_title_players() { return s_title && s_players ? s_players : session_game().num_players(); }
void ui_title_set_players(int n) { if (s_title) s_players = n; }

static void start(int life)
{
    session_new_game(life == 40 ? Format::Commander : Format::Standard, ui_title_players(), life);
    ui_title_close();
    ui_rebuild();
    ui_sound_up();
    if (session_game().num_players() > 1) ui_pick_first_player();   // like Settings > Game > New game
}

static void confirm_cb(lv_event_t *e)
{
    lv_obj_t *m = lv_event_get_current_target(e);
    bool yes = lv_msgbox_get_active_btn(m) == 0;
    int life = (int)(intptr_t)lv_event_get_user_data(e);
    lv_msgbox_close(m);
    if (yes) start(life);
}

static void start_cb(lv_event_t *e)
{
    int life = (int)(intptr_t)lv_event_get_user_data(e);
    if (!in_progress()) { start(life); return; }
    ui_sound_click();
    ui_ask("Start new game?", "The current game is lost.", confirm_cb, (void *)(intptr_t)life);
}

static void sync_cb(lv_event_t *)
{
    ui_sound_click();
    if (session_settings().link_off) link_enable(true);
    ui_menu_open_sync();
}

static void settings_cb(lv_event_t *)
{
    ui_sound_click();
    ui_menu_open_game();
}

static lv_obj_t *wide(lv_obj_t *box, const char *icon, const char *txt, int h, lv_event_cb_t cb, int life = 0)
{
    lv_obj_t *b = theme::button(box, nullptr, lv_pct(100), h, cb, (void *)(intptr_t)life);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(b, 10, 0);
    lv_obj_set_style_radius(b, theme::rad(14), 0);
    const struct { const char *t; const lv_font_t *f; } part[2] = {{icon, &font_icons_24}, {txt, &lv_font_montserrat_24}};
    for (const auto &p : part) {
        if (!p.t) continue;
        lv_obj_t *l = theme::label(b, p.t, p.f, theme::text());
        lv_obj_remove_local_style_prop(l, LV_STYLE_TEXT_COLOR, 0);   // follows the button's
    }
    return b;
}

void ui_title_open()
{
    ui_title_close();
    ui_player_panel_close();
    ui_menu_close();
    s_title = lv_obj_create(lv_layer_top());
    theme::plain(s_title);
    lv_obj_set_size(s_title, 320, 480);
    theme::screen_bg(s_title);
    lv_obj_set_style_bg_opa(s_title, LV_OPA_COVER, 0);
    lv_obj_add_flag(s_title, LV_OBJ_FLAG_CLICKABLE);

    const bool resume = in_progress();
    lv_obj_t *head = lv_obj_create(s_title);
    theme::plain(head);
    lv_obj_set_size(head, 320, 150);
    lv_obj_align(head, LV_ALIGN_TOP_MID, 0, resume ? 14 : 44);
    lv_obj_t *a = theme::label(head, TITLE_TOP, &lv_font_montserrat_48, theme::text());
    lv_obj_align(a, LV_ALIGN_TOP_MID, 0, 6);
    lv_obj_t *c = theme::label(head, TITLE_BOTTOM, &lv_font_montserrat_36, theme::text());
    lv_obj_align(c, LV_ALIGN_TOP_MID, 0, 58);
    for (int i = 0; i < 4; i++) {   // the four player colors
        lv_obj_t *t = lv_obj_create(head);
        theme::plain(t);
        lv_obj_set_size(t, 56, 14);
        lv_obj_set_style_radius(t, theme::rad(6), 0);
        lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(t, theme::player(i), 0);
        lv_obj_align(t, LV_ALIGN_TOP_MID, (2 * i - 3) * 32, 114);
    }

    lv_obj_t *box = lv_obj_create(s_title);
    theme::plain(box);
    lv_obj_set_size(box, 264, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(box, 12, 0);
    lv_obj_align(box, LV_ALIGN_BOTTOM_MID, 0, resume ? -24 : -52);
    if (resume) {
        lv_obj_t *r = wide(box, ICON_PLAY, "Resume", 74, resume_cb);
        theme::set_fill(r, theme::go());
        lv_obj_set_style_text_color(r, lv_color_white(), 0);
        lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_flex_align(r, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(r, 3, 0);
        char t[56];
        details(t, sizeof t);
        lv_obj_t *l = s_details = theme::label(r, t, &lv_font_montserrat_14, lv_color_white());
        lv_obj_set_width(l, lv_pct(100));
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    }
    lv_obj_t *r = lv_obj_create(box);
    theme::plain(r);
    lv_obj_set_size(r, lv_pct(100), 72);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(r, 10, 0);
    for (int i = 0; i < 2; i++) {
        lv_obj_t *b = wide(r, nullptr, i ? "Start\n40 Life" : "Start\n20 Life", 72, start_cb, i ? 40 : 20);
        lv_obj_set_width(b, 10);
        lv_obj_set_flex_grow(b, 1);
        lv_obj_set_style_text_align(b, LV_TEXT_ALIGN_CENTER, 0);
        theme::set_fill(b, theme::accent());
        if (lv_color_brightness(theme::accent()) > 160) lv_obj_set_style_text_color(b, lv_color_black(), 0);   // reads better on yellow, gold and light blue
    }
    wide(box, ICON_SYNC, "Sync Play", 56, sync_cb);
    wide(box, ICON_COG, "Settings", 56, settings_cb);
}

void ui_title_close()
{
    if (!s_title) return;
    lv_obj_del(s_title);
    s_title = s_details = nullptr;
    s_players = 0;
    s_entered = true;
}

void ui_title_update()
{
    if (!s_details) return;
    char t[56];
    details(t, sizeof t);
    if (strcmp(t, lv_label_get_text(s_details))) lv_label_set_text(s_details, t);
}
bool ui_title_is_open() { return s_title; }
void ui_title_refresh() { if (s_title) { lv_obj_del(s_title); s_title = s_details = nullptr; ui_title_open(); } }
