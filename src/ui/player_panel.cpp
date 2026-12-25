// Per-player panel, opened rotated to face the player whose tile was tapped.
// Two pages: Damage (life, poison, commander damage taken from each opponent)
// and Counters (monarch, initiative, rad, energy, ... speed).
#include "ui.h"
#include "theme.h"
#include "touch_guard.h"
#include "trackers.h"
#include "../game/session.h"
#include <stdio.h>
#include <string.h>

using namespace game;

struct Row {
    uint8_t   stat;
    uint8_t   source;
    lv_obj_t *value;      // number label (holder rows: label inside the toggle)
    lv_obj_t *btn;        // holder rows: the toggle button
    int       shown;      // value on screen, to redraw only changed rows
    lv_obj_t *tile = nullptr;   // colored tiles: gets a white frame when lethal
    uint32_t  col = 0;          // the tile's normal frame color
    int8_t    step = 1;         // amount per tap (commander tax goes up by 2)
};

enum Page : uint8_t { PAGE_DAMAGE = 0, PAGE_COUNTERS = 1, NUM_TABS = 2, PAGE_DUNGEON = 2 };   // dungeon: own screen, no tabs

static lv_obj_t *s_backdrop;
static int       s_player = -1;
static int       s_rot;
static uint8_t   s_page = PAGE_DAMAGE;
static Row       s_rows[NUM_TRACKERS + MAX_PLAYERS + 2];
static int       s_row_count;
static int       s_row_h = 42;

static void close_cb(lv_event_t *) { ui_sound_click(); ui_player_panel_close(); }

// ---------------------------------------------------------------- counters page

static void holder_cb(lv_event_t *e)
{
    const Row &r = s_rows[(uintptr_t)lv_event_get_user_data(e)];
    const Game &g = session_game();
    int holder = r.stat == (uint8_t)Stat::Monarch ? g.monarch() : g.initiative();
    int delta = holder == s_player ? -1 : 1;     // tap again to give it up
    Change c{(uint8_t)s_player, r.stat, 0, (int16_t)delta};
    if (session_apply(c)) {
        if (delta > 0 && r.stat == (uint8_t)Stat::Monarch) ui_sound_monarch();
        else if (delta > 0 && r.stat == (uint8_t)Stat::Initiative) ui_sound_initiative();
        else if (delta > 0) ui_sound_up(); else ui_sound_down();
        ui_refresh_all();                        // the previous holder's tile changes too
    }
}

// Damage and Counters page tiles, styled like the floating mana tiles: tap the tile for -1,
// the + button for +1; holding either steps by 5 and repeats.
static constexpr int TILE_HOLD_STEP = 5;

static void tile_apply(int idx, int delta)
{
    const Row &r = s_rows[idx];
    Change c{(uint8_t)s_player, r.stat, r.source, (int16_t)(delta * r.step)};
    if (session_apply(c)) {
        const bool counter = r.stat >= game::FIRST_COUNTER;
        if ((delta > 0) == counter) ui_sound_up(); else ui_sound_down();   // damage going up is bad news
        ui_refresh_player(s_player);
    }
}

static void tile_cb(lv_event_t *e)   // user data: row index, bit 15 set = add
{
    uintptr_t u = (uintptr_t)lv_event_get_user_data(e);
    int idx = (int)(u & 0x7FFF), sign = (u & 0x8000) ? 1 : -1;
    switch (lv_event_get_code(e)) {
    case LV_EVENT_SHORT_CLICKED:       tile_apply(idx, sign); break;
    case LV_EVENT_LONG_PRESSED:
    case LV_EVENT_LONG_PRESSED_REPEAT: tile_apply(idx, sign * TILE_HOLD_STEP); break;
    default: break;
    }
}

static void tile_events(lv_obj_t *o, uintptr_t u)
{
    lv_obj_add_event_cb(o, tile_cb, LV_EVENT_SHORT_CLICKED, (void *)u);
    lv_obj_add_event_cb(o, tile_cb, LV_EVENT_LONG_PRESSED, (void *)u);
    lv_obj_add_event_cb(o, tile_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *)u);
}

