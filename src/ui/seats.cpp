#include "seats.h"

namespace seats {

static constexpr int W = 320, H = 480, MENU_H = 56;   // MENU_H: strip for the menu button
enum Kind : uint8_t { SIDES, SIDES_EMPTY, ENDS, STACKED, COLUMNS, SAME_WAY, NONE };
struct Choice { Kind kind; const char *name; };

static const Choice CHOICES[9][MAX_LAYOUTS] = {
    {{NONE, ""}},
    {{STACKED, "One"}, {NONE, ""}},
    {{ENDS, "Across"}, {SIDES, "Across, long way"}, {COLUMNS, "Side by side"}, {STACKED, "Stacked"}},
    {{SIDES, "One at the end"}, {SIDES_EMPTY, "Four spots, one empty"}, {STACKED, "All facing one way"}, {NONE, ""}},
    {{SIDES, "Two each side"}, {ENDS, "One on each side"}, {SAME_WAY, "All facing one way"}, {NONE, ""}},
    {{SIDES, "One at the end"}, {SIDES_EMPTY, "Six spots, one empty"}, {SAME_WAY, "All facing one way"}, {NONE, ""}},
    {{SIDES, "Three each side"}, {ENDS, "One at each end"}, {SAME_WAY, "All facing one way"}, {NONE, ""}},
    {{SIDES, "One at the end"}, {SIDES_EMPTY, "Eight spots, one empty"}, {SAME_WAY, "All facing one way"}, {NONE, ""}},
    {{SIDES, "Four each side"}, {ENDS, "One at each end"}, {SAME_WAY, "All facing one way"}, {NONE, ""}},
};

int count(int n)
{
    int k = 0;
    while (n >= 1 && n <= 8 && k < MAX_LAYOUTS && CHOICES[n][k].name && CHOICES[n][k].kind != NONE) k++;
    return k;
}
const char *name(int n, int l) { return CHOICES[n][l].name; }

bool in_spot(int n, int l) { return CHOICES[n][l].kind == SIDES_EMPTY; }
bool has_bar(int n, int l) { const Kind k = CHOICES[n][l].kind; return in_spot(n, l) || n == 3 || n == 4 || (n == 2 && (k == ENDS || k == STACKED)); }
int undo_side(int n, int l)
{
    const Kind k = CHOICES[n][l].kind;
    if (k == STACKED || (k == ENDS && n == 2)) return 0;
    return (k == SIDES && n == 3) || (k == ENDS && n == 4) || (k == SAME_WAY && (n & 1)) ? -1 : 1;   // -1: a wide tile is below the button
}

int get(int n, int l, Seat *out, Point *menu, int bar)
{
    const Kind kind = CHOICES[n][l].kind;
    int c = 0, p = 0;
    // The menu button (user's rule): two players, the center of the screen; more,
    // a corner where tiles meet. Three stacked tiles have no such corner, so there
    // it gets a strip at the bottom.
    const int under = n == 4 ? bar : 0, gap = n == 3 ? bar : 0;   // four: the bar is under all tiles, the menu button stays between them
    const int F = kind == STACKED && n != 2 ? H - MENU_H : H - under;
    *menu = {W / 2, (int16_t)(kind == STACKED && n != 2 ? H - MENU_H / 2 : H / 2)};
    // Clockwise around the table, from the bottom: end, left side up, other end, right side down
    auto sides = [&](int top, int height, int rows, int right_player) {
        const int h = height / rows;
        for (int j = rows - 1; j >= 0; j--) out[c++] = {0, (int16_t)(top + j * h), W / 2, (int16_t)h, 90, (int8_t)p++};
        if (right_player >= 0) p = right_player;
        for (int j = 0; j < rows; j++) out[c++] = {W / 2, (int16_t)(top + j * h), W / 2, (int16_t)h, 270, (int8_t)(p < n ? p : -1)}, p++;
        menu->y = (int16_t)(n == 2 ? H / 2 : top + (rows + 1) / 2 * h + gap / 2);   // one or three rows: the lower corner
    };
    switch (kind) {
    case SIDES: {
        static const int16_t END_H[] = {0, 0, 0, 160, 0, 120, 0, 96, 0};
        const int e = n & 1 ? END_H[n] - (bar ? 16 : 0) : 0;
        if (e) out[c++] = {0, (int16_t)(H - e), W, (int16_t)e, 0, (int8_t)p++};
        sides(0, H - e - bar, n / 2, -1);
        break;
    }
    case SIDES_EMPTY: sides(0, H, (n + 1) / 2, -1); break;
    case ENDS: {
        static const int16_t END_H[] = {0, 0, 0, 0, 160, 0, 102, 0, 84};   // low, so the four or six others have more room
        const int rows = (n - 2) / 2, e = rows ? END_H[n] - (under ? 20 : 0) : (H - bar) / 2;
        out[c++] = {0, (int16_t)(H - under - e), W, (int16_t)e, 0, (int8_t)p++};
        if (rows) sides(e, H - under - 2 * e, rows, 2 + rows);
        out[c++] = {0, 0, W, (int16_t)e, 180, (int8_t)(1 + rows)};
        break;
    }
    case STACKED:
        if (n == 2) {
            const int h = (H - bar) / 2;
            out[c++] = {0, 0, W, (int16_t)h, 0, 0};
            out[c++] = {0, (int16_t)(H - h), W, (int16_t)h, 0, 1};
            break;
        }
        for (int i = 0; i < n; i++) out[c++] = {0, (int16_t)(i * F / n), W, (int16_t)(F / n), 0, (int8_t)i};
        break;
    case COLUMNS:
        for (int i = 0; i < n; i++) out[c++] = {(int16_t)(i * W / n), 0, (int16_t)(W / n), (int16_t)F, 0, (int8_t)i};
        break;
    case SAME_WAY: {   // rows of two; an odd last one takes the whole row
        const int rows = (n + 1) / 2, h = F / rows;
        menu->y = (int16_t)((n & 1 ? rows - 1 : (rows + 1) / 2) * h);   // above the wide one, or the middle
        for (int i = 0; i < n; i++) {
            const bool wide = (n & 1) && i == n - 1;
            out[c++] = {(int16_t)(i & 1 ? W / 2 : 0), (int16_t)(i / 2 * h), (int16_t)(wide ? W : W / 2), (int16_t)h, 0, (int8_t)i};
        }
        break;
    }
    default: break;
    }
    return c;
}

}  // namespace seats
