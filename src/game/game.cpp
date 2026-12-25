#include "game.h"
#include <string.h>
#include <stdio.h>

namespace game {

static constexpr int LIFE_MIN = -999, LIFE_MAX = 999;
static constexpr int COUNTER_MAX = 99;

static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

int counter_max(Stat s) { return s == Stat::Speed ? SPEED_MAX : COUNTER_MAX; }

void Game::new_game(Format f, int num_players, uint32_t game_id, int start_life)
{
    memset(&s_, 0, sizeof(s_));
    s_.magic = MAGIC;
    s_.version = VERSION;
    s_.format = (uint8_t)f;
    s_.num_players = (uint8_t)clampi(num_players, 1, MAX_PLAYERS);
    s_.start_life = (int16_t)(start_life > 0 ? clampi(start_life, 1, LIFE_MAX) : (f == Format::Commander) ? 40 : 20);
    s_.cmd_dmg_hits_life = 1;
    for (int i = 0; i < MAX_PLAYERS; i++) {
        s_.p[i].color = (uint8_t)i;
        snprintf(s_.p[i].name, NAME_LEN, "Player %d", i + 1);
    }
    restart(game_id);
}

void Game::restart(uint32_t game_id)
{
    s_.game_id = game_id;
    s_.rev = 0;
    for (int i = 0; i < MAX_PLAYERS; i++) {
        s_.p[i].life = s_.start_life;
        s_.p[i].poison = 0;
        memset(s_.p[i].cmd_dmg, 0, sizeof(s_.p[i].cmd_dmg));
        memset(s_.p[i].ctr, 0, sizeof(s_.p[i].ctr));
        s_.p[i].dungeon = 0;
        s_.p[i].dungeons_done = 0;
    }
    s_.monarch = NOBODY;
    s_.initiative = NOBODY;
    s_.turn = 0;
    s_.turn_player = 0;
    reset_history();
}

void Game::reset_history()
{
    memset(&hist_, 0, sizeof(hist_));
    sealed_ = true;
}

void Game::set_name(int i, const char *name)
{
    if (i < 0 || i >= MAX_PLAYERS || !name) return;
    strncpy(s_.p[i].name, name, NAME_LEN - 1);
    s_.p[i].name[NAME_LEN - 1] = 0;
}

int Game::stat_value(int pl, Stat st, int source) const
{
    const Player &p = s_.p[pl];
    switch (st) {
    case Stat::Life:   return p.life;
    case Stat::Poison: return p.poison;
    case Stat::CmdDmg: return p.cmd_dmg[source];
    case Stat::Monarch:    return s_.monarch == NOBODY ? -1 : s_.monarch;
    case Stat::Initiative: return s_.initiative == NOBODY ? -1 : s_.initiative;
    default: break;
    }
    if (is_counter(st)) return p.ctr[(int)st - FIRST_COUNTER];
    return 0;
}

int Game::apply(const Change &c, uint32_t now_ms)
{
    if (c.player >= s_.num_players || c.delta == 0) return 0;
    Stat st = (Stat)c.stat;
    if (st == Stat::CmdDmg && (c.source >= s_.num_players || c.source == c.player)) return 0;
    if (c.stat > (uint8_t)Stat::Last) return 0;
    if (is_holder(st)) return apply_holder(c, st, now_ms);
    if (st == Stat::Dungeon) return apply_dungeon(c, now_ms);
    if (st == Stat::Turn) return apply_turn(c, now_ms);

    Player &p = s_.p[c.player];
    int applied = 0;
    bool hit_life = false;
    switch (st) {
    case Stat::Life: {
        int v = clampi(p.life + c.delta, LIFE_MIN, LIFE_MAX);
        applied = v - p.life;
        p.life = (int16_t)v;
        break;
    }
    case Stat::Poison: {
        int v = clampi(p.poison + c.delta, 0, COUNTER_MAX);
        applied = v - p.poison;
        p.poison = (uint8_t)v;
        break;
    }
    case Stat::CmdDmg: {
        int v = clampi(p.cmd_dmg[c.source] + c.delta, 0, COUNTER_MAX);
        applied = v - p.cmd_dmg[c.source];
        p.cmd_dmg[c.source] = (uint8_t)v;
        hit_life = s_.cmd_dmg_hits_life != 0;
        if (hit_life) p.life = (int16_t)clampi(p.life - applied, LIFE_MIN, LIFE_MAX);
        break;
    }
    default: {   // counters
        uint8_t &ctr = p.ctr[(int)st - FIRST_COUNTER];
        int v = clampi(ctr + c.delta, 0, counter_max(st));
        applied = v - ctr;
        ctr = (uint8_t)v;
        break;
    }
    }
    if (applied == 0) return 0;
    s_.rev++;

    // Merge quick repeated taps on the same counter into one entry.
    Entry *last = newest();
    if (!sealed_ && last && origin_at(0) == origin_now_ && last->player == c.player && last->stat == c.stat &&
        last->source == c.source && last->hit_life == (uint8_t)hit_life &&
        now_ms - last->t_ms < MERGE_MS) {
        last->delta = (int16_t)(last->delta + applied);
        last->after = (int16_t)stat_value(c.player, st, c.source);
        last->t_ms = now_ms;
        if (last->delta == 0) {   // e.g. +1 then -1: nothing left to remember
            hist_.count--;
            hist_.head = (uint16_t)((hist_.head + HISTORY_LEN - 1) % HISTORY_LEN);
            sealed_ = true;
        }
        return applied;
    }

    Entry e{};
    e.player = c.player;
    e.stat = c.stat;
    e.source = c.source;
    e.hit_life = hit_life;
    e.delta = (int16_t)applied;
    e.after = (int16_t)stat_value(c.player, st, c.source);
    e.t_ms = now_ms;
    push(e);
    sealed_ = false;
    return applied;
}

// Monarch / initiative: one holder. Taking it from someone else is one entry
// that remembers the previous holder, so undo gives it back.
int Game::apply_holder(const Change &c, Stat st, uint32_t now_ms)
{
    uint8_t &holder = (st == Stat::Monarch) ? s_.monarch : s_.initiative;
    uint8_t prev = holder;
    uint8_t next = c.delta > 0 ? c.player : (holder == c.player ? NOBODY : holder);
    if (next == prev) return 0;
    holder = next;
    s_.rev++;
    Entry e{};
    e.player = c.player;
    e.stat = c.stat;
    e.source = prev;
    e.delta = (int16_t)(c.delta > 0 ? 1 : -1);
    e.after = (int16_t)(next == NOBODY ? -1 : next);
    e.t_ms = now_ms;
    push(e);
    sealed_ = true;   // never merged
    return e.delta;
}

// Dungeon moves: one history entry each, never merged; undo goes back a room.
int Game::apply_dungeon(const Change &c, uint32_t now_ms)
{
    Player &p = s_.p[c.player];
    uint8_t from = p.dungeon, to = c.source;
    bool completed = false;
    if (c.delta > 0 && to == 0) {                  // finish the dungeon from its last room
        if (!dungeon_is_last(from)) return 0;
        completed = true;
    } else if (c.delta < 0) {                      // leave without finishing
        if (from == 0 || to != 0) return 0;
    } else if (!dungeon_can_move(from, to)) {
        return 0;
    }
    p.dungeon = to;
    if (completed && p.dungeons_done < COUNTER_MAX) p.dungeons_done++;
    s_.rev++;
    Entry e{};
    e.player = c.player;
    e.stat = c.stat;
    e.source = from;
    e.hit_life = completed;
    e.delta = (int16_t)(c.delta > 0 ? 1 : -1);
    e.after = to;
    e.t_ms = now_ms;
    push(e);
    sealed_ = true;
    return e.delta;
}

// Turn passes: one history entry each; undo gives the turn back.
int Game::apply_turn(const Change &c, uint32_t now_ms)
{
    int before = s_.turn, after;
    if (c.delta < 0) {
        if (!before) return 0;
        after = 0;
    } else {
        // Counts seats, not just turns taken: passing over a player who is out
        // counts their seat too, so round() stays right with players missing.
        int n = s_.num_players, seats = (c.player + n - s_.turn_player) % n;
        after = c.source == 1 || !before ? 1 : before + (seats ? seats : n);
        if (after > 9999) return 0;
    }
    Entry e{};
    e.player = c.player;
    e.stat = c.stat;
    e.source = before ? s_.turn_player : NOBODY;
    e.delta = (int16_t)(after - before);
    e.after = (int16_t)after;
    e.t_ms = now_ms;
    if (!e.delta && s_.turn_player == c.player) return 0;
    s_.turn = (uint16_t)after;
    if (after) s_.turn_player = c.player;
    s_.rev++;
    push(e);
    sealed_ = true;
    return e.delta ? e.delta : 1;
}

int Game::next_turn_player() const
{
    int n = s_.num_players, cur = s_.turn ? s_.turn_player : n - 1;
    for (int k = 1; k <= n; k++) {
        int i = (cur + k) % n;
        if (!is_out(i)) return i;
    }
    return (cur + 1) % n;
}

bool Game::undo()
{
    Entry *e = newest();
    if (!e) return false;
    Player &p = s_.p[e->player];
    switch ((Stat)e->stat) {
    case Stat::Life:   p.life = (int16_t)(p.life - e->delta); break;
    case Stat::Poison: p.poison = (uint8_t)(p.poison - e->delta); break;
    case Stat::CmdDmg:
        p.cmd_dmg[e->source] = (uint8_t)(p.cmd_dmg[e->source] - e->delta);
        if (e->hit_life) p.life = (int16_t)(p.life + e->delta);
        break;
    case Stat::Monarch:    s_.monarch = e->source; break;
    case Stat::Initiative: s_.initiative = e->source; break;
    case Stat::Turn:
        s_.turn = (uint16_t)(e->after - e->delta);
        if (e->source != NOBODY) s_.turn_player = e->source;
        break;
    case Stat::Dungeon:
        p.dungeon = e->source;
        if (e->hit_life && p.dungeons_done) p.dungeons_done--;
        break;
    default:
        if (is_counter((Stat)e->stat)) p.ctr[e->stat - FIRST_COUNTER] = (uint8_t)(p.ctr[e->stat - FIRST_COUNTER] - e->delta);
        break;
    }
    hist_.count--;
    hist_.head = (uint16_t)((hist_.head + HISTORY_LEN - 1) % HISTORY_LEN);
    s_.rev++;
    sealed_ = true;
    return true;
}

uint8_t Game::origin_at(int i) const
{
    if (i < 0 || i >= hist_.count) return 0;
    return origin_[((int)hist_.head - 1 - i + HISTORY_LEN * 2) % HISTORY_LEN];
}

int Game::newest_from(uint8_t origin) const
{
    for (int i = 0; i < hist_.count; i++) {
        if (origin_at(i) != origin) continue;
        if (i == 0) return 0;
        Stat st = (Stat)history_at(i)->stat;
        bool plain = st == Stat::Life || st == Stat::Poison || st == Stat::CmdDmg || is_counter(st);
        return plain ? i : -1;   // a turn, holder or dungeon step can only be undone while newest
    }
    return -1;
}

void Game::remove_at(int i)
{
    // Move every newer entry one slot back, then drop the newest slot.
    for (int k = i; k > 0; k--) {
        int to = ((int)hist_.head - 1 - k + HISTORY_LEN * 2) % HISTORY_LEN;
        int from = (to + 1) % HISTORY_LEN;
        hist_.e[to] = hist_.e[from];
        origin_[to] = origin_[from];
    }
    hist_.count--;
    hist_.head = (uint16_t)((hist_.head + HISTORY_LEN - 1) % HISTORY_LEN);
}

bool Game::undo_from(uint8_t origin)
{
    int i = newest_from(origin);
    if (i < 0) return false;
    if (i == 0) return undo();
    // An older plain number: revert just its amount. These add up in any
    // order, so the later entries stay right.
    const Entry e = *history_at(i);
    Player &p = s_.p[e.player];
    switch ((Stat)e.stat) {
    case Stat::Life:   p.life = (int16_t)(p.life - e.delta); break;
    case Stat::Poison: p.poison = (uint8_t)clampi(p.poison - e.delta, 0, 255); break;
    case Stat::CmdDmg:
        p.cmd_dmg[e.source] = (uint8_t)clampi(p.cmd_dmg[e.source] - e.delta, 0, 255);
        if (e.hit_life) p.life = (int16_t)(p.life + e.delta);
        break;
    default: {
        uint8_t &c = p.ctr[e.stat - FIRST_COUNTER];
        c = (uint8_t)clampi(c - e.delta, 0, counter_max((Stat)e.stat));
        break;
    }
    }
    remove_at(i);
    s_.rev++;
    sealed_ = true;
    return true;
}

const Entry *Game::history_at(int i) const
{
    if (i < 0 || i >= hist_.count) return nullptr;
    int idx = ((int)hist_.head - 1 - i + HISTORY_LEN * 2) % HISTORY_LEN;
    return &hist_.e[idx];
}

Entry *Game::newest()
{
    return const_cast<Entry *>(history_at(0));
}

void Game::push(const Entry &e)
{
    hist_.e[hist_.head] = e;
    origin_[hist_.head] = origin_now_;
    hist_.head = (uint16_t)((hist_.head + 1) % HISTORY_LEN);
    if (hist_.count < HISTORY_LEN) hist_.count++;
}

int Game::max_cmd_dmg(int i) const
{
    int m = 0;
    for (int s = 0; s < s_.num_players; s++)
        if (s_.p[i].cmd_dmg[s] > m) m = s_.p[i].cmd_dmg[s];
    return m;
}

bool Game::is_out(int i) const
{
    const Player &p = s_.p[i];
    if (p.life <= 0 || p.poison >= POISON_LETHAL) return true;
    return is_commander() && max_cmd_dmg(i) >= CMD_DMG_LETHAL;
}

int Game::players_in() const
{
    int k = 0;
    for (int i = 0; i < s_.num_players; i++) k += !is_out(i);
    return k;
}

bool Game::valid() const
{
    if (s_.magic != MAGIC || s_.version != VERSION) return false;
    if (s_.num_players < 1 || s_.num_players > MAX_PLAYERS) return false;
    if (hist_.count > HISTORY_LEN || hist_.head >= HISTORY_LEN) return false;
    if ((s_.monarch != NOBODY && s_.monarch >= s_.num_players) ||
        (s_.initiative != NOBODY && s_.initiative >= s_.num_players)) return false;
    if (s_.turn && s_.turn_player >= s_.num_players) return false;
    for (int i = 0; i < hist_.count; i++) {
        const Entry *e = history_at(i);
        if (e->player >= MAX_PLAYERS || e->stat > (uint8_t)Stat::Last) return false;
        if (e->stat == (uint8_t)Stat::Dungeon) continue;     // source is a room there
        bool may_be_nobody = is_holder((Stat)e->stat) || e->stat == (uint8_t)Stat::Turn;
        if (e->source >= MAX_PLAYERS && !(may_be_nobody && e->source == NOBODY)) return false;
    }
    return true;
}

}  // namespace game
