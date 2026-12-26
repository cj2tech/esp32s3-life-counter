// Menu > Settings > Update: the version, and updating it from
// GitHub or from another board. The same version can be installed again. Also the About page (Settings > Device).
// The work is done by net/update.cpp.
#include "ui.h"
#include "theme.h"
#include "../version.h"
#include "../net/update.h"
#include "../net/wlan.h"
#include "../net/link.h"
#include "../hal/battery.h"
#include <stdio.h>
#include <string.h>

static constexpr int MIN_BATTERY = 30;   // percent needed to install
static lv_obj_t *s_root, *s_body, *s_bar, *s_pct;
static int       s_shown = -1;           // what the page shows now (see page_state)
static lv_obj_t *s_tab;                 // the Update tab while the menu is open
enum Page : uint8_t { PG_HOME, PG_GITHUB, PG_GET, PG_SHARE, PG_ABOUT };
static Page      s_page = PG_HOME;
static lv_obj_t *s_title;
static const UpdatePeer *s_pick;        // the board whose code is being typed
static char      s_typed[5];
static lv_obj_t *s_digit[4], *s_hint;

static lv_obj_t *text(lv_obj_t *p, const char *t, const lv_font_t *f, lv_color_t c)
{
    lv_obj_t *l = theme::label(p, t, f, c);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, lv_pct(100));
    return l;
}

static lv_obj_t *centered(lv_obj_t *p, const char *t, const lv_font_t *f, lv_color_t c)
{
    lv_obj_t *l = text(p, t, f, c);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    return l;
}

static void gap(lv_obj_t *p, int h)
{
    lv_obj_t *g = lv_obj_create(p);
    theme::plain(g);
    lv_obj_set_size(g, 1, h);
}

static void spring(lv_obj_t *p)   // pushes what follows to the bottom
{
    lv_obj_t *g = lv_obj_create(p);
    theme::plain(g);
    lv_obj_set_width(g, 1);
    lv_obj_set_flex_grow(g, 1);
}

static bool online() { return wlan_status() == WlanStatus::Connected; }
static bool power_ok() { return battery_usb_host() || ui_battery_percent() >= MIN_BATTERY; }

static void build();
static void open_page();
static void close_page();
static void show(Page p)
{
    if (update_status() == UpdateStatus::Restarting) return;   // too late to leave
    update_leave();       // stops what the page before was doing
    s_page = p;
    s_pick = nullptr;
    if (p == PG_HOME) { close_page(); return; }
    if (!s_root) open_page();
    if (p == PG_SHARE) share_start();
    if (p == PG_GET) peers_search(true);
    static const char *const T[] = {"", "GitHub", "Get an update", "Share", "About"};
    lv_label_set_text(s_title, T[p]);
    build();
}
static void back_cb(lv_event_t *)
{
    ui_sound_click();
    UpdateStatus st = update_status();
    if (s_page != PG_GET || !s_pick || st == UpdateStatus::Downloading || st == UpdateStatus::Restarting) { show(PG_HOME); return; }
    show(PG_GET);          // from the code back to the list
}
static void page_cb(lv_event_t *e) { ui_sound_click(); show((Page)(uintptr_t)lv_event_get_user_data(e)); }
static void done_cb(lv_event_t *) { ui_sound_click(); show(PG_HOME); }
static void peer_cb(lv_event_t *e) { ui_sound_click(); s_pick = peers_pick((int)(uintptr_t)lv_event_get_user_data(e)); s_typed[0] = 0; build(); }
static void close_cb(lv_event_t *) { ui_sound_click(); ui_menu_close(); }
static void check_cb(lv_event_t *) { ui_sound_click(); update_check(); }
static void start_cb(lv_event_t *) { ui_sound_click(); update_start(); }
static void cancel_cb(lv_event_t *) { ui_sound_click(); update_cancel(); }
static void wifi_cb(lv_event_t *) { ui_sound_click(); ui_menu_open_wifi(); }

static lv_obj_t *big_icon(lv_obj_t *p, const char *sym, lv_color_t c)
{
    lv_obj_t *r = lv_obj_create(p);
    theme::plain(r);
    lv_obj_set_size(r, lv_pct(100), 62);
    lv_obj_center(theme::label(r, sym, &lv_font_montserrat_48, c));
    return r;
}

