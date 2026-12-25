// Menu > Settings > Wi-Fi: the switch, the networks around, and the pages for
// typing a password or forgetting a network. The connection is net/wlan.cpp.
#include "ui.h"
#include "theme.h"
#include "touch_guard.h"
#include "../net/wlan.h"
#include "../net/link.h"
#include <stdio.h>
#include <string.h>

enum Page : uint8_t { PG_NONE, PG_PASS, PG_NAME, PG_INFO };
static lv_obj_t *s_tab;             // the Wi-Fi tab while the menu is open
static lv_obj_t *s_root, *s_body;   // full-screen page over the menu
static Page      s_page = PG_NONE;
static char      s_net[WLAN_SSID_LEN];   // network the page is about
static bool      s_other;           // typed in under Other network (may be hidden)
static bool      s_ask_again;       // joining with a typed password: come back here if it is refused
static bool      s_dirty;           // tab out of date (waits while a finger is down)
static int       s_shown_bars;

static void build_tab();
static void show(Page p);

// ---------------------------------------------------------------- helpers

static lv_obj_t *text(lv_obj_t *p, const char *t, const lv_font_t *f, lv_color_t c)
{
    lv_obj_t *l = theme::label(p, t, f, c);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, lv_pct(100));
    return l;
}

static lv_obj_t *box(lv_obj_t *p, int h)
{
    lv_obj_t *r = lv_obj_create(p);
    theme::plain(r);
    lv_obj_set_size(r, lv_pct(100), h);
    return r;
}

// Network names can hold any bytes; the fonts only have plain ASCII.
static const char *shown_name(const char *ssid)
{
    static char b[WLAN_SSID_LEN];
    int n = 0;
    for (const char *c = ssid; *c && n < WLAN_SSID_LEN - 1; c++) {
        if (((uint8_t)*c & 0xC0) == 0x80) continue;    // rest of a multi-byte character
        b[n++] = (*c >= 32 && *c < 127) ? *c : '?';
    }
    b[n] = 0;
    return b;
}

static lv_obj_t *name_label(lv_obj_t *p, const char *ssid, const lv_font_t *f, lv_color_t c, int w)
{
    lv_obj_t *l = theme::label(p, shown_name(ssid), f, c);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_size(l, w, lv_font_get_line_height(f));
    return l;
}

// Four little bars, lit by signal strength.
static lv_obj_t *signal(lv_obj_t *p, int bars, lv_color_t c)
{
    lv_obj_t *o = lv_obj_create(p);
    theme::plain(o);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(o, 22, 18);
    for (int i = 0; i < 4; i++) {
        lv_obj_t *b = lv_obj_create(o);
        theme::plain(b);
        lv_obj_clear_flag(b, LV_OBJ_FLAG_CLICKABLE);
        int h = 6 + i * 4;
        lv_obj_set_size(b, 4, h);
        lv_obj_set_pos(b, i * 6, 18 - h);
        lv_obj_set_style_radius(b, 1, 0);
        lv_obj_set_style_bg_color(b, c, 0);
        lv_obj_set_style_bg_opa(b, i < bars ? LV_OPA_COVER : LV_OPA_30, 0);
    }
    return o;
}

