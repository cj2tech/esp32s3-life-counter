// Low battery warning: a small battery badge on the menu button from 15% down
// and a message at 15% and 5% (once each until charged again).
//
// The board has no "charging" signal, so charging is seen by the voltage: it
// jumps up when the cable goes in and drops when it comes out.
#include "ui.h"
#include "theme.h"
#include "../game/session.h"
#include "../hal/battery.h"
#include <string.h>

static constexpr int NUM_LEVELS = 2;
static const uint8_t LEVELS[NUM_LEVELS] = {15, 5};
static constexpr int      REARM_PCT = 10;       // a level can warn again after charging this far above it
static constexpr uint32_t SETTLE_S = 10;        // after power-on, before the first check
static constexpr int      JUMP_MV = 50;         // cable in / out
static constexpr int      JUMP_S = 5;           // seconds the jump has to last
static constexpr uint32_t QUIET_MS = 1500;      // never pop up under a tapping finger
static constexpr uint32_t FIRST_CLOSE_S = 8;    // the 15% message closes by itself

static uint32_t s_secs;
static uint32_t s_avg16;       // slow average of the voltage, x16 (rides out sound and Wi-Fi dips)
static uint32_t s_mark;        // lowest (on battery) or highest (charging) average so far
static int      s_jump;
static bool     s_charging;
static uint8_t  s_done;        // bit per level: already warned
static int      s_pending = -1;   // level waiting to be shown
static lv_obj_t *s_badge, *s_box;
static uint32_t s_box_secs;
static int      s_box_level;

static uint32_t avg_mv() { return s_avg16 / 16; }
static lv_color_t amber() { return lv_color_hex(0xF0A030); }
static lv_color_t red()   { return lv_color_hex(0xD92D20); }

// ---------------------------------------------------------------- message

static void box_close()
{
    if (!s_box) return;
    lv_obj_del_async(s_box);
    s_box = nullptr;
}

static void ok_cb(lv_event_t *) { ui_sound_click(); box_close(); }