static lv_obj_t *action(lv_obj_t *p, const char *t, lv_event_cb_t cb, bool main)
{
    lv_obj_t *b = theme::button(p, t, lv_pct(100), 50, cb, nullptr);
    if (main) theme::set_fill(b, theme::go());
    return b;
}

static void line(lv_obj_t *p, const char *icon, const char *name, const char *sub, Page to)
{
    lv_obj_t *b = theme::button(p, nullptr, lv_pct(100), 58, page_cb, (void *)(uintptr_t)to);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_t *ic = theme::label(b, icon, &lv_font_montserrat_20, theme::accent());
    lv_obj_align(ic, LV_ALIGN_LEFT_MID, 12, 0);
    lv_obj_align(theme::label(b, name, &lv_font_montserrat_16, theme::text()), LV_ALIGN_LEFT_MID, 46, -11);
    lv_obj_align(theme::label(b, sub, &lv_font_montserrat_14, theme::text_dim()), LV_ALIGN_LEFT_MID, 46, 12);
    lv_obj_align(theme::label(b, LV_SYMBOL_RIGHT, &lv_font_montserrat_16, theme::text_dim()), LV_ALIGN_RIGHT_MID, -12, 0);
}

static void waiting(lv_obj_t *p, const char *t)
{
    lv_obj_t *r = lv_obj_create(p);
    theme::plain(r);
    lv_obj_set_size(r, lv_pct(100), 40);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, 10, 0);
    lv_obj_t *sp = lv_spinner_create(r, 1000, 60);
    lv_obj_set_size(sp, 24, 24);
    lv_obj_set_style_arc_width(sp, 3, 0);
    lv_obj_set_style_arc_width(sp, 3, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(sp, theme::surface_hi(), 0);
    lv_obj_set_style_arc_color(sp, theme::accent(), LV_PART_INDICATOR);
    theme::label(r, t, &lv_font_montserrat_16, theme::text_dim());
}

static void progress(lv_obj_t *p)
{
    s_bar = lv_bar_create(p);
    lv_obj_set_size(s_bar, lv_pct(100), 22);
    lv_obj_set_style_radius(s_bar, theme::rad(8), 0);
    lv_obj_set_style_radius(s_bar, theme::rad(8), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s_bar, theme::surface_hi(), 0);
    lv_obj_set_style_bg_opa(s_bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_bar, theme::accent(), LV_PART_INDICATOR);
    s_pct = centered(p, "", &lv_font_montserrat_20, theme::text());
}

static void build_home()
{
    lv_obj_t *s_body = s_tab;
    gap(s_body, 0);
    centered(s_body, "Version " APP_VERSION, &lv_font_montserrat_24, theme::text());
    gap(s_body, 6);
    line(s_body, LV_SYMBOL_DOWNLOAD, "Update from GitHub", "Needs Wi-Fi", PG_GITHUB);
    line(s_body, LV_SYMBOL_LOOP, "Get from another board", "No Wi-Fi needed", PG_GET);
    line(s_body, LV_SYMBOL_UPLOAD, "Share with another board", "No Wi-Fi needed", PG_SHARE);
}

// The credit has to stay visible in versions made from this one (NOTICE.md).
static void build_about()
{
    gap(s_body, 14);
    centered(s_body, APP_NAME, &lv_font_montserrat_24, theme::text());
    centered(s_body, "by " APP_AUTHOR, &lv_font_montserrat_20, theme::light() ? theme::text() : theme::accent());
    centered(s_body, "Version " APP_VERSION, &lv_font_montserrat_16, theme::text_dim());
    gap(s_body, 14);
    centered(s_body, "Free software under the\nGNU GPL 3.0, without warranty.", &lv_font_montserrat_16, theme::text());
    gap(s_body, 6);
    centered(s_body, "SOURCE CODE", &lv_font_montserrat_14, theme::text_dim());
    centered(s_body, "github.com/cj2tech/\nsignetboard-tcg-life-counter", &lv_font_montserrat_18, theme::text());
    spring(s_body);
    centered(s_body, "Unofficial Fan Content permitted under the Fan Content Policy. Not approved/endorsed by Wizards. "
                     "Portions of the materials used are property of Wizards of the Coast. (c) Wizards of the Coast LLC.",
             &lv_font_montserrat_12, theme::text_dim());
}

