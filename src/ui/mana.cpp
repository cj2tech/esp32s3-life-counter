// Menu tab Mana: one shared floating mana pool (W U B R G and colorless).
// The small + button on a color adds one, tapping the tile spends one;
// holding either steps by 5 and repeats, like the life totals. Reset empties the pool.
// The pool lives in RAM only: floating mana never outlasts a step anyway.
#include "ui.h"
#include "theme.h"
#include <stdio.h>

LV_FONT_DECLARE(font_mana_44);

namespace {

constexpr int NUM = 6, MAX_MANA = 99, HOLD_STEP = 5;   // same hold step as life

struct Color {
    const char *glyph;   // Mana font symbol
    uint32_t    bg;      // tile color
    bool        dark;    // dark text on a light tile
};
const Color COLORS[NUM] = {
    {"\xEE\x98\x80", 0xE8C25A, true},    // W sun
    {"\xEE\x98\x81", 0x1F6FCC, false},   // U drop
    {"\xEE\x98\x82", 0x3A3836, false},   // B skull
    {"\xEE\x98\x83", 0xD43A34, false},   // R fire
    {"\xEE\x98\x84", 0x2E9B48, false},   // G tree
    {"\xEE\xA4\x84", 0xA8A5A0, true},    // C diamond
};

uint8_t   s_pool[NUM];
lv_obj_t *s_count[NUM], *s_plus[NUM], *s_total;

void refresh()
{
    int total = 0;
    for (int i = 0; i < NUM; i++) {
        total += s_pool[i];
        if (!s_count[i]) continue;
        lv_label_set_text_fmt(s_count[i], "%d", s_pool[i]);
        lv_obj_set_style_text_opa(s_count[i], s_pool[i] ? LV_OPA_COVER : LV_OPA_50, 0);
        lv_obj_set_style_opa(s_plus[i], s_pool[i] < MAX_MANA ? LV_OPA_COVER : LV_OPA_40, 0);
    }
    if (s_total) lv_label_set_text_fmt(s_total, "Pool: %d mana", total);
}

void change(int i, int delta)
{
    int v = s_pool[i] + delta;
    v = v < 0 ? 0 : v > MAX_MANA ? MAX_MANA : v;
    if (v == s_pool[i]) return;
    if (v > s_pool[i]) ui_sound_up(); else ui_sound_down();
    s_pool[i] = (uint8_t)v;
    refresh();
}

// Tap = 1, hold = 5 and again every repeat. user_data: color index, bit 7 set = add.
void step_cb(lv_event_t *e)
{
    uintptr_t u = (uintptr_t)lv_event_get_user_data(e);
    int i = (int)(u & 0x7F), sign = (u & 0x80) ? 1 : -1;
    switch (lv_event_get_code(e)) {
    case LV_EVENT_SHORT_CLICKED:       change(i, sign); break;
    case LV_EVENT_LONG_PRESSED:
    case LV_EVENT_LONG_PRESSED_REPEAT: change(i, sign * HOLD_STEP); break;
    default: break;
    }
}

void add_steps(lv_obj_t *obj, uintptr_t u)
{
    lv_obj_add_event_cb(obj, step_cb, LV_EVENT_SHORT_CLICKED, (void *)u);
    lv_obj_add_event_cb(obj, step_cb, LV_EVENT_LONG_PRESSED, (void *)u);
    lv_obj_add_event_cb(obj, step_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *)u);
}

void reset_cb(lv_event_t *)
{
    ui_sound_click();
    for (int i = 0; i < NUM; i++) s_pool[i] = 0;
    refresh();
}

void count_deleted_cb(lv_event_t *e)
{
    int i = (int)(uintptr_t)lv_event_get_user_data(e);
    s_count[i] = s_plus[i] = nullptr;
}

}  // namespace

void ui_mana_build(lv_obj_t *tab)
{
    lv_obj_t *grid = lv_obj_create(tab);
    theme::plain(grid);
    lv_obj_set_width(grid, lv_pct(100));
    lv_obj_set_flex_grow(grid, 1);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_gap(grid, 8, 0);

    for (int i = 0; i < NUM; i++) {
        const Color &c = COLORS[i];
        lv_color_t fg = c.dark ? lv_color_hex(0x161616) : lv_color_white();

        lv_obj_t *t = theme::button(grid, nullptr, 146, 96, nullptr, nullptr);
        add_steps(t, (uintptr_t)i);
        // Black mana has no glow on black: outline it in gray
        theme::fill(t, theme::outline() && i == 2 && !theme::mono() ? lv_color_hex(0x9A9A9A) : lv_color_hex(c.bg));
        if (theme::outline()) fg = i == 2 && !theme::mono() ? lv_color_hex(0xC8C8C8) : theme::glow(lv_color_hex(c.bg));
        lv_color_t nfg = theme::outline() ? theme::num_color(lv_color_hex(i == 2 ? 0xC8C8C8 : c.bg)) : fg;   // count color
        lv_obj_set_style_radius(t, theme::rad(12), 0);
        lv_obj_set_style_pad_all(t, 0, 0);

        lv_obj_t *sym = theme::label(t, c.glyph, &font_mana_44, fg);
        lv_obj_align(sym, LV_ALIGN_LEFT_MID, 14, 0);

        s_count[i] = theme::label(t, "0", theme::num_font(40), nfg);
        lv_obj_align(s_count[i], LV_ALIGN_RIGHT_MID, -14, -14);
        lv_obj_add_event_cb(s_count[i], count_deleted_cb, LV_EVENT_DELETE, (void *)(uintptr_t)i);

        // Add one: small dark button in the corner (its own tap never reaches the tile)
        lv_obj_t *m = theme::button(t, LV_SYMBOL_PLUS, 50, 30, nullptr, nullptr);
        add_steps(m, (uintptr_t)i | 0x80);
        lv_obj_set_style_bg_color(m, theme::outline() ? fg : lv_color_black(), 0);
        lv_obj_set_style_bg_opa(m, theme::outline() ? LV_OPA_30 : LV_OPA_40, 0);
        lv_obj_set_style_bg_opa(m, LV_OPA_60, LV_STATE_PRESSED);
        lv_obj_set_style_text_color(lv_obj_get_child(m, 0), theme::outline() ? theme::text() : lv_color_white(), 0);
        lv_obj_align(m, LV_ALIGN_BOTTOM_RIGHT, -8, -8);
        s_plus[i] = m;
    }

    lv_obj_t *row = lv_obj_create(tab);
    theme::plain(row);
    lv_obj_set_size(row, lv_pct(100), 48);
    s_total = theme::label(row, "", &lv_font_montserrat_18, theme::text_dim());
    lv_obj_align(s_total, LV_ALIGN_LEFT_MID, 4, 0);
    lv_obj_t *rb = theme::button(row, "Reset", 130, 46, reset_cb, nullptr);
    lv_obj_set_style_text_font(lv_obj_get_child(rb, 0), &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(rb, 0), theme::bad(), 0);
    lv_obj_align(rb, LV_ALIGN_RIGHT_MID, 0, 0);
    refresh();
}

void ui_mana_close() { s_total = nullptr; }