static void box_show(int level, int pct)
{
    box_close();
    session_save_now();        // the message promises it
    s_box_level = level;
    s_box_secs = 0;
    const lv_color_t col = level == 0 ? amber() : red();

    // System layer: above an open menu or prompt, which stay as they are.
    s_box = lv_obj_create(lv_layer_sys());
    if (theme::scanlines()) lv_obj_move_to_index(s_box, 0);
    theme::plain(s_box);
    lv_obj_set_size(s_box, 320, 480);
    lv_obj_set_style_bg_color(s_box, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_box, LV_OPA_60, 0);
    lv_obj_add_flag(s_box, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *box = lv_obj_create(s_box);
    theme::plain(box);
    lv_obj_set_size(box, 270, LV_SIZE_CONTENT);
    lv_obj_center(box);
    lv_obj_set_style_bg_color(box, theme::surface(), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(box, theme::rad(16), 0);
    lv_obj_set_style_pad_all(box, 16, 0);
    lv_obj_set_style_border_color(box, col, 0);
    lv_obj_set_style_border_width(box, 3, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(box, 10, 0);

    // Battery drawing, filled to the level
    const int BW = 84, BH = 40, LINE = 3, GAP = 3;
    lv_obj_t *pic = lv_obj_create(box);
    theme::plain(pic);
    lv_obj_set_size(pic, BW + 6, BH);
    lv_obj_t *body = lv_obj_create(pic);
    theme::plain(body);
    lv_obj_set_size(body, BW, BH);
    lv_obj_set_style_border_width(body, LINE, 0);
    lv_obj_set_style_border_color(body, theme::text(), 0);
    lv_obj_set_style_radius(body, theme::rad(8), 0);
    lv_obj_t *tip = lv_obj_create(pic);
    theme::plain(tip);
    lv_obj_set_size(tip, 5, 16);
    lv_obj_align(tip, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(tip, theme::text(), 0);
    lv_obj_set_style_bg_opa(tip, LV_OPA_COVER, 0);
    lv_obj_t *fill = lv_obj_create(body);
    theme::plain(fill);
    lv_obj_set_size(fill, LV_MAX(5, (BW - 2 * (LINE + GAP)) * pct / 100), BH - 2 * (LINE + GAP));
    lv_obj_align(fill, LV_ALIGN_LEFT_MID, GAP, 0);
    lv_obj_set_style_bg_color(fill, col, 0);
    lv_obj_set_style_bg_opa(fill, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(fill, theme::rad(3), 0);

    lv_obj_t *t = theme::label(box, "", &lv_font_montserrat_24, theme::text());
    lv_label_set_text_fmt(t, "Battery at %d%%", pct);
    t = theme::label(box, level == 1 ? "Plug in now, or this device\nwill turn off.\nYour game is saved."
                                     : "Plug in soon.\nYour game is saved.",
                     &lv_font_montserrat_16, theme::text());
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(t, lv_pct(100));
    lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
    theme::button(box, "OK", lv_pct(100), 48, ok_cb, nullptr);
    ui_sound_down();
}

// ---------------------------------------------------------------- badge

// Top left of the menu button; the link dot has the top right.
static void badge_update(int pct)
{
    // Its look only steps back once the level is well clear, so it never flickers
    static int shown = 0;      // levels reached: 0 none, 1 = 15%, 2 = 5%
    int reached = 0;
    for (int i = 0; i < NUM_LEVELS; i++) if (pct <= LEVELS[i] + (shown > i ? 3 : 0)) reached = i + 1;
    shown = reached;
    const bool on = reached && !s_charging;
    if (!on) {
        if (s_badge) lv_obj_add_flag(s_badge, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if (!s_badge) {
        // Part of the game screen, so menus and panels cover it; gone when that is rebuilt
        s_badge = lv_obj_create(lv_scr_act());
        lv_obj_add_event_cb(s_badge, [](lv_event_t *) { s_badge = nullptr; }, LV_EVENT_DELETE, nullptr);
        theme::plain(s_badge);
        lv_obj_clear_flag(s_badge, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(s_badge, 30, 20);
        lv_obj_set_style_radius(s_badge, 6, 0);
        lv_obj_set_style_bg_opa(s_badge, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(s_badge, lv_color_black(), 0);
        lv_obj_set_style_border_width(s_badge, 2, 0);
        lv_obj_t *l = theme::label(s_badge, "", &lv_font_montserrat_16, lv_color_white());
        lv_obj_center(l);
    }
    const bool low = reached >= 2;
    const lv_color_t c = !low ? amber() : (s_secs & 1) ? lv_color_hex(0x4A0D0D) : red();   // almost empty: blinks
    if (lv_obj_get_style_bg_color(s_badge, 0).full != c.full) lv_obj_set_style_bg_color(s_badge, c, 0);
    lv_obj_t *l = lv_obj_get_child(s_badge, 0);
    const char *ic = low ? LV_SYMBOL_BATTERY_EMPTY : LV_SYMBOL_BATTERY_1;
    if (strcmp(lv_label_get_text(l), ic)) {
        lv_label_set_text(l, ic);
        lv_obj_set_style_text_color(l, low ? lv_color_white() : lv_color_black(), 0);
    }
    const lv_point_t m = ui_menu_button_pos();
    lv_obj_align(s_badge, LV_ALIGN_TOP_LEFT, m.x - 31, m.y - 28);
    lv_obj_clear_flag(s_badge, LV_OBJ_FLAG_HIDDEN);
}

// ---------------------------------------------------------------- once a second

// Cable in or out? The fresh voltage is compared with the lowest (highest)
// average since the last change; the jump has to last a few seconds.
static void check_cable(uint32_t mv)
{
    const uint32_t avg = avg_mv();
    if (s_charging) s_mark = LV_MAX(s_mark, avg);
    else            s_mark = LV_MIN(s_mark, avg);
    const bool usb = battery_usb_host();
    const bool jumped = s_charging ? !usb && mv + JUMP_MV <= s_mark : usb || mv >= s_mark + JUMP_MV;
    s_jump = jumped ? s_jump + 1 : 0;
    if (s_jump < JUMP_S && !(usb && !s_charging)) return;
    s_charging = !s_charging;
    s_jump = 0;
    s_avg16 = mv * 16;
    s_mark = mv;
}

static void tick_cb(lv_timer_t *)
{
    const uint32_t mv = battery_mv();
    s_secs++;
    if (s_secs <= SETTLE_S) {
        s_avg16 = mv * 16;
        s_mark = mv;
        return;
    }
    s_avg16 = s_avg16 - s_avg16 / 16 + mv;
    check_cable(mv);
    const int pct = battery_percent_of(avg_mv());

    for (int i = 0; i < NUM_LEVELS; i++) {
        const uint8_t bit = 1 << i;
        if (pct >= LEVELS[i] + REARM_PCT) s_done &= ~bit;
        else if (!s_charging && pct <= LEVELS[i] && !(s_done & bit)) {
            s_done |= bit;
            s_pending = i;     // several at once (switched on when low): only the last, most urgent
        }
    }
    if (s_charging) {
        s_pending = -1;
        box_close();
    }
    if (s_pending >= 0 && lv_disp_get_inactive_time(nullptr) >= QUIET_MS) {
        box_show(s_pending, pct);
        s_pending = -1;
    }
    if (s_box && s_box_level == 0 && ++s_box_secs > FIRST_CLOSE_S) box_close();
    badge_update(pct);
}

// The same steady reading the warnings use
int ui_battery_percent() { return s_secs ? battery_percent_of(avg_mv()) : battery_percent(); }

// One color per 10%: red up to 10%, yellow at 50%, green at 100% (user)
lv_color_t ui_battery_color(int pct)
{
    const lv_color_t yellow = lv_color_hex(0xF5C518);
    const int step = LV_CLAMP(1, (pct + 9) / 10, 10);     // 1..10
    if (step <= 5) return lv_color_mix(yellow, lv_color_hex(0xE0261C), (step - 1) * 255 / 4);
    return lv_color_mix(lv_color_hex(0x22A64F), yellow, (step - 5) * 255 / 5);
}

void ui_battery_badge() { if (s_secs > SETTLE_S) badge_update(battery_percent_of(avg_mv())); }

void ui_battery_init() { lv_timer_create(tick_cb, 1000, nullptr); }
