#include "trackers.h"
#include "theme.h"

using game::Stat;

static const TrackerInfo TRACKERS[NUM_TRACKERS] = {
    {Stat::Monarch,    "Monarch",    0xF5C542, 1},
    {Stat::Initiative, "Initiative", 0xC9A0FF, 1},
    {Stat::Rad,        "Rad",        0xD4E157, 1},
    {Stat::Energy,     "Energy",     0xFFD23F, 1},
    {Stat::Experience, "Experience", 0x7FD1FF, 1},
    {Stat::Ticket,     "Tickets",    0xFF9F6B, 1},
    {Stat::CmdTax,     "CMD Tax",   0xE0B84C, 2},
    {Stat::Storm,      "Storm",      0x8FA8FF, 1},
    {Stat::Clue,       "Clues",      0xB0BEC5, 1},
    {Stat::Food,       "Food",       0xE59866, 1},
    {Stat::Treasure,   "Treasure",   0x5EEAD4, 1},
    {Stat::Speed,      "Speed",      0xFF6B6B, 1},
};

const TrackerInfo &tracker(int i) { return TRACKERS[i]; }

const TrackerInfo *tracker_for(Stat st)
{
    for (const TrackerInfo &t : TRACKERS)
        if (t.stat == st) return &t;
    return nullptr;
}

// font_counters_* has the first color of each icon at U+E700 + n and the second
// at U+E710 + n; both glyphs are equally wide, so they go on top of each other.
lv_color_t counter_color(Stat st)
{
    switch (st) {
    case Stat::Energy:     return lv_color_hex(0xF2B233);   // gold, with a black bolt
    case Stat::Treasure:   return lv_color_hex(0xB8743A);   // brown chest, gold bands
    case Stat::Initiative: return lv_color_hex(theme::light() ? 0x7A838F : 0xE3E7ED);   // light gray stone (darker on white), brown door
    default: break;
    }
    const TrackerInfo *t = tracker_for(st);
    return t ? lv_color_hex(t->color) : lv_color_white();
}

lv_obj_t *counter_icon(lv_obj_t *parent, Stat st, int px, lv_color_t color, bool solid)
{
    static const uint32_t SECOND[] = {   // 0 = one color
        0,        // poison
        0x8295AD, // commander damage: outer shields
        0,        // rad
        0x000008, // energy: bolt (black)
        0x2F63B8, // experience: panels
        0,        // tickets
        0xA8702A, // commander tax: coin edges
        0xFFE066, // storm: bolt
        0x4FB3E8, // clues: lens
        0xF5E6C8, // food: bone
        0xFFC94A, // treasure: bands and lock
        0xF5F5F5, // speed: needle
        0,        // monarch
        0xA8662E, // initiative: door
    };
    const int n = st == Stat::Poison ? 0 : st == Stat::CmdDmg ? 1 : st == Stat::Monarch ? 12 : st == Stat::Initiative ? 13
                                         : 2 + (int)st - game::FIRST_COUNTER;
    const lv_font_t *f = px == 24 ? &font_counters_24 : px == 20 ? &font_counters_20 : px == 18 ? &font_counters_18 : px == 17 ? &font_counters_17 : &font_counters_16;
    char txt[4] = {(char)0xEE, (char)0x9C, (char)(0x80 + n), 0};
    lv_obj_t *l = theme::label(parent, txt, f, color);
    if (SECOND[n]) {
        txt[2] = (char)(0x90 + n);
        lv_obj_set_pos(theme::label(l, txt, f, solid ? color : lv_color_hex(SECOND[n])), 0, 0);
    }
    return l;
}
