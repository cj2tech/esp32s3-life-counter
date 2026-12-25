#pragma once
// Game state for the life counter. Plain C++ with no Arduino or LVGL
// dependency, so it can be unit tested on a PC and later shared with the
// ESP-NOW sync layer.
//
// Sync design (step 3): every change to the game goes through
// Game::apply(Change). A Change is small, fixed-size and deterministic, so a
// device can broadcast it and every linked device applies the same Change.
// State::rev counts applied changes and game_id identifies the game, so a
// device that missed packets can detect it and ask for a full State copy.
#include <stdint.h>
#include <stddef.h>
#include "dungeons.h"

namespace game {

constexpr int MAX_PLAYERS      = 8;
constexpr int NAME_LEN         = 12;
constexpr int HISTORY_LEN      = 96;
constexpr int POISON_LETHAL    = 10;
constexpr int CMD_DMG_LETHAL   = 21;
constexpr uint32_t MERGE_MS    = 1800;  // taps on the same counter within this window form one history entry

enum class Format : uint8_t { Standard = 0, Commander = 1 };

enum class Stat : uint8_t {
    Life = 0, Poison = 1, CmdDmg = 2,
    Monarch = 3, Initiative = 4,      // one holder at a time: delta > 0 takes it, < 0 gives it up
    // Per-player counters (Player::ctr), in this order:
    Rad = 5, Energy, Experience, Ticket, CmdTax, Storm, Clue, Food, Treasure, Speed,
    LastCounter = Speed,
    // Dungeon: Change.source = packed room to move to (dungeons.h). delta > 0
    // ventures there, or completes the dungeon when source is 0 and the
    // player is in the last room; delta < 0 with source 0 leaves it.
    Dungeon = 15,
    // Turn: Change.player = whose turn it becomes. delta > 0 passes the turn to
    // them (source 1: start over at turn 1); delta < 0 stops the turn tracker.
    Turn = 16,
    Last = Turn,
};
constexpr int FIRST_COUNTER = (int)Stat::Rad;
constexpr int NUM_COUNTERS  = (int)Stat::LastCounter - FIRST_COUNTER + 1;
constexpr uint8_t NOBODY    = 0xFF;   // no monarch / initiative holder
constexpr int SPEED_MAX     = 4;      // "Start your engines!" speed tops out at 4

inline bool is_counter(Stat s) { return (int)s >= FIRST_COUNTER && (int)s <= (int)Stat::LastCounter; }
inline bool is_holder(Stat s)  { return s == Stat::Monarch || s == Stat::Initiative; }
int counter_max(Stat s);

struct Player {
    int16_t life;
    uint8_t poison;
    uint8_t color;                    // index into the UI player palette
    uint8_t cmd_dmg[MAX_PLAYERS];     // commander damage taken, by source player
    uint8_t ctr[NUM_COUNTERS];        // rad, energy, ... (Stat::Rad + i)
    uint8_t dungeon;                  // where they are in a dungeon (dungeon_pack), 0 = none
    uint8_t dungeons_done;            // dungeons completed this game
    char    name[NAME_LEN];
};

struct State {
    uint32_t magic;
    uint16_t version;
    uint8_t  format;                  // Format
    uint8_t  num_players;             // 1..8
    int16_t  start_life;
    uint8_t  cmd_dmg_hits_life;       // 1: commander damage also lowers life (official rule)
    uint8_t  monarch;                 // player index or NOBODY
    uint8_t  initiative;              // player index or NOBODY
    uint8_t  turn_player;             // whose turn it is (valid while turn > 0)
    uint16_t turn;                    // turns so far, counting every seat's (also seats that are out); 0 = not started
    uint32_t game_id;                 // random per new game
    uint32_t rev;                     // number of changes applied (sync)
    Player   p[MAX_PLAYERS];
};

// One requested change. delta is what the user asked for; the game may clamp it.
struct Change {
    uint8_t player;                   // who is changed
    uint8_t stat;                     // Stat
    uint8_t source;                   // CmdDmg: the attacking player
    int16_t delta;
};

// One history line, after clamping. Undo applies the exact inverse.
struct Entry {
    uint8_t  player;
    uint8_t  stat;
    uint8_t  source;                  // CmdDmg: attacker. Monarch/Initiative/Turn: previous holder. Dungeon: previous room
    uint8_t  hit_life;                // CmdDmg entry also moved life by -delta. Dungeon: it completed one
    int16_t  delta;                   // applied delta (merged taps add up)
    int16_t  after;                   // value after the entry (Monarch/Initiative: new holder or -1, Dungeon: new room, Turn: new turn)
    uint32_t t_ms;                    // time of last merge (not saved meaningfully)
};

struct History {
    uint16_t count;                   // valid entries (<= HISTORY_LEN)
    uint16_t head;                    // index of next write
    Entry    e[HISTORY_LEN];
};

class Game {
public:
    // Starts a fresh game: num_players 1..8, Standard = 20 life, Commander = 40.
    // start_life 0 = the format's usual (20, Commander 40).
    void new_game(Format f, int num_players, uint32_t game_id, int start_life = 0);
    // Same players and format, everyone back to starting values.
    void restart(uint32_t game_id);

