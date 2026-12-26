#include "session.h"
#include "storage.h"
#include "../net/link.h"
#include <string.h>
#include <stddef.h>

using namespace game;

static constexpr uint32_t SETTINGS_MAGIC = 0x53455431;  // "SET1"
static constexpr uint32_t SAVE_DELAY_MS = 1500;

static Game     s_game;
static Settings s_set;
static uint8_t  s_seating[MAX_PLAYERS + 1];   // per number of tiles
static bool     s_dirty_game = false, s_dirty_set = false, s_dirty_seats = false;
static uint32_t s_last_change = 0;

static void default_settings()
{
    memset(&s_set, 0, sizeof(s_set));
    s_set.magic = SETTINGS_MAGIC;
    s_set.view = (uint8_t)ViewMode::Table;
    s_set.local_player = 0;
    s_set.opponent = 1;
    s_set.sound = 1;
    s_set.volume = 60;
    s_set.brightness = 100;
}

static void clamp_players()
{
    int n = s_game.num_players();
    if (s_set.local_player >= n) s_set.local_player = 0;
    if (s_set.opponent >= n || (s_set.opponent == s_set.local_player && n > 1))
        s_set.opponent = (s_set.local_player + 1) % n;
}

static void touch_game() { s_dirty_game = true; s_last_change = storage_millis(); }

void session_init()
{
    storage_begin();
    bool set_ok = storage_load("set", &s_set, sizeof(s_set));
    if (!set_ok) {   // saved before the board name: same layout, 12 bytes shorter
        memset(&s_set, 0, sizeof(s_set));
        set_ok = storage_load("set", &s_set, offsetof(Settings, board_name));
    }
    if (!set_ok) {   // saved before the group byte: same layout, 4 bytes shorter
        memset(&s_set, 0, sizeof(s_set));
        set_ok = storage_load("set", &s_set, offsetof(Settings, group));
    }
    if (!set_ok) {   // settings saved before the theme byte: same layout, 4 bytes shorter
        memset(&s_set, 0, sizeof(s_set));
        set_ok = storage_load("set", &s_set, offsetof(Settings, theme));
    }
    if (!set_ok || s_set.magic != SETTINGS_MAGIC) default_settings();

    if (!storage_load("seats", s_seating, sizeof(s_seating))) memset(s_seating, 0, sizeof(s_seating));

    bool ok = storage_load("state", &s_game.raw_state(), sizeof(State)) &&
              storage_load("hist", &s_game.raw_history(), sizeof(History)) && s_game.valid();
    if (!ok) {
        s_game.new_game(Format::Commander, 4, storage_random());
        s_dirty_game = true;
    }
    s_game.seal();
    clamp_players();
}

Game &session_game() { return s_game; }

int session_view_players(uint8_t *out, int players)
{
    const int n = players ? players : s_game.num_players();
    ViewMode v = (ViewMode)s_set.view;
    int want = v == ViewMode::Single ? 1 : v == ViewMode::Double ? 2 : v == ViewMode::Trio ? 3 : v == ViewMode::Quad ? 4 : n;
    if (n == 1) want = 1;
    if (want >= n) {   // the whole table (also Trio with 3 players and so on)
        for (int i = 0; i < n; i++) out[i] = (uint8_t)i;
        return n;
    }
    if (v == ViewMode::Single) { out[0] = s_set.local_player < n ? s_set.local_player : 0; return 1; }
    if (v == ViewMode::Double) {
        out[0] = s_set.local_player < n ? s_set.local_player : 0;
        out[1] = s_set.opponent < n && s_set.opponent != out[0] ? s_set.opponent : (uint8_t)((out[0] + 1) % n);
        return 2;
    }
    int cnt = 0;
    uint8_t g = s_set.group & (uint8_t)((1 << n) - 1);
    if (__builtin_popcount(g) == want) {
        int start = 0;   // seat order around the table, also when the group wraps past the last player
        for (int i = 0; i < n; i++)
            if ((g & (1 << i)) && !(g & (1 << ((i + n - 1) % n)))) { start = i; break; }
        for (int k = 0; k < n; k++) {
            int i = (start + k) % n;
            if (g & (1 << i)) out[cnt++] = (uint8_t)i;
        }
    } else {   // this board's player and the ones after them
        for (int i = 0; i < want; i++) out[cnt++] = (uint8_t)((s_set.local_player + i) % n);
    }
    return cnt;
}
Settings &session_settings() { return s_set; }

