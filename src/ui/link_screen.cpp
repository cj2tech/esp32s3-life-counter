// Link boards screens (Menu > Settings > Device > Link boards) and the small
// link chip on the game screen. The link itself is net/link.cpp.
#include "ui.h"
#include "theme.h"
#include "touch_guard.h"
#include "../game/session.h"
#include "../net/link.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

using namespace game;

enum Page : uint8_t { PG_NONE, PG_START, PG_HOST, PG_JOIN, PG_SEAT, PG_JOINED, PG_LOBBY, PG_WAIT, PG_NAME };
static lv_obj_t *s_root, *s_body;   // full-screen page (join, pick players) and what is being filled
static lv_obj_t *s_tab;             // Menu > Settings > Sync tab while it exists
static lv_obj_t *s_name_ta;         // name page: the typed name
static Page      s_page = PG_NONE;
static uint8_t   s_pick_code;          // game picked on the Join page
static uint8_t   s_pick_mask;          // "pick this board's players" selection
enum Pick : uint8_t { PK_MENU, PK_FOCUS, PK_LIST };
static Pick      s_pick;               // PG_SEAT step: the choices, the one player for Focus mode, or up to four players
static bool      s_keep;               // hosting the game that was on: Start game keeps its scores
static lv_obj_t *s_chip;
static lv_obj_t *s_chip2;            // right half of the chip, the other side of the menu button
static uint32_t  s_chip_full_until;
static int       s_chip_boards = -1;
static LinkStatus s_chip_status = LinkStatus::Off;

static void show(Page p);

// ---------------------------------------------------------------- helpers

static void close_cb(lv_event_t *) { ui_sound_click(); ui_link_close(); ui_menu_close(); }

static void back_cb(lv_event_t *)
{
    ui_sound_click();
    switch (s_page) {
    case PG_JOIN: link_stop(); show(PG_START); break;
    case PG_NAME: s_name_ta = nullptr; ui_link_close(); ui_link_open(); break;
    case PG_SEAT:
        if (s_pick != PK_MENU) { s_pick = PK_MENU; show(PG_SEAT); break; }   // back to the choices
        if (link_status() == LinkStatus::Hosting) show(link_started() ? PG_HOST : PG_LOBBY);
        else if (link_waiting()) show(PG_WAIT);
        else if (link_is_client()) show(PG_JOINED);
        else show(PG_JOIN);
        break;
    case PG_LOBBY: link_lobby_open(false); ui_link_close(); if (s_tab) show(PG_HOST); break;
    default: ui_link_close(); break;   // back to the menu
    }
}

static bool in_tab() { return s_tab && s_body == s_tab; }

// Status pages (not linked, hosting, joined) fill the Sync tab; joining
// (games found, picking players) opens full screen over the menu.
static lv_obj_t *page(const char *title)
{
    bool status = s_page == PG_START || s_page == PG_HOST || s_page == PG_JOINED;
    if (status && s_tab) {
        if (s_root) { lv_obj_del(s_root); s_root = nullptr; }
        lv_obj_clean(s_tab);
        s_body = s_tab;
        return s_tab;
    }
    if (s_root) lv_obj_del(s_root);
    s_root = lv_obj_create(lv_layer_top());
    theme::plain(s_root);
    lv_obj_set_size(s_root, 320, 480);
    lv_obj_set_style_bg_color(s_root, theme::surface(), 0);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_COVER, 0);
    lv_obj_add_flag(s_root, LV_OBJ_FLAG_CLICKABLE);
    theme::trim(s_root);
    theme::no_gloss(s_root);
    lv_obj_t *head = lv_obj_create(s_root);
    theme::plain(head);
    lv_obj_set_size(head, 320, 48);
    lv_obj_t *b = theme::button(head, LV_SYMBOL_LEFT, 52, 38, back_cb, nullptr);
    lv_obj_align(b, LV_ALIGN_LEFT_MID, 6, 0);
    lv_obj_t *t = theme::label(head, title, &lv_font_montserrat_20, theme::text());
    lv_obj_align(t, LV_ALIGN_CENTER, 0, 0);
    lv_obj_t *x = theme::button(head, LV_SYMBOL_CLOSE, 52, 38, close_cb, nullptr);
    lv_obj_align(x, LV_ALIGN_RIGHT_MID, -6, 0);

    s_body = lv_obj_create(s_root);
    theme::plain(s_body);
    lv_obj_set_size(s_body, 320, 432);
    lv_obj_set_pos(s_body, 0, 48);
    lv_obj_set_style_pad_all(s_body, 10, 0);
    lv_obj_set_style_pad_row(s_body, 8, 0);
    lv_obj_set_flex_flow(s_body, LV_FLEX_FLOW_COLUMN);
    lv_obj_add_flag(s_body, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(s_body, LV_DIR_VER);
    theme::scroll_page(s_body);
    return s_body;
}

static lv_obj_t *text(lv_obj_t *p, const char *t, const lv_font_t *f, lv_color_t c)
{
    lv_obj_t *l = theme::label(p, t, f, c);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, lv_pct(100));
    return l;
}

static void section(lv_obj_t *p, const char *t)
{
    lv_obj_t *l = theme::label(p, t, &lv_font_montserrat_14, theme::text_dim());
    lv_obj_set_style_pad_top(l, 6, 0);
}