// The code on one line and at the same height in every theme: their digits
// differ a lot in width, so wide ones get the next smaller size.
static void code_digits(lv_obj_t *p, const char *code)
{
    const lv_font_t *f = theme::num_font(96);
    int widest = 0;
    for (char c = '0'; c <= '9'; c++) widest = LV_MAX(widest, lv_font_get_glyph_width(f, c, 0));
    if (widest * 4 > 292) f = theme::num_font(64);
    lv_obj_t *box = lv_obj_create(p);
    theme::plain(box);
    lv_obj_set_size(box, lv_pct(100), 76);
    lv_obj_t *l = theme::label(box, code, f, theme::light() ? theme::text() : theme::accent());
    lv_font_glyph_dsc_t d;
    int y = 0;
    if (lv_font_get_glyph_dsc(f, &d, '0', 0)) y = (76 - d.box_h) / 2 - (f->line_height - f->base_line - d.ofs_y - d.box_h);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
}

static void build_share()
{
    char buf[160];
    switch (share_status()) {
    case ShareStatus::Sending:
        gap(s_body, 40);
        centered(s_body, "Sending " APP_VERSION, &lv_font_montserrat_24, theme::text());
        gap(s_body, 10);
        progress(s_body);
        gap(s_body, 10);
        centered(s_body, "Keep both boards on and close together.", &lv_font_montserrat_16, theme::text_dim());
        spring(s_body);
        action(s_body, "Cancel", done_cb, false);
        break;
    case ShareStatus::Sent:
        gap(s_body, 40);
        big_icon(s_body, LV_SYMBOL_OK, theme::good());
        centered(s_body, "Sent", &lv_font_montserrat_24, theme::text());
        centered(s_body, "The other board restarts by itself.", &lv_font_montserrat_16, theme::text_dim());
        spring(s_body);
        action(s_body, "Done", done_cb, false);
        break;
    case ShareStatus::Failed:
        gap(s_body, 40);
        big_icon(s_body, LV_SYMBOL_WARNING, theme::bad());
        centered(s_body, "Sharing stopped", &lv_font_montserrat_24, theme::text());
        centered(s_body, "Neither board was changed.", &lv_font_montserrat_16, theme::text_dim());
        spring(s_body);
        action(s_body, "Done", done_cb, false);
        break;
    default:
        gap(s_body, 6);
        centered(s_body, "Sharing version " APP_VERSION, &lv_font_montserrat_16, theme::text_dim());
        gap(s_body, 0);
        code_digits(s_body, share_code());
        gap(s_body, 0);
        snprintf(buf, sizeof buf, "On the other board, open Settings > Update, tap \"Get from another board\", pick \"%s\"\nand type this code.", share_name());
        centered(s_body, buf, &lv_font_montserrat_16, theme::text());
        gap(s_body, 6);
        waiting(s_body, "Waiting for a board...");
        spring(s_body);
        action(s_body, "Stop sharing", done_cb, false);
    }
}

static void build_get()
{
    text(s_body, "On the board with the version you want, open Settings > Update and tap \"Share with another board\".",
         &lv_font_montserrat_16, theme::text_dim());
    gap(s_body, 2);
    if (peers_count()) text(s_body, "BOARDS FOUND", &lv_font_montserrat_14, theme::text_dim());
    char buf[48];
    for (int i = 0; i < peers_count(); i++) {
        const UpdatePeer *q = peers_get(i);
        lv_obj_t *b = theme::button(s_body, nullptr, lv_pct(100), 66, peer_cb, (void *)(uintptr_t)i);
        lv_obj_set_style_pad_all(b, 0, 0);
        lv_obj_align(theme::label(b, q->name, &lv_font_montserrat_20, theme::text()), LV_ALIGN_LEFT_MID, 14, -12);
        snprintf(buf, sizeof buf, "%s  " LV_SYMBOL_BULLET "  %s", q->version, q->cmp > 0 ? "newer" : q->cmp == 0 ? "same as yours" : "older than yours");
        lv_obj_align(theme::label(b, buf, &lv_font_montserrat_14, q->cmp > 0 ? theme::good() : theme::text_dim()), LV_ALIGN_LEFT_MID, 14, 14);
        lv_obj_align(theme::label(b, LV_SYMBOL_RIGHT, &lv_font_montserrat_16, theme::text_dim()), LV_ALIGN_RIGHT_MID, -12, 0);
        if (q->cmp < 0 || !power_ok()) lv_obj_add_state(b, LV_STATE_DISABLED);
    }
    if (!power_ok()) {
        snprintf(buf, sizeof buf, "Charge the battery to %d%% first.", MIN_BATTERY);
        text(s_body, buf, &lv_font_montserrat_16, theme::bad());
    }
    waiting(s_body, "Looking for boards...");
    spring(s_body);
    text(s_body, "You have version " APP_VERSION ".", &lv_font_montserrat_14, theme::text_dim());
}

