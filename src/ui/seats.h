#pragma once
// How the tiles sit around the board, for each number of players. The player
// picks one when a game starts (start_screen.cpp); game_screen.cpp draws it.
#include <stdint.h>

namespace seats {

struct Seat { int16_t x, y, w, h, rot; int8_t player; };   // rot: 0 bottom edge, 90 left, 180 top, 270 right; player -1 = empty spot

struct Point { int16_t x, y; };
constexpr int MAX_SEATS = 8, MAX_LAYOUTS = 4;

int         count(int players);                       // layouts to choose from
const char *name(int players, int layout);
// On a 320 x 480 screen; returns the number of spots. menu: middle of the menu
// button. bar: height of the turn tracker's bar between the tiles (four: under them), if it is on.
int         get(int players, int layout, Seat *out, Point *menu, int bar = 0);
bool        has_bar(int players, int layout);             // the turn tracker's bar fits
bool        in_spot(int players, int layout);             // it goes in the empty spot instead (bar: 0)
int         undo_side(int players, int layout);           // undo goes below (1), above (-1) or beside (0) the menu button

}  // namespace seats
