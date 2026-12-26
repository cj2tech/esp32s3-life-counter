#pragma once
// Linking boards (up to 8) over ESP-NOW: one board hosts the game, the others
// join it and mirror it.
//
// How it works:
// - The host keeps the real game. Every board, the host too, changes it only
//   through session_apply()/session_undo()/... A joined board applies the
//   change at once (so taps feel instant) and sends it to the host, which
//   applies it to the real game.
// - The host broadcasts the whole game (state + history + who sits where) a
//   few times a second while it changes, and once a second when idle. Each
//   joined board takes that copy and re-applies its own changes the host has
//   not confirmed yet. Lost packets just mean waiting for the next copy.
// - Everything is a broadcast; no Wi-Fi network is needed. A 2-digit table
//   code keeps two tables nearby apart.
// - Wi-Fi (net/wlan.h) can be on at the same time, but the one radio is only
//   ever on one channel and a connected board must use its router's. So the
//   whole table uses the host's channel. Wi-Fi goes first: that is its router's
//   channel when it is connected. Without Wi-Fi the host picks the least busy
//   one, or moves the table to the channel a joined board's Wi-Fi needs. A joined board stays on Wi-Fi if its router is on the table's
//   channel. Boards looking for a table (or for a lost host) try every channel.
// All functions run in the LVGL task.
#include <stdint.h>
#include "../game/game.h"

enum class LinkStatus : uint8_t {
    Off,        // not linked
    Hosting,    // this board hosts the game
    Searching,  // looking for games to join (Join screen open)
    Joining,    // asked a host for a seat, waiting for its answer
    Linked,     // joined and in sync
    Lost,       // joined, but the host has gone quiet
};

constexpr int     LINK_MAX_BOARDS = 8;   // host included

// Which players a board shows. By default the host shares the players out
// between the boards, in seat order, as evenly as it can (5 players on 2
// boards: 2 and 3), and each board picks the view for its share (Single,
// Duo, Trio, Quad). A board can instead show the whole table (center screen),
// or keep players picked on it (changing the view or "This device is").
enum : uint8_t { LINK_W_AUTO = 0, LINK_W_CENTER = 1, LINK_W_MANUAL = 2 };

// A board in the game, for the host page.
struct LinkBoard {
    bool    self;             // this board
    bool    host;
    uint8_t want;             // LINK_W_*
    uint8_t mask;             // players it shows (0 = whole table)
    uint8_t number;           // "Board 2" (the host is board 1)
    char    name[game::NAME_LEN];   // the board's name ("" = none)
    bool    seated;           // in the game (false: waiting for the host)
};

// A game seen nearby while searching.
struct LinkGame {
    uint8_t  code;            // table code, 10..99
    uint8_t  channel;         // radio channel the table is on
    uint8_t  format;          // game::Format
    uint8_t  num_players;
    int16_t  start_life;
    uint8_t  seats_taken;     // bit per player a board picked for itself
    uint8_t  boards;          // boards linked, host included
    char     host_name[game::NAME_LEN];
    char     names[game::MAX_PLAYERS][game::NAME_LEN];   // for the seat picker
    uint8_t  colors[game::MAX_PLAYERS];
    int16_t  life[game::MAX_PLAYERS];
    uint32_t seen_ms;
};

void link_init();             // after session_init(): resumes a saved link
void link_tick();             // call often (every 20-50 ms)

void link_host_start();       // this board hosts its current game
void link_search_start();     // start listening for games to join
void link_join(uint8_t code, uint8_t want, uint8_t mask = 0);   // LINK_W_*, mask for LINK_W_MANUAL
void link_auto_split();       // back to sharing the players out (LINK_W_AUTO)
void link_take_over();        // joined board whose host is gone: host the game it has
void link_stop();             // unlink (hosting or joined)
void link_end_table();        // the game is over: a host ends it on every board (LINK_EV_ENDED there), a joined board leaves