    // Applies a change, records history. Returns the delta actually applied
    // (0 if nothing changed). now_ms groups quick taps into one history entry.
    int apply(const Change &c, uint32_t now_ms);

    bool undo();                      // reverts the newest history entry
    // Linked boards: which board made each history entry (0 = this board when
    // not linked, else the link slot). undo_from() reverts that board's newest
    // entry; an older one only for plain numbers (life, poison, damage, counters).
    void set_origin(uint8_t o) { origin_now_ = o; }
    bool undo_from(uint8_t origin);
    bool can_undo_from(uint8_t origin) const { return newest_from(origin) >= 0; }
    uint8_t origin_at(int i) const;   // history order, like history_at()
    bool can_undo() const { return hist_.count > 0; }

    // History, newest first: i = 0 is the latest entry.
    int history_count() const { return hist_.count; }
    const Entry *history_at(int i) const;

    // Ends the merge window so the next tap starts a new history entry.
    void seal() { sealed_ = true; }

    const State &state() const { return s_; }
    const Player &player(int i) const { return s_.p[i]; }
    int  num_players() const { return s_.num_players; }
    bool is_commander() const { return s_.format == (uint8_t)Format::Commander; }
    void set_name(int i, const char *name);
    void set_cmd_dmg_hits_life(bool on) { s_.cmd_dmg_hits_life = on; }

    // Lethal: life <= 0, 10+ poison, or 21+ commander damage from one source.
    bool is_out(int i) const;
    int  players_in() const;          // how many are not out
    int  max_cmd_dmg(int i) const;    // highest commander damage taken from one source
    int  counter(int i, Stat st) const { return s_.p[i].ctr[(int)st - FIRST_COUNTER]; }
    int  monarch() const { return s_.monarch == NOBODY ? -1 : s_.monarch; }
    int  initiative() const { return s_.initiative == NOBODY ? -1 : s_.initiative; }
    // Turns: whose turn it is (-1 = not started), turn count and round (1 = everyone's first turn).
    int  turn_player() const { return s_.turn ? s_.turn_player : -1; }
    int  turn() const { return s_.turn; }
    int  round() const { return s_.turn ? (s_.turn - 1) / s_.num_players + 1 : 0; }
    int  next_turn_player() const;    // next player after the current one who is still in

    // Raw access for saving/loading and full-state sync.
    State   &raw_state() { return s_; }
    History &raw_history() { return hist_; }
    uint8_t *raw_origins() { return origin_; }   // by ring slot, like History::e (not saved)
    bool     valid() const;           // sanity check after loading
    void     reset_history();

    static constexpr uint32_t MAGIC   = 0x4D544731;  // "MTG1"
    static constexpr uint16_t VERSION = 3;   // 2: counters, monarch, initiative. 3: dungeons

private:
    Entry *newest();
    void   push(const Entry &e);
    int    stat_value(int player, Stat st, int source) const;
    int    apply_holder(const Change &c, Stat st, uint32_t now_ms);
    int    apply_dungeon(const Change &c, uint32_t now_ms);
    int    apply_turn(const Change &c, uint32_t now_ms);

    int    newest_from(uint8_t origin) const;   // history index, -1 = none
    void   remove_at(int i);                    // drops one entry, keeps the order

    State   s_{};
    History hist_{};
    uint8_t origin_[HISTORY_LEN]{};
    uint8_t origin_now_ = 0;
    bool    sealed_ = true;
};

}  // namespace game