// Tall button: big symbol on the left, title and a smaller line beside it.
static lv_obj_t *big_btn(lv_obj_t *p, const char *icon, const char *title, const char *sub, int h, bool accent,
                         lv_event_cb_t cb, void *user = nullptr)
{
    // Icon, then title over subtitle, centered as a block; grows to fit the text.
    lv_obj_t *b = theme::button(p, nullptr, lv_pct(100), LV_SIZE_CONTENT, cb, user);
    lv_obj_set_style_min_height(b, h, 0);
    lv_obj_set_style_pad_ver(b, 10, 0);
    lv_obj_set_style_pad_hor(b, 12, 0);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(b, 12, 0);
    if (accent) theme::set_fill(b, theme::accent());
    lv_color_t tc = accent ? theme::on(theme::accent()) : theme::text();
    lv_obj_t *l = theme::label(b, icon, &lv_font_montserrat_32, tc);
    lv_obj_set_width(l, 38);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t *col = lv_obj_create(b);
    theme::plain(col);
    lv_obj_clear_flag(col, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(col, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_size(col, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(col, 1);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(col, 2, 0);
    theme::label(col, title, &lv_font_montserrat_22, tc);
    l = theme::label(col, sub, &lv_font_montserrat_14, tc);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, lv_pct(100));
    lv_obj_set_style_text_opa(l, LV_OPA_80, 0);
    lv_obj_update_layout(b);
    if (lv_obj_get_height(b) <= h) lv_obj_set_height(b, h);   // a fixed height centers short text; it stays at the top otherwise
    return b;
}

// Theme number fonts sit at different heights in their line: shift the label so
// the digits themselves are centered on the line it is aligned to.
static int digits_dy(const lv_font_t *f)
{
    lv_font_glyph_dsc_t g;
    int lh = lv_font_get_line_height(f);
    int bh = lv_font_get_glyph_dsc(f, &g, '0', 0) ? g.box_h : lh;
    return theme::digit_bottom_gap(f) + bh / 2 - lh / 2;
}

// Theme number font for a table code: the biggest that fits w x h (digits),
// so wide or tall theme fonts (Arcade) come out the same size as the others.
static const lv_font_t *code_font(int px, int w, int h)
{
    static const int SIZES[] = {64, 48, 40, 36, 32, 28, 24};
    for (int sz : SIZES) {
        if (sz > px) continue;
        const lv_font_t *f = theme::num_font(sz);
        lv_point_t d;
        lv_txt_get_size(&d, "88", f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        lv_font_glyph_dsc_t g;
        int gh = lv_font_get_glyph_dsc(f, &g, '0', 0) ? g.box_h : d.y;
        if (d.x <= w && gh <= h) return f;
    }
    return theme::num_font(24);
}

// Full-width button with a smaller label, so long text keeps a margin.
static lv_obj_t *wide_btn(lv_obj_t *p, const char *txt, lv_event_cb_t cb)
{
    lv_obj_t *b = theme::button(p, txt, lv_pct(100), 44, cb, nullptr);
    lv_obj_t *l = lv_obj_get_child(b, 0);
    if (l) lv_obj_set_style_text_font(l, &lv_font_montserrat_18, 0);
    return b;
}

static lv_obj_t *card(lv_obj_t *p, int h)
{
    lv_obj_t *c = lv_obj_create(p);
    theme::plain(c);
    lv_obj_set_size(c, lv_pct(100), h);
    lv_obj_set_style_bg_color(c, theme::surface_hi(), 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(c, theme::rad(10), 0);
    theme::trim(c);
    return c;
}

static lv_obj_t *dot(lv_obj_t *p, lv_color_t c, int s)
{
    lv_obj_t *d = lv_obj_create(p);
    theme::plain(d);
    lv_obj_set_size(d, s, s);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(d, c, 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
    return d;
}

static lv_obj_t *two_buttons(lv_obj_t *p, const char *l, lv_event_cb_t lcb, const char *r, lv_event_cb_t rcb)
{
    if (in_tab()) return theme::button(p, l, lv_pct(100), 48, lcb, nullptr);   // the menu has its own close
    lv_obj_t *row = lv_obj_create(p);
    theme::plain(row);
    lv_obj_set_size(row, lv_pct(100), 48);
    lv_obj_t *a = theme::button(row, l, 150, 48, lcb, nullptr);
    lv_obj_align(a, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *b = theme::button(row, r, 130, 48, rcb, nullptr);
    theme::set_fill(b, theme::accent());
    lv_obj_align(b, LV_ALIGN_RIGHT_MID, 0, 0);
    return row;
}

static void code_card(lv_obj_t *p, const char *line1, const char *line2)
{
    lv_obj_t *c = card(p, 74);
    char code[4];
    snprintf(code, sizeof code, "%d", link_code());
    const lv_font_t *cf = code_font(48, 66, 36);
    lv_obj_t *n = theme::label(c, code, cf, theme::accent());
    lv_obj_align(n, LV_ALIGN_RIGHT_MID, -16, digits_dy(cf));
    lv_obj_update_layout(n);
    int tw = 300 - 14 - 16 - 10 - lv_obj_get_width(n);   // text left of the code, never under it
    lv_obj_t *l = theme::label(c, line1, &lv_font_montserrat_16, theme::text_dim());
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_width(l, tw);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 14, -12);
    l = theme::label(c, line2, &lv_font_montserrat_14, theme::text_dim());
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_width(l, tw);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 14, 12);
}

// ---------------------------------------------------------------- pages

static void host(bool keep)
{
    ui_sound_up();
    s_keep = keep;
    link_host_start();
    s_pick_mask = 0;
    s_pick = PK_MENU;
    show(PG_SEAT);
}
static void host_cb(lv_event_t *) { host(true); }

// Host new game: players and life total first, then like hosting the game that is on.
static void host_new() { ui_start_host(session_game().state().start_life, session_game().is_commander(), [] { host(false); }); }
static void host_new_ask_cb(lv_event_t *e)
{
    lv_obj_t *m = lv_event_get_current_target(e);
    bool yes = lv_msgbox_get_active_btn(m) == 0;
    lv_msgbox_close(m);
    if (yes) host_new();
}
static void host_new_cb(lv_event_t *)
{
    ui_sound_click();
    if (ui_game_in_progress()) ui_ask("Host new game?", "The current game is lost.", host_new_ask_cb, nullptr);
    else host_new();
}

// Hosting already: the same boards play another game.
static void again_ask_cb(lv_event_t *e)
{
    lv_obj_t *m = lv_event_get_current_target(e);
    bool yes = lv_msgbox_get_active_btn(m) == 0;
    lv_msgbox_close(m);
    if (yes) ui_start_new(session_game().state().start_life, session_game().is_commander());
}
static void again_cb(lv_event_t *)
{
    ui_sound_click();
    ui_ask("Start new game?", "The current game is lost on every linked board.", again_ask_cb, nullptr);
}

static void my_players_cb(lv_event_t *) { ui_sound_click(); s_pick_mask = 0; s_pick = PK_MENU; show(PG_SEAT); }
static void join_cb(lv_event_t *) { ui_sound_click(); link_search_start(); show(PG_JOIN); }
static void done_cb(lv_event_t *) { ui_sound_click(); ui_link_close(); ui_menu_close(); }
static void stop_cb(lv_event_t *) { ui_sound_down(); link_stop(); show(PG_START); }
static void take_over_cb(lv_event_t *) { ui_sound_up(); link_take_over(); show(PG_HOST); }
static void lobby_cb(lv_event_t *) { ui_sound_click(); link_lobby_open(true); show(PG_LOBBY); }

static void name_open_cb(lv_event_t *) { ui_sound_click(); show(PG_NAME); }

static void sync_sw_cb(lv_event_t *e)
{
    bool on = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
    ui_sound_click();
    link_enable(on);
    lv_async_call([](void *) { show(PG_START); }, nullptr);   // this switch is rebuilt
}

// Top of the Sync tab: the switch and this board's name.
static void sync_header(lv_obj_t *b)
{
    if (!in_tab()) return;
    lv_obj_t *r = lv_obj_create(b);
    theme::plain(r);
    lv_obj_set_size(r, lv_pct(100), 40);
    lv_obj_t *l = theme::label(r, LV_SYMBOL_REFRESH "  Sync", &lv_font_montserrat_18, theme::text());
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *sw = lv_switch_create(r);
    touch_guard(sw);
    lv_obj_set_size(sw, 56, 30);
    lv_obj_set_style_bg_color(sw, theme::accent(), LV_PART_INDICATOR | LV_STATE_CHECKED);
    if (link_enabled()) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_align(sw, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_event_cb(sw, sync_sw_cb, LV_EVENT_VALUE_CHANGED, nullptr);
    if (!link_enabled()) return;
    const char *nm = session_settings().board_name;
    char buf[48];
    snprintf(buf, sizeof buf, "%s", nm[0] ? nm : "Player");
    lv_obj_t *nb = theme::button(b, nullptr, lv_pct(100), 44, name_open_cb, nullptr);
    l = theme::label(nb, "Player name", &lv_font_montserrat_16, theme::text_dim());
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 8, 0);
    l = theme::label(nb, buf, &lv_font_montserrat_18, theme::text());
    lv_obj_align(l, LV_ALIGN_RIGHT_MID, -34, 0);
    l = theme::label(nb, LV_SYMBOL_EDIT, &lv_font_montserrat_16, theme::text_dim());
    lv_obj_align(l, LV_ALIGN_RIGHT_MID, -8, 0);
}

static void build_start()
{
    lv_obj_t *b = page("Link boards");
    sync_header(b);
    if (!link_enabled()) {
        text(b, "Sync is off, which saves battery. Turn it on to link boards.",
             &lv_font_montserrat_16, theme::text_dim());
        return;
    }
    text(b, "One game on up to 8 boards.\nNo Wi-Fi network needed.", &lv_font_montserrat_16, theme::text());
    big_btn(b, LV_SYMBOL_PLUS, "Host new game", "Pick players and life first", 72, true, host_new_cb);
    if (ui_game_in_progress())
        big_btn(b, LV_SYMBOL_REFRESH, "Host this game", "Others join it as it is now", 72, false, host_cb);
    big_btn(b, LV_SYMBOL_DOWNLOAD, "Join a game", "Find a board that is hosting", 72, false, join_cb);
    section(b, "STATUS");
    text(b, "Not linked", &lv_font_montserrat_18, theme::text_dim());
}

// "Player 1, Player 2" or "Whole table"; with the view name for a share.
static void share_text(char *buf, size_t n, uint8_t mask, bool self)
{
    const Game &g = session_game();
    int k = __builtin_popcount(mask);
    if (!mask || k >= g.num_players()) { snprintf(buf, n, "Whole table"); return; }
    static const char *const VIEWS[5] = {"", "Single", "Duo", "Trio", "Quad"};
    int o = 0;
    if (k == 1 && self) o = snprintf(buf, n, "%s: ", session_settings().focus ? "Focus" : "Single");
    else if (k > 1) o = snprintf(buf, n, "%s: ", k <= 4 ? VIEWS[k] : "");   // one player on another board: Single or Focus isn't known here
    bool first = true;
    for (int i = 0; i < g.num_players() && o < (int)n; i++)
        if (mask & (1 << i)) {
            const char *nm = g.player(i).name;
            int num;
            char shortn[8];
            if (sscanf(nm, "Player %d", &num) == 1) { snprintf(shortn, sizeof shortn, "P%d", num); nm = shortn; }
            o += snprintf(buf + o, n - o, "%s%s", first ? "" : ", ", nm);
            first = false;
        }
}

static void board_rows(lv_obj_t *b)
{
    const Game &g = session_game();
    char buf[64];
    for (int i = 0; i < link_board_count(); i++) {
        LinkBoard lb;
        if (!link_board(i, &lb)) break;
        lv_obj_t *r = card(b, 58);
        // the players' colors, then which board, then what it shows
        int x = 12;
        for (int p = 0; p < g.num_players(); p++)
            if (lb.mask & (1 << p)) {
                lv_obj_t *d = dot(r, theme::player(g.player(p).color), 12);
                lv_obj_align(d, LV_ALIGN_TOP_LEFT, x, 10);
                x += 15;
            }
        if (!lb.mask) {
            lv_obj_t *l = theme::label(r, LV_SYMBOL_EYE_OPEN, &lv_font_montserrat_14, theme::text_dim());
            lv_obj_align(l, LV_ALIGN_TOP_LEFT, 12, 6);
            x += 22;
        }
        bool named = lb.name[0] && strcasecmp(lb.name, "Player");
        if (named) snprintf(buf, sizeof buf, "%s%s", lb.name, lb.self ? " (this board)" : lb.host ? " (host)" : "");
        else if (lb.self) snprintf(buf, sizeof buf, "This board");
        else snprintf(buf, sizeof buf, "Board %d%s", lb.number, lb.host ? " (host)" : "");
        lv_obj_t *l = theme::label(r, buf, &lv_font_montserrat_16, theme::text());
        lv_obj_align(l, LV_ALIGN_TOP_LEFT, x + 4, 6);
        l = theme::label(r, lb.want == LINK_W_AUTO ? "Shared out" : lb.want == LINK_W_CENTER ? "Center screen" : "Picked",
                         &lv_font_montserrat_14, lb.want == LINK_W_AUTO ? theme::good() : theme::text_dim());
        lv_obj_align(l, LV_ALIGN_TOP_RIGHT, -12, 8);
        share_text(buf, sizeof buf, lb.mask, lb.self);
        l = theme::label(r, buf, &lv_font_montserrat_14, theme::text_dim());
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_set_width(l, 270);
        lv_obj_align(l, LV_ALIGN_BOTTOM_LEFT, 12, -6);
    }
}


static void build_host()
{
    lv_obj_t *b = page("Hosting");
    sync_header(b);
    code_card(b, "Table code", "Others pick it to join");
    char buf[48];
    snprintf(buf, sizeof buf, "BOARDS  (%d linked)", link_boards());
    section(b, buf);
    board_rows(b);
    if (!link_started()) {
        lv_obj_t *sb = theme::button(b, "Lobby: start the game", lv_pct(100), 48, lobby_cb, nullptr);
        theme::set_fill(sb, theme::accent());
    } else {
        theme::set_fill(wide_btn(b, "New game", again_cb), theme::accent());
    }
    wide_btn(b, "Change this board's players", my_players_cb);
    two_buttons(b, "Stop hosting", stop_cb, "Done", done_cb);
}

static void game_cb(lv_event_t *e)
{
    const LinkGame *f = link_found((int)(uintptr_t)lv_event_get_user_data(e));
    if (!f) return;
    ui_sound_click();
    s_pick_code = f->code;
    s_pick_mask = 0;
    s_pick = PK_MENU;
    show(PG_SEAT);
}

static void build_join()
{
    lv_obj_t *b = page("Join a game");
    lv_obj_t *r = lv_obj_create(b);
    theme::plain(r);
    lv_obj_set_size(r, lv_pct(100), 40);
    lv_obj_t *sp = lv_spinner_create(r, 1000, 60);
    lv_obj_set_size(sp, 30, 30);
    lv_obj_set_style_arc_width(sp, 4, 0);
    lv_obj_set_style_arc_width(sp, 4, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(sp, theme::surface_hi(), 0);
    lv_obj_set_style_arc_color(sp, theme::accent(), LV_PART_INDICATOR);
    lv_obj_align(sp, LV_ALIGN_LEFT_MID, 2, 0);
    lv_obj_t *l = theme::label(r, "Looking for games nearby...", &lv_font_montserrat_16, theme::text());
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 44, 0);
    if (!link_found_count()) {
        text(b, "On the other board, open Settings > Sync and host a game.", &lv_font_montserrat_14, theme::text_dim());
        return;
    }
    section(b, "GAMES FOUND");
    for (int i = 0; i < link_found_count(); i++) {
        const LinkGame *f = link_found(i);
        lv_obj_t *c = theme::button(b, nullptr, lv_pct(100), 78, game_cb, (void *)(uintptr_t)i);
        char buf[40];
        snprintf(buf, sizeof buf, "%d", f->code);
        const lv_font_t *cf = code_font(40, 56, 30);
        lv_obj_t *t = theme::label(c, buf, cf, theme::accent());
        lv_obj_align(t, LV_ALIGN_LEFT_MID, 10, digits_dy(cf));
        lv_obj_update_layout(t);
        const int tx = LV_MAX(74, 10 + lv_obj_get_width(t) + 14);   // wide theme digits push the text over
        if (f->format == (uint8_t)Format::Commander) snprintf(buf, sizeof buf, "Commander, %d life", f->start_life);
        else snprintf(buf, sizeof buf, "%d life", f->start_life);
        t = theme::label(c, buf, &lv_font_montserrat_18, theme::text());
        lv_obj_align(t, LV_ALIGN_TOP_LEFT, tx, 8);
        snprintf(buf, sizeof buf, "Host: %s", f->host_name);
        t = theme::label(c, buf, &lv_font_montserrat_14, theme::text_dim());
        lv_obj_align(t, LV_ALIGN_TOP_LEFT, tx, 32);
        snprintf(buf, sizeof buf, "%d player%s, %d board%s linked", f->num_players, f->num_players == 1 ? "" : "s",
                 f->boards, f->boards == 1 ? "" : "s");
        t = theme::label(c, buf, &lv_font_montserrat_14, theme::text_dim());
        lv_obj_align(t, LV_ALIGN_TOP_LEFT, tx, 50);
    }
    text(b, "Pick the code shown on the host board.", &lv_font_montserrat_14, theme::text_dim());
}


// The player picker: while joining it picks for the game found; once
// hosting or joined it changes this board's players.
static bool picking_own() { return link_status() == LinkStatus::Hosting || link_is_client(); }

static void choose(uint8_t want, uint8_t mask)
{
    ui_sound_up();
    if (picking_own()) link_set_players(want, mask);
    else link_join(s_pick_code, want, mask);
    if (link_status() == LinkStatus::Hosting) show(link_started() ? PG_HOST : PG_LOBBY);
    else if (link_waiting()) show(PG_WAIT);
    else { ui_link_close(); ui_menu_close(); }
}

static void join_auto_cb(lv_event_t *) { choose(LINK_W_AUTO, 0); }
static void join_center_cb(lv_event_t *) { choose(LINK_W_CENTER, 0); }
static void set_focus(uint8_t on)
{
    if (session_settings().focus == on) return;
    session_settings().focus = on;
    session_settings_changed();
}
static void picked_done() { choose(LINK_W_MANUAL, s_pick_mask); }
static void next_cb(lv_event_t *);
// Focus mode: one player here, with the others' life totals above.
static void focus_cb(lv_event_t *) { ui_sound_click(); s_pick_mask = 0; s_pick = PK_FOCUS; show(PG_SEAT); }
static void list_cb(lv_event_t *) { ui_sound_click(); s_pick_mask = 0; s_pick = PK_LIST; show(PG_SEAT); }
static void focus_tile_cb(lv_event_t *e)
{
    set_focus(1);
    choose(LINK_W_MANUAL, (uint8_t)(1 << (int)(uintptr_t)lv_event_get_user_data(e)));
}

static LinkGame s_own;   // the picker's data from this board's own game

static const LinkGame *picked()
{
    if (picking_own()) {
        const Game &g = session_game();
        memset(&s_own, 0, sizeof s_own);
        s_own.code = link_code();
        s_own.num_players = (uint8_t)g.num_players();
        for (int i = 0; i < g.num_players(); i++) {
            memcpy(s_own.names[i], g.player(i).name, NAME_LEN);
            s_own.colors[i] = g.player(i).color;
            s_own.life[i] = g.player(i).life;
        }
        LinkBoard lb;   // players other boards picked for themselves
        for (int i = 0; link_board(i, &lb); i++)
            if (!lb.self && lb.want == LINK_W_MANUAL) s_own.seats_taken |= lb.mask;
        return &s_own;
    }
    for (int i = 0; i < link_found_count(); i++)
        if (link_found(i)->code == s_pick_code) return link_found(i);
    return nullptr;
}

static void pick_tile_cb(lv_event_t *e)
{
    int i = (int)(uintptr_t)lv_event_get_user_data(e);
    uint8_t m = s_pick_mask ^ (uint8_t)(1 << i);
    if (__builtin_popcount(m) > 4) return;   // Quad is the most on one board
    s_pick_mask = m;
    ui_sound_click();
    lv_coord_t y = lv_obj_get_scroll_y(s_body);
    show(PG_SEAT);
    lv_obj_scroll_to_y(s_body, y, LV_ANIM_OFF);
}

// Small drawing of Focus mode in a button's icon: three totals over one big tile.
static void focus_icon(lv_obj_t *btn)
{
    lv_obj_t *ic = lv_obj_get_child(btn, 0);
    lv_obj_set_height(ic, 38);
    for (int i = 0; i < 4; i++) {
        lv_obj_t *o = lv_obj_create(ic);
        theme::plain(o);
        lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(o, i < 3 ? 10 : 34, i < 3 ? 9 : 26);
        lv_obj_set_pos(o, i < 3 ? 2 + i * 12 : 2, i < 3 ? 0 : 12);
        lv_obj_set_style_radius(o, theme::rad(i < 3 ? 2 : 4), 0);
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(o, theme::text(), 0);
    }
}

// On to how the picked players sit, or Focus or Single for one player.
static void next_cb(lv_event_t *)
{
    const LinkGame *f = picked();
    if (!f || !s_pick_mask) return;
    ui_sound_click();
    const int n = f->num_players;
    if (n < 2) { picked_done(); return; }
    uint8_t who[MAX_PLAYERS];     // the same order as link_view_players()
    int start = 0, cnt = 0;
    for (int i = 0; i < n; i++)
        if ((s_pick_mask & (1 << i)) && !(s_pick_mask & (1 << ((i + n - 1) % n)))) { start = i; break; }
    for (int j = 0; j < n; j++)
        if (s_pick_mask & (1 << (start + j) % n)) who[cnt++] = (uint8_t)((start + j) % n);
    ui_start_link(who, f->colors, cnt, n, picked_done);
}

static void build_seat()
{
    const LinkGame *f = picked();
    char buf[48];
    snprintf(buf, sizeof buf, "Table %d", s_pick_code);
    lv_obj_t *b = page(picking_own() ? "My players" : buf);
    if (!f) {
        text(b, "That game is gone. Go back and pick another one.", &lv_font_montserrat_16, theme::text_dim());
        return;
    }
    int n = f->num_players, rows = (n + 1) / 2;
    if (s_pick == PK_MENU) {
        text(b, "Which players are at this board?", &lv_font_montserrat_18, theme::text());
        big_btn(b, LV_SYMBOL_SHUFFLE, "Share players out", "Split the players evenly between the boards", 72, true, join_auto_cb);
        if (n > 1)
            focus_icon(big_btn(b, "", "Focus mode", "One player, plus the others' life totals", 72, false, focus_cb));
        big_btn(b, LV_SYMBOL_EYE_OPEN, "No players", "Just show the whole table, like a center screen", 72, false, join_center_cb);
        big_btn(b, LV_SYMBOL_LIST, "Pick players", "Choose who is at this board, up to 4", 72, false, list_cb);
        return;
    }
    text(b, s_pick == PK_FOCUS ? "Which player is at this board?" : "Which players are at this board?", &lv_font_montserrat_18, theme::text());
    text(b, s_pick == PK_FOCUS ? "The other players' life totals show above." : "Pick up to 4.", &lv_font_montserrat_14, theme::text_dim());
    int th = 58;
    lv_obj_t *grid = lv_obj_create(b);
    theme::plain(grid);
    lv_obj_set_size(grid, lv_pct(100), rows * (th + 8) - 8);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_gap(grid, 8, 0);
    s_pick_mask &= (uint8_t)~f->seats_taken;
    for (int i = 0; i < n; i++) {
        bool taken = f->seats_taken & (1 << i), on = s_pick_mask & (1 << i);
        lv_obj_t *t = lv_obj_create(grid);
        theme::plain(t);
        lv_obj_set_size(t, n == 1 ? 300 : 146, th);
        lv_obj_set_style_radius(t, theme::rad(12), 0);
        lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
        lv_color_t pc = theme::player(f->colors[i]);
        theme::fill(t, taken ? theme::player_dark(f->colors[i]) : pc);
        if (on) {
            lv_obj_set_style_border_color(t, theme::active_frame(), 0);
            lv_obj_set_style_border_width(t, 4, 0);
        } else if (!taken) {
            lv_obj_set_style_bg_opa(t, theme::outline() ? LV_OPA_COVER : LV_OPA_50, 0);
        }
        lv_color_t tc = taken ? theme::text_dim() : theme::outline() ? theme::num_color(pc) : theme::on(pc);
        lv_obj_t *l = theme::label(t, f->names[i], &lv_font_montserrat_16, tc);
        lv_obj_align(l, LV_ALIGN_CENTER, 0, -11);   // centered pair: borders (outline themes) keep it centered
        lv_obj_t *s2 = theme::label(t, taken ? "Taken" : on ? LV_SYMBOL_OK "  This board" : s_pick == PK_FOCUS ? "Tap to choose" : "Tap to add",
                                    &lv_font_montserrat_14, tc);
        lv_obj_align(s2, LV_ALIGN_CENTER, 0, 12);
        if (!taken) {
            lv_obj_add_flag(t, LV_OBJ_FLAG_CLICKABLE);
            touch_guard(t);
            lv_obj_add_event_cb(t, s_pick == PK_FOCUS ? focus_tile_cb : pick_tile_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        }
    }
    if (s_pick == PK_FOCUS) return;   // tapping the player is the choice
    int k = __builtin_popcount(s_pick_mask);
    lv_obj_t *jb = theme::button(b, k ? "Next" : "Pick players above", lv_pct(100), 48, next_cb, nullptr);
    if (k) theme::set_fill(jb, theme::accent());
    else lv_obj_set_style_text_color(jb, theme::text_dim(), 0);
}

static void leave_cb(lv_event_t *)
{
    ui_sound_down();
    link_stop();
    if (s_tab) show(PG_START);
    else ui_link_close();
}

static void build_joined()
{
    LinkStatus ls = link_status();
    char buf[64];
    snprintf(buf, sizeof buf, "Table %d", link_code());
    lv_obj_t *b = page(buf);
    if (ls == LinkStatus::Joining) {
        lv_obj_t *r = lv_obj_create(b);
        theme::plain(r);
        lv_obj_set_size(r, lv_pct(100), 40);
        lv_obj_t *sp = lv_spinner_create(r, 1000, 60);
        lv_obj_set_size(sp, 30, 30);
        lv_obj_set_style_arc_width(sp, 4, 0);
        lv_obj_set_style_arc_width(sp, 4, LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(sp, theme::surface_hi(), 0);
        lv_obj_set_style_arc_color(sp, theme::accent(), LV_PART_INDICATOR);
        lv_obj_align(sp, LV_ALIGN_LEFT_MID, 2, 0);
        lv_obj_t *l = theme::label(r, "Joining...", &lv_font_montserrat_18, theme::text());
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 44, 0);
        text(b, "Keep the host board on and close by.", &lv_font_montserrat_14, theme::text_dim());
        two_buttons(b, "Cancel", leave_cb, "Close", done_cb);
        return;
    }
    sync_header(b);
    code_card(b, ls == LinkStatus::Lost ? LV_SYMBOL_WARNING "  Host lost" : LV_SYMBOL_REFRESH "  Linked",
              ls == LinkStatus::Lost ? "Reconnecting..." : "Joined this table");
    snprintf(buf, sizeof buf, "BOARDS  (%d linked)", link_boards());
    section(b, buf);
    board_rows(b);
    wide_btn(b, "Change this board's players", my_players_cb);
    if (ls == LinkStatus::Lost) {
        text(b, "If the host board is off for good, this board can host the game instead. "
                "The others then find it on their own.", &lv_font_montserrat_14, theme::text_dim());
        big_btn(b, LV_SYMBOL_REFRESH, "Host it here", "Keep playing with the scores on this board", 80, true, take_over_cb);
    }
    two_buttons(b, "Leave table", leave_cb, "Done", done_cb);
}

// ---------------------------------------------------------------- lobby (host)

static void start_cb(lv_event_t *)
{
    bool first = !link_started();
    link_lobby_start();
    ui_link_close();
    ui_menu_close();
    ui_title_close();
    ui_sound_up();
    if (first && !s_keep) {   // a fresh start for everyone, then who goes first
        session_restart();
        ui_refresh_all();
        if (session_game().num_players() > 1) ui_pick_first_player();
    }
}

static void build_lobby()
{
    lv_obj_t *b = page("Lobby");
    code_card(b, "Table code", "Join it from Sync");
    char buf[64];
    int nb = link_board_count();
    snprintf(buf, sizeof buf, "BOARDS  (%d)", nb);
    section(b, buf);
    board_rows(b);
    text(b, nb < 2 ? "Waiting for boards to join. Each one picks its players." :
                     "Each board picks its own players. They wait until you start.", &lv_font_montserrat_14, theme::text_dim());
    wide_btn(b, "Change this board's players", my_players_cb);
    bool first = !link_started();
    lv_obj_t *st = theme::button(b, "Start game", lv_pct(100), 52, start_cb, nullptr);
    theme::set_fill(st, theme::accent());
    if (first) text(b, s_keep ? "The game goes on with the scores it has." : "Every board starts the new game, then picks who goes first.",
                    &lv_font_montserrat_14, theme::text_dim());
}

// ---------------------------------------------------------------- waiting (joined board)

static void build_wait()
{
    char buf[48];
    snprintf(buf, sizeof buf, "Table %d", link_code() ? link_code() : s_pick_code);
    lv_obj_t *b = page(buf);
    lv_obj_t *c = card(b, 150);
    lv_obj_t *l = theme::label(c, "This is", &lv_font_montserrat_18, theme::text_dim());
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 14);
    int num = link_my_number();
    if (num) snprintf(buf, sizeof buf, "Board %d", num);
    else snprintf(buf, sizeof buf, "Board ?");
    l = theme::label(c, buf, &lv_font_montserrat_32, theme::accent());
    lv_obj_align(l, LV_ALIGN_CENTER, 0, 4);
    l = theme::label(c, "The host sees this number", &lv_font_montserrat_14, theme::text_dim());
    lv_obj_align(l, LV_ALIGN_BOTTOM_MID, 0, -12);
    lv_obj_t *r = lv_obj_create(b);
    theme::plain(r);
    lv_obj_set_size(r, lv_pct(100), 44);
    lv_obj_t *sp = lv_spinner_create(r, 1000, 60);
    lv_obj_set_size(sp, 30, 30);
    lv_obj_set_style_arc_width(sp, 4, 0);
    lv_obj_set_style_arc_width(sp, 4, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(sp, theme::surface_hi(), 0);
    lv_obj_set_style_arc_color(sp, theme::accent(), LV_PART_INDICATOR);
    lv_obj_align(sp, LV_ALIGN_LEFT_MID, 2, 0);
    const char *msg = link_status() == LinkStatus::Joining ? "Joining..." : "Waiting for the host to start";
    l = theme::label(r, msg, &lv_font_montserrat_18, theme::text());
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 44, 0);
    char sh[64];
    LinkBoard me;
    for (int i = 0; link_board(i, &me); i++)
        if (me.self) {
            share_text(sh, sizeof sh, me.mask, true);
            char line[80];
            snprintf(line, sizeof line, "This board: %s", sh);
            text(b, line, &lv_font_montserrat_16, theme::text());
        }
    wide_btn(b, "Change this board's players", my_players_cb);
    theme::button(b, "Leave table", lv_pct(100), 44, leave_cb, nullptr);
}

// ---------------------------------------------------------------- board name


static char      s_name[NAME_LEN];
static bool      s_shift;            // next letter is a capital
static bool      s_auto;             // shift was turned on by itself (first letter)
static bool      s_caps;             // caps lock: shift tapped twice
static lv_obj_t *s_letters[26];      // letter key labels, to show the case
static lv_obj_t *s_shift_btn;

static void keys_show()
{
    for (int i = 0; i < 26; i++) {
        if (!s_letters[i]) continue;
        uintptr_t k = (uintptr_t)lv_obj_get_user_data(s_letters[i]);
        char t[2] = {(char)((s_shift || s_caps) ? k - 32 : k), 0};
        lv_label_set_text(s_letters[i], t);
    }
    if (s_shift_btn) {
        bool on = s_shift || s_caps;
        theme::set_fill(s_shift_btn, on ? theme::accent() : theme::surface_hi());
        lv_obj_t *l = lv_obj_get_child(s_shift_btn, 0);
        lv_obj_set_style_text_color(l, on ? theme::on(theme::accent()) : theme::text(), 0);
        lv_label_set_text(l, s_caps ? LV_SYMBOL_UP LV_SYMBOL_UP : LV_SYMBOL_UP);
    }
}

static void name_save()
{
    Settings &st = session_settings();
    const char *t = s_name;
    while (*t == ' ') t++;
    strncpy(st.board_name, t, sizeof st.board_name - 1);
    st.board_name[sizeof st.board_name - 1] = 0;
    for (int i = (int)strlen(st.board_name) - 1; i >= 0 && st.board_name[i] == ' '; i--) st.board_name[i] = 0;
    if (!strcasecmp(st.board_name, "Player")) st.board_name[0] = 0;   // the default
    session_settings_dirty();
    session_save_now();
    link_name_changed();
}

static void name_show()
{
    if (!s_name_ta) return;
    char buf[NAME_LEN + 2];
    snprintf(buf, sizeof buf, "%s|", s_name);
    lv_label_set_text(s_name_ta, buf);
}

// Keys: letters, 1 = backspace, 2 = clear, 3 = done, 4 = shift.
static void key_cb(lv_event_t *e)
{
    uintptr_t k = (uintptr_t)lv_event_get_user_data(e);
    int n = (int)strlen(s_name);
    ui_sound_click();
    if (k == 4) {   // shift: once = next letter, again = caps lock, again = off
        // On by itself for the first letter: a tap turns it off, for a small letter.
        if (s_caps) { s_caps = false; s_shift = false; }
        else if (s_shift && s_auto) s_shift = false;
        else if (s_shift) { s_caps = true; s_shift = false; }
        else s_shift = true;
        s_auto = false;
        keys_show();
        return;
    }
    if (k == 1) { if (n) s_name[n - 1] = 0; if (n <= 1) s_shift = s_auto = true; }
    else if (k == 2) { s_name[0] = 0; s_shift = s_auto = true; }
    else if (k == 3) {
        name_save();
        ui_sound_up();
        s_name_ta = nullptr;
        lv_async_call([](void *) { ui_link_close(); ui_link_open(); }, nullptr);
        return;
    } else if (n < NAME_LEN - 1) {
        char c = (char)k;
        if (c >= 'a' && c <= 'z' && (s_shift || s_caps)) c -= 32;
        if (!(c == ' ' && (n == 0 || s_name[n - 1] == ' '))) { s_name[n] = c; s_name[n + 1] = 0; }
        s_shift = s_auto = false;
    }
    keys_show();
    name_show();
}

static lv_obj_t *key(lv_obj_t *row, const char *txt, uintptr_t k, int w, int h, bool accent = false)
{
    lv_obj_t *b = theme::button(row, nullptr, w, h, key_cb, (void *)k);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_set_style_radius(b, theme::rad(6), 0);
    if (accent) theme::set_fill(b, theme::accent());
    lv_obj_t *l = theme::label(b, txt, &lv_font_montserrat_18, accent ? theme::on(theme::accent()) : theme::text());
    lv_obj_center(l);
    return b;
}

static lv_obj_t *key_row(lv_obj_t *kb, int w, int h)
{
    lv_obj_t *row = lv_obj_create(kb);
    theme::plain(row);
    lv_obj_set_size(row, w, h);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 4, 0);
    return row;
}

static void build_name()
{
    lv_obj_t *b = page("Player name");
    text(b, "Shown on every linked board for the first player on this board. "
            "Leave it empty to keep Player 1, Player 2...", &lv_font_montserrat_14, theme::text_dim());
    snprintf(s_name, sizeof s_name, "%s", session_settings().board_name);
    lv_obj_t *field = lv_obj_create(b);
    theme::plain(field);
    lv_obj_set_size(field, lv_pct(100), 48);
    lv_obj_set_style_bg_color(field, theme::bg(), 0);
    lv_obj_set_style_bg_opa(field, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(field, theme::rad(8), 0);
    lv_obj_set_style_border_width(field, 2, 0);
    lv_obj_set_style_border_color(field, theme::accent(), 0);
    s_name_ta = theme::label(field, "", &lv_font_montserrat_22, theme::text());
    lv_obj_align(s_name_ta, LV_ALIGN_LEFT_MID, 10, 0);

    // Keyboard at the bottom of the page: big plain keys, capitals shown.
    const int W = 308, gap = 4, kh = 50, kw = (W - gap * 9) / 10;
    lv_obj_t *kb = lv_obj_create(s_root);
    theme::plain(kb);
    lv_obj_set_size(kb, W, kh * 4 + gap * 3);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, -8);
    lv_obj_set_flex_flow(kb, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(kb, gap, 0);
    static const char *const ROWS[3] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
    const int wide = (W - 7 * kw - 8 * gap) / 2;   // shift and backspace beside Z..M
    memset(s_letters, 0, sizeof s_letters);
    s_caps = false;
    s_shift = s_auto = !s_name[0];   // first letter: capital unless shift is tapped off
    for (int r = 0; r < 3; r++) {
        lv_obj_t *row = key_row(kb, W, kh);
        if (r == 2) s_shift_btn = key(row, LV_SYMBOL_UP, 4, wide, kh);
        for (const char *c = ROWS[r]; *c; c++) {
            lv_obj_t *l = lv_obj_get_child(key(row, "", (uintptr_t)*c, kw, kh), 0);
            lv_obj_set_user_data(l, (void *)(uintptr_t)*c);
            s_letters[*c - 'a'] = l;
        }
        if (r == 2) key(row, LV_SYMBOL_BACKSPACE, 1, wide, kh);
    }
    lv_obj_t *row = key_row(kb, W, kh);
    key(row, "Clear", 2, kw * 2 + gap, kh);
    lv_obj_t *sp = key(row, "Space", ' ', 10, kh);
    lv_obj_set_flex_grow(sp, 1);
    key(row, LV_SYMBOL_OK " Done", 3, kw * 3 + gap * 2, kh, true);
    keys_show();
    name_show();
}

static void show(Page p)
{
    s_page = p;
    switch (p) {
    case PG_START:  build_start(); break;
    case PG_HOST:   build_host(); break;
    case PG_JOIN:   build_join(); break;
    case PG_SEAT:   build_seat(); break;
    case PG_JOINED: build_joined(); break;
    case PG_LOBBY:  build_lobby(); break;
    case PG_WAIT:   build_wait(); break;
    case PG_NAME:   build_name(); break;
    default: break;
    }
}

void ui_link_open()
{
    switch (link_status()) {
    case LinkStatus::Hosting:   show(PG_HOST); break;
    case LinkStatus::Searching: show(PG_JOIN); break;
    case LinkStatus::Off:       show(PG_START); break;
    default:                    show(PG_JOINED); break;
    }
}

void ui_link_close()
{
    if (!s_root) return;
    if (s_page == PG_JOIN || s_page == PG_SEAT) {   // closed without joining
        if (link_status() == LinkStatus::Searching) link_stop();
    }
    lv_obj_del(s_root);
    s_root = nullptr;
    s_body = nullptr;
    s_page = PG_NONE;
}

void ui_link_build_tab(lv_obj_t *tab)
{
    s_tab = tab;
    s_page = PG_NONE;
    if (link_status() == LinkStatus::Searching) link_stop();
    ui_link_open();
}

void ui_link_tab_gone()
{
    if (s_body == s_tab) { s_body = nullptr; if (!s_root) s_page = PG_NONE; }
    s_tab = nullptr;
}

const char *ui_link_status_text()
{
    static char buf[40];
    switch (link_status()) {
    case LinkStatus::Hosting: snprintf(buf, sizeof buf, "Hosting table %d", link_code()); break;
    case LinkStatus::Joining: snprintf(buf, sizeof buf, "Joining table %d", link_code()); break;
    case LinkStatus::Linked:  snprintf(buf, sizeof buf, "Linked, table %d", link_code()); break;
    case LinkStatus::Lost:    snprintf(buf, sizeof buf, "Host lost"); break;
    default:                  snprintf(buf, sizeof buf, "Not linked"); break;
    }
    return buf;
}

// ---------------------------------------------------------------- chip

// Top center of the game screen: the table and board count for a few
// seconds after something changes, then just the link symbol. A warning
// stays up while the host is lost.
static void chip_tap_cb(lv_event_t *) {}

static void chip_update()
{
    LinkStatus ls = link_status();
    bool on = ls == LinkStatus::Hosting || ls == LinkStatus::Linked || ls == LinkStatus::Lost || ls == LinkStatus::Joining;
    if (!on || s_root || ui_menu_is_open() || ui_title_is_open() || ui_start_is_open() || ui_pick_is_open()) {   // would cover the pick's banner
        if (s_chip) lv_obj_add_flag(s_chip, LV_OBJ_FLAG_HIDDEN);
        if (s_chip2) lv_obj_add_flag(s_chip2, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if (!s_chip) {
        s_chip = lv_obj_create(lv_layer_sys());
        theme::plain(s_chip);
        lv_obj_add_event_cb(s_chip, chip_tap_cb, LV_EVENT_CLICKED, nullptr);
        lv_obj_set_size(s_chip, LV_SIZE_CONTENT, 26);
        lv_obj_set_style_pad_hor(s_chip, 9, 0);
        lv_obj_set_style_radius(s_chip, 13, 0);
        lv_obj_set_style_bg_color(s_chip, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(s_chip, LV_OPA_60, 0);
        lv_obj_t *l = lv_label_create(s_chip);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
        lv_obj_center(l);
    }
    int boards = link_boards();
    uint32_t t = lv_tick_get();
    if (ls != s_chip_status || boards != s_chip_boards) {
        s_chip_status = ls;
        s_chip_boards = boards;
        s_chip_full_until = t + 4000;
    }
    int waiting = 0;
    bool full = waiting || ls == LinkStatus::Lost || ls == LinkStatus::Joining || (int32_t)(s_chip_full_until - t) > 0;
    char buf[48], buf2[24] = "";
    lv_color_t c = lv_color_hex(0x7CE38B);
    if (waiting) {   // host: a board joined mid-game; tap to seat it
        snprintf(buf, sizeof buf, LV_SYMBOL_BELL "  %d board%s waiting  -  tap to seat", waiting, waiting == 1 ? "" : "s");
        c = lv_color_hex(0xFFB020);
    } else if (ls == LinkStatus::Lost) {
        snprintf(buf, sizeof buf, LV_SYMBOL_WARNING " Host lost");
        snprintf(buf2, sizeof buf2, "Reconnecting...");
        c = lv_color_hex(0xFFB020);
    } else if (ls == LinkStatus::Joining) {
        snprintf(buf, sizeof buf, LV_SYMBOL_REFRESH " Joining");
        snprintf(buf2, sizeof buf2, "Table %d...", link_code());
    } else {
        snprintf(buf, sizeof buf, LV_SYMBOL_REFRESH " Table %d", link_code());
        snprintf(buf2, sizeof buf2, "%d board%s", boards, boards == 1 ? "" : "s");
    }
    lv_obj_t *l = lv_obj_get_child(s_chip, 0);
    if (waiting) lv_obj_add_flag(s_chip, LV_OBJ_FLAG_CLICKABLE);
    else lv_obj_clear_flag(s_chip, LV_OBJ_FLAG_CLICKABLE);
    if (!s_chip2) {
        s_chip2 = lv_obj_create(lv_layer_sys());
        theme::plain(s_chip2);
        lv_obj_clear_flag(s_chip2, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(s_chip2, LV_SIZE_CONTENT, 26);
        lv_obj_set_style_pad_hor(s_chip2, 9, 0);
        lv_obj_set_style_radius(s_chip2, 13, 0);
        lv_obj_set_style_bg_color(s_chip2, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(s_chip2, LV_OPA_70, 0);
        lv_obj_t *l2 = lv_label_create(s_chip2);
        lv_obj_set_style_text_font(l2, lv_obj_get_style_text_font(l, 0), 0);
        lv_obj_center(l2);
    }
    if (full) {   // for a few seconds: two halves either side of the menu button, on the line
                  // between the tiles, so it never covers a name plate
        lv_point_t m = ui_menu_button_pos();
        if (strcmp(lv_label_get_text(l), buf)) lv_label_set_text(l, buf);
        lv_obj_t *l2 = lv_obj_get_child(s_chip2, 0);
        if (strcmp(lv_label_get_text(l2), buf2)) lv_label_set_text(l2, buf2);
        lv_obj_set_style_text_color(l2, c, 0);
        lv_obj_set_style_text_color(l, c, 0);
        lv_obj_set_size(s_chip, LV_SIZE_CONTENT, 26);
        lv_obj_set_style_pad_hor(s_chip, 9, 0);
        lv_obj_set_style_radius(s_chip, 13, 0);
        lv_obj_set_style_bg_color(s_chip, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(s_chip, LV_OPA_70, 0);
        lv_obj_set_style_border_width(s_chip, 0, 0);
        lv_obj_update_layout(s_chip);
        lv_obj_update_layout(s_chip2);
        int gap = 23 + 6;   // menu button radius + space
        int x1 = m.x - gap - lv_obj_get_width(s_chip), x2 = m.x + gap;
        // Sideways tiles keep their name plates at the screen's left and right edges (about 40 px):
        // if a half would reach one, stack the halves above and below the button instead.
        int edge = ui_has_side_tiles() ? 48 : 2;
        if (x1 >= edge && x2 + lv_obj_get_width(s_chip2) <= LV_HOR_RES - edge) {
            lv_obj_align(s_chip, LV_ALIGN_TOP_LEFT, x1, m.y - 13);
            lv_obj_align(s_chip2, LV_ALIGN_TOP_LEFT, x2, m.y - 13);
        } else {
            lv_obj_align(s_chip, LV_ALIGN_TOP_LEFT, m.x - lv_obj_get_width(s_chip) / 2, m.y - gap - 26);
            lv_obj_align(s_chip2, LV_ALIGN_TOP_LEFT, m.x - lv_obj_get_width(s_chip2) / 2, m.y + gap);
        }
        lv_obj_clear_flag(s_chip2, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_chip2, LV_OBJ_FLAG_HIDDEN);      // then a small green dot on the menu button's edge
        if (lv_label_get_text(l)[0]) lv_label_set_text(l, "");
        lv_point_t m = ui_menu_button_pos();
        lv_obj_set_size(s_chip, 12, 12);
        lv_obj_set_style_pad_hor(s_chip, 0, 0);
        lv_obj_set_style_radius(s_chip, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(s_chip, c, 0);
        lv_obj_set_style_bg_opa(s_chip, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(s_chip, lv_color_black(), 0);
        lv_obj_set_style_border_width(s_chip, 2, 0);
        lv_obj_align(s_chip, LV_ALIGN_TOP_LEFT, m.x + 11, m.y - 23);
    }
    lv_obj_clear_flag(s_chip, LV_OBJ_FLAG_HIDDEN);
}

// ---------------------------------------------------------------- tick

static void link_timer_cb(lv_timer_t *)
{
    link_tick();
    uint8_t ev = link_take_events();
    if (ev & LINK_EV_ENDED) { ui_end_game(); return; }
    bool pick = ev & LINK_EV_PICK;   // last, on top of what the rest changes
    if (ev & LINK_EV_REBUILD) {
        ui_player_panel_close();
        ui_rebuild();
    } else if (ev & LINK_EV_STATE) {
        ui_refresh_all();
    }
    if (ev & LINK_EV_SEAT_LOST) ui_sound_down();
    // Open link page: follow what happens (boards joining, games found, joined)
    if (ev & (LINK_EV_REBUILD | LINK_EV_STATE)) ui_title_update();
    // Joined but not seated: the waiting screen stays up. After a restart the title page
    // comes first, and Resume leads here.
    if (link_waiting() && !ui_title_is_open() && s_page != PG_WAIT && s_page != PG_JOIN && s_page != PG_SEAT) { ui_menu_close(); show(PG_WAIT); ev = 0; }
    if (s_body) {
        if (s_page == PG_WAIT && link_is_client() && !link_waiting()) {
            ui_link_close();   // seated: straight to the game
            ui_title_close();
            ui_menu_close();
            ui_sound_up();
        } else if ((s_page == PG_HOST && (ev & (LINK_EV_STATUS | LINK_EV_STATE))) ||
                   (s_page == PG_LOBBY && (ev & (LINK_EV_STATUS | LINK_EV_STATE))) ||
                   (s_page == PG_WAIT && (ev & LINK_EV_STATUS)) ||
                   (s_page == PG_JOIN && (ev & LINK_EV_FOUND)) ||
                   (s_page == PG_SEAT && !ui_start_is_open() && (ev & (LINK_EV_FOUND | LINK_EV_STATUS))) ||
                   (s_page == PG_JOINED && (ev & LINK_EV_STATUS))) {
            lv_coord_t y = s_body ? lv_obj_get_scroll_y(s_body) : 0;
            show(s_page);
            if (s_body) lv_obj_scroll_to_y(s_body, y, LV_ANIM_OFF);
        }
    }
    if (pick) ui_pick_from_link();
    chip_update();
}

void ui_link_init()
{
    link_init();
    lv_timer_create(link_timer_cb, 20, nullptr);
}
