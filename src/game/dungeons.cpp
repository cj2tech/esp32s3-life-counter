#include "dungeons.h"

namespace game {

static const DungeonRoom LOST_MINE[] = {
    {"Cave Entrance",       "Scry 1.", 0, {1, 2}, 6},
    {"Goblin Lair",         "Create a 1/1 red Goblin creature token.", 1, {3, 4}, 3},
    {"Mine Tunnels",        "Create a Treasure token.", 1, {4, 5}, 9},
    {"Storeroom",           "Put a +1/+1 counter on target creature.", 2, {6, -1}, 2},
    {"Dark Pool",           "Each opponent loses 1 life and you gain 1 life.", 2, {6, -1}, 6},
    {"Fungi Cavern",        "Target creature gets -4/-0 until your next turn.", 2, {6, -1}, 10},
    {"Temple of Dumathoin", "Draw a card.", 3, {-1, -1}, 6},
};

static const DungeonRoom MAD_MAGE[] = {
    {"Yawning Portal",      "You gain 1 life.", 0, {1, -1}, 6},
    {"Dungeon Level",       "Scry 1.", 1, {2, 3}, 6},
    {"Goblin Bazaar",       "Create a Treasure token.", 2, {4, -1}, 3},
    {"Twisted Caverns",     "Target creature can't attack until your next turn.", 2, {4, -1}, 9},
    {"Lost Level",          "Scry 2.", 3, {5, 6}, 6},
    {"Runestone Caverns",   "Exile the top two cards of your library. You may play them.", 4, {7, -1}, 3},
    {"Muiral's Graveyard",  "Create two 1/1 black Skeleton creature tokens.", 4, {7, -1}, 9},
    {"Deep Mines",          "Scry 3.", 5, {8, -1}, 6},
    {"Mad Wizard's Lair",   "Draw three cards and reveal them. You may cast one of them without paying its mana cost.", 6, {-1, -1}, 6},
};

static const DungeonRoom TOMB[] = {
    {"Trapped Entry",       "Each player loses 1 life.", 0, {1, 2}, 6},
    {"Veils of Fear",       "Each player loses 2 life unless they discard a card.", 1, {3, -1}, 3},
    {"Oubliette",           "Discard a card and sacrifice an artifact, a creature, and a land.", 1, {4, -1}, 9},
    {"Sandfall Cell",       "Each player loses 2 life unless they sacrifice an artifact, a creature, or a land.", 2, {4, -1}, 3},
    {"Cradle of the Death God", "Create a 4/4 black God Horror creature token with deathtouch.", 3, {-1, -1}, 6},
};

static const DungeonRoom UNDERCITY[] = {
    {"Secret Entrance",     "Search your library for a basic land card, reveal it, put it into your hand, then shuffle.", 0, {1, 2}, 6},
    {"Forge",               "Put two +1/+1 counters on target creature.", 1, {3, 4}, 3},
    {"Lost Well",           "Scry 2.", 1, {4, 5}, 9},
    {"Trap!",               "Target player loses 5 life.", 2, {6, -1}, 2},
    {"Arena",               "Goad target creature.", 2, {6, 7}, 6},
    {"Stash",               "Create a Treasure token.", 2, {7, -1}, 10},
    {"Archives",            "Draw a card.", 3, {8, -1}, 3},
    {"Catacombs",           "Create a 4/1 black Skeleton creature token with menace.", 3, {8, -1}, 9},
    {"Throne of the Dead Three", "Reveal the top ten cards of your library. Put a creature card from among them onto the battlefield with three +1/+1 counters on it. It gains hexproof until your next turn. Then shuffle.", 4, {-1, -1}, 6},
};

#define N(a) (uint8_t)(sizeof(a) / sizeof(a[0]))
static const Dungeon DUNGEONS[NUM_DUNGEONS] = {
    {"Lost Mine of Phandelver", N(LOST_MINE), 4, 3, LOST_MINE},
    {"Dungeon of the Mad Mage", N(MAD_MAGE), 7, 2, MAD_MAGE},
    {"Tomb of Annihilation",    N(TOMB), 4, 2, TOMB},
    {"Undercity",               N(UNDERCITY), 5, 3, UNDERCITY},
};

const Dungeon *dungeon(int d) { return (d >= 1 && d <= NUM_DUNGEONS) ? &DUNGEONS[d - 1] : nullptr; }

const DungeonRoom *dungeon_room(uint8_t packed)
{
    const Dungeon *d = dungeon(dungeon_of(packed));
    int r = room_of(packed);
    return (d && r < d->num_rooms) ? &d->rooms[r] : nullptr;
}

bool dungeon_is_last(uint8_t packed)
{
    const DungeonRoom *r = dungeon_room(packed);
    return r && r->next[0] < 0;
}

bool dungeon_can_move(uint8_t from, uint8_t to)
{
    if (!dungeon_room(to)) return false;
    if (from == 0) return room_of(to) == 0;               // entering: always the first room
    const DungeonRoom *r = dungeon_room(from);
    if (!r || dungeon_of(from) != dungeon_of(to)) return false;
    return r->next[0] == room_of(to) || r->next[1] == room_of(to);
}

}  // namespace game
