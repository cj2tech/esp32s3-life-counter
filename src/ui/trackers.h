#pragma once
// How each tracker looks: icon, name and color. Shared by the player panel,
// the tile badges and the history list.
#include <lvgl.h>
#include "../game/game.h"

struct TrackerInfo {
    game::Stat  stat;
    const char *name;      // panel / history
    uint32_t    color;
    int8_t      step;      // amount per tap (commander tax goes up by 2)
};

// Monarch, initiative, then the counters in Stat order.
constexpr int NUM_TRACKERS = 2 + game::NUM_COUNTERS;
const TrackerInfo &tracker(int i);
const TrackerInfo *tracker_for(game::Stat st);   // nullptr for life/poison/cmd dmg

// First color of a counter's icon.
lv_color_t counter_color(game::Stat st);

// The icon of a counter (poison, commander damage, rad ... speed), the monarch
// or the initiative, in one or two colors. px: 16 or 24 (the initiative also
// 17, 18 and 20). solid: all in `color`, for colored boxes.
lv_obj_t *counter_icon(lv_obj_t *parent, game::Stat st, int px, lv_color_t color, bool solid = false);
