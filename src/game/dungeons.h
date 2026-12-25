#pragma once
// The four venture dungeons: rooms, effects and which rooms lead where.
// Plain data shared by the game rules (legal moves) and the UI.
#include <stdint.h>

namespace game {

struct DungeonRoom {
    const char *name;
    const char *effect;
    uint8_t     level;      // 0 = top room
    int8_t      next[2];    // rooms you can venture into from here (-1 = none)
    uint8_t     cx;         // map position: center in twelfths of the width, like the card layout
};

struct Dungeon {
    const char        *name;
    uint8_t            num_rooms;
    uint8_t            levels;
    uint8_t            cols;          // most rooms side by side on one level (map box width)
    const DungeonRoom *rooms;
};

enum : uint8_t { DUNGEON_NONE = 0, DUNGEON_LOST_MINE = 1, DUNGEON_MAD_MAGE = 2, DUNGEON_TOMB = 3, DUNGEON_UNDERCITY = 4 };
constexpr int NUM_DUNGEONS = 4;

// Player::dungeon packs where a player is: dungeon (1..4) in the high nibble,
// room index in the low nibble. 0 = not in a dungeon.
inline uint8_t dungeon_pack(int d, int room) { return d ? (uint8_t)((d << 4) | (room & 0x0F)) : 0; }
inline int dungeon_of(uint8_t packed) { return packed >> 4; }
inline int room_of(uint8_t packed) { return packed & 0x0F; }

const Dungeon *dungeon(int d);                       // 1..4, nullptr otherwise
const DungeonRoom *dungeon_room(uint8_t packed);     // nullptr if not in a dungeon
bool dungeon_is_last(uint8_t packed);                // in the final room
bool dungeon_can_move(uint8_t from, uint8_t to);     // legal venture step (from 0: entering)

}  // namespace game
