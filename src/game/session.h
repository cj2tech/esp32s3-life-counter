#pragma once
// The running game plus device settings, and saving both to flash.
// Every change goes through here so it can be saved (and, in step 3,
// broadcast to linked devices).
#include "game.h"

// Saved values: Double is "Duo" on screen. Trio / Quad show 3 / 4 players
// (Settings::group) on one board, laid out like the whole table with that many.
enum class ViewMode : uint8_t { Single = 0, Double = 1, Table = 2, Trio = 3, Quad = 4 };

struct Settings {
    uint32_t magic;
    uint8_t  view;           // ViewMode
    uint8_t  local_player;   // the player this device belongs to (Single/Double views)
    uint8_t  opponent;       // the player shown across from them in Double view
    uint8_t  sound;          // 1 = button sounds on
    uint8_t  volume;         // 0..100
    uint8_t  brightness;     // 5..100
    uint8_t  undo_secs;      // how long the undo button stays up; 0 = default (5)
    uint8_t  turns;          // TURNS_* bits: turn tracker on, turn timer shown
    uint8_t  theme;          // theme::THEME_* (0 = Modern)
    uint8_t  link_role;      // LINK_ROLE_*: resumes the link after a restart
    uint8_t  link_code;      // table code hosted or joined
    uint8_t  link_want;      // LINK_W_*: players handed out by the host, none, or picked here
    uint8_t  group;          // Trio/Quad: bit per player shown (0 = local player and the next ones)
    uint8_t  link_mask;      // LINK_W_MANUAL: the players picked
    uint8_t  link_off;       // 1: Sync switched off (radio never starts)
    uint8_t  focus;          // Single view: also show the other players' life totals (was reserved, 0)
    char     board_name[12]; // shown to the table for this board's players ("" = "Player")
};

// Settings::turns: bits 0-2 switches, bits 3-7 alert interval in minutes (0 = default).
enum : uint8_t { TURNS_ON = 1, TURNS_TIMER = 2, TURNS_ALERT = 4, TURNS_MINS_SHIFT = 3 };
constexpr int TURN_ALERT_MINS_DEFAULT = 5;
inline int turn_alert_mins(const Settings &s) { int m = s.turns >> TURNS_MINS_SHIFT; return m ? m : TURN_ALERT_MINS_DEFAULT; }
inline void set_turn_alert_mins(Settings &s, int m) { s.turns = (uint8_t)((s.turns & 7) | ((m & 31) << TURNS_MINS_SHIFT)); }

enum : uint8_t { LINK_ROLE_NONE = 0, LINK_ROLE_HOST = 1, LINK_ROLE_CLIENT = 2 };

constexpr int UNDO_SECS_DEFAULT = 5;
inline int undo_secs(const Settings &s) { return s.undo_secs ? s.undo_secs : UNDO_SECS_DEFAULT; }

// Players this board shows in its view, in seat order (Single: 1, Duo: 2, ...). Returns the count.
// players: as if the game had that many (0 = as many as it has).
int  session_view_players(uint8_t *out, int players = 0);

// Seating picked for that many tiles (ui/seats.h), kept on this board.
int  session_seating(int tiles);
void session_set_seating(int tiles, int layout);

void session_init();                 // loads the saved game or starts Commander, 4 players
game::Game &session_game();
Settings   &session_settings();

// Wrappers that also schedule a save.
int  session_apply(const game::Change &c);
bool session_undo();
void session_new_game(game::Format f, int players, int start_life = 0);   // 0: format's usual
void session_restart();
void session_settings_changed();
void session_set_cmd_dmg_hits_life(bool on);

// For the link layer (net/link.cpp): changes made on other boards, tagged
// with that board's history mark, and the full copy a joined board gets from
// the host. These do not call back into the link layer.
int  session_apply_from(const game::Change &c, uint8_t origin);
bool session_undo_from(uint8_t origin);
void session_settings_dirty();   // settings changed by the link layer (saved, not sent)
void session_load_copy(const game::State &st, const game::History &h, const uint8_t *origins);

void session_tick();                 // call often; saves ~1.5 s after the last change
void session_save_now();
void session_factory_reset();        // erases everything saved and restarts the board