static void show_typed()
{
    int n = (int)strlen(s_typed);
    for (int i = 0; i < 4; i++) {
        char t[2] = {i < n ? s_typed[i] : (char)0, 0};
        lv_label_set_text(lv_obj_get_child(s_digit[i], 0), t);
        lv_obj_set_style_border_color(s_digit[i], i == n ? theme::accent() : theme::text_dim(), 0);
    }
}

static void digit_cb(lv_event_t *e)
{
    ui_sound_click();
    int k = (int)(intptr_t)lv_event_get_user_data(e), n = (int)strlen(s_typed);
    lv_label_set_text(s_hint, "");
    if (k < 0) { if (n) s_typed[n - 1] = 0; }
    else if (n < 4) { s_typed[n] = (char)('0' + k); s_typed[n + 1] = 0; }
    show_typed();
    if (k >= 0 && n == 3) update_from_peer(s_typed);
}

// The code from the sharing board's screen; the 4th digit sends it.
static void build_code()
{
    char buf[64];
    snprintf(buf, sizeof buf, "Type the code shown on\n%s", s_pick->name);
    centered(s_body, buf, &lv_font_montserrat_18, theme::text());
    lv_obj_t *r = lv_obj_create(s_body);
    theme::plain(r);
    lv_obj_set_size(r, lv_pct(100), 62);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, 10, 0);
    for (lv_obj_t *&d : s_digit) {
        d = lv_obj_create(r);
        theme::plain(d);
        lv_obj_set_size(d, 48, 58);
        lv_obj_set_style_radius(d, theme::rad(8), 0);
        lv_obj_set_style_border_width(d, 2, 0);
        lv_obj_center(theme::label(d, "", &lv_font_montserrat_32, theme::text()));
    }
    bool wrong = update_status() == UpdateStatus::WrongCode;
    s_typed[0] = 0;
    if (wrong) ui_sound_down();
    s_hint = centered(s_body, wrong ? "Wrong code, try again" : "", &lv_font_montserrat_16, theme::bad());
    show_typed();
    static const int8_t KEYS[4][3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}, {-2, 0, -1}};
    for (auto &row : KEYS) {
        lv_obj_t *q = lv_obj_create(s_body);
        theme::plain(q);
        lv_obj_set_size(q, lv_pct(100), 54);
        for (int i = 0; i < 3; i++) {
            if (row[i] == -2) continue;
            char t[4] = {(char)('0' + row[i]), 0};
            lv_obj_t *b = theme::button(q, row[i] < 0 ? LV_SYMBOL_BACKSPACE : t, 92, 54, digit_cb, (void *)(intptr_t)row[i]);
            lv_obj_set_style_text_font(lv_obj_get_child(b, 0), &lv_font_montserrat_24, 0);
            lv_obj_set_pos(b, i * 100, 0);
        }
    }
}

