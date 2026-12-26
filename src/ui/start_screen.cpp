// Starting a game: how many players, their life, what this board shows, then how they sit around it.
#include "ui.h"
#include "theme.h"
#include "seats.h"
#include "../game/session.h"
#include "../net/link.h"
#include <stdio.h>

using namespace game;

static lv_obj_t *s_page, *s_custom_lbl;
static int       s_life, s_custom, s_players;   // s_players 0: only the seating of the game that is on
static bool      s_commander;
static bool      s_from_players;                    // started with "How many players?"
static enum { AT_PLAYERS, AT_LIFE, AT_CUSTOM, AT_VIEW, AT_SEATS } s_at;   // the page on now
static int       s_tiles;                           // tiles on this board, and whose they are
static uint8_t   s_shown[MAX_PLAYERS];
static bool      s_whole;                           // the new game shows everyone on this board
static enum { SHOW_ALL, SHOW_FOCUS, SHOW_SINGLE } s_show;   // picked for the new game

static void    (*s_link_done)();                  // picking for a linked board: go on here
static void    (*s_host_done)();                  // a new game to host: go on here after its life total
static uint8_t   s_colors[MAX_PLAYERS];             // the players' colors, by player

static void show_players();
static void show_life();
static void show_custom();
static void show_view();
static void show_seats();
static void back_cb(lv_event_t *);