static lv_obj_t *spinner(lv_obj_t *p, int size)
{
    lv_obj_t *sp = lv_spinner_create(p, 1000, 60);
    lv_obj_set_size(sp, size, size);
    lv_obj_clear_flag(sp, LV_OBJ_FLAG_CLICKABLE);
    int w = size >= 28 ? 4 : 3;
    lv_obj_set_style_arc_width(sp, w, 0);
    lv_obj_set_style_arc_width(sp, w, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(sp, theme::surface(), 0);
    lv_obj_set_style_arc_color(sp, theme::accent(), LV_PART_INDICATOR);
    return sp;
}

static const char *strength(int rssi)
{
    static const char *const W[5] = {"", "Weak", "Fair", "Good", "Excellent"};
    return W[wlan_bars(rssi)];
}

static const char *error_text()
{
    switch (wlan_error()) {
    case WlanError::WrongPassword: return "Wrong password";
    case WlanError::NotFound:      return "Network not found";
    case WlanError::OtherChannel:  return "Not on this table's channel";
    default:                       return "Couldn't connect";
    }
}

// ---------------------------------------------------------------- pages over the menu

void ui_wifi_close()
{
    if (!s_root) return;
    lv_obj_del(s_root);
    s_root = s_body = nullptr;
    s_page = PG_NONE;
}

static void close_cb(lv_event_t *) { ui_sound_click(); ui_menu_close(); }

static void back_cb(lv_event_t *)
{
    ui_sound_click();
    if (s_page == PG_PASS && s_other) { show(PG_NAME); return; }
    ui_wifi_close();
}

static lv_obj_t *page(const char *title)
{
    if (s_root) lv_obj_del(s_root);
    s_root = lv_obj_create(lv_layer_top());
    theme::plain(s_root);
    lv_obj_set_size(s_root, 320, 480);
    lv_obj_set_style_bg_color(s_root, theme::surface(), 0);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_COVER, 0);
    lv_obj_add_flag(s_root, LV_OBJ_FLAG_CLICKABLE);
    theme::trim(s_root);
    theme::no_gloss(s_root);
    lv_obj_t *head = box(s_root, 48);
    lv_obj_t *b = theme::button(head, LV_SYMBOL_LEFT, 52, 38, back_cb, nullptr);
    lv_obj_align(b, LV_ALIGN_LEFT_MID, 6, 0);
    lv_obj_t *t = name_label(head, title, &lv_font_montserrat_20, theme::text(), 190);
    lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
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
    return s_body;
}

// ---------------------------------------------------------------- typing

// Same big keys as the player name page, plus numbers and symbols: together
// the three layers have every character a password can use.
enum { K_BACK = 1, K_SHIFT, K_DONE, K_LAYER, K_MORE };
enum { L_ABC, L_NUM, L_SYM };
static char      s_text[WLAN_PASS_LEN];
static int       s_max;             // most characters allowed
static int       s_layer;
static bool      s_shift, s_caps;
static bool      s_hide;            // password shown as dots
static lv_obj_t *s_kb, *s_field_lbl, *s_hint, *s_eye;

static void kb_build();
static void typed_done();

static void text_show()
{
    char b[WLAN_PASS_LEN + 2];
    int n = (int)strlen(s_text);
    bool dots = s_hide && s_page == PG_PASS;
    for (int i = 0; i < n; i++) b[i] = dots ? '*' : s_text[i];
    b[n] = '|';
    b[n + 1] = 0;
    // Longer than the field: show the end, where the typing happens.
    const char *from = b;
    const int room = s_page == PG_PASS ? 232 : 276;
    while (from[1] && lv_txt_get_width(from, strlen(from), &lv_font_montserrat_20, 0, LV_TEXT_FLAG_NONE) > room) from++;
    lv_label_set_text(s_field_lbl, from);
}

static void key_cb(lv_event_t *e)
{
    uintptr_t k = (uintptr_t)lv_event_get_user_data(e);
    int n = (int)strlen(s_text);
    ui_sound_click();
    switch (k) {
    case K_BACK: if (n) s_text[n - 1] = 0; break;
    case K_SHIFT:                    // once = next letter, twice = caps lock, again = off
        if (s_caps) s_caps = s_shift = false;
        else if (s_shift) { s_caps = true; s_shift = false; }
        else s_shift = true;
        kb_build();
        return;
    case K_LAYER: s_layer = s_layer == L_ABC ? L_NUM : L_ABC; kb_build(); return;
    case K_MORE:  s_layer = s_layer == L_NUM ? L_SYM : L_NUM; kb_build(); return;
    case K_DONE:  typed_done(); return;
    default:
        if (n < s_max) { s_text[n] = (char)k; s_text[n + 1] = 0; }
        if (s_shift) { s_shift = false; kb_build(); }
        break;
    }
    text_show();
}

static lv_obj_t *key(lv_obj_t *row, const char *txt, uintptr_t k, int w, int h, bool lit = false)
{
    lv_obj_t *b = theme::button(row, nullptr, w, h, key_cb, (void *)k);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_set_style_radius(b, theme::rad(6), 0);
    if (lit) theme::set_fill(b, theme::accent());
    lv_obj_center(theme::label(b, txt, &lv_font_montserrat_18, lit ? theme::on(theme::accent()) : theme::text()));
    return b;
}