static void build()
{
    s_bar = s_pct = nullptr;
    lv_obj_clean(s_body);
    lv_obj_scroll_to_y(s_body, 0, LV_ANIM_OFF);
    char buf[64];
    bool working = update_status() == UpdateStatus::Downloading || update_status() == UpdateStatus::Restarting ||
                   update_status() == UpdateStatus::Failed;
    if (s_page == PG_ABOUT) { build_about(); return; }
    if (s_page == PG_SHARE) { build_share(); return; }
    if (s_page == PG_GET && update_status() == UpdateStatus::Connecting) {
        gap(s_body, 60);
        waiting(s_body, "Checking the code...");
        spring(s_body);
        action(s_body, "Cancel", cancel_cb, false);
        return;
    }
    if (s_page == PG_GET && !working) { if (s_pick) build_code(); else build_get(); return; }
    UpdateStatus st = update_status();
    bool busy = st == UpdateStatus::Downloading || st == UpdateStatus::Restarting;

    if (!online() && !busy && s_page == PG_GITHUB) {
        gap(s_body, 30);
        big_icon(s_body, LV_SYMBOL_WIFI, theme::text_dim());
        centered(s_body, "No Wi-Fi", &lv_font_montserrat_24, theme::text());
        centered(s_body, "Connect to a network to look for updates.", &lv_font_montserrat_16, theme::text_dim());
        gap(s_body, 8);
        action(s_body, "Wi-Fi settings", wifi_cb, false);
        return;
    }
    switch (st) {
    default:
    case UpdateStatus::Checking: {
        gap(s_body, 60);
        lv_obj_t *r = lv_obj_create(s_body);
        theme::plain(r);
        lv_obj_set_size(r, lv_pct(100), 60);
        lv_obj_t *sp = lv_spinner_create(r, 1000, 60);
        lv_obj_set_size(sp, 52, 52);
        lv_obj_center(sp);
        lv_obj_set_style_arc_width(sp, 5, 0);
        lv_obj_set_style_arc_width(sp, 5, LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(sp, theme::surface_hi(), 0);
        lv_obj_set_style_arc_color(sp, theme::accent(), LV_PART_INDICATOR);
        centered(s_body, "Looking for updates...", &lv_font_montserrat_18, theme::text());
        break;
    }
    case UpdateStatus::UpToDate:
        gap(s_body, 30);
        big_icon(s_body, LV_SYMBOL_OK, theme::good());
        centered(s_body, "Up to date", &lv_font_montserrat_24, theme::text());
        centered(s_body, "Version " APP_VERSION, &lv_font_montserrat_16, theme::text_dim());
        gap(s_body, 8);
        action(s_body, "Check again", check_cb, false);
        if (update_can_reinstall()) {
            lv_obj_t *b = action(s_body, "Reinstall " APP_VERSION, start_cb, false);
            if (!power_ok()) {
                lv_obj_add_state(b, LV_STATE_DISABLED);
                snprintf(buf, sizeof buf, "To reinstall, charge the battery to %d%% first.", MIN_BATTERY);
                centered(s_body, buf, &lv_font_montserrat_14, theme::text_dim());
            }
        }
        break;
    case UpdateStatus::Available: {
        snprintf(buf, sizeof buf, "Version %s", update_version());
        text(s_body, buf, &lv_font_montserrat_24, theme::text());
        uint32_t mb10 = (update_size() + 52429) / 104858;
        snprintf(buf, sizeof buf, "You have " APP_VERSION "  " LV_SYMBOL_BULLET "  %u.%u MB", (unsigned)(mb10 / 10), (unsigned)(mb10 % 10));
        text(s_body, buf, &lv_font_montserrat_14, theme::text_dim());
        gap(s_body, 2);
        text(s_body, "WHAT'S NEW", &lv_font_montserrat_14, theme::text_dim());
        lv_obj_t *n = lv_obj_create(s_body);   // scrolls when the list is long
        theme::plain(n);
        lv_obj_set_width(n, lv_pct(100));
        lv_obj_set_flex_grow(n, 1);
        lv_obj_add_flag(n, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_pad_right(n, 8, 0);
        theme::scroll_page(n);
        lv_obj_set_flex_flow(n, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(n, 6, 0);
        char line[120];
        for (const char *c = update_notes(); *c;) {
            int len = (int)strcspn(c, "\n");
            snprintf(line, sizeof line, LV_SYMBOL_BULLET " %.*s", LV_MIN(len, 110), c);
            text(n, line, &lv_font_montserrat_16, theme::text());
            c += len;
            if (*c) c++;
        }
        if (link_status() != LinkStatus::Off)
            text(s_body, "Update every linked board, so they can still play together.", &lv_font_montserrat_14, theme::text_dim());
        bool ok = power_ok();
        if (!ok) {
            snprintf(buf, sizeof buf, "Charge the battery to %d%% first.", MIN_BATTERY);
            text(s_body, buf, &lv_font_montserrat_16, theme::bad());
        }
        lv_obj_t *b = action(s_body, "Update now", start_cb, true);
        if (!ok) lv_obj_add_state(b, LV_STATE_DISABLED);
        break;
    }
    case UpdateStatus::Downloading: {
        gap(s_body, 40);
        snprintf(buf, sizeof buf, "Installing %s", update_version());
        centered(s_body, buf, &lv_font_montserrat_24, theme::text());
        gap(s_body, 10);
        progress(s_body);
        gap(s_body, 10);
        centered(s_body, "Keep the board on. It restarts by itself, and your game is saved.", &lv_font_montserrat_16, theme::text_dim());
        spring(s_body);
        action(s_body, "Cancel", cancel_cb, false);
        break;
    }
    case UpdateStatus::Restarting:
        gap(s_body, 60);
        big_icon(s_body, LV_SYMBOL_OK, theme::good());
        centered(s_body, "Installed", &lv_font_montserrat_24, theme::text());
        centered(s_body, "Restarting...", &lv_font_montserrat_16, theme::text_dim());
        break;
    case UpdateStatus::CheckFailed:
    case UpdateStatus::Failed: {
        bool inst = st == UpdateStatus::Failed;
        gap(s_body, 30);
        big_icon(s_body, LV_SYMBOL_WARNING, theme::bad());
        centered(s_body, inst ? "Update failed" : "Couldn't check", &lv_font_montserrat_24, theme::text());
        centered(s_body, inst ? "Nothing was changed. You still have version " APP_VERSION "."
                              : update_none_published() ? "GitHub has no update to download yet."
                              : "GitHub could not be reached. Check your internet connection.",
                 &lv_font_montserrat_16, theme::text_dim());
        gap(s_body, 8);
        action(s_body, "Try again", inst ? start_cb : check_cb, false);
        break;
    }
    }
}

static int page_state()
{
    int peers = 0;
    for (int i = 0; i < peers_count(); i++) for (const char *c = peers_get(i)->name; *c; c++) peers = peers * 7 + *c;
    if (s_pick) peers = 0;    // typing: leave the page alone
    return (int)update_status() | (online() ? 0x100 : 0) | (power_ok() ? 0x200 : 0) | (link_status() != LinkStatus::Off ? 0x400 : 0) |
           ((int)share_status() << 11) | ((s_pick ? 0 : peers_count()) << 14) | ((peers & 0xFFF) << 17);
}

static void tick_cb(lv_timer_t *)
{
    update_tick();
    if (!s_root) return;
    if (s_page == PG_GITHUB && online() && update_status() == UpdateStatus::Idle) update_check();
    int now = page_state();
    if (now != s_shown) { s_shown = now; build(); }
    if (s_bar) {
        int p = s_page == PG_SHARE ? share_percent() : update_percent();
        lv_bar_set_value(s_bar, p, LV_ANIM_OFF);
        char t[8];
        snprintf(t, sizeof t, "%d%%", p);
        if (strcmp(t, lv_label_get_text(s_pct))) lv_label_set_text(s_pct, t);
    }
}

static void open_page()
{
    s_root = lv_obj_create(lv_layer_top());
    theme::plain(s_root);
    lv_obj_set_size(s_root, 320, 480);
    lv_obj_set_style_bg_color(s_root, theme::surface(), 0);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_COVER, 0);
    lv_obj_add_flag(s_root, LV_OBJ_FLAG_CLICKABLE);
    theme::trim(s_root);
    theme::no_gloss(s_root);
    lv_obj_t *b = theme::button(s_root, LV_SYMBOL_LEFT, 52, 38, back_cb, nullptr);
    lv_obj_set_pos(b, 6, 5);
    s_title = theme::label(s_root, "", &lv_font_montserrat_20, theme::text());
    lv_obj_align(s_title, LV_ALIGN_TOP_MID, 0, 12);
    lv_obj_t *x = theme::button(s_root, LV_SYMBOL_CLOSE, 52, 38, close_cb, nullptr);
    lv_obj_align(x, LV_ALIGN_TOP_RIGHT, -6, 5);
    s_body = lv_obj_create(s_root);
    theme::plain(s_body);
    lv_obj_set_size(s_body, 320, 432);
    lv_obj_set_pos(s_body, 0, 48);
    lv_obj_set_style_pad_all(s_body, 14, 0);
    lv_obj_set_style_pad_row(s_body, 8, 0);
    lv_obj_set_flex_flow(s_body, LV_FLEX_FLOW_COLUMN);
    s_shown = page_state();
}

static void close_page()
{
    if (!s_root) return;
    lv_obj_del(s_root);
    s_root = s_body = s_bar = s_pct = nullptr;
}

void ui_update_close() { if (s_root) show(PG_HOME); }   // also stops sharing or searching

void ui_about_open() { show(PG_ABOUT); }

void ui_update_build_tab(lv_obj_t *tab)
{
    static bool timer = false;
    if (!timer) { lv_timer_create(tick_cb, 100, nullptr); timer = true; }
    s_tab = tab;
    build_home();
}

void ui_update_tab_gone() { s_tab = nullptr; }