static lv_obj_t *page(const char *title)
{
    ui_start_close();
    s_page = lv_obj_create(lv_layer_top());
    theme::plain(s_page);
    lv_obj_set_size(s_page, 320, 480);
    theme::screen_bg(s_page);
    lv_obj_set_style_bg_opa(s_page, LV_OPA_COVER, 0);
    lv_obj_add_flag(s_page, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *b = theme::button(s_page, LV_SYMBOL_LEFT, 48, 44, back_cb, nullptr);
    lv_obj_align(b, LV_ALIGN_TOP_LEFT, 8, 8);
    lv_obj_t *l = theme::label(s_page, title, &lv_font_montserrat_20, theme::text());
    lv_obj_align(l, LV_ALIGN_TOP_MID, 24, 18);
    return s_page;
}

static void mark(lv_obj_t *b)      // the choice used last time
{
    lv_obj_set_style_outline_width(b, 3, 0);
    lv_obj_set_style_outline_pad(b, 0, 0);
    lv_obj_set_style_outline_color(b, theme::accent(), 0);
}

static lv_obj_t *part(lv_obj_t *o, int x, int y, int w, int h, int r, lv_color_t c, lv_opa_t opa = LV_OPA_COVER)
{
    lv_obj_t *p = lv_obj_create(o);
    theme::plain(p);
    lv_obj_clear_flag(p, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(p, w, h);
    lv_obj_set_pos(p, x, y);
    lv_obj_set_style_radius(p, r, 0);
    lv_obj_set_style_bg_color(p, c, 0);
    lv_obj_set_style_bg_opa(p, opa, 0);
    return p;
}

// A person, u pixels tall, whose head points away from the edge they sit at.
static void person(lv_obj_t *tile, int cx, int cy, int u, int rot, lv_color_t c)
{
    const int d = u * 48 / 100, bw = u * 86 / 100, bh = u * 44 / 100, o = u / 2;
    const bool side = rot == 90 || rot == 270;
    const int s = rot == 0 || rot == 270 ? -1 : 1;     // the head's side: up or left / down or right
    const int head = s < 0 ? -o : o - d, body = s < 0 ? o - bh : -o;
    if (side) {
        part(tile, cx + head, cy - d / 2, d, d, d, c);
        part(tile, cx + body, cy - bw / 2, bh, bw, bh / 2, c);
    } else {
        part(tile, cx - d / 2, cy + head, d, d, d, c);
        part(tile, cx - bw / 2, cy + body, bw, bh, bh / 2, c);
    }
}

// The board as it will look: tiles in the players' colors, an empty spot dark.
static void picture(lv_obj_t *card, int layout, int w, int h, int y)
{
    lv_obj_t *box = part(card, 0, 0, w, h, 6, theme::light() ? lv_color_hex(0x707070) : lv_color_black());
    lv_obj_align(box, LV_ALIGN_TOP_MID, 0, y);
    seats::Seat st[seats::MAX_SEATS];
    seats::Point menu;
    const int n = seats::get(s_tiles, layout, st, &menu);
    for (int i = 0; i < n; i++) {
        const int x0 = st[i].x * w / 320, y0 = st[i].y * h / 480, x1 = (st[i].x + st[i].w) * w / 320, y1 = (st[i].y + st[i].h) * h / 480;
        const int tw = x1 - x0 - 2, th = y1 - y0 - 2;
        const bool empty = st[i].player < 0;
        const lv_color_t c = empty ? theme::surface() : theme::player(s_colors[s_shown[st[i].player]]);
        lv_obj_t *t = part(box, x0 + 1, y0 + 1, tw, th, theme::rad(4), c, empty ? LV_OPA_50 : LV_OPA_COVER);
        if (!empty) person(t, tw / 2, th / 2, LV_MIN(LV_MIN(tw, th) * 7 / 10, 34), st[i].rot, theme::on(c));
    }
    if (menu.y > 420) part(box, w / 2 - 5, menu.y * h / 480 - 5, 10, 10, 5, theme::text_dim());   // its own strip
}

// ---------------------------------------------------------------- start

static void start_game()
{
    const int players = s_players, life = s_life;
    const Format f = s_commander ? Format::Commander : Format::Standard;
    ui_start_close();
    ui_menu_close();
    ui_title_close();
    if (link_status() == LinkStatus::Hosting && !link_started()) link_lobby_start();   // boards in the lobby come along
    if (s_whole) {   // not linked: the view picked, All with one player
        Settings &st = session_settings();
        st.view = (uint8_t)(s_show == SHOW_ALL ? ViewMode::Table : ViewMode::Single);
        if (s_show != SHOW_ALL) st.focus = s_show == SHOW_FOCUS;
        session_settings_changed();
    }
    session_new_game(f, players, life);
    ui_rebuild();
    ui_sound_up();
    if (players > 1) ui_pick_first_player();   // straight on to who goes first
}

static void back_cb(lv_event_t *)
{
    ui_sound_click();
    if (s_link_done) ui_start_close();       // the picked players are still below
    else if (s_at == AT_LIFE) show_players();
    else if (s_at == AT_SEATS && s_whole && s_players > 1) show_view();
    else if (s_at == AT_CUSTOM || ((s_at == AT_VIEW || s_at == AT_SEATS) && s_from_players)) show_life();
    else ui_start_close();
}

static void link_done()
{
    void (*done)() = s_link_done;
    ui_start_close();
    done();
}

static void layout_cb(lv_event_t *e)
{
    session_set_seating(s_tiles, (int)(intptr_t)lv_event_get_user_data(e));
    if (s_link_done) { link_done(); return; }
    if (s_players) { start_game(); return; }
    ui_start_close();          // only the seating, from Settings > Game
    ui_menu_close();
    ui_rebuild();
    ui_sound_up();
}

// ---------------------------------------------------------------- pages

static void players_cb(lv_event_t *e)
{
    ui_sound_click();
    s_players = (int)(intptr_t)lv_event_get_user_data(e);
    show_life();
}

static void show_players()
{
    s_at = AT_PLAYERS;
    lv_obj_t *p = page("How many players?");
    for (int i = 0; i < 8; i++) {
        char t[4];
        snprintf(t, sizeof t, "%d", i + 1);
        lv_obj_t *b = theme::button(p, t, 148, 94, players_cb, (void *)(intptr_t)(i + 1));
        lv_obj_set_pos(b, 8 + (i & 1) * 156, 66 + i / 2 * 102);
        lv_obj_set_style_text_font(lv_obj_get_child(b, 0), &lv_font_montserrat_48, 0);
    }
}

static const int LIFE[3] = {20, 30, 40};

static void life_cb(lv_event_t *e)
{
    ui_sound_click();
    const int life = LIFE[(intptr_t)lv_event_get_user_data(e)];
    if (life != s_life) s_commander = life >= 40;       // like in Settings > Game
    s_life = life;
    show_view();
}

static void custom_cb(lv_event_t *) { ui_sound_click(); show_custom(); }

static void show_life()
{
    s_at = AT_LIFE;
    lv_obj_t *p = page("Starting life total");
    bool usual = false;
    for (int i = 0; i < 4; i++) {
        const bool custom = i == 3, on = custom ? !usual : s_life == LIFE[i];
        usual |= on;
        char t[12];
        if (!custom) snprintf(t, sizeof t, "%d", LIFE[i]);
        else if (on) snprintf(t, sizeof t, "%d", s_life);
        else snprintf(t, sizeof t, "Custom");
        lv_obj_t *b = theme::button(p, t, 304, 94, custom ? custom_cb : life_cb, (void *)(intptr_t)i);
        lv_obj_set_pos(b, 8, 66 + i * 102);
        lv_obj_t *l = lv_obj_get_child(b, 0);
        lv_obj_set_style_text_font(l, custom && !on ? &lv_font_montserrat_36 : &lv_font_montserrat_48, 0);
        if (custom && on) {
            lv_obj_align(l, LV_ALIGN_CENTER, 0, -10);
            lv_obj_align(theme::label(b, "Custom", &lv_font_montserrat_16, theme::text_dim()), LV_ALIGN_BOTTOM_MID, 0, -2);
        }
        if (on) mark(b);
    }
}

static void custom_show() { lv_label_set_text_fmt(s_custom_lbl, "%d", s_custom); }

static void custom_step_cb(lv_event_t *e)
{
    s_custom = LV_CLAMP(1, s_custom + (int)(intptr_t)lv_event_get_user_data(e), 999);
    ui_sound_click();
    custom_show();
}

static void custom_ok_cb(lv_event_t *)
{
    ui_sound_click();
    s_life = s_custom;
    show_view();
}

static void show_custom()
{
    s_at = AT_CUSTOM;
    s_custom = s_life;
    lv_obj_t *p = page("Starting life total");
    s_custom_lbl = theme::label(p, "", theme::life_font(280, 160), theme::text());
    lv_obj_align(s_custom_lbl, LV_ALIGN_CENTER, 0, -80);
    custom_show();
    static const int STEP[4] = {-10, 10, -1, 1};
    static const char *const TXT[4] = {"-10", "+10", "-1", "+1"};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *b = theme::button(p, TXT[i], 148, 70, custom_step_cb, (void *)(intptr_t)STEP[i]);
        lv_obj_set_pos(b, 8 + (i & 1) * 156, 248 + i / 2 * 78);
        lv_obj_set_style_text_font(lv_obj_get_child(b, 0), &lv_font_montserrat_36, 0);
    }
    lv_obj_t *ok = theme::button(p, "Next", 304, 66, custom_ok_cb, nullptr);
    lv_obj_set_pos(ok, 8, 406);
    lv_obj_set_style_text_font(lv_obj_get_child(ok, 0), &lv_font_montserrat_24, 0);
    theme::set_fill(ok, theme::accent());
    if (lv_color_brightness(theme::accent()) > 160) lv_obj_set_style_text_color(lv_obj_get_child(ok, 0), lv_color_black(), 0);   // like on the title page
}

static void view_cb(lv_event_t *e)
{
    s_show = (decltype(s_show))(intptr_t)lv_event_get_user_data(e);
    if (s_link_done) {
        session_settings().focus = s_show == SHOW_FOCUS;
        session_settings_changed();
        link_done();
        return;
    }
    if (s_show != SHOW_ALL) { start_game(); return; }   // one player on the board: no seating
    ui_sound_click();
    show_seats();
}

// A small board showing the whole table, one player under the others, or one player.
static void view_picture(lv_obj_t *card, int show)
{
    const int w = 74, h = 104;
    lv_obj_t *box = part(card, 14, 11, w, h, 6, theme::light() ? lv_color_hex(0x707070) : lv_color_black());
    auto tile = [&](int player, int x, int y, int tw, int th, int rot, int u) {
        const lv_color_t c = theme::player(player % 8);
        lv_obj_t *t = part(box, x + 1, y + 1, tw - 2, th - 2, theme::rad(4), c);
        if (u) person(t, (tw - 2) / 2, (th - 2) / 2, u, rot, theme::on(c));
    };
    if (show == SHOW_ALL) {
        seats::Seat st[seats::MAX_SEATS];
        seats::Point menu;
        const int k = session_seating(s_players) < seats::count(s_players) ? session_seating(s_players) : 0;
        const int n = seats::get(s_players, k, st, &menu);
        for (int i = 0; i < n; i++) {
            if (st[i].player < 0) continue;
            const int x0 = st[i].x * w / 320, y0 = st[i].y * h / 480, x1 = (st[i].x + st[i].w) * w / 320, y1 = (st[i].y + st[i].h) * h / 480;
            tile(st[i].player, x0, y0, x1 - x0, y1 - y0, st[i].rot, LV_MIN(LV_MIN(x1 - x0, y1 - y0) * 6 / 10, 28));
        }
        return;
    }
    const int strip = show == SHOW_FOCUS ? 18 : 0, k = s_players - 1;
    for (int i = 0; strip && i < k; i++) tile(i + 1, w * i / k, 0, w * (i + 1) / k - w * i / k, strip, 0, 0);
    tile(0, 0, strip, w, h - strip - 12, 0, 40);
    part(box, w / 2 - 4, h - 10, 8, 8, 4, theme::text_dim());
}

static void view_page();
static void seats_page();

// Only on a board that isn't linked: linked boards show the players picked there.
static void show_view()
{
    uint8_t shown[MAX_PLAYERS];
    s_show = SHOW_ALL;
    if (s_host_done) {   // each board picks its players next, then the host starts it
        void (*done)() = s_host_done;
        ui_start_close();
        session_new_game(s_commander ? Format::Commander : Format::Standard, s_players, s_life);
        ui_rebuild();
        done();
        return;
    }
    if (s_players < 2 || link_view_players(s_players, shown)) { show_seats(); return; }
    s_whole = true;
    view_page();
}

static void view_page()
{
    s_at = AT_VIEW;
    const int first = s_link_done ? 1 : 0;    // one player on a linked board: Focus or Single
    lv_obj_t *p = page("What to show?");
    static const char *const NAME[3] = {"Party", "Focus", "Single"};
    static const char *const TEXT[3] = {"The whole table on this board", "Your player, and the others' life totals", "Only your player"};
    const Settings &st = session_settings();
    const int now = !first && st.view != (uint8_t)ViewMode::Single ? SHOW_ALL : st.focus ? SHOW_FOCUS : SHOW_SINGLE;
    for (int i = first; i < 3; i++) {
        lv_obj_t *b = theme::button(p, nullptr, 304, 128, view_cb, (void *)(intptr_t)i);
        lv_obj_set_pos(b, 8, 66 + (i - first) * 136);
        lv_obj_set_style_pad_all(b, 0, 0);
        lv_obj_set_style_border_width(b, 0, 0);
        if (i == now) mark(b);
        view_picture(b, i);
        lv_obj_t *l = theme::label(b, NAME[i], &lv_font_montserrat_24, theme::text());
        lv_obj_set_pos(l, 106, 28);
        l = theme::label(b, TEXT[i], &lv_font_montserrat_14, theme::text_dim());
        lv_obj_set_width(l, 184);
        lv_obj_set_pos(l, 106, 62);
    }
}

// Skipped with one tile on this board: nothing to choose.
static void show_seats()
{
    const int n = s_players ? s_players : session_game().num_players();
    s_tiles = link_view_players(n, s_shown);
    // Not linked: a new game is for everyone at this board, also when a view with
    // fewer players was on (Single is left behind by linked boards, too).
    s_whole = !s_tiles && s_players;
    if (s_whole) for (int i = 0; i < n; i++) s_shown[s_tiles++] = (uint8_t)i;
    if (!s_tiles) s_tiles = session_view_players(s_shown, n);
    if (s_tiles < 2) {
        if (s_players) start_game();
        else ui_start_close();
        return;
    }
    for (int i = 0; i < MAX_PLAYERS; i++) s_colors[i] = session_game().player(i).color;
    seats_page();
}

static void seats_page()
{
    s_at = AT_SEATS;
    lv_obj_t *p = page("Who sits where?");
    const int k = seats::count(s_tiles), now = session_seating(s_tiles) < k ? session_seating(s_tiles) : 0;
    for (int i = 0; i < k; i++) {
        lv_obj_t *b = theme::button(p, nullptr, 148, 200, layout_cb, (void *)(intptr_t)i);
        lv_obj_set_pos(b, 8 + (i & 1) * 156, 62 + i / 2 * 208);
        lv_obj_set_style_pad_all(b, 0, 0);
        lv_obj_set_style_border_width(b, 0, 0);
        if (i == now) mark(b);
        picture(b, i, 100, 150, 8);
        lv_obj_t *l = theme::label(b, seats::name(s_tiles, i), &lv_font_montserrat_14, theme::text());
        lv_obj_set_width(l, 144);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_update_layout(l);
        lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 179 - lv_obj_get_height(l) / 2);
    }
}

void ui_start_link(const uint8_t *who, const uint8_t *colors, int count, int players, void (*done)())
{
    s_link_done = done;
    s_host_done = nullptr;
    s_players = players;
    s_tiles = count;
    for (int i = 0; i < count; i++) s_shown[i] = who[i];
    for (int i = 0; i < players; i++) s_colors[i] = colors[i];
    if (count > 1) seats_page();
    else view_page();
}

void ui_start_new(int life, bool commander)
{
    s_link_done = s_host_done = nullptr;
    s_life = life;
    s_commander = commander;
    s_from_players = true;
    show_players();
}

void ui_start_host(int life, bool commander, void (*done)())
{
    ui_start_new(life, commander);
    s_host_done = done;
}

void ui_start_players(int players, int life, bool commander)
{
    s_link_done = s_host_done = nullptr;
    s_players = players;
    s_life = life;
    s_commander = commander;
    s_from_players = false;
    show_view();
}

void ui_seating_open()
{
    s_link_done = s_host_done = nullptr;
    s_players = 0;
    s_from_players = false;
    show_seats();
}

bool ui_start_is_open() { return s_page; }
void ui_start_close()
{
    if (s_page) { lv_obj_del(s_page); s_page = nullptr; }
}