static void kb_build()
{
    static const char *const ROWS[3][3] = {
        {"qwertyuiop", "asdfghjkl", "zxcvbnm"},
        {"1234567890", "!@#$%&*()_", "-+=.,?/"},
        {"[]{}<>\\|~`", "^:;\"'", "-+=.,?/"},
    };
    const int W = 308, gap = 4, kh = 50, kw = (W - gap * 9) / 10;
    const int wide = (W - 7 * kw - 8 * gap) / 2;
    if (!s_kb) {
        s_kb = lv_obj_create(s_root);
        theme::plain(s_kb);
        lv_obj_set_size(s_kb, W, kh * 4 + gap * 3);
        lv_obj_align(s_kb, LV_ALIGN_BOTTOM_MID, 0, -8);
        lv_obj_set_flex_flow(s_kb, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(s_kb, gap, 0);
    }
    lv_obj_clean(s_kb);
    for (int r = 0; r < 4; r++) {
        lv_obj_t *row = lv_obj_create(s_kb);
        theme::plain(row);
        lv_obj_set_size(row, W, kh);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(row, gap, 0);
        if (r == 3) {
            key(row, s_layer == L_ABC ? "123" : "ABC", K_LAYER, kw * 2 + gap, kh);
            lv_obj_set_flex_grow(key(row, "Space", ' ', 10, kh), 1);
            key(row, s_page == PG_NAME ? "Next" : LV_SYMBOL_OK " Join", K_DONE, kw * 3 + gap * 2, kh, true);
            break;
        }
        if (r == 2) {
            if (s_layer == L_ABC) key(row, s_caps ? LV_SYMBOL_UP LV_SYMBOL_UP : LV_SYMBOL_UP, K_SHIFT, wide, kh, s_shift || s_caps);
            else key(row, s_layer == L_NUM ? "[ ]" : "123", K_MORE, wide, kh);
        }
        for (const char *c = ROWS[s_layer][r]; *c; c++) {
            char t[2] = {*c, 0};
            if (s_layer == L_ABC && (s_shift || s_caps)) t[0] = (char)(t[0] - 32);
            key(row, t, (uintptr_t)(uint8_t)t[0], kw, kh);
        }
        if (r == 2) key(row, LV_SYMBOL_BACKSPACE, K_BACK, wide, kh);
    }
}

static void eye_cb(lv_event_t *)
{
    ui_sound_click();
    s_hide = !s_hide;
    lv_label_set_text(lv_obj_get_child(s_eye, 0), s_hide ? LV_SYMBOL_EYE_CLOSE : LV_SYMBOL_EYE_OPEN);
    text_show();
}

static void type_page(const char *title, const char *hint, lv_color_t hint_color)
{
    lv_obj_t *b = page(title);
    s_hint = text(b, hint, &lv_font_montserrat_16, hint_color);
    lv_obj_t *row = box(b, 48);
    lv_obj_t *field = lv_obj_create(row);
    theme::plain(field);
    lv_obj_set_size(field, s_page == PG_PASS ? 250 : 300, 48);
    lv_obj_set_style_bg_color(field, theme::bg(), 0);
    lv_obj_set_style_bg_opa(field, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(field, theme::rad(8), 0);
    lv_obj_set_style_border_width(field, 2, 0);
    lv_obj_set_style_border_color(field, theme::accent(), 0);
    s_field_lbl = theme::label(field, "", &lv_font_montserrat_20, theme::text());
    lv_obj_align(s_field_lbl, LV_ALIGN_LEFT_MID, 8, 0);
    if (s_page == PG_PASS) {
        s_eye = theme::button(row, s_hide ? LV_SYMBOL_EYE_CLOSE : LV_SYMBOL_EYE_OPEN, 44, 48, eye_cb, nullptr);
        lv_obj_align(s_eye, LV_ALIGN_RIGHT_MID, 0, 0);
    }
    s_layer = L_ABC;
    s_shift = s_caps = false;
    s_kb = nullptr;
    kb_build();
    text_show();
}

static void typed_done()
{
    int n = (int)strlen(s_text);
    if (s_page == PG_NAME) {
        if (!n) { lv_label_set_text(s_hint, "Type the network's name first."); return; }
        snprintf(s_net, sizeof s_net, "%s", s_text);
        s_text[0] = 0;
        show(PG_PASS);
        return;
    }
    if (n < 8 && !(s_other && n == 0)) {
        lv_label_set_text(s_hint, "Too short: at least 8 characters");
        lv_obj_set_style_text_color(s_hint, theme::bad(), 0);
        return;
    }
    s_ask_again = true;
    wlan_connect(s_net, s_text, s_other);
    ui_wifi_close();                 // the tab shows how it goes
    build_tab();
}

static void ask_password(const char *ssid, bool other)
{
    snprintf(s_net, sizeof s_net, "%s", ssid);
    s_other = other;
    s_text[0] = 0;
    show(PG_PASS);
}

// ---------------------------------------------------------------- one network

static void forget_cb(lv_event_t *) { ui_sound_down(); wlan_forget(s_net); ui_wifi_close(); build_tab(); }
static void join_cb(lv_event_t *)
{
    ui_sound_click();
    s_ask_again = true;
    s_other = false;
    s_text[0] = 0;
    wlan_connect(s_net, nullptr);
    ui_wifi_close();
    build_tab();
}

static void info_row(lv_obj_t *p, const char *what, const char *value)
{
    lv_obj_t *r = box(p, 34);
    lv_obj_align(theme::label(r, what, &lv_font_montserrat_16, theme::text_dim()), LV_ALIGN_LEFT_MID, 4, 0);
    lv_obj_align(theme::label(r, value, &lv_font_montserrat_16, theme::text()), LV_ALIGN_RIGHT_MID, -4, 0);
}

static void build_info()
{
    lv_obj_t *b = page(s_net);
    bool here = wlan_status() == WlanStatus::Connected && !strcmp(wlan_ssid(), s_net);
    info_row(b, "Status", here ? "Connected" : "Saved");
    int rssi = here ? wlan_rssi() : -100;
    for (int i = 0; !here && i < wlan_found_count(); i++)
        if (!strcmp(wlan_found(i)->ssid, s_net)) rssi = wlan_found(i)->rssi;
    info_row(b, "Signal", strength(rssi));
    if (here) {
        char ip[20];
        wlan_ip(ip, sizeof ip);
        info_row(b, "IP address", ip);
    } else {
        theme::set_fill(theme::button(b, "Connect", lv_pct(100), 48, join_cb, nullptr), theme::accent());
    }
    theme::button(b, "Forget this network", lv_pct(100), 48, forget_cb, nullptr);
    text(b, "Forgetting it erases the saved password.", &lv_font_montserrat_14, theme::text_dim());
}

static void show(Page p)
{
    s_page = p;
    if (p == PG_PASS) {
        s_max = WLAN_PASS_LEN - 2;   // 63
        type_page(s_net, s_other ? "Password (empty if it has none)" : "Password", theme::text_dim());
    } else if (p == PG_NAME) {
        s_max = WLAN_SSID_LEN - 1;
        s_other = true;
        snprintf(s_text, sizeof s_text, "%s", s_net);
        type_page("Other network", "Network name, exactly as it is set up", theme::text_dim());
    } else if (p == PG_INFO) build_info();
}

// ---------------------------------------------------------------- the tab

static void switch_cb(lv_event_t *e)
{
    bool on = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
    ui_sound_click();
    s_ask_again = false;
    wlan_enable(on);
    if (on) wlan_scan();
    s_dirty = true;                  // rebuilt from the timer: this switch is part of it
}

static void scan_cb(lv_event_t *) { ui_sound_click(); wlan_scan(); s_dirty = true; }

static void net_cb(lv_event_t *e)
{
    const WlanNet *n = wlan_found((int)(uintptr_t)lv_event_get_user_data(e));
    if (!n || !n->supported) return;
    ui_sound_click();
    snprintf(s_net, sizeof s_net, "%s", n->ssid);
    s_other = false;
    if (n->saved) { show(PG_INFO); return; }
    if (n->secure) { ask_password(n->ssid, false); return; }
    s_ask_again = false;
    wlan_connect(s_net, "");
    build_tab();
}

static void status_cb(lv_event_t *)
{
    if (!wlan_ssid()[0]) return;
    ui_sound_click();
    snprintf(s_net, sizeof s_net, "%s", wlan_ssid());
    if (wlan_status() == WlanStatus::Connected) show(PG_INFO);
    else if (wlan_error() == WlanError::WrongPassword) ask_password(s_net, false);
}

static void other_cb(lv_event_t *) { ui_sound_click(); s_net[0] = 0; show(PG_NAME); }

static lv_obj_t *card(lv_obj_t *p, int h, lv_event_cb_t cb)
{
    lv_obj_t *c = theme::button(p, nullptr, lv_pct(100), h, cb, nullptr);
    lv_obj_set_style_pad_all(c, 0, 0);
    return c;
}

// Connected / connecting / what went wrong.
static void status_card(lv_obj_t *t)
{
    WlanStatus st = wlan_status();
    bool err = st == WlanStatus::Idle && wlan_error() != WlanError::None;
    if (st != WlanStatus::Connected && st != WlanStatus::Connecting && !err) return;
    lv_obj_t *c = card(t, 62, status_cb);
    char buf[48];
    lv_color_t col = theme::text_dim();
    if (st == WlanStatus::Connected) {
        s_shown_bars = wlan_bars(wlan_rssi());
        lv_obj_align(signal(c, s_shown_bars, theme::good()), LV_ALIGN_LEFT_MID, 14, 0);
        snprintf(buf, sizeof buf, "Connected");
        col = theme::good();
        lv_obj_align(theme::label(c, LV_SYMBOL_RIGHT, &lv_font_montserrat_16, theme::text_dim()), LV_ALIGN_RIGHT_MID, -12, 0);
    } else if (st == WlanStatus::Connecting) {
        lv_obj_align(spinner(c, 26), LV_ALIGN_LEFT_MID, 12, 0);
        snprintf(buf, sizeof buf, "Connecting...");
    } else {
        lv_obj_align(theme::label(c, LV_SYMBOL_WARNING, &lv_font_montserrat_20, theme::bad()), LV_ALIGN_LEFT_MID, 14, 0);
        snprintf(buf, sizeof buf, "%s%s", error_text(), wlan_error() == WlanError::WrongPassword ? ". Tap to retype it." : "");
        col = theme::bad();
    }
    lv_obj_align(name_label(c, wlan_ssid(), &lv_font_montserrat_18, theme::text(), 214), LV_ALIGN_LEFT_MID, 50, -11);
    lv_obj_align(theme::label(c, buf, &lv_font_montserrat_14, col), LV_ALIGN_LEFT_MID, 50, 13);
}

static void net_row(lv_obj_t *t, int i)
{
    const WlanNet *n = wlan_found(i);
    lv_obj_t *r = theme::button(t, nullptr, lv_pct(100), 46, net_cb, (void *)(uintptr_t)i);
    lv_obj_set_style_pad_all(r, 0, 0);
    lv_color_t c = n->supported ? theme::text() : theme::text_dim();
    lv_obj_align(signal(r, wlan_bars(n->rssi), c), LV_ALIGN_LEFT_MID, 14, 0);
    const char *note = !n->supported ? "Not supported" : n->saved ? "Saved" : nullptr;
    int w = note ? (n->supported ? 170 : 130) : 206;
    lv_obj_align(name_label(r, n->ssid, &lv_font_montserrat_16, c, w), LV_ALIGN_LEFT_MID, 50, 0);
    if (note) lv_obj_align(theme::label(r, note, &lv_font_montserrat_14, n->supported ? theme::good() : theme::text_dim()), LV_ALIGN_RIGHT_MID, -12, 0);
    else if (n->secure) lv_obj_align(theme::label(r, ICON_LOCK, &font_icons_16, theme::text_dim()), LV_ALIGN_RIGHT_MID, -14, 0);
}

static void build_tab()
{
    s_dirty = false;
    if (!s_tab) return;
    lv_coord_t y = lv_obj_get_scroll_y(s_tab);
    lv_obj_clean(s_tab);
    lv_obj_t *r = box(s_tab, 40);
    lv_obj_align(theme::label(r, LV_SYMBOL_WIFI "  Wi-Fi", &lv_font_montserrat_18, theme::text()), LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *sw = lv_switch_create(r);
    touch_guard(sw);
    lv_obj_set_size(sw, 56, 30);
    lv_obj_set_style_bg_color(sw, theme::accent(), LV_PART_INDICATOR | LV_STATE_CHECKED);
    if (wlan_enabled()) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_align(sw, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_event_cb(sw, switch_cb, LV_EVENT_VALUE_CHANGED, nullptr);

    if (wlan_status() == WlanStatus::Off) {
        text(s_tab, "Wi-Fi is off, which saves battery. Turn it on to connect this device to your network.\n\n"
                    "You don't need Wi-Fi to play or to link boards.", &lv_font_montserrat_16, theme::text_dim());
        return;
    }
    if (wlan_status() == WlanStatus::Paused) {
        lv_obj_t *c = card(s_tab, 62, nullptr);
        lv_obj_clear_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_align(theme::label(c, LV_SYMBOL_PAUSE, &lv_font_montserrat_20, theme::accent()), LV_ALIGN_LEFT_MID, 16, 0);
        lv_obj_align(theme::label(c, "Paused", &lv_font_montserrat_18, theme::text()), LV_ALIGN_LEFT_MID, 50, -11);
        char buf[48];
        bool away = link_wifi_rule() == LINK_CH_NONE;   // trying every channel for a table
        if (away) snprintf(buf, sizeof buf, "Looking for a table");
        else snprintf(buf, sizeof buf, "Table %d is on another channel", link_code());
        lv_obj_align(theme::label(c, buf, &lv_font_montserrat_14, theme::text_dim()), LV_ALIGN_LEFT_MID, 50, 13);
        text(s_tab, away ? "Wi-Fi reconnects by itself in a moment."
                         : "The table follows the host's Wi-Fi. Join the same network as the host, or leave the table to reconnect.",
             &lv_font_montserrat_14, theme::text_dim());
        if (away) return;
    }

    status_card(s_tab);
    r = box(s_tab, 34);
    lv_obj_align(theme::label(r, "NETWORKS", &lv_font_montserrat_14, theme::text_dim()), LV_ALIGN_LEFT_MID, 0, 2);
    bool busy = wlan_status() == WlanStatus::Connecting;
    if (wlan_scanning()) lv_obj_align(spinner(r, 24), LV_ALIGN_RIGHT_MID, -10, 0);
    else if (!busy) lv_obj_align(theme::button(r, LV_SYMBOL_REFRESH, 44, 32, scan_cb, nullptr), LV_ALIGN_RIGHT_MID, 0, 0);

    int shown = 0;
    for (int i = 0; i < wlan_found_count(); i++) {
        bool top = (wlan_status() == WlanStatus::Connected || busy) && !strcmp(wlan_found(i)->ssid, wlan_ssid());
        if (top) continue;           // already in the card above
        net_row(s_tab, i);
        shown++;
    }
    if (!shown) text(s_tab, wlan_scanning() || !wlan_scan_done() ? "Looking for networks..." : "No other networks found.",
                     &lv_font_montserrat_16, theme::text_dim());
    theme::button(s_tab, "Other network...", lv_pct(100), 46, other_cb, nullptr);
    lv_obj_update_layout(s_tab);
    lv_obj_scroll_to_y(s_tab, y, LV_ANIM_OFF);
}

void ui_wifi_build_tab(lv_obj_t *tab)
{
    s_tab = tab;
    wlan_scan();
    build_tab();
}

void ui_wifi_tab_gone() { s_tab = nullptr; s_ask_again = false; }

// ---------------------------------------------------------------- tick

static bool finger_down()
{
    for (lv_indev_t *i = lv_indev_get_next(nullptr); i; i = lv_indev_get_next(i))
        if (i->proc.state == LV_INDEV_STATE_PRESSED) return true;
    return false;
}

static void wifi_timer_cb(lv_timer_t *)
{
    wlan_tick();
    uint8_t ev = wlan_take_events();
    if (!s_tab) return;
    if (ev) s_dirty = true;
    static uint32_t last = 0;
    if (wlan_status() == WlanStatus::Connected && lv_tick_elaps(last) > 3000) {
        last = lv_tick_get();
        if (wlan_bars(wlan_rssi()) != s_shown_bars) s_dirty = true;
    }
    // The password just typed was refused: back to it, to fix the typo.
    if (s_ask_again && wlan_status() != WlanStatus::Connecting) {
        s_ask_again = false;
        if (wlan_error() == WlanError::WrongPassword && !s_root && !strcmp(wlan_ssid(), s_net)) {
            show(PG_PASS);
            lv_label_set_text(s_hint, "Wrong password, try again");
            lv_obj_set_style_text_color(s_hint, theme::bad(), 0);
            ui_sound_down();
        } else if (wlan_status() == WlanStatus::Connected) ui_sound_up();
    }
    if (s_dirty && !finger_down()) build_tab();
}

void ui_wifi_init()
{
    wlan_init();
    lv_timer_create(wifi_timer_cb, 50, nullptr);
}