static void add_tile(lv_obj_t *list, const char *title, lv_color_t bg,
                     Stat st, int source, int w, int h, int step = 1)
{
    const bool counter = (int)st >= game::FIRST_COUNTER;
    const bool dark = counter && theme::light();   // counters stay dark on the light theme, for the icon colors
    int idx = s_row_count++;
    s_rows[idx] = Row{(uint8_t)st, (uint8_t)source, nullptr, nullptr, -10000};

    lv_obj_t *t = theme::button(list, nullptr, w, h, nullptr, nullptr);
    tile_events(t, (uintptr_t)idx);
    theme::fill(t, bg);
    lv_obj_set_style_radius(t, theme::rad(12), 0);
    lv_obj_set_style_pad_all(t, 0, 0);
    s_rows[idx].col = lv_color_to32(theme::outline() ? theme::glow(bg) : lv_color_white());
    if (theme::gold_trim()) s_rows[idx].col = 0xC9A227;   // gold trim, white when lethal
    else if (!theme::outline()) {
        lv_obj_set_style_border_color(t, lv_color_white(), 0);   // lethal frame
        lv_obj_set_style_border_width(t, 0, 0);
    }
    s_rows[idx].tile = t;
    s_rows[idx].step = (int8_t)step;
    const bool small = counter && h < 62;   // four or five rows: thin frame, name closer to the top
    if (small && theme::outline()) lv_obj_set_style_border_width(t, 2, 0);
    if (dark) {
        lv_obj_set_style_bg_color(t, lv_color_hex(0x1B1F26), 0);
        lv_obj_set_style_border_width(t, 0, 0);
    }
    const int edge = small ? lv_obj_get_style_border_width(t, 0) : 0;   // positions below count from inside the frame

    const int in = counter && theme::rad(12) > 16 ? 7 : 0;   // very round corners (Bubblegum): text further in

    // Top: icon + name
    lv_obj_t *top = lv_obj_create(t);
    theme::plain(top);
    lv_obj_set_size(top, w - 16 - in, 20);
    lv_obj_align(top, LV_ALIGN_TOP_LEFT, 8 + in - edge, small ? 3 - edge : 6);
    lv_obj_set_flex_flow(top, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(top, 5, 0);
    const lv_color_t ink = theme::outline() && !dark ? theme::text() : lv_color_white();
    if (counter) counter_icon(top, st, 16, counter_color(st));
    else counter_icon(top, st, 16, ink, true);
    lv_obj_t *nl = theme::label(top, title, &lv_font_montserrat_14, ink);
    lv_label_set_long_mode(nl, LV_LABEL_LONG_DOT);
    lv_obj_set_height(nl, lv_font_get_line_height(&lv_font_montserrat_14));
    lv_obj_set_flex_grow(nl, 1);

    // Count bottom left, + button bottom right
    const lv_font_t *f = theme::num_font(h >= 72 ? 40 : h >= 62 ? 32 : 24);
    lv_obj_t *v = theme::label(t, "0", f, dark || !theme::outline() ? lv_color_white() : theme::num_color(bg));
    // digits end the same distance above the tile's bottom edge in every font
    lv_obj_align(v, LV_ALIGN_BOTTOM_LEFT, 10 + in - edge, theme::digit_bottom_gap(f) - (h >= 72 ? 8 : 6) + edge);
    s_rows[idx].value = v;

    int bw = w >= 120 ? 50 : 40, bh = h >= 62 ? 30 : small ? 24 : 26;
    lv_obj_t *m = theme::button(t, LV_SYMBOL_PLUS, bw, bh, nullptr, nullptr);
    tile_events(m, (uintptr_t)idx | 0x8000);
    lv_obj_set_style_bg_color(m, theme::outline() ? lv_color_hex(s_rows[idx].col) : lv_color_black(), 0);
    lv_obj_set_style_bg_opa(m, theme::outline() ? LV_OPA_30 : LV_OPA_40, 0);
    lv_obj_set_style_bg_opa(m, LV_OPA_60, LV_STATE_PRESSED);
    lv_obj_set_style_text_color(lv_obj_get_child(m, 0), theme::outline() ? theme::text() : lv_color_white(), 0);
    if (dark) {
        lv_obj_set_style_bg_color(m, lv_color_white(), 0);
        lv_obj_set_style_text_color(lv_obj_get_child(m, 0), lv_color_white(), 0);
    }
    lv_obj_align(m, LV_ALIGN_BOTTOM_RIGHT, (small ? edge - 6 : -7) - (in ? 4 : 0), small ? edge - 5 : -7);
}

// Monarch / initiative toggle on the Damage page: icon + name, lit while held.
static void add_holder_btn(lv_obj_t *list, Stat st, int w)
{
    const TrackerInfo &ti = *tracker_for(st);
    int idx = s_row_count++;
    s_rows[idx] = Row{(uint8_t)st, 1, nullptr, nullptr, -10000};   // source 1: compact toggle
    lv_obj_t *b = theme::button(list, nullptr, w, s_row_h, holder_cb, (void *)(uintptr_t)idx);
    lv_obj_set_style_bg_color(b, lv_color_hex(ti.color), LV_STATE_CHECKED);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(b, 6, 0);
    counter_icon(b, st, 16, counter_color(st));
    s_rows[idx].value = theme::label(b, ti.name, &lv_font_montserrat_14, theme::text());
    s_rows[idx].btn = b;
}

static void build_counters(lv_obj_t *list, int list_w, int list_h)
{
    bool cmdr = session_game().is_commander();
    int count = 0;
    for (int i = 0; i < NUM_TRACKERS; i++)
        if ((cmdr || tracker(i).stat != Stat::CmdTax) && !is_holder(tracker(i).stat)) count++;
    const int gap = 6;
    int cols = list_w > 400 ? 3 : 2;
    int rows = (count + cols - 1) / cols;
    int w = (list_w - gap * (cols - 1)) / cols;
    int h = LV_MIN(72, (list_h - gap * (rows - 1)) / rows);
    for (int i = 0; i < NUM_TRACKERS; i++) {
        if (!cmdr && tracker(i).stat == Stat::CmdTax) continue;   // commander only
        if (is_holder(tracker(i).stat)) continue;                  // monarch, initiative: Damage page
        const TrackerInfo &ti = tracker(i);
        const lv_color_t c = lv_color_hex(ti.color);
        add_tile(list, ti.name, theme::outline() ? c : lv_color_mix(c, lv_color_black(), 140), ti.stat, 0, w, h, ti.step);
    }
}

// ---------------------------------------------------------------- dungeon page

static void open_page(int player, int rot, uint8_t page);

// Dungeon colors come from the theme. Accent = your room, open paths, icon.
static lv_color_t dungeon_accent() { return theme::mono() ? theme::text() : theme::accent(); }   // black-and-white themes: no color
// Frame of a room tapped on the map: must differ from the accent and the panel.
static lv_color_t dungeon_pick() { return theme::light() ? lv_color_hex(0x1E5BD8) : theme::mono() ? theme::active_frame() : lv_color_white(); }
static lv_color_t dungeon_on_accent() { return lv_color_brightness(dungeon_accent()) > 115 ? lv_color_black() : lv_color_white(); }

// Dungeon screen state: the room tapped on the map to read it (-1 = your room).
static int8_t s_sel_room = -1;

static void dungeon_rebuild() { open_page(s_player, s_rot, PAGE_DUNGEON); }

// Moves: user data = packed target room (0 = complete); bit 8 = leave.
static void dungeon_cb(lv_event_t *e)
{
    uintptr_t u = (uintptr_t)lv_event_get_user_data(e);
    Change c{(uint8_t)s_player, (uint8_t)Stat::Dungeon, (uint8_t)(u & 0xFF), (int16_t)((u >> 8) ? -1 : 1)};
    if (session_apply(c)) {
        if (c.delta > 0) ui_sound_up(); else ui_sound_down();
        ui_refresh_player(s_player);
        s_sel_room = -1;
        dungeon_rebuild();   // rebuild for the new room
    }
}

static void room_cb(lv_event_t *e)   // map tap: only shows that room
{
    int i = (int)(uintptr_t)lv_event_get_user_data(e);
    uint8_t at = session_game().player(s_player).dungeon;
    s_sel_room = (i == room_of(at) || i == s_sel_room) ? -1 : (int8_t)i;   // tap again: back to your room
    ui_sound_click();
    dungeon_rebuild();
}

// A room: name over its effect. As a button (cb set) it ventures there.
// look = a room tapped on the map, shown with its own frame color.
static lv_obj_t *room_box(lv_obj_t *parent, const DungeonRoom &r, int w, bool current, lv_event_cb_t cb, uintptr_t user,
                          bool small = false, bool look = false, int max_lines = 0)
{
    lv_obj_t *b = cb ? theme::button(parent, nullptr, w, LV_SIZE_CONTENT, cb, (void *)user) : lv_obj_create(parent);
    if (!cb) {
        theme::plain(b);
        lv_obj_set_size(b, w, LV_SIZE_CONTENT);
        lv_color_t c = look ? dungeon_pick() : dungeon_accent();
        lv_obj_set_style_bg_color(b, c, 0);
        lv_obj_set_style_bg_opa(b, look ? LV_OPA_10 : LV_OPA_20, 0);
        lv_obj_set_style_border_color(b, c, 0);
        lv_obj_set_style_border_width(b, 2, 0);
        lv_obj_set_style_radius(b, theme::rad(10), 0);
    }
    lv_obj_set_style_pad_all(b, small ? 6 : 8, 0);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(b, 2, 0);
    lv_obj_t *n = theme::label(b, r.name, current ? &lv_font_montserrat_20 : small ? &lv_font_montserrat_14 : &lv_font_montserrat_16,
                               current ? dungeon_accent() : theme::text());
    lv_obj_set_width(n, lv_pct(100));
    lv_label_set_long_mode(n, LV_LABEL_LONG_WRAP);
    const lv_font_t *ef = small || strlen(r.effect) > 90 ? &lv_font_montserrat_12 : &lv_font_montserrat_14;
    lv_obj_t *t = theme::label(b, r.effect, ef, (current || look) ? theme::text() : theme::text_dim());
    lv_obj_set_width(t, lv_pct(100));
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
    if (max_lines) {   // long effects get "..."; tap the room on the map to read it all
        lv_obj_update_layout(t);
        int lh = lv_font_get_line_height(ef) * max_lines;
        if (lv_obj_get_height(t) > lh) {
            lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
            lv_obj_set_height(t, lh);
        }
    }
    return b;
}

// The whole dungeon like on the card: rooms by level, top to bottom, with
// lines for the paths. Your room is in the accent color, the rooms you can go to next are
// outlined and their paths lit, a tapped room has a white (or contrasting) frame.
static lv_point_t s_path_pts[24][2];   // lv_line keeps a pointer to its points

static void build_map(lv_obj_t *parent, int map_w, int map_h, uint8_t at)
{
    const Dungeon *d = dungeon(dungeon_of(at));
    const int cur_i = room_of(at);
    const DungeonRoom *cur = dungeon_room(at);
    const lv_color_t accent = dungeon_accent();
    const lv_color_t card = theme::light() ? lv_color_hex(0xF2F2F2) : theme::bg();
    const lv_color_t room = theme::surface_hi(), next = theme::light() ? lv_color_hex(0xBDBDBD) : lv_color_mix(accent, room, 50);

    lv_obj_t *map = lv_obj_create(parent);
    theme::plain(map);
    lv_obj_set_size(map, map_w, map_h);
    lv_obj_set_style_bg_color(map, card, 0);
    lv_obj_set_style_bg_opa(map, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(map, theme::rad(10), 0);

    const int pad = 4;
    int row_h = (map_h - 2 * pad) / d->levels;
    int box_h = LV_MIN(row_h - 6, 40);
    const bool two_lines = box_h >= 30;
    int box_w = d->cols == 3 ? (map_w - 2 * pad) / 3 - 6 : (map_w - 2 * pad) / 2 - 12;
    auto room_xy = [&](int i, int &x, int &y) {
        const DungeonRoom &r = d->rooms[i];
        x = pad + (map_w - 2 * pad) * r.cx / 12 - box_w / 2;
        y = pad + r.level * row_h + (row_h - box_h) / 2;
    };
    auto is_next = [&](int i) { return cur->next[0] == i || cur->next[1] == i; };

    // Paths first, so the boxes sit on top of them
    int np = 0;
    for (int i = 0; i < d->num_rooms; i++) {
        for (int k = 0; k < 2; k++) {
            int nx = d->rooms[i].next[k];
            if (nx < 0 || np >= 24) continue;
            int x1, y1, x2, y2;
            room_xy(i, x1, y1);
            room_xy(nx, x2, y2);
            s_path_pts[np][0] = {(lv_coord_t)(x1 + box_w / 2), (lv_coord_t)(y1 + box_h)};
            s_path_pts[np][1] = {(lv_coord_t)(x2 + box_w / 2), (lv_coord_t)y2};
            bool open = i == cur_i;
            lv_obj_t *ln = lv_line_create(map);
            lv_line_set_points(ln, s_path_pts[np], 2);
            lv_obj_set_style_line_width(ln, open ? 3 : 2, 0);
            lv_obj_set_style_line_color(ln, open ? accent : lv_color_mix(theme::text_dim(), card, 110), 0);
            lv_obj_set_style_line_rounded(ln, true, 0);
            np++;
        }
    }

    for (int i = 0; i < d->num_rooms; i++) {
        const DungeonRoom &r = d->rooms[i];
        bool is_cur = i == cur_i, nxt = is_next(i), picked = i == s_sel_room;
        int x, y;
        room_xy(i, x, y);
        lv_obj_t *b = theme::button(map, nullptr, box_w, box_h, room_cb, (void *)(uintptr_t)i);
        lv_obj_set_pos(b, x, y);
        lv_obj_set_style_radius(b, theme::rad(8), 0);
        lv_obj_set_style_pad_all(b, 2, 0);
        lv_obj_set_style_bg_color(b, is_cur ? accent : nxt ? next : room, 0);
        lv_obj_set_style_bg_color(b, lv_color_mix(accent, room, 120), LV_STATE_PRESSED);
        if (picked || nxt) {
            lv_obj_set_style_border_color(b, picked ? dungeon_pick() : accent, 0);
            lv_obj_set_style_border_width(b, picked ? 3 : 2, 0);
        }
        lv_obj_t *l = theme::label(b, r.name, &lv_font_montserrat_12,
                                   is_cur ? dungeon_on_accent() : (nxt || picked) ? theme::text() : theme::text_dim());
        lv_obj_set_style_pad_all(b, 1, 0);
        lv_obj_set_width(l, box_w - 4);
        // a word that doesn't fit on one line gets the smaller font, not a split
        {
            char word[24]; const char *q = r.name; int wmax = 0;
            while (*q) {
                int n = 0;
                while (*q && *q != ' ' && n < 23) word[n++] = *q++;
                word[n] = 0;
                while (*q == ' ') q++;
                lv_point_t sz;
                lv_txt_get_size(&sz, word, &lv_font_montserrat_12, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
                if (sz.x > wmax) wmax = sz.x;
            }
            if (wmax > box_w - 4) lv_obj_set_style_text_font(l, &lv_font_montserrat_10, 0);
        }
        lv_label_set_long_mode(l, two_lines ? LV_LABEL_LONG_WRAP : LV_LABEL_LONG_DOT);
        if (!two_lines) lv_obj_set_height(l, 15);
        else {
            lv_obj_update_layout(l);
            if (lv_obj_get_height(l) > 30) { lv_label_set_long_mode(l, LV_LABEL_LONG_DOT); lv_obj_set_height(l, 30); }
        }
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(l);
    }
}

static void build_dungeon(lv_obj_t *list, int w, int h)
{
    const Player &p = session_game().player(s_player);
    bool landscape = w > 400;
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(list, 8, 0);

    if (!p.dungeon) {
        lv_obj_t *t = theme::label(list, "Venture into a dungeon", &lv_font_montserrat_16, theme::text_dim());
        lv_obj_set_width(t, lv_pct(100));
        int bw = (w - 8) / 2, bh = landscape ? 60 : 74;
        for (int d = 1; d <= NUM_DUNGEONS; d++) {
            lv_obj_t *b = theme::button(list, nullptr, bw, bh, dungeon_cb, (void *)(uintptr_t)dungeon_pack(d, 0));
            lv_obj_t *l = theme::label(b, dungeon(d)->name, &lv_font_montserrat_16, theme::text());
            lv_obj_set_width(l, bw - 16);
            lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
            lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_center(l);
        }
        lv_obj_t *u = theme::label(list, "Undercity is for taking the initiative.", &lv_font_montserrat_14, theme::text_dim());
        lv_obj_set_width(u, lv_pct(100));
    } else {
        const Dungeon *d = dungeon(dungeon_of(p.dungeon));
        const DungeonRoom &r = *dungeon_room(p.dungeon);
        if (s_sel_room >= d->num_rooms) s_sel_room = -1;
        lv_obj_set_style_pad_column(list, 8, 0);

        // Sideways: map on the left, the rest in a column on the right.
        // Upright: map on top.
        int map_w = landscape ? (w - 8) / 2 : w;
        int map_h = landscape ? h : d->levels <= 4 ? h * 2 / 5 + 14 : h * 2 / 5;
        build_map(list, map_w, map_h, p.dungeon);
        int cw = landscape ? w - map_w - 8 : w;
        lv_obj_t *col = list;
        if (landscape) {
            col = lv_obj_create(list);
            theme::plain(col);
            lv_obj_set_size(col, cw, h);
            lv_obj_set_flex_flow(col, LV_FLEX_FLOW_ROW_WRAP);
            lv_obj_set_style_pad_row(col, 6, 0);
            lv_obj_set_style_pad_column(col, 6, 0);
        }

        // Top line: dungeon, depth, leave
        lv_obj_t *top = lv_obj_create(col);
        theme::plain(top);
        lv_obj_set_size(top, cw, 32);
        lv_obj_t *dn = theme::label(top, "", &lv_font_montserrat_14, theme::text_dim());
        lv_label_set_text_fmt(dn, "%s  -  room %d of %d", d->name, r.level + 1, d->levels);
        lv_label_set_long_mode(dn, LV_LABEL_LONG_DOT);
        if (landscape) lv_obj_set_height(dn, lv_font_get_line_height(&lv_font_montserrat_14) * 2);
        lv_obj_set_width(dn, cw - 80);
        lv_obj_align(dn, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_t *lb = theme::button(top, nullptr, 72, 32, dungeon_cb, (void *)(uintptr_t)(1 << 8));
        lv_obj_t *ll = theme::label(lb, "Leave", &lv_font_montserrat_14, theme::text());
        lv_obj_center(ll);
        lv_obj_align(lb, LV_ALIGN_RIGHT_MID, 0, 0);

        // Your room, or the one tapped on the map
        if (s_sel_room >= 0) room_box(col, d->rooms[s_sel_room], cw, false, nullptr, 0, landscape, true);
        else room_box(col, r, cw, true, nullptr, 0, landscape);

        if (r.next[0] < 0) {
            lv_obj_t *b = theme::button(col, nullptr, cw, 48, dungeon_cb, (void *)(uintptr_t)0);
            lv_obj_set_style_bg_color(b, theme::go(), 0);
            lv_obj_t *l = theme::label(b, "Complete the dungeon", &lv_font_montserrat_18, lv_color_white());
            lv_obj_center(l);
        } else {
            if (!landscape) {
                lv_obj_t *t = theme::label(col, "Venture into:", &lv_font_montserrat_14, theme::text_dim());
                lv_obj_set_width(t, lv_pct(100));
            }
            int n = r.next[1] >= 0 ? 2 : 1;
            int bw = (!landscape && n == 2) ? (cw - 8) / 2 : cw;
            lv_obj_t *opt[2];
            for (int k = 0; k < n; k++)
                opt[k] = room_box(col, d->rooms[r.next[k]], bw, false, dungeon_cb,
                                  dungeon_pack(dungeon_of(p.dungeon), r.next[k]), true, false, landscape ? 2 : 3);
            if (n == 2 && bw < cw) {          // side by side: same height
                lv_obj_update_layout(col);
                int hh = LV_MAX(lv_obj_get_height(opt[0]), lv_obj_get_height(opt[1]));
                lv_obj_set_height(opt[0], hh);
                lv_obj_set_height(opt[1], hh);
            }
        }
    }
    if (p.dungeons_done) {
        lv_obj_t *c = theme::label(list, "", &lv_font_montserrat_14, dungeon_accent());
        lv_label_set_text_fmt(c, "Dungeons completed: %d", p.dungeons_done);
        lv_obj_set_width(c, lv_pct(100));
    }
}

// ---------------------------------------------------------------- panel

static void tab_cb(lv_event_t *e)
{
    uint8_t page = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    if (page == s_page) return;
    ui_sound_click();
    open_page(s_player, s_rot, page);
}

static void dungeon_page_cb(lv_event_t *)   // the Dungeons button: opens the dungeon screen
{
    ui_sound_click();
    ui_player_panel_open_dungeon(s_player, s_rot);
}

void ui_player_panel_open(int player, int rot)
{
    open_page(player, rot, PAGE_DAMAGE);
}

void ui_player_panel_open_dungeon(int player, int rot)
{
    s_sel_room = -1;
    open_page(player, rot, PAGE_DUNGEON);
}

static void open_page(int player, int rot, uint8_t page)
{
    ui_player_panel_close();
    const Game &g = session_game();
    const Player &p = g.player(player);
    s_player = player;
    s_rot = rot;
    s_page = page;
    s_row_count = 0;
    int n = g.num_players();
    s_row_h = n >= 7 ? 36 : 42;   // 7-8 players: 7 commander rows must fit a turned panel
    bool landscape = (rot == 90 || rot == 270);

    s_backdrop = lv_obj_create(lv_layer_top());
    theme::plain(s_backdrop);
    lv_obj_set_size(s_backdrop, 320, 480);
    lv_obj_set_style_bg_color(s_backdrop, theme::bg(), 0);   // opaque: nothing behind needs redrawing
    lv_obj_set_style_bg_opa(s_backdrop, LV_OPA_COVER, 0);
    lv_obj_add_flag(s_backdrop, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *box = ui_rotated_box(s_backdrop, 6, 6, 308, 468, rot);
    lv_obj_set_style_bg_color(box, theme::surface(), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(box, theme::rad(16), 0);
    lv_obj_set_style_border_color(box, theme::player(p.color), 0);
    lv_obj_set_style_border_width(box, 3, 0);
    theme::trim(box, 0, 3);
    theme::no_gloss(box);   // nearly full screen
    lv_obj_set_style_pad_all(box, 10, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(box, 8, 0);

    // Header: name, page tabs, close
    lv_obj_t *head = lv_obj_create(box);
    theme::plain(head);
    lv_obj_set_size(head, lv_pct(100), 40);
    lv_obj_set_flex_flow(head, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(head, 4, 0);
    lv_obj_t *name = theme::label(head, p.name, &lv_font_montserrat_18,
                                  theme::player(p.color));
    lv_obj_set_style_text_color(name, theme::light() ? theme::player(p.color) : lv_color_mix(theme::player(p.color), lv_color_white(), 160), 0);
    lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
    lv_obj_set_height(name, lv_font_get_line_height(lv_obj_get_style_text_font(name, 0)));
    lv_obj_set_style_pad_left(name, 2, 0);
    lv_obj_set_flex_grow(name, 1);
    theme::button(head, LV_SYMBOL_CLOSE, 40, 40, close_cb, nullptr);

    if (page == PAGE_DUNGEON) {
        // Dungeon screen: no tabs, just its icon beside the name.
        lv_obj_t *t = theme::label(head, ICON_MAP, &font_icons_24, dungeon_accent());
        lv_obj_set_style_pad_right(t, 4, 0);
        lv_obj_move_to_index(t, 1);
    } else {
        // Damage / Counters tabs and the Dungeons button: under the name when
        // upright; in the header row on turned (wide but short) panels.
        lv_obj_t *tabs = head;
        if (!landscape) {
            tabs = lv_obj_create(box);
            theme::plain(tabs);
            lv_obj_set_size(tabs, lv_pct(100), 40);
            lv_obj_set_flex_flow(tabs, LV_FLEX_FLOW_ROW);
            lv_obj_set_style_pad_column(tabs, 6, 0);
        }
        static const char *const TAB_TEXT[NUM_TABS + 1] = {"Damage", "Counters", "Dungeons"};
        static const char *const TAB_ICON[NUM_TABS + 1] = {ICON_POISON, ICON_COUNTERS, ICON_MAP};
        const lv_font_t *tf = landscape ? &lv_font_montserrat_14 : &lv_font_montserrat_12;   // upright: all fit in a row

        // Damage / Counters: a tab bar like the menu's (dark strip, open tab lit
        // with an accent underline, the other dimmed)
        lv_obj_t *bar = lv_obj_create(tabs);
        theme::plain(bar);
        lv_obj_set_size(bar, landscape ? LV_SIZE_CONTENT : lv_pct(100), 40);
        lv_obj_set_style_bg_color(bar, theme::bg(), 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        theme::trim(bar);
        lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
        // gold trim (Fantasy) takes room: tabs get shorter, side pads thinner
        const int tb = theme::gold_trim() ? 2 : 0, hp = landscape ? 4 - tb : 0;
        for (int t = 0; t < NUM_TABS; t++) {
            bool on = t == page;
            lv_obj_t *b = theme::button(bar, nullptr, landscape ? LV_SIZE_CONTENT : 10, 40 - 2 * tb, tab_cb, (void *)(uintptr_t)t);
            if (!landscape) lv_obj_set_flex_grow(b, 5);
            lv_obj_set_style_radius(b, theme::rad(0), 0);
            lv_obj_set_style_pad_hor(b, hp, 0);
            lv_obj_set_style_bg_color(b, on ? lv_color_mix(theme::accent(), theme::surface(), 90) : theme::bg(), 0);
            lv_obj_set_style_border_width(b, 0, 0);   // the strip carries the trim
            if (on) {
                lv_obj_set_style_border_side(b, LV_BORDER_SIDE_BOTTOM, 0);
                lv_obj_set_style_border_width(b, 3, 0);
                lv_obj_set_style_border_color(b, theme::accent(), 0);
            }
            lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_column(b, 4, 0);
            lv_color_t c = on ? theme::text() : theme::text_dim();
            theme::label(b, TAB_ICON[t], &font_icons_16, c);
            theme::label(b, TAB_TEXT[t], tf, c);
        }

        // Dungeons: a shorter normal button on the same strip, opens the dungeon screen
        lv_obj_t *cell = lv_obj_create(bar);
        theme::plain(cell);
        lv_obj_set_size(cell, landscape ? LV_SIZE_CONTENT : 10, 40 - 2 * tb);
        if (!landscape) lv_obj_set_flex_grow(cell, 6);   // a bit wider than a tab (5): the button sits inset
        lv_obj_set_style_pad_hor(cell, 4 - tb, 0);
        lv_obj_set_flex_flow(cell, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(cell, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_t *db = theme::button(cell, nullptr, landscape ? LV_SIZE_CONTENT : lv_pct(100), 30, dungeon_page_cb, nullptr);
        lv_obj_set_style_radius(db, theme::rad(8), 0);
        lv_obj_set_style_pad_hor(db, hp, 0);
        lv_obj_set_flex_flow(db, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(db, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(db, 4, 0);
        theme::label(db, TAB_ICON[NUM_TABS], &font_icons_16, dungeon_accent());
        theme::label(db, TAB_TEXT[NUM_TABS], tf, dungeon_accent());
        if (landscape) lv_obj_move_to_index(lv_obj_get_child(head, 1), -1);   // close button last
    }

    // Page content. Sized to fit without scrolling (turned panels are drawn
    // as an image, which cannot scroll); upright panels may still scroll.
    lv_obj_t *list = lv_obj_create(box);
    theme::plain(list);
    lv_obj_set_width(list, lv_pct(100));
    lv_obj_set_flex_grow(list, 1);
    if (rot == 0) {
        lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(list, LV_DIR_VER);
        theme::scroll_page(list);
        lv_obj_set_width(list, 308 - 2 * (3 + 10) + 8);   // reaches into the box's edge, for the scroll bar
        lv_obj_set_style_pad_right(list, 8, 0);
    }
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(list, 6, 0);
    lv_obj_set_style_pad_column(list, 6, 0);

    if (page == PAGE_COUNTERS || page == PAGE_DUNGEON) {
        lv_obj_update_layout(box);
        int lw = lv_obj_get_content_width(list), lh = lv_obj_get_content_height(list);
        if (page == PAGE_COUNTERS) build_counters(list, lw, lh);
        else build_dungeon(list, lw, lh);
    } else {
        // Monarch + initiative toggles, then colored tiles: poison and the
        // commander damage taken from each opponent (in that player's color).
        lv_obj_update_layout(box);
        int lw = lv_obj_get_content_width(list), lh = lv_obj_get_content_height(list);
        const int gap = 6;
        add_holder_btn(list, Stat::Monarch, (lw - gap) / 2);
        add_holder_btn(list, Stat::Initiative, (lw - gap) / 2);

        bool cmd = g.is_commander() && n > 1;
        int k = 1 + (cmd ? n - 1 : 0);
        int cols = landscape ? (k <= 4 ? LV_MAX(k, 2) : k <= 6 ? 3 : 4) : 2;
        int rows = (k + cols - 1) / cols;
        int tw = (lw - gap * (cols - 1)) / cols;
        int th = LV_MIN(74, (lh - s_row_h - gap - gap * (rows - 1)) / rows);   // label right over the number
        add_tile(list, "Poison", lv_color_hex(0x3E8E2F), Stat::Poison, 0, tw, th);
        if (cmd) {
            for (int s = 0; s < n; s++) {
                if (s == player) continue;
                add_tile(list, g.player(s).name, theme::player(g.player(s).color), Stat::CmdDmg, s, tw, th);
            }
        }
    }
    ui_player_panel_refresh();
    ui_rot_only(box);     // tiles are hidden behind the panel: skip their redraws until it closes
}

void ui_player_panel_refresh()
{
    if (!s_backdrop || s_player < 0) return;
    const Game &g = session_game();
    const Player &p = g.player(s_player);
    for (int i = 0; i < s_row_count; i++) {
        Row &r = s_rows[i];
        int v = 0;
        lv_color_t c = theme::text();
        Stat st = (Stat)r.stat;
        switch (st) {
        case Stat::Life:   v = p.life; if (v <= 0) c = theme::bad(); break;
        case Stat::Poison: v = p.poison; if (v >= POISON_LETHAL) c = theme::bad(); break;
        case Stat::CmdDmg: v = p.cmd_dmg[r.source]; if (v >= CMD_DMG_LETHAL) c = theme::bad(); break;
        case Stat::Monarch:    v = g.monarch(); break;
        case Stat::Initiative: v = g.initiative(); break;
        default:
            v = g.counter(s_player, st);
            break;
        }
        if (v == r.shown) continue;
        r.shown = v;
        if (r.btn && r.source == 1) {   // compact holder toggle: lit while held
            bool held = v == s_player;
            lv_color_t fg = held ? lv_color_black() : theme::text();
            lv_obj_set_style_text_color(r.value, fg, 0);
            lv_obj_del(lv_obj_get_child(r.btn, 0));   // icon: own colors, or black on the lit button
            lv_obj_t *ic = held ? counter_icon(r.btn, st, 16, lv_color_black(), true)
                                : counter_icon(r.btn, st, 16, counter_color(st));
            lv_obj_move_to_index(ic, 0);
            if (held) lv_obj_add_state(r.btn, LV_STATE_CHECKED);
            else lv_obj_clear_state(r.btn, LV_STATE_CHECKED);
            ui_rot_dirty(r.btn);
            continue;
        }
        lv_label_set_text_fmt(r.value, "%d", v);
        if (r.tile) {   // colored tile: white number, white frame when lethal
            bool lethal = lv_color_to32(c) == lv_color_to32(theme::bad());
            if (theme::gold_trim()) {
                lv_obj_set_style_border_color(r.tile, lethal ? theme::active_frame() : lv_color_hex(r.col), 0);
                lv_obj_set_style_border_width(r.tile, lethal ? 4 : 2, 0);
            } else if (theme::outline())   // outline look: frame turns white
                lv_obj_set_style_border_color(r.tile, lethal ? theme::active_frame() : lv_color_hex(r.col), 0);
            else
                lv_obj_set_style_border_width(r.tile, lethal ? 4 : 0, 0);
            ui_rot_dirty(r.tile);
            continue;
        }
        lv_obj_set_style_text_color(r.value, c, 0);
        ui_rot_dirty(r.value);   // just this number
    }
}

void ui_player_panel_close()
{
    if (s_backdrop) {
        lv_obj_del_async(s_backdrop);   // may be closing from inside its own button event
        ui_rot_only(nullptr);
        s_backdrop = nullptr;
    }
    s_player = -1;
    session_game().seal();
}