int session_seating(int tiles) { return tiles >= 0 && tiles <= MAX_PLAYERS ? s_seating[tiles] : 0; }

void session_set_seating(int tiles, int layout)
{
    if (tiles < 0 || tiles > MAX_PLAYERS || s_seating[tiles] == layout) return;
    s_seating[tiles] = (uint8_t)layout;
    s_dirty_seats = true;
    s_last_change = storage_millis();
}

int session_apply_from(const Change &c, uint8_t origin)
{
    s_game.set_origin(origin);
    int d = s_game.apply(c, storage_millis());
    if (d) touch_game();
    return d;
}

bool session_undo_from(uint8_t origin)
{
    bool ok = s_game.undo_from(origin);
    if (ok) touch_game();
    return ok;
}

// On a joined board these change the local copy at once and send the same
// change to the host; on the host they get broadcast.
int session_apply(const Change &c)
{
    int d = session_apply_from(c, link_origin());
    if (d) link_on_change(c);
    return d;
}

bool session_undo()   // this board's own newest change
{
    bool ok = session_undo_from(link_origin());
    if (ok) link_on_undo();
    return ok;
}

void session_settings_dirty() { s_dirty_set = true; }

void session_load_copy(const State &st, const History &h, const uint8_t *origins)
{
    s_game.raw_state() = st;
    s_game.raw_history() = h;
    memcpy(s_game.raw_origins(), origins, HISTORY_LEN);
    s_game.seal();
    clamp_players();
    touch_game();
}

void session_new_game(Format f, int players, int start_life)
{
    if (link_is_client()) { link_on_new_game((uint8_t)f, (uint8_t)players, (int16_t)start_life); return; }   // the host starts it
    bool hits = s_game.state().cmd_dmg_hits_life;
    char names[MAX_PLAYERS][NAME_LEN];
    for (int i = 0; i < MAX_PLAYERS; i++) memcpy(names[i], s_game.player(i).name, NAME_LEN);
    s_game.new_game(f, players, storage_random(), start_life);
    for (int i = 0; i < MAX_PLAYERS; i++) s_game.set_name(i, names[i]);   // keep names between games
    s_game.set_cmd_dmg_hits_life(hits);
    clamp_players();
    touch_game();
    s_dirty_set = true;
    link_on_host_change();
}

void session_restart()
{
    if (link_is_client()) { link_on_restart(); return; }
    s_game.restart(storage_random());
    touch_game();
    link_on_host_change();
}

void session_settings_changed()
{
    clamp_players();
    s_dirty_set = true;
    s_last_change = storage_millis();
    link_on_settings();
}

void session_set_cmd_dmg_hits_life(bool on)
{
    s_game.set_cmd_dmg_hits_life(on);
    touch_game();
    link_on_rule(on);
}

void session_save_now()
{
    if (s_dirty_game) {
        storage_save("state", &s_game.raw_state(), sizeof(State));
        storage_save("hist", &s_game.raw_history(), sizeof(History));
        s_dirty_game = false;
    }
    if (s_dirty_set) {
        storage_save("set", &s_set, sizeof(s_set));
        s_dirty_set = false;
    }
    if (s_dirty_seats) {
        storage_save("seats", s_seating, sizeof(s_seating));
        s_dirty_seats = false;
    }
}

// Leaves the table, erases the saved game and settings, and restarts: the
// board then comes up like a new one (session_init() finds nothing saved).
void session_factory_reset()
{
    link_stop();
    s_dirty_game = s_dirty_set = s_dirty_seats = false;   // nothing may be saved again on the way out
    storage_erase();
    storage_restart();
}

void session_tick()
{
    if ((s_dirty_game || s_dirty_set || s_dirty_seats) && storage_millis() - s_last_change > SAVE_DELAY_MS) session_save_now();
}