LinkStatus link_status();
bool    link_is_client();     // joined (Joining, Linked or Lost)
uint8_t link_code();          // table code (0 when off)
int     link_boards();        // boards in the game, this one included
int     link_board_count();   // boards in the roster (host first)
bool    link_board(int i, LinkBoard *out);
uint8_t link_want();          // this board's LINK_W_* (host: AUTO or MANUAL for the whole table)

// Lobby: every board (the host too) picks its own players; joined boards
// wait until the host taps Start game. After that, boards that join go
// straight in.
int     link_view_players(int players, uint8_t *out);     // this board's share of a new game, 0 = not linked
void    link_set_players(uint8_t want, uint8_t mask);   // this board: LINK_W_*, mask for LINK_W_MANUAL
bool    link_started();
bool    link_waiting();       // joined board: waiting for the host to start
uint8_t link_my_number();     // this board's number (host = 1, 0 = none yet)
void    link_lobby_open(bool open);
void    link_lobby_start();   // host: start the game on every board

// Sync switch (Settings > Sync): off stops the link and keeps the radio off.
bool    link_enabled();
void    link_pause(bool on);  // radio off for a while (net/update.cpp needs it); the table is kept

// For net/wlan.cpp: which channel Wi-Fi may use now. 0 = any, 1..13 = only
// that one (joined to a table), LINK_CH_NONE = none (trying every channel).
constexpr int LINK_CH_NONE = -1;
int     link_wifi_rule();
void    link_table_move(int channel);   // host: Wi-Fi is about to use this channel, take the table along
void    link_enable(bool on);
// Settings::board_name (Sync > Player name) changed: the table gets it. The first
// player on that board shows the name; duplicates become "Mike 1", "Mike 2".
void    link_name_changed();
int     link_found_count();   // games found while searching
const LinkGame *link_found(int i);
uint8_t link_origin();        // this board's mark in the history (game::Game::set_origin)

// UI events since the last call: bits below.
enum : uint8_t { LINK_EV_STATE = 1, LINK_EV_REBUILD = 2, LINK_EV_STATUS = 4, LINK_EV_FOUND = 8, LINK_EV_SEAT_LOST = 16 /* picked players went to another board */, LINK_EV_WAITING = 32 /* host: a board waits to be seated */,
                LINK_EV_PICK = 64 /* who goes first: host: a board asks for it; joined: link_pick() is on */,
                LINK_EV_ENDED = 128 /* joined: the host ended the game */ };
uint8_t link_take_events();

// Who goes first, on every board at once: the host picks and tells the table
// what to show and how far along it is, so all boards stop together on the
// same player. A joined board asks the host for it.
struct LinkPick {
    uint32_t id;              // a new one for each pick
    uint32_t start_ms;        // when it began (storage_millis())
    uint8_t  players, target; // the pick ends on player `target`
    uint8_t  steps;           // players lit up before that
    uint8_t  by;              // who asked for it (history mark, 0 = the host)
};
bool    link_ask_pick();                      // joined board: false if the host can't be reached now
void    link_share_pick(const LinkPick &p, uint32_t length_ms);   // host: tell the table until it is over
const LinkPick &link_pick();                  // joined board, at LINK_EV_PICK: show this one
uint8_t link_pick_asker();                    // host, at LINK_EV_PICK: the board that asks (its history mark)

// Called by session.cpp only.
void link_on_change(const game::Change &c);
void link_on_undo();
void link_on_new_game(uint8_t format, uint8_t players, int16_t start_life);
void link_on_restart();
void link_on_rule(bool cmd_dmg_hits_life);
void link_on_settings();      // turn tracker switches are shared by the table
void link_on_host_change();   // host: the game changed, send it soon

// Radio, one per platform (link_espnow.cpp on the board, the simulator has its own).
bool     link_hw_begin();
void     link_hw_end();
bool     link_hw_send(const void *data, int len);     // broadcast, <= 250 bytes
int      link_hw_recv(void *buf, int max);            // next packet, 0 if none
void     link_hw_flush();                             // waits until what was sent is on the air
int      link_hw_channel();                           // channel the radio is on now
bool     link_hw_set_channel(int ch);                 // false if it can't (Wi-Fi busy, or not allowed here)
uint32_t link_hw_id();                                // this board's id (from its MAC)
