// Menu tabs Dice (dice roller and coin flip) and Calculator. ("Who goes first" is in Menu > Game.)
// Rolls are animated: 3D dice tumble in and coins flip in the air, then settle
// on the result (drawn pixel by pixel, no LVGL transforms).
#include "ui.h"
#include "theme.h"
#include "touch_guard.h"
#include "../game/session.h"
#include "../game/storage.h"
#include "../hal/audio.h"
#if __has_include(<src/draw/sw/lv_draw_sw.h>)   // row blending for the 3D coin (not in lvgl.h)
#include <src/draw/sw/lv_draw_sw.h>
#else
#include <draw/sw/lv_draw_sw.h>
#endif
#include <stdio.h>
#include <string.h>
#include <math.h>

using namespace game;

static const uint8_t SIDES[] = {2, 4, 6, 8, 10, 12, 20, 0};   // 0 = the planar die
static constexpr int SET_BOX_W = 280, SET_CHIP_W = 96;   // the results box and the set number in it
static constexpr int MAX_ROLL = 20;         // most dice or coins in one roll
static constexpr int SET = 5;               // at most this many are shown; bigger rolls go set by set
static constexpr int SET_PAUSE_MS = 700;    // time to read a set before the next one rolls
static constexpr int ROLL_MS = 1100, FLIP_MS = 1052, FRAME_MS = 30;   // FLIP_MS: the coin lands with its sound
static constexpr int AREA_H = 112, AREA_H_ONE = 120, AREA_H_MANY = 137;   // MANY: two rows (4 to 6)

enum Kind : uint8_t { K_DICE, K_COIN };

struct Item {            // one die or coin in the animation
    int16_t x, y;        // final center inside the area
    int16_t dx;          // start offset (rolls in from the side)
    float   a0;          // start angle (dice) or number of half turns (coins)
    int16_t delay;       // ms before this one starts moving
    uint32_t next_tick;  // when it rattles next
};

static lv_obj_t   *s_area, *s_big, *s_sub, *s_count_lbl, *s_roll_btn, *s_shape[sizeof(SIDES)];
static lv_timer_t *s_anim;
static uint32_t    s_start, s_t;   // s_t = ms into the animation
static uint8_t     s_sides = 20, s_count = 1;   // s_count = how many are shown
static uint8_t     s_num = 1;       // how many the Roll button rolls
static uint8_t     s_all[MAX_ROLL], s_total = 1;   // the whole roll
static uint8_t     s_set;           // which set of it is on screen
static bool        s_over;          // every set has landed
static lv_obj_t   *s_more;          // arrow: tap for the next set
static lv_obj_t   *s_set_box, *s_set_lbl, *s_set_nums;   // "Set 2 of 4" and its results, each in a fixed spot
static int  sets() { return (s_total + SET - 1) / SET; }
static Kind        s_kind;

// Planechase: the planar die is a six-sided die with the planeswalker symbol on
// one face, the chaos symbol on another and four blank faces. Rolling it costs
// as much mana as the times it was already rolled this turn (rule 901.9).
LV_FONT_DECLARE(font_planar_44);    // its two symbols, stored as the digits 1 and 6
LV_FONT_DECLARE(font_planar_26);
static constexpr int PLANAR_WALK = 1, PLANAR_CHAOS = 6;   // face numbers; 2 to 5 are blank
static bool        s_planar;        // it is the die on screen (with s_sides 6)
static uint8_t     s_plane_rolls;   // rolls so far this turn = mana for the next one
static uint32_t    s_plane_turn;    // the turn they belong to
static lv_obj_t   *s_minus, *s_plus, *s_reset_btn;
static lv_timer_t *s_plane_timer;
static bool        s_rolled;       // false: showing a preview of the selection
static int         s_final[SET];       // the set on screen
static Item        s_it[SET];
static int16_t     s_size;          // die/coin size in px

static int rnd(int n) { return (int)(storage_random() % (uint32_t)n); }
static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static int anim_ms() { return s_kind == K_COIN ? FLIP_MS : ROLL_MS; }

// Progress of item i (0..1), eased out.
static float item_p(int i, float *raw)
{
    float p = clamp01((float)((int)s_t - s_it[i].delay) / (float)(anim_ms() - 240));
    if (raw) *raw = p;
    return 1 - (1 - p) * (1 - p);
}

// Dice look per theme, in THEME_ order.
struct DieLook {
    uint32_t body;    // faces turned away
    uint32_t face;    // face looking up
    uint32_t edge;    // outline
    uint32_t ink;     // number
    uint32_t grad;    // bottom color of a vertical fade over the die (0 = none)
};
static const DieLook DICE[theme::NUM_THEMES] = {
    {0x2F6BD8, 0x4C8DFF, 0xB4D0FF, 0xFFFFFF, 0},          // Modern: accent blue
    {0xB06A22, 0xE8A33D, 0x5E3414, 0x2A1A0C, 0},          // Retro: mustard and rust
    {0xA81010, 0xE0201B, 0xFFD400, 0xFFFFFF, 0},          // Arcade: red with a yellow edge
    {0x16041F, 0x16041F, 0xFF2E97, 0x2DE2E6, 0},          // Neon Wave: glowing pink edge, cyan number
    {0x5A1420, 0x7E1F2C, 0xD4AF37, 0xF2D98A, 0},          // Fantasy: ruby with gold
    {0x00200E, 0x00200E, 0x00FF41, 0x00FF41, 0},          // Code Rain: phosphor green outline
    {0x8CC4F0, 0x8CC4F0, 0xEAF6FF, 0xFFFFFF, 0x2E5C9E},   // Glass: light top, deep bottom
    {0xFF5FA8, 0xFF5FA8, 0xFFFFFF, 0xFFFFFF, 0x6A2DE2},   // Gradient: pink to violet
    {0xFF6FB5, 0xFF9CCE, 0xFFF0F8, 0x7A1450, 0},          // Bubblegum: candy pink
    {0xEFEFEF, 0xEFEFEF, 0x000000, 0x000000, 0},          // Light: black on white
    {0x141414, 0x141414, 0xFFFFFF, 0xFFFFFF, 0},          // Dark: white on black
    {0x4A1080, 0xC2182E, 0x24242C, 0xFFF6E0, 0x7A1FB0},   // Stained Glass: ruby to violet pane, lead edge
    {0x4A0810, 0x7D0F1C, 0xF1E4D3, 0xF1E4D3, 0},          // Blood Moon: blood red, bone edge
    {0x0A5E6E, 0x12A79C, 0xB8FFF4, 0xFFFFFF, 0x0B4A8C},   // Deep Sea: aqua sinking into blue
    {0x4A3018, 0x7A5230, 0xB5C04A, 0xF0EBD6, 0},          // Old Forest: carved wood, moss edge
    {0x0D438A, 0x0D438A, 0xFFFFFF, 0xFFFFFF, 0},          // Blueprint: white lines on blue
    {0x7A4418, 0xE0A060, 0x4A2810, 0x2A1608, 0xA85E28},   // Artificer: polished copper
    {0x240A04, 0x240A04, 0xFF6A13, 0xFFB03A, 0},          // Lava: black rock, glowing cracks
    {0x306230, 0x8BAC0F, 0x0F380F, 0x0F380F, 0},          // Handheld: two greens
};

// Coin look per theme, in THEME_ order: heads, then tails.
struct CoinLook { uint32_t face, rim, ink, grad; };   // grad: bottom color of a vertical fade (0 = none)
static const CoinLook COINS[theme::NUM_THEMES][2] = {
    {{0x4C8DFF, 0xB4D0FF, 0xFFFFFF, 0}, {0x56637A, 0xB8C2D2, 0xFFFFFF, 0}},                  // Modern: blue / slate
    {{0xE8A33D, 0x7A4418, 0x2A1A0C, 0}, {0xA8442A, 0x5A2010, 0xF3E9D2, 0}},                  // Retro: mustard / rust
    {{0xFFD400, 0xB07800, 0x000000, 0}, {0xE0201B, 0xFFD400, 0xFFFFFF, 0}},                  // Arcade: gold token / red token
    {{0x16041F, 0xFF2E97, 0x2DE2E6, 0}, {0x03181C, 0x2DE2E6, 0xFF2E97, 0}},                  // Neon Wave: pink ring / cyan ring
    {{0xD4AF37, 0x7A5A14, 0x3A2408, 0}, {0x7E1F2C, 0xD4AF37, 0xF2D98A, 0}},                  // Fantasy: gold / ruby enamel
    {{0x00200E, 0x00FF41, 0x00FF41, 0}, {0x00C832, 0x00FF41, 0x000000, 0}},                  // Code Rain: outline / solid green
    {{0x8CC4F0, 0xEAF6FF, 0xFFFFFF, 0x2E5C9E}, {0xB8A0F0, 0xF2ECFF, 0xFFFFFF, 0x5A3C9E}},    // Glass: blue / violet
    {{0xFF5FA8, 0xFFFFFF, 0xFFFFFF, 0x6A2DE2}, {0x00C2D8, 0xFFFFFF, 0xFFFFFF, 0x3A4CE0}},    // Gradient: pink-violet / cyan-blue
    {{0xFF9CCE, 0xFFF0F8, 0x7A1450, 0}, {0x8FE8C8, 0xF0FFF8, 0x145A46, 0}},                  // Bubblegum: pink / mint
    {{0xEFEFEF, 0x000000, 0x000000, 0}, {0x171717, 0x757575, 0xFFFFFF, 0}},                  // Light: white / black
    {{0x141414, 0xFFFFFF, 0xFFFFFF, 0}, {0xE8E8E8, 0x8A8A8A, 0x000000, 0}},                  // Dark: black / white
    {{0xF2B632, 0x24242C, 0x3A1040, 0xE0560E}, {0x2A6AE0, 0x24242C, 0xFFF6E0, 0x6A1FB0}},    // Stained Glass: amber / sapphire pane
    {{0xC4162B, 0x4A0810, 0xF1E4D3, 0}, {0xE6D8C4, 0x8C7A68, 0x5A0C16, 0}},                  // Blood Moon: red moon / bone
    {{0x1FD1C2, 0xD8FFFA, 0x03303C, 0x0B7FA0}, {0xFF8A78, 0xFFE4DC, 0x5A1810, 0xC0506A}},    // Deep Sea: aqua / coral
    {{0x7A5230, 0x3A2410, 0xF0EBD6, 0}, {0x5E8038, 0x2C4018, 0xF0EBD6, 0}},                  // Old Forest: wood / leaf
    {{0x0D438A, 0xFFFFFF, 0xFFFFFF, 0}, {0xE8F2FF, 0x7FC4FF, 0x0B3A78, 0}},                  // Blueprint: line drawing / inked in
    {{0xE0A060, 0x7A4418, 0x2A1608, 0xA85E28}, {0xB8BCC0, 0x5E6468, 0x1E2226, 0x767C82}},    // Artificer: copper / steel
    {{0x240A04, 0xFF6A13, 0xFFB03A, 0}, {0xFF6A13, 0xFFD23A, 0x1E0A06, 0}},                  // Lava: cooled / molten
    {{0x9BBC0F, 0x306230, 0x0F380F, 0}, {0x306230, 0x9BBC0F, 0xE0F0A0, 0}},                  // Handheld: light / dark green
};

static float cover(float d) { return clamp01(d + 0.5f); }   // edge smoothing: d = pixels inside

// How much of a pixel the raised letter covers. x, y: spot on the face (-1..1),
// rx, ry: pixels per unit there (ry shrinks as the coin turns away).
static float letter_cover(bool heads, float x, float y, float rx, float ry)
{
    static constexpr float HH = 0.40f, BAR = 0.075f;   // half height, half stroke
    float ax = fabsf(x), ay = fabsf(y);
    if (ax > 0.45f || ay > 0.55f) return 0;
    float up, across;
    if (heads) {
        up = LV_MIN(cover((BAR - fabsf(ax - 0.25f)) * rx), cover((HH - ay) * ry));
        across = LV_MIN(cover((0.25f - ax) * rx), cover((BAR - ay) * ry));
    } else {
        up = LV_MIN(cover((BAR - ax) * rx), cover((HH - ay) * ry));
        across = LV_MIN(cover((0.32f - ax) * rx), cover((BAR - fabsf(y + HH - BAR)) * ry));
    }
    return LV_MAX(up, across);
}

// amt > 0: toward white, < 0: toward black (-1..1)
static lv_color_t shade(lv_color_t c, float amt)
{
    return amt >= 0 ? lv_color_mix(lv_color_white(), c, (uint8_t)(LV_MIN(amt, 1.0f) * 255))
                    : lv_color_mix(lv_color_black(), c, (uint8_t)(LV_MIN(-amt, 1.0f) * 255));
}

// ---- 3D dice ----
// A die is a solid cut out by flat planes, all the same distance from its
// middle. x points right, y down, z at the viewer.
struct V3 { float x, y, z; };
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static V3 scale(V3 a, float f) { return {a.x * f, a.y * f, a.z * f}; }
static V3 unit(V3 a) { return scale(a, 1 / sqrtf(dot(a, a))); }

static constexpr int MAX_FACES = 20;
struct Solid {
    uint8_t sides;               // which die this is (0 = not built yet)
    float   in;                  // plane distance, when the corners are at 1
    V3      n[MAX_FACES + 1];    // [value]: outward normal of the face with that number
    V3      down[MAX_FACES + 1]; // [value]: down direction of its number
    uint8_t edges;               // edges per face
    uint8_t next[MAX_FACES + 1][5];   // [value]: the faces across those edges
};
static Solid s_solid;

static void build_solid(uint8_t sides)
{
    if (s_solid.sides == sides) return;
    Solid &s = s_solid;
    s.sides = sides;
    static constexpr float G = 1.618034f, H = 0.618034f;
    V3 half[MAX_FACES / 2];      // one of each pair of opposite faces
    int m = 0;
    switch (sides) {
    case 4:
        s.n[1] = {1, 1, 1}; s.n[2] = {1, -1, -1}; s.n[3] = {-1, 1, -1}; s.n[4] = {-1, -1, 1};
        s.in = 0.3333f;
        break;
    case 6:
        half[m++] = {1, 0, 0}; half[m++] = {0, 1, 0}; half[m++] = {0, 0, 1};
        s.in = 0.5774f;
        break;
    case 8:
        half[m++] = {1, 1, 1}; half[m++] = {-1, 1, 1}; half[m++] = {1, -1, 1}; half[m++] = {1, 1, -1};
        s.in = 0.5774f;
        break;
    case 10:
        for (int k = 0; k < 5; k++) {
            float a = 2 * (float)M_PI * k / 5;
            half[m++] = {cosf(a) * 0.74f, sinf(a) * 0.74f, 0.67f};
        }
        s.in = 0.67f;
        break;
    case 12:
        half[m++] = {0, 1, G}; half[m++] = {0, 1, -G}; half[m++] = {1, G, 0};
        half[m++] = {1, -G, 0}; half[m++] = {G, 0, 1}; half[m++] = {G, 0, -1};
        s.in = 0.7947f;
        break;
    default:
        half[m++] = {1, 1, 1}; half[m++] = {-1, 1, 1}; half[m++] = {1, -1, 1}; half[m++] = {1, 1, -1};
        half[m++] = {0, H, G}; half[m++] = {0, H, -G}; half[m++] = {H, G, 0};
        half[m++] = {H, -G, 0}; half[m++] = {G, 0, H}; half[m++] = {G, 0, -H};
        s.in = 0.7947f;
        break;
    }
    // Opposite faces add up to sides + 1, like real dice; high and low numbers mix.
    for (int k = 0; k < m; k++) {
        int v = k & 1 ? sides - k : k + 1;
        s.n[v] = half[k];
        s.n[sides + 1 - v] = scale(half[k], -1);
    }
    for (int v = 1; v <= sides; v++) s.n[v] = unit(s.n[v]);
    for (int v = 1; v <= sides; v++) {
        V3 n = s.n[v], to = {0, 0, n.z > 0 ? -1.0f : 1.0f};   // d10: the number stands toward the tip
        if (sides != 10) {       // the others: on the edge it shares with a neighbor
            float best = -2;
            for (int j = 1; j <= sides; j++) {
                float d = dot(n, s.n[j]);
                if (j != v && d > best + 0.001f) { best = d; to = s.n[j]; }
            }
        }
        float d = dot(to, n);
        s.down[v] = unit({to.x - n.x * d, to.y - n.y * d, to.z - n.z * d});
    }
    // Neighbors: the faces pointing nearest the same way. On a d10 that is a tie,
    // so go by its two caps.
    s.edges = sides == 6 || sides == 10 ? 4 : sides == 12 ? 5 : 3;
    for (int v = 1; v <= sides; v++) {
        int c = 0;
        float want = -2;
        for (int j = 1; j <= sides; j++) if (j != v) want = LV_MAX(want, dot(s.n[v], s.n[j]));
        for (int j = 1; j <= sides && c < s.edges; j++) {
            if (j == v) continue;
            float d = dot(s.n[v], s.n[j]);
            bool cap = (s.n[v].z > 0) == (s.n[j].z > 0);
            if (sides == 10 ? (cap ? d > 0.3f : d > -0.1f) : d > want - 0.01f) s.next[v][c++] = (uint8_t)j;
        }
    }
}

// Digits of a theme font unpacked to one byte per pixel, so numbers can be
// drawn at any angle on the faces.
static constexpr int GLYPH_MAX = 48;
struct Digits {
    const lv_font_t *font;
    uint8_t w[10], h[10];
    int8_t  ox[10], top[10];     // left gap, and top edge above the middle of a digit
    uint8_t adv[10], dh;         // step to the next digit, digit height
    uint8_t px[10][GLYPH_MAX * GLYPH_MAX];
};
static Digits *s_dig;

static const Digits *digits(const lv_font_t *f)
{
    if (!s_dig) {
        s_dig = (Digits *)lv_mem_alloc(sizeof(Digits));
        if (!s_dig) return nullptr;
        s_dig->font = nullptr;
    }
    if (s_dig->font == f) return s_dig;
    Digits &g = *s_dig;
    g.font = f;
    g.dh = 1;
    for (int d = 0; d < 10; d++) {
        lv_font_glyph_dsc_t gd;
        g.w[d] = g.h[d] = g.adv[d] = 0;
        if (!lv_font_get_glyph_dsc(f, &gd, '0' + d, 0) || gd.is_placeholder) continue;
        const uint8_t *bm = lv_font_get_glyph_bitmap(gd.resolved_font ? gd.resolved_font : f, '0' + d);
        if (!bm || (gd.bpp != 4 && gd.bpp != 8)) continue;
        int w = LV_MIN((int)gd.box_w, GLYPH_MAX), h = LV_MIN((int)gd.box_h, GLYPH_MAX);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                int i = y * gd.box_w + x;
                g.px[d][y * w + x] = gd.bpp == 8 ? bm[i] : (uint8_t)((i & 1 ? bm[i >> 1] & 15 : bm[i >> 1] >> 4) * 17);
            }
        if (d == 0) g.dh = (uint8_t)h;
        g.w[d] = (uint8_t)w;
        g.h[d] = (uint8_t)h;
        g.ox[d] = (int8_t)gd.ofs_x;
        g.top[d] = (int8_t)(gd.ofs_y + h);   // above the baseline for now
        g.adv[d] = (uint8_t)gd.adv_w;
    }
    if (f == &font_planar_44) {   // symbols: each centered on itself
        g.dh = LV_MAX(g.h[PLANAR_WALK], g.h[PLANAR_CHAOS]);
        for (int d = 0; d < 10; d++) g.top[d] = (int8_t)(g.h[d] / 2);
        return s_dig;
    }
    for (int d = 0; d < 10; d++) g.top[d] = (int8_t)(g.top[d] - g.dh / 2);
    return s_dig;
}

// Ink (0..255) of digit d at x, y inside its box, smoothed between pixels.
static float digit_ink(const Digits &g, int d, float x, float y)
{
    x -= 0.5f; y -= 0.5f;
    int xi = (int)floorf(x), yi = (int)floorf(y), w = g.w[d], h = g.h[d];
    if (xi < -1 || yi < -1 || xi >= w || yi >= h) return 0;
    float fx = x - xi, fy = y - yi;
    auto at = [&](int a, int b) { return a < 0 || b < 0 || a >= w || b >= h ? 0.0f : (float)g.px[d][b * w + a]; };
    return (at(xi, yi) * (1 - fx) + at(xi + 1, yi) * fx) * (1 - fy) + (at(xi, yi + 1) * (1 - fx) + at(xi + 1, yi + 1) * fx) * fy;
}

// Per die: how far it leans back at rest (so its sides show), number height
// and widest two-digit number, both as a part of the radius.
struct Pose { float tilt_x, tilt_y, num_h, num_w; };
static Pose die_pose(uint8_t sides)
{
    switch (sides) {
    case 4:  return {0.60f, -0.16f, 0.60f, 0.60f};
    case 6:  return {0.34f, -0.30f, 0.68f, 0.90f};
    case 8:  return {0.16f, -0.10f, 0.48f, 0.60f};
    case 10: return {0.10f, -0.08f, 0.46f, 0.62f};
    case 12: return {0.14f, -0.12f, 0.50f, 0.68f};
    default: return {0.06f, -0.05f, 0.36f, 0.50f};
    }
}

// One die as a real solid, worked out pixel by pixel like the coin. It always
// comes to rest with its result facing up; spin = radians still to turn.
static void draw_die(lv_draw_ctx_t *ctx, int i, int cx, int cy, float spin)
{
    static constexpr int MAX_W = 108;
    build_solid(s_sides);
    const Solid &so = s_solid;
    Pose po = die_pose(s_sides);
    if (s_planar) po.num_h = 1.0f;
    const float R = s_size * 0.55f;
    const int   n = s_sides;

    // Where the die points: result up, leaned back, then turned by the spin.
    int res = s_rolled ? s_final[i] : s_planar ? PLANAR_WALK : s_sides;
    V3 fz = so.n[res], fy = so.down[res], fx = cross(fy, fz);
    float ca = cosf(po.tilt_x), sa = sinf(po.tilt_x), cb = cosf(po.tilt_y), sb = sinf(po.tilt_y);
    V3 ax = unit({0.45f * (i % 3 - 1) + 0.2f, 1.0f, i & 1 ? 0.35f : -0.35f});
    float cs = cosf(spin), ss = sinf(spin);
    auto turn = [&](V3 v) {
        V3 p = {dot(v, fx), dot(v, fy), dot(v, fz)};
        p = {p.x, p.y * ca - p.z * sa, p.y * sa + p.z * ca};
        p = {p.x * cb + p.z * sb, p.y, p.z * cb - p.x * sb};
        V3 c = cross(ax, p);
        float k = dot(ax, p) * (1 - cs);
        return V3{p.x * cs + c.x * ss + ax.x * k, p.y * cs + c.y * ss + ax.y * k, p.z * cs + c.z * ss + ax.z * k};
    };

    // Theme colors
    const DieLook &lk = DICE[theme::current()];
    lv_color_t body = lv_color_hex(lk.body), face = lv_color_hex(lk.face), low = lv_color_hex(lk.grad ? lk.grad : lk.face);
    lv_color_t edge = lv_color_hex(lk.edge), ink = lv_color_hex(lk.ink);
    bool done = s_rolled && s_t >= (uint32_t)anim_ms();
    if (done && s_total == 1 && s_sides == 20 && (s_final[0] == 20 || s_final[0] == 1)) {   // natural 20 / 1
        face = low = s_final[0] == 20 ? theme::good() : theme::bad();
        body = lv_color_darken(face, 60);
        ink = lv_color_brightness(face) > 115 ? lv_color_black() : lv_color_white();
        edge = lv_color_darken(face, 110);
    }
    if (!s_rolled) {   // not rolled yet: the same die, faded into the background
        lv_color_t bg = theme::bg();
        body = lv_color_mix(body, bg, 110);
        face = lv_color_mix(face, bg, 110);
        low = lv_color_mix(low, bg, 110);
        edge = lv_color_mix(edge, bg, 130);
        ink = lv_color_mix(ink, bg, 190);
    }

    const float num_h = R * po.num_h;
    const Digits *dg = digits(s_planar ? &font_planar_44 : theme::num_font(num_h > 24 ? 40 : num_h > 15 ? 28 : 24));
    float fk = dg ? dg->dh / num_h : 1;                  // font pixels per screen pixel, on a face seen head on
    if (dg && n >= 10) {                                 // wide theme fonts: shrink until "20" fits
        float w = dg->adv[n == 20 ? 2 : 1] + dg->adv[n == 12 ? 2 : 0];
        fk = LV_MAX(fk, w / (R * po.num_w));
    }

    // Faces, front ones first. Each is z = c - gx * x - gy * y.
    // e[]: pixels to each of its edges, as x * ex + y * ey + e0 (inside > 0).
    // s, t: spot on the face in font pixels from the middle of its number.
    struct Face {
        float c, gx, gy;
        float ex[5], ey[5], e0[5];
        uint8_t to[5];               // face across that edge
        float sx, sy, s0, tx, ty, t0;
        uint8_t v;
        lv_color_t top, bot, ink;
        bool text;
    };
    uint8_t at[MAX_FACES + 1];       // [value]: index in f
    static Face f[MAX_FACES];        // static: easy on the LVGL task's stack
    const V3 L = unit({-0.45f, -0.65f, 0.75f});
    V3 rest = {fz.x, fz.y, fz.z};
    {   // light on the result face at rest = the theme's true color
        V3 p = {0, -sa, ca};
        rest = {p.z * sb, p.y, p.z * cb};
    }
    const float ref = dot(rest, L);
    const bool flat = theme::outline() || theme::mono();
    const float dist = so.in * R;
    int nf = 0, nb = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int v = 1; v <= n; v++) {
            V3 q = turn(so.n[v]);
            bool front = q.z >= 0;
            if (front != (pass == 0)) continue;
            Face &a = f[nf + nb];
            float z = front ? LV_MAX(q.z, 0.01f) : LV_MIN(q.z, -0.01f);
            a.c = dist / z; a.gx = q.x / z; a.gy = q.y / z;
            a.v = (uint8_t)v; at[v] = (uint8_t)(nf + nb);
            if (front) {
                float lit = (dot(q, L) - ref) * (flat ? 0.30f : 0.60f);
                uint8_t m = (uint8_t)(clamp01((q.z - 0.45f) * 2.2f) * 255);   // turned away: the darker body color
                a.top = shade(lv_color_mix(face, body, m), lit);
                a.bot = shade(lv_color_mix(low, body, m), lit);
                a.text = dg && q.z > 0.22f && dg->w[v % 10];
                a.ink = lv_color_mix(ink, a.top, (uint8_t)(clamp01((q.z - 0.2f) * 3.0f) * 255));
                if (a.text) {
                    V3 d = turn(so.down[v]), w = cross(d, q);
                    a.sx = (w.x - w.z * a.gx) * fk; a.sy = (w.y - w.z * a.gy) * fk; a.s0 = w.z * a.c * fk;
                    a.tx = (d.x - d.z * a.gx) * fk; a.ty = (d.y - d.z * a.gy) * fk; a.t0 = d.z * a.c * fk;
                }
                nf++;
            } else nb++;
        }
    // Edges. Those between a front and a back face make the outline.
    struct Cut { float x, y, c; };
    static Cut out[MAX_FACES * 2];
    int no = 0;
    for (int a = 0; a < nf; a++)
        for (int k = 0; k < so.edges; k++) {
            Face &p = f[a];
            int b = at[so.next[p.v][k]];
            const Face &q = f[b];
            float x = p.gx - q.gx, y = p.gy - q.gy, c = q.c - p.c;
            float m = sqrtf(x * x + y * y);
            m = (b < nf ? 1.0f : -1.0f) / LV_MAX(m, 1e-4f);
            p.to[k] = (uint8_t)b;
            p.ex[k] = x * m; p.ey[k] = y * m; p.e0[k] = c * m;
            if (b >= nf) out[no++] = {p.ex[k], p.ey[k], p.e0[k]};
        }
    const bool fade = low.full != face.full;
    const float line_w = s_size > 60 ? 1.5f : 0.9f;      // half on each side of an edge

    int ext = LV_MIN((int)(R + 2), MAX_W / 2 - 1);
    int x1 = LV_MAX(cx - ext, ctx->clip_area->x1), x2 = LV_MIN(cx + ext, ctx->clip_area->x2);
    int y1 = LV_MAX(cy - ext, ctx->clip_area->y1), y2 = LV_MIN(cy + ext, ctx->clip_area->y2);
    if (x1 > x2 || y1 > y2) return;

    static lv_color_t line[MAX_W];
    static lv_opa_t   mask[MAX_W];
    lv_area_t row;
    lv_draw_sw_blend_dsc_t bd;
    memset(&bd, 0, sizeof(bd));
    bd.blend_area = &row;
    bd.mask_area = &row;
    bd.mask_res = LV_DRAW_MASK_RES_CHANGED;
    bd.opa = LV_OPA_COVER;

    for (int y = y1; y <= y2; y++) {
        const float py = (float)(y - cy);
        // the part of this row that is on the die
        float from = (float)(x1 - cx), to = (float)(x2 - cx);
        for (int k = 0; k < no; k++) {
            float at0 = out[k].y * py + out[k].c + 0.5f;
            if (out[k].x > 1e-4f) from = LV_MAX(from, -at0 / out[k].x);
            else if (out[k].x < -1e-4f) to = LV_MIN(to, -at0 / out[k].x);
            else if (at0 < 0) to = from - 1;
        }
        if (to < from) continue;
        const int first = (int)ceilf(from) + cx - x1, last = (int)floorf(to) + cx - x1;
        if (last < first) continue;

        int a = 0;                                       // the front face here: the nearest plane
        {
            float px = (float)(first + x1 - cx), best = 1e9f;
            for (int j = 0; j < nf; j++) {
                float z = f[j].c - f[j].gx * px - f[j].gy * py;
                if (z < best) { best = z; a = j; }
            }
        }
        for (int k = first; k <= last; k++) {
            const float px = (float)(k + x1 - cx);
            float rim = 99, near = 99;                   // pixels to the outline / to the next front face
            for (int hop = 0; hop < 4; hop++) {          // step over an edge when we cross one
                const Face &p = f[a];
                int over = -1;
                rim = near = 99;
                for (int j = 0; j < so.edges; j++) {
                    float e = p.ex[j] * px + p.ey[j] * py + p.e0[j];
                    if (p.to[j] >= nf) rim = LV_MIN(rim, e);
                    else if (e < near) { near = e; over = p.to[j]; }
                }
                if (near >= 0 || over < 0) break;
                a = over;
            }
            mask[k] = (lv_opa_t)(cover(rim) * 255);

            const Face &fa = f[a];
            lv_color_t c = fade ? lv_color_mix(fa.bot, fa.top, (uint8_t)(clamp01(py / (2 * R) + 0.5f) * 255)) : fa.top;
            if (fa.text) {
                float t = fa.tx * px + fa.ty * py + fa.t0;
                if (fabsf(t) < dg->dh) {
                    float s = fa.sx * px + fa.sy * py + fa.s0;
                    int d1 = fa.v / 10, d0 = fa.v % 10;
                    // center on the ink, not on the uneven space around it
                    float w = d1 ? dg->adv[d1] - dg->ox[d1] + dg->ox[d0] + dg->w[d0] : dg->w[d0];
                    float s0 = s + w * 0.5f, o = 0;
                    if (d1) {
                        o = digit_ink(*dg, d1, s0, t + dg->top[d1]);
                        s0 -= dg->adv[d1] - dg->ox[d1];
                        o = LV_MAX(o, digit_ink(*dg, d0, s0 - dg->ox[d0], t + dg->top[d0]));
                    } else o = digit_ink(*dg, d0, s0, t + dg->top[d0]);
                    if (o > 0) c = lv_color_mix(fa.ink, c, (uint8_t)o);
                }
            }
            float e = LV_MAX(cover(line_w - near), cover(line_w * 1.6f - rim));
            if (e > 0) c = lv_color_mix(edge, c, (uint8_t)(e * 255));
            line[k] = c;
        }
        row.x1 = (lv_coord_t)(x1 + first);
        row.x2 = (lv_coord_t)(x1 + last);
        row.y1 = row.y2 = (lv_coord_t)y;
        bd.src_buf = line + first;
        bd.mask_buf = mask + first;
        lv_draw_sw_blend(ctx, &bd);
    }
}

// The coin is a solid disc turning about an axis across the screen, worked out
// pixel by pixel: a face (rim, raised letter, a glint that sweeps over it) and
// a ridged edge that shows as it tips. phase = half turns, roll = lean of the
// axis (radians), scale = size (smaller = further away).
static void draw_coin(lv_draw_ctx_t *ctx, int i, int cx, int cy, float phase, float roll, float scale)
{
    static constexpr float REST_TILT = 0.30f;   // lies tipped back a little, so its edge shows
    static constexpr float THICK = 0.11f;       // half thickness / radius
    static constexpr float RIM = 0.86f;
    static constexpr int MAX_W = 96;

    float ang = phase * (float)M_PI + REST_TILT;
    float ca = cosf(ang), sa = sinf(ang);
    int turns = (int)s_it[i].a0, half = (int)floorf(ang / (float)M_PI + 0.5f);
    bool heads = ((half - turns) % 2 == 0) == (s_final[i] != 0);
    if (!s_rolled) heads = true;

    const CoinLook &lk = COINS[theme::current()][heads ? 0 : 1];
    lv_color_t face = lv_color_hex(lk.face), rim = lv_color_hex(lk.rim), ink = lv_color_hex(lk.ink);
    lv_color_t low = lv_color_hex(lk.grad ? lk.grad : lk.face);
    if (!s_rolled) {
        lv_color_t bg = theme::bg();
        face = lv_color_mix(face, bg, 110);
        low = lv_color_mix(low, bg, 110);
        rim = lv_color_mix(rim, bg, 130);
        ink = lv_color_mix(ink, bg, 190);
    }

    float R = s_size * 0.5f * scale;
    float B = LV_MAX(R * fabsf(ca), 0.5f);              // the face is an ellipse R x B
    float d = R * THICK * fabsf(sa);                    // half of the edge that shows
    float up = ca >= 0 ? sa : -sa;                      // > 0: visible face looks up, toward the light
    float fc = up >= 0 ? -d : d;                        // its center, off the coin's center
    float lit = up - sinf(REST_TILT);                   // 0 at rest: true theme colors
    lit *= lit > 0 ? 0.45f : 0.5f;
    face = shade(face, lit);
    low = shade(low, lit);
    lv_color_t rim_lit = shade(rim, lit);
    bool fade = face.full != low.full;
    bool bevel = !theme::outline();                     // outline themes keep a clean glowing ring
    float glint = fabsf(up - sinf(REST_TILT)) < 0.03f ? 0 : 0.5f * fabsf(sa);
    float glint_at = up * 1.5f;
    float cr = cosf(roll), sr = sinf(roll);

    int ext = LV_MIN((int)(R + 2), MAX_W / 2 - 1);
    int x1 = LV_MAX(cx - ext, ctx->clip_area->x1), x2 = LV_MIN(cx + ext, ctx->clip_area->x2);
    int y1 = LV_MAX(cy - ext, ctx->clip_area->y1), y2 = LV_MIN(cy + ext, ctx->clip_area->y2);
    if (x1 > x2 || y1 > y2) return;

    static lv_color_t line[MAX_W];
    static lv_opa_t   mask[MAX_W];
    lv_area_t row;
    lv_draw_sw_blend_dsc_t bd;
    memset(&bd, 0, sizeof(bd));
    bd.blend_area = &row;
    bd.mask_area = &row;
    bd.src_buf = line;
    bd.mask_buf = mask;
    bd.mask_res = LV_DRAW_MASK_RES_CHANGED;
    bd.opa = LV_OPA_COVER;

    const float iR = 1 / R, iB = 1 / B;
    // Distance in pixels inside an R x B ellipse; well inside skips the square roots.
    auto inside = [&](float u, float v) {
        float x = u * iR, y = v * iB, f2 = x * x + y * y;
        if (f2 > 4) return -2.0f;
        float g2 = x * x * iR * iR + y * y * iB * iB;
        if (g2 < 1e-9f) return 9.0f;
        float a = (1 - f2) * 0.5f;                      // first-order distance to the outline
        return a * fabsf(a) > 4 * g2 ? 9.0f : a / sqrtf(g2);
    };

    for (int y = y1; y <= y2; y++) {
        int first = -1, last = -1;
        for (int x = x1; x <= x2; x++) {
            int k = x - x1;
            float px = (float)(x - cx), py = (float)(y - cy);
            float u = px * cr + py * sr, v = py * cr - px * sr;
            float av = fabsf(v) - d;
            float whole = LV_MIN(cover(inside(u, av > 0 ? av : 0)), cover(R - fabsf(u)));
            mask[k] = (lv_opa_t)(whole * 255);
            if (!mask[k]) { line[k] = rim; continue; }
            if (first < 0) first = k;
            last = k;

            float on_face = cover(inside(u, v - fc));
            lv_color_t c = rim;
            if (on_face < 1) {                          // the edge: round, with ridges
                float q = LV_MIN(fabsf(u * iR), 1.0f);
                float a = asinf(q);
                bool ridge = ((int)(a * R * 0.34f)) & 1;
                c = shade(rim, -0.18f - 0.45f * q * q - (ridge ? 0.22f : 0));
            }
            if (on_face > 0) {
                float fx = u * iR, fy = (v - fc) * iB, r2 = fx * fx + fy * fy;
                lv_color_t f = fade ? lv_color_mix(low, face, (uint8_t)(clamp01(fy * 0.5f + 0.5f) * 255)) : face;
                if (r2 < RIM * RIM) {
                    // letter, with a soft shadow at its lower right so it looks raised
                    float l = letter_cover(heads, fx, fy, R, B);
                    if (l < 1) {
                        float s = letter_cover(heads, fx - 1.5f * iR, fy - 1.5f * iB, R, B);
                        if (s > 0) f = shade(f, -0.35f * s);
                    }
                    if (l > 0) f = lv_color_mix(ink, f, (uint8_t)(l * 255));
                }
                float in_r = (RIM - 0.08f) * (RIM - 0.08f);
                if (r2 > in_r) {
                    float t = cover((sqrtf(r2) - RIM) * R);
                    // rim catches the light at the upper left, the face dips behind it
                    lv_color_t rc = bevel ? shade(rim_lit, -(fx + fy) * 0.28f) : rim_lit;
                    if (bevel && t < 1) f = shade(f, (fx + fy) * 0.16f);
                    f = lv_color_mix(rc, f, (uint8_t)(t * 255));
                }
                if (glint > 0) {
                    float b = 1 - fabsf(fx * 0.5f + fy * 0.87f - glint_at) * 3.2f;
                    if (b > 0) f = shade(f, b * glint);
                }
                c = on_face >= 1 ? f : lv_color_mix(f, c, (uint8_t)(on_face * 255));
            }
            line[k] = c;
        }
        if (first < 0) continue;
        row.x1 = (lv_coord_t)(x1 + first);
        row.x2 = (lv_coord_t)(x1 + last);
        row.y1 = row.y2 = (lv_coord_t)y;
        bd.src_buf = line + first;
        bd.mask_buf = mask + first;
        lv_draw_sw_blend(ctx, &bd);
    }
}

// How high things may jump without leaving the area.
static int lift() { int l = s_it[0].y - s_size / 2 - 2; return l > 34 ? 34 : l < 6 ? 6 : l; }

static void area_draw_cb(lv_event_t *e)
{
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t co;
    lv_obj_get_coords(s_area, &co);
    for (int i = 0; i < s_count; i++) {
        float raw, p = s_rolled ? item_p(i, &raw) : 1;
        if (!s_rolled) raw = 1;
        int cx = co.x1 + s_it[i].x + (int)(s_it[i].dx * (1 - p));
        int cy = co.y1 + s_it[i].y;
        if (s_kind == K_DICE) {
            // bounces that get smaller as it rolls in
            cy -= (int)(lift() * fabsf(sinf(raw * 3.0f * (float)M_PI)) * (1 - raw) * (1 - raw));
            draw_die(ctx, i, cx, cy, -s_it[i].a0 * (1 - p));
        } else {
            // one high toss (further away = smaller), then a little bounce
            static constexpr float LAND = 0.80f;
            float up = raw < LAND ? sinf(raw / LAND * (float)M_PI)
                                  : 0.12f * sinf((raw - LAND) / (1 - LAND) * (float)M_PI);
            float scale = 1 - 0.28f * up;
            int room = s_it[i].y - (int)(s_size * 0.36f) - 3;
            cy -= (int)(LV_CLAMP(4, room, 44) * up);
            // spins steadily until it lands, then rocks on the table and settles
            float air = LV_MIN(raw / LAND, 1.0f);
            float phase = s_it[i].a0 * air * (1.2f - 0.2f * air);
            float rest = raw > LAND ? 1 - (raw - LAND) / (1 - LAND) : 0;
            phase += 0.13f * rest * sinf((1 - rest) * 4 * (float)M_PI);
            float roll = (i & 1 ? 0.55f : -0.55f) * (1 - raw) * sinf(raw * 5.0f);   // the axis sways, then levels out
            draw_coin(ctx, i, cx, cy, phase, roll, scale);
        }
    }
}

// Lays out the items for the current kind and count.
static void layout()
{
    const bool big_roll = s_rolled && sets() > 1;   // every set the same size, so nothing jumps
    const bool many = s_count > 3 || big_roll;
    int h = s_count == 1 && !many ? AREA_H_ONE : many ? AREA_H_MANY : AREA_H;
    lv_obj_set_height(s_area, h);
    lv_obj_update_layout(s_area);
    int w = lv_obj_get_width(s_area);
    int cols = !many ? s_count : s_count == 4 ? 2 : 3, rows = s_count > 3 ? 2 : 1;
    s_size = s_count == 1 && !many ? 88 : many ? 56 : 68;
    if (s_kind == K_COIN && (s_count > 1 || many)) s_size -= 4;
    int gapx = s_size + (many ? 34 : 22), gapy = many ? 65 : s_size + 6;
    int top = many ? (rows == 1 ? AREA_H_MANY / 2 + 6 : 37) : h - 8 - gapy / 2 + 4;     // one row: keep the toss room above
    // two rows: the dice get the space, the total under them is smaller
    lv_obj_set_style_text_font(s_big, many ? &lv_font_montserrat_20 : &lv_font_montserrat_32, 0);
    for (int i = 0; i < s_count; i++) {
        int r = i / cols, c = i % cols;
        int in_row = r == rows - 1 ? s_count - r * cols : cols;
        s_it[i].x = (int16_t)(w / 2 + (c - (in_row - 1) / 2.0f) * gapx);
        s_it[i].y = (int16_t)(s_count == 1 && !many ? 72 : top + r * gapy);
    }
}

// Updates the text under the animation (final result, or a hint).
static void show_text()
{
    char big[32] = "", sub[64];
    lv_color_t col = theme::text();
    bool done = s_rolled && s_t >= (uint32_t)anim_ms();
    if (s_planar) {
        int v = s_final[0];
        if (!s_rolled) snprintf(sub, sizeof(sub), "Planar die");
        else if (done) {
            snprintf(big, sizeof(big), v == PLANAR_WALK ? "Planeswalk!" : v == PLANAR_CHAOS ? "Chaos ensues!" : "Blank");
            snprintf(sub, sizeof(sub), v == PLANAR_WALK ? "Go to the next plane" : v == PLANAR_CHAOS ? "The plane's chaos ability triggers" : "Nothing happens");
        } else snprintf(sub, sizeof(sub), "Rolling...");
    } else if (!s_rolled) {
        snprintf(sub, sizeof(sub), s_num > 1 ? "Tap Roll for %dd%d" : "Tap a die to roll it", s_num, s_kind == K_COIN ? 2 : s_sides);
    } else if (s_total > 1) {   // "31 so far", then the total; the results on screen go in the box below
        int upto = s_over ? s_total : LV_MIN(s_total, s_set * SET + (done ? SET : 0));
        int sum = 0, n = 0;
        sub[0] = 0;
        for (int i = 0; i < upto; i++) sum += s_all[i];
        if (upto) {
            const char *tail = s_over ? "" : " so far";
            if (s_kind == K_DICE) snprintf(big, sizeof(big), s_over ? "Total %d" : "%d so far", sum);
            else snprintf(big, sizeof(big), "%d head%s, %d tail%s%s", sum, sum == 1 ? "" : "s", upto - sum, upto - sum == 1 ? "" : "s", tail);
        }
        if (done) {
            for (int i = 0; i < s_count && n < (int)sizeof(sub) - 6; i++)
                n += s_kind == K_DICE ? snprintf(sub + n, sizeof(sub) - n, i ? " + %d" : "%d", s_final[i])
                                      : snprintf(sub + n, sizeof(sub) - n, i ? " - %c" : "%c", s_final[i] ? 'H' : 'T');
        }
    } else if (s_kind == K_DICE) {
        int v = s_final[0];
        snprintf(sub, sizeof(sub), "1d%d", s_sides);
        if (done) snprintf(big, sizeof(big), "%d", v);   // the faces are small, so repeat it large
        if (done && s_sides == 20 && (v == 20 || v == 1)) {
            snprintf(sub, sizeof(sub), v == 20 ? "Natural 20!" : "Natural 1");
            col = v == 20 ? theme::good() : theme::bad();
        }
    } else {
        if (done) snprintf(big, sizeof(big), "%s", s_final[0] ? "Heads" : "Tails");
        snprintf(sub, sizeof(sub), "Coin flip");
    }
    lv_label_set_text(s_big, big);
    lv_obj_set_style_text_color(s_big, col, 0);
    lv_label_set_text(s_sub, sub);
    const bool boxed = s_rolled && s_total > 1;
    if (boxed) {   // the box takes the place of the line; the set number only shows when there are more sets
        const bool chip = sets() > 1;
        lv_obj_t *c = lv_obj_get_parent(s_set_lbl);
        if (chip) lv_obj_clear_flag(c, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(c, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text_fmt(s_set_lbl, "Set %d of %d", s_set + 1, sets());
        lv_obj_set_width(s_set_nums, SET_BOX_W - (chip ? SET_CHIP_W : 0));   // centered in the room that is left
        lv_label_set_text(s_set_nums, sub);
        lv_label_set_text(s_sub, "");
        lv_obj_clear_flag(s_set_box, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_set_box, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_rolled && s_over && sets() > 1) lv_obj_clear_flag(s_more, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(s_more, LV_OBJ_FLAG_HIDDEN);
    lv_obj_align_to(s_big, s_area, LV_ALIGN_OUT_BOTTOM_MID, 0, !boxed && s_count > 3 ? 1 : -2);
}

static void begin_set(int set);

static void stop_anim()
{
    if (s_anim) { lv_timer_del(s_anim); s_anim = nullptr; }
}

static void anim_cb(lv_timer_t *)
{
    uint32_t t = lv_tick_get() - s_start;
    bool snd = session_settings().sound, landed = s_t >= (uint32_t)anim_ms();
    if (t >= (uint32_t)anim_ms()) {
        if (!landed) {
            s_t = anim_ms();
            s_over = s_set + 1 == sets();
            lv_obj_invalidate(s_area);
            show_text();
            if (s_kind == K_DICE) ui_sound_up();   // the coin sound has its own landing
        }
        if (s_over) stop_anim();
        else if (t >= (uint32_t)(anim_ms() + SET_PAUSE_MS)) begin_set(s_set + 1);
        return;
    }
    s_t = t;
    if (s_kind == K_DICE && s_t >= s_it[0].next_tick) {   // rattle, slower and slower
        float raw;
        item_p(0, &raw);
        s_it[0].next_tick = s_t + 50 + (uint32_t)(raw * 160);
        if (snd && raw < 0.8f) audio_tone(2200, 6);
    }
    lv_obj_invalidate(s_area);
}

// Puts a set of the roll on screen, at rest on its results.
static void show_set(int set)
{
    s_set = (uint8_t)set;
    s_count = (uint8_t)LV_MIN(SET, s_total - set * SET);
    for (int i = 0; i < s_count; i++) s_final[i] = s_all[set * SET + i];
    layout();
    for (int i = 0; i < s_count; i++) {
        Item &it = s_it[i];
        it.delay = (int16_t)(i * 40 + (s_kind == K_COIN && i == 0 ? 0 : rnd(30)));   // first coin: in time with the sound
        if (s_kind == K_DICE) {
            it.dx = (int16_t)((rnd(2) ? 1 : -1) * (60 + rnd(60)));
            it.a0 = (it.dx > 0 ? -1.0f : 1.0f) * (6.0f + rnd(60) / 10.0f);   // radians of roll
        } else {
            it.dx = 0;
            it.a0 = (float)(7 + rnd(4));   // half turns
        }
        it.next_tick = 0;
    }
    s_t = anim_ms();
    lv_obj_invalidate(s_area);
}

// The same, but it rolls in first.
static void begin_set(int set)
{
    show_set(set);
    s_t = 0;
    s_start = lv_tick_get();
    show_text();
    if (!s_anim) s_anim = lv_timer_create(anim_cb, FRAME_MS, nullptr);
    anim_cb(nullptr);
    if (s_kind == K_COIN && session_settings().sound) audio_coin();
}

static void start(Kind k, int count)
{
    s_kind = k;
    s_rolled = true;
    s_over = false;
    s_total = (uint8_t)count;
    for (int i = 0; i < count; i++)   // decided now; the animation is just for show
        s_all[i] = (uint8_t)(k == K_COIN ? rnd(2) : 1 + rnd(s_sides));
    begin_set(0);
}

// Tapping the result of a bigger roll: skips to the total while it is still
// rolling, then leafs through the sets.
static void result_cb(lv_event_t *)
{
    if (!s_rolled || sets() < 2) return;
    int next = s_over ? (s_set + 1) % sets() : sets() - 1;
    stop_anim();
    s_over = true;
    show_set(next);
    show_text();
    ui_sound_click();
}

// Shows the selected dice, not rolled yet.
static void preview()
{
    stop_anim();
    s_rolled = false;
    s_count = s_planar ? 1 : LV_MIN(s_num, SET);
    layout();
    for (int i = 0; i < s_count; i++) { s_it[i].dx = 0; s_it[i].a0 = 0; }
    show_text();
    lv_obj_invalidate(s_area);
}

// The dice buttons: each is the flat outline of its die with the name inside.
// Corners in 1/100 of half the button's drawing size, clockwise from the top.
struct Outline { int8_t n; int8_t p[6][2]; int8_t mid_y; };   // n 0 = round (the coin), mid_y = middle of the shape
static const Outline OUTLINES[sizeof(SIDES)] = {
    {0, {}, 0},                                                              // D2: coin
    {3, {{0, -96}, {110, 90}, {-110, 90}}, 30},                              // D4: triangle
    {4, {{-86, -86}, {86, -86}, {86, 86}, {-86, 86}}, 0},                    // D6: square
    {4, {{0, -100}, {100, 0}, {0, 100}, {-100, 0}}, 0},                      // D8: diamond
    {4, {{0, -100}, {102, 26}, {0, 100}, {-102, 26}}, 13},                    // D10: kite
    {5, {{0, -100}, {100, -26}, {62, 92}, {-62, 92}, {-100, -26}}, 0},       // D12: pentagon
    {6, {{0, -100}, {90, -50}, {90, 50}, {0, 100}, {-90, 50}, {-90, -50}}, 0},   // D20: hexagon
    {4, {{-86, -86}, {86, -86}, {86, 86}, {-86, 86}}, 0},                    // planar die: square with its symbol
};

static void shape_draw_cb(lv_event_t *e)
{
    lv_obj_t *o = lv_event_get_target(e);
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    int k = (int)(uintptr_t)lv_event_get_user_data(e);
    const Outline &ol = OUTLINES[k];
    lv_area_t co;
    lv_obj_get_coords(o, &co);
    int cx = (co.x1 + co.x2) / 2, cy = (co.y1 + co.y2) / 2;
    float half = (LV_MIN(lv_obj_get_width(o), lv_obj_get_height(o)) - 8) / 2.0f;

    const DieLook &dl = DICE[theme::current()];
    const CoinLook &cl = COINS[theme::current()][0];
    uint32_t face = ol.n ? dl.face : cl.face, edge = ol.n ? dl.edge : cl.rim, grad = ol.n ? dl.grad : cl.grad;
    bool down = lv_obj_has_state(o, LV_STATE_PRESSED);
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    // the edge color first, then the face a little smaller on top
    static constexpr float EDGE_W = 3.0f;
    for (int pass = 0; pass < 2; pass++) {
        lv_color_t c = lv_color_hex(pass ? face : edge);
        d.bg_color = down ? lv_color_mix(c, theme::bg(), 150) : c;
        if (pass && grad) {
            d.bg_grad.dir = LV_GRAD_DIR_VER;
            d.bg_grad.stops_count = 2;
            d.bg_grad.stops[0].color = d.bg_color;
            d.bg_grad.stops[0].frac = 0;
            d.bg_grad.stops[1].color = down ? lv_color_mix(lv_color_hex(grad), theme::bg(), 150) : lv_color_hex(grad);
            d.bg_grad.stops[1].frac = 255;
        }
        if (!ol.n) {
            int r = (int)half - (pass ? (int)EDGE_W : 0);
            lv_area_t a = {(lv_coord_t)(cx - r), (lv_coord_t)(cy - r), (lv_coord_t)(cx + r), (lv_coord_t)(cy + r)};
            d.radius = LV_RADIUS_CIRCLE;
            lv_draw_rect(ctx, &d, &a);
            continue;
        }
        lv_point_t pt[6];
        for (int i = 0; i < ol.n; i++) {
            float x = ol.p[i][0] * half / 100, y = ol.p[i][1] * half / 100;
            if (pass) {   // move the corner in so both sides next to it shift by EDGE_W
                const int8_t *q = ol.p[(i + ol.n - 1) % ol.n], *t = ol.p[(i + 1) % ol.n], *m = ol.p[i];
                float ax = m[0] - q[0], ay = m[1] - q[1], bx = t[0] - m[0], by = t[1] - m[1];
                float la = sqrtf(ax * ax + ay * ay), lb = sqrtf(bx * bx + by * by);
                ax /= la; ay /= la; bx /= lb; by /= lb;
                float s = EDGE_W / (ax * by - ay * bx);
                x += (bx - ax) * s;
                y += (by - ay) * s;
            }
            pt[i] = {(lv_coord_t)lroundf(cx + x), (lv_coord_t)lroundf(cy + y)};
        }
        lv_draw_polygon(ctx, &d, pt, ol.n);
    }

    // The name, centered by the ink of its letters (a label centers the
    // letter spacing too, which leaves the text a little off).
    char t[6];
    if (SIDES[k]) snprintf(t, sizeof(t), "D%d", SIDES[k]);
    else snprintf(t, sizeof(t), "%d", PLANAR_WALK);
    lv_draw_label_dsc_t ld;
    lv_draw_label_dsc_init(&ld);
    ld.font = !SIDES[k] ? &font_planar_26 : k == 1 || k == 4 ? &lv_font_montserrat_14 : &lv_font_montserrat_16;   // less room in the D4 and D10
    ld.color = lv_color_hex(ol.n ? dl.ink : cl.ink);
    int x = 0, x0 = 0, x1 = 0, top = 0, cap = 0;   // pen position, then the ink's left, right, top and height
    for (int i = 0; t[i]; i++) {
        lv_font_glyph_dsc_t g;
        lv_font_get_glyph_dsc(ld.font, &g, t[i], t[i + 1]);
        if (i == 0) {
            x0 = g.ofs_x;
            cap = g.box_h;
            top = ld.font->line_height - ld.font->base_line - g.box_h - g.ofs_y;
        }
        x1 = x + g.ofs_x + g.box_w;
        x += g.adv_w;
    }
    lv_area_t ta;
    ta.x1 = (lv_coord_t)(cx - (x1 - x0) / 2 - x0);
    ta.y1 = (lv_coord_t)(cy + lroundf(ol.mid_y * half / 100) - cap / 2 - top);
    ta.x2 = (lv_coord_t)(ta.x1 + x + 2);
    ta.y2 = (lv_coord_t)(ta.y1 + ld.font->line_height - 1);
    lv_draw_label(ctx, &ld, &ta, t, nullptr);
}

// Which turn it is, so the planar die is free again on the next one. Without
// the turn tracker this only changes with a new game (then: Reset cost).
static uint32_t turn_key()
{
    const Game &g = session_game();
    return g.state().game_id * 31u + (uint32_t)g.turn() * MAX_PLAYERS + (uint32_t)(g.turn_player() + 1);
}

static bool plane_new_turn()
{
    uint32_t k = turn_key();
    if (k == s_plane_turn) return false;
    s_plane_turn = k;
    s_plane_rolls = 0;
    return true;
}

static void set_hidden(lv_obj_t *o, bool hide)
{
    if (hide) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
}

// Marks the picked die and names it on the Roll button.
static void show_pick()
{
    int sides = s_planar ? 0 : s_kind == K_COIN ? 2 : s_sides;
    for (int k = 0; k < (int)sizeof(SIDES); k++) {
        if (SIDES[k] == sides) lv_obj_add_state(s_shape[k], LV_STATE_CHECKED);
        else lv_obj_clear_state(s_shape[k], LV_STATE_CHECKED);
    }
    lv_obj_t *txt = lv_obj_get_child(s_roll_btn, 0);
    set_hidden(s_minus, s_planar);      // one planar die at a time: its cost takes the counter's place
    set_hidden(s_count_lbl, s_planar);
    set_hidden(s_plus, s_planar);
    set_hidden(s_reset_btn, !s_planar);
    lv_obj_set_style_text_font(txt, s_planar ? &lv_font_montserrat_20 : &lv_font_montserrat_22, 0);
    if (!s_planar) { lv_label_set_text_fmt(txt, "Roll %dd%d", s_num, sides); return; }
    plane_new_turn();
    if (s_plane_rolls) {
        lv_label_set_text_fmt(txt, "Roll: %d mana", s_plane_rolls);
        lv_obj_clear_state(s_reset_btn, LV_STATE_DISABLED);
        lv_obj_clear_state(lv_obj_get_child(s_reset_btn, 0), LV_STATE_DISABLED);
    } else {
        lv_label_set_text(txt, "Roll: free");
        lv_obj_add_state(s_reset_btn, LV_STATE_DISABLED);
        lv_obj_add_state(lv_obj_get_child(s_reset_btn, 0), LV_STATE_DISABLED);
    }
}

// Tapping a die (or the D2 coin) picks it and rolls one right away.
static void die_cb(lv_event_t *e)
{
    int sides = SIDES[(int)(uintptr_t)lv_event_get_user_data(e)];
    s_planar = !sides;
    if (s_planar) {   // only picks it: a roll costs mana, so that takes the Roll button
        s_kind = K_DICE;
        s_sides = 6;
        preview();
        show_pick();
        ui_sound_click();
        return;
    }
    if (sides != 2) s_sides = (uint8_t)sides;
    start(sides == 2 ? K_COIN : K_DICE, 1);
    show_pick();
}

// The Roll button rolls as many of the picked die as the counter says.
static void roll_cb(lv_event_t *)
{
    if (!s_planar) { start(s_kind, s_num); return; }
    if (s_anim) return;   // still rolling: a second tap must not cost mana
    plane_new_turn();
    if (s_plane_rolls < 99) s_plane_rolls++;
    start(K_DICE, 1);
    show_pick();
}

static void reset_cost_cb(lv_event_t *)
{
    s_plane_rolls = 0;
    show_pick();
    ui_sound_click();
}

static void shape_button(lv_obj_t *parent, int k, int w, int h)
{
    lv_obj_t *b = lv_obj_create(parent);
    s_shape[k] = b;
    theme::plain(b);
    lv_obj_set_style_radius(b, theme::rad(10), 0);   // the picked one sits on a lit plate
    lv_obj_set_style_bg_color(b, theme::accent(), LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(b, LV_OPA_40, LV_STATE_CHECKED);
    lv_obj_set_size(b, w, h);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    touch_guard(b);
    lv_obj_add_event_cb(b, shape_draw_cb, LV_EVENT_DRAW_MAIN, (void *)(uintptr_t)k);
    lv_obj_add_event_cb(b, [](lv_event_t *e) { lv_obj_invalidate(lv_event_get_target(e)); }, LV_EVENT_PRESSED, nullptr);
    lv_obj_add_event_cb(b, [](lv_event_t *e) { lv_obj_invalidate(lv_event_get_target(e)); }, LV_EVENT_RELEASED, nullptr);
    lv_obj_add_event_cb(b, [](lv_event_t *e) { lv_obj_invalidate(lv_event_get_target(e)); }, LV_EVENT_PRESS_LOST, nullptr);
    lv_obj_add_event_cb(b, die_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)k);
}

static void count_cb(lv_event_t *e)
{
    int d = (int)(intptr_t)lv_event_get_user_data(e);
    int c = s_num + d;
    if (lv_event_get_code(e) != LV_EVENT_SHORT_CLICKED)   // held: 5, 10, 15, 20
        c = d > 0 ? (s_num / 5 + 1) * 5 : (s_num - 1) / 5 * 5;
    c = LV_CLAMP(1, c, MAX_ROLL);
    if (c == s_num) return;
    s_num = (uint8_t)c;
    lv_label_set_text_fmt(s_count_lbl, "%d", s_num);
    show_pick();
    preview();
    ui_sound_click();
}

static lv_obj_t *count_button(lv_obj_t *parent, const char *txt, int d)
{
    lv_obj_t *b = theme::button(parent, txt, 48, 46, nullptr, nullptr);
    lv_obj_add_event_cb(b, count_cb, LV_EVENT_SHORT_CLICKED, (void *)(intptr_t)d);
    lv_obj_add_event_cb(b, count_cb, LV_EVENT_LONG_PRESSED, (void *)(intptr_t)d);
    lv_obj_add_event_cb(b, count_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t)d);
    return b;
}

static void build_dice(lv_obj_t *tab)
{
    // Result
    lv_obj_t *res = lv_obj_create(tab);
    theme::plain(res);
    lv_obj_set_size(res, lv_pct(100), 190);
    lv_obj_set_style_bg_color(res, theme::bg(), 0);
    lv_obj_set_style_bg_opa(res, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(res, theme::rad(14), 0);
    theme::trim(res);
    touch_guard(res);
    lv_obj_add_event_cb(res, result_cb, LV_EVENT_CLICKED, nullptr);
    s_more = theme::label(res, LV_SYMBOL_RIGHT, &lv_font_montserrat_20, theme::text_dim());
    lv_obj_align(s_more, LV_ALIGN_RIGHT_MID, -10, -20);
    s_set_box = lv_obj_create(res);
    theme::plain(s_set_box);
    lv_obj_set_size(s_set_box, SET_BOX_W, 26);
    lv_obj_align(s_set_box, LV_ALIGN_BOTTOM_MID, 0, -5);
    lv_obj_set_style_bg_color(s_set_box, theme::surface_hi(), 0);
    lv_obj_set_style_bg_opa(s_set_box, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_set_box, theme::rad(8), 0);
    theme::trim(s_set_box, 0, 1);
    lv_obj_clear_flag(s_set_box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *chip = lv_obj_create(s_set_box);   // the set number sits in a brighter box of its own
    theme::plain(chip);
    lv_obj_set_size(chip, SET_CHIP_W, 26);
    lv_obj_align(chip, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_color(chip, theme::accent(), 0);
    lv_obj_set_style_bg_opa(chip, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(chip, theme::rad(8), 0);
    theme::trim(chip, 0, 1);
    lv_obj_clear_flag(chip, LV_OBJ_FLAG_CLICKABLE);
    bool pale = lv_color_brightness(theme::accent()) > 150;   // small text: black where white would wash out
    s_set_lbl = theme::label(chip, "", &lv_font_montserrat_16, pale ? lv_color_black() : theme::on(theme::accent()));
    lv_obj_center(s_set_lbl);
    s_set_nums = theme::label(s_set_box, "", &lv_font_montserrat_16, theme::text());
    lv_obj_set_style_text_align(s_set_nums, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_set_nums, LV_ALIGN_RIGHT_MID, 0, 0);
    s_area = lv_obj_create(res);
    theme::plain(s_area);
    lv_obj_set_size(s_area, lv_pct(100), AREA_H);
    lv_obj_align(s_area, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_clear_flag(s_area, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_area, area_draw_cb, LV_EVENT_DRAW_MAIN, nullptr);
    s_big = theme::label(res, "", &lv_font_montserrat_32, theme::text());
    lv_obj_set_style_text_align(s_big, LV_TEXT_ALIGN_CENTER, 0);
    s_sub = theme::label(res, "", &lv_font_montserrat_16, theme::text_dim());
    lv_obj_align(s_sub, LV_ALIGN_BOTTOM_MID, 0, -8);
    lv_label_set_long_mode(s_sub, LV_LABEL_LONG_DOT);
    lv_obj_set_style_max_width(s_sub, 280, 0);
    lv_obj_set_style_text_align(s_sub, LV_TEXT_ALIGN_CENTER, 0);
    preview();

    // Dice: D2 D4 D6 D8 over D10 D12 D20 and the planar die
    static constexpr int SH = 56;
    lv_obj_t *dr = lv_obj_create(tab);
    theme::plain(dr);
    lv_obj_set_size(dr, lv_pct(100), 2 * SH + 2);
    lv_obj_set_flex_flow(dr, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(dr, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(dr, 2, 0);
    lv_obj_set_style_pad_column(dr, 0, 0);
    for (int i = 0; i < (int)sizeof(SIDES); i++) shape_button(dr, i, 70, SH);

    // How many, then Roll
    lv_obj_t *cr = lv_obj_create(tab);
    theme::plain(cr);
    lv_obj_set_size(cr, lv_pct(100), 48);
    lv_obj_set_flex_flow(cr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(cr, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(cr, 6, 0);
    s_minus = count_button(cr, LV_SYMBOL_MINUS, -1);
    s_count_lbl = theme::label(cr, "", &lv_font_montserrat_24, theme::text());
    lv_label_set_text_fmt(s_count_lbl, "%d", s_num);
    lv_obj_set_width(s_count_lbl, 32);
    lv_obj_set_style_text_align(s_count_lbl, LV_TEXT_ALIGN_CENTER, 0);
    s_plus = count_button(cr, LV_SYMBOL_PLUS, 1);
    s_reset_btn = theme::button(cr, "Reset cost", 120, 46, reset_cost_cb, nullptr);
    lv_obj_set_style_text_font(lv_obj_get_child(s_reset_btn, 0), &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_opa(lv_obj_get_child(s_reset_btn, 0), LV_OPA_40, LV_STATE_DISABLED);
    s_roll_btn = theme::button(cr, "", 100, 46, roll_cb, nullptr);
    lv_obj_set_flex_grow(s_roll_btn, 1);
    theme::set_fill(s_roll_btn, theme::accent());
    lv_obj_set_style_text_font(lv_obj_get_child(s_roll_btn, 0), &lv_font_montserrat_22, 0);
    show_pick();
    // a linked board can pass the turn while this is open
    if (!s_plane_timer) s_plane_timer = lv_timer_create([](lv_timer_t *) {
        if (s_planar && s_roll_btn && plane_new_turn()) show_pick();
    }, 300, nullptr);
}

// ---------------------------------------------------------------- calculator
// Type a sum (+ - x /, times and divide first), pick one or more players,
// then Lose or Gain applies the result to each of them.

static constexpr int CALC_LEN = 40, CALC_MAX = 99999;
static char      s_expr[CALC_LEN];
static uint8_t   s_targets;                       // bit per player
static lv_obj_t *s_expr_lbl, *s_res_lbl, *s_msg_lbl, *s_tgt_btn[MAX_PLAYERS], *s_lose_btn, *s_gain_btn, *s_cmd_btn, *s_inf_btn, *s_cmd_pick;

static bool is_op(char c) { return c == '+' || c == '-' || c == '*' || c == '/'; }

// Evaluates s_expr (times and divide before plus and minus); a trailing
// operator is ignored. Returns false on divide by 0.
static bool calc_eval(long *out)
{
    long sum = 0, term = 0, num = 0;
    char add = '+', mul = 0;   // pending + / - for the term, pending x / / inside it
    bool have = false;
    for (const char *c = s_expr;; c++) {
        if (*c >= '0' && *c <= '9') { num = num * 10 + (*c - '0'); have = true; continue; }
        if (have) {   // a number just ended: fold it into the term
            if (!mul) term = num;
            else if (mul == '*') term *= num;
            else { if (!num) return false; term /= num; }
        }
        if (*c == '*' || *c == '/') {
            if (have) mul = *c;
        } else {      // + - or the end close the term
            if (have || mul) sum += add == '+' ? term : -term;
            if (!*c) break;
            add = *c; mul = 0; term = 0;
        }
        num = 0; have = false;
        if (term > CALC_MAX * 10) term = CALC_MAX * 10;
        if (term < -CALC_MAX * 10) term = -CALC_MAX * 10;
    }
    if (sum > CALC_MAX) sum = CALC_MAX;
    if (sum < -CALC_MAX) sum = -CALC_MAX;
    *out = sum;
    return true;
}

static void calc_refresh()
{
    if (!s_expr_lbl) return;
    // show x and / as the real signs
    char shown[CALC_LEN * 3];
    int n = 0;
    for (const char *c = s_expr; *c && n < (int)sizeof(shown) - 6; c++) {
        const char *rep = *c == '*' ? " x " : *c == '/' ? " / " : *c == '+' ? " + " : *c == '-' ? " - " : nullptr;
        if (rep) n += snprintf(shown + n, sizeof(shown) - n, "%s", rep);
        else shown[n++] = *c;
    }
    shown[n] = 0;
    lv_label_set_text(s_expr_lbl, s_expr[0] ? shown : "Type a number");
    long v = 0;
    bool ok = calc_eval(&v);
    if (!ok) lv_label_set_text(s_res_lbl, "can't / 0");
    else lv_label_set_text_fmt(s_res_lbl, "%ld", v);
    bool can = ok && v > 0 && s_targets;   // the button says which way; the sum is the amount
    lv_obj_t *ab[4] = {s_lose_btn, s_gain_btn, s_cmd_btn, s_inf_btn};
    for (lv_obj_t *b : ab) {
        if (!b) continue;
        if (can) lv_obj_clear_state(b, LV_STATE_DISABLED); else lv_obj_add_state(b, LV_STATE_DISABLED);
    }
    for (int i = 0; i < session_game().num_players(); i++) {
        bool on = s_targets & (1u << i);
        lv_obj_set_style_border_width(s_tgt_btn[i], on ? 3 : theme::gold_trim() ? 2 : 0, 0);
        lv_obj_set_style_border_color(s_tgt_btn[i], on || !theme::gold_trim() ? (theme::light() ? lv_color_black() : lv_color_white()) : lv_color_hex(0xC9A227), 0);
        lv_obj_set_style_bg_opa(s_tgt_btn[i], on ? LV_OPA_COVER : LV_OPA_40, 0);
        if (theme::current() == theme::THEME_CODE) {
            // Black names on every player, so unselected ones are only slightly
            // faded. Selected: bright green ring, with a black line inside it to
            // set it off from the green player's own color.
            lv_obj_t *b = s_tgt_btn[i];
            lv_obj_set_style_text_color(lv_obj_get_child(b, 0), lv_color_black(), 0);
            lv_obj_set_style_bg_opa(b, on ? LV_OPA_COVER : LV_OPA_80, 0);
            lv_obj_set_style_border_width(b, on ? 2 : 0, 0);
            lv_obj_set_style_border_color(b, lv_color_black(), 0);
            lv_obj_set_style_outline_width(b, on ? 2 : 0, 0);
            lv_obj_set_style_outline_color(b, theme::accent(), 0);
            lv_obj_set_style_outline_opa(b, LV_OPA_COVER, 0);
        }
    }
}

static void key_cb(lv_event_t *e)
{
    char k = (char)(uintptr_t)lv_event_get_user_data(e);
    int n = (int)strlen(s_expr);
    if (k == 'C') s_expr[0] = 0;
    else if (k == '<') { if (n) s_expr[n - 1] = 0; }
    else if (is_op(k)) {
        if (!n) { if (k == '-') { s_expr[0] = '0'; s_expr[1] = '-'; s_expr[2] = 0; } }
        else if (is_op(s_expr[n - 1])) s_expr[n - 1] = k;   // change the operator
        else if (n < CALC_LEN - 1) { s_expr[n] = k; s_expr[n + 1] = 0; }
    } else if (n < CALC_LEN - 1) {
        int digits = 0;
        for (int i = n - 1; i >= 0 && !is_op(s_expr[i]); i--) digits++;
        if (digits < 5) { s_expr[n] = k; s_expr[n + 1] = 0; }
    }
    lv_label_set_text(s_msg_lbl, "");
    ui_sound_click();
    calc_refresh();
}

static void target_cb(lv_event_t *e)
{
    int i = (int)(uintptr_t)lv_event_get_user_data(e);
    s_targets ^= (uint8_t)(1u << i);
    ui_sound_click();
    calc_refresh();
}

static void all_cb(lv_event_t *)
{
    int n = session_game().num_players();
    uint8_t all = (uint8_t)((1u << n) - 1);
    s_targets = s_targets == all ? 0 : all;
    ui_sound_click();
    calc_refresh();
}

// user data: -1 damage, 1 heal, 2 infect (poison counters)
static void apply_cb(lv_event_t *e)
{
    int mode = (int)(intptr_t)lv_event_get_user_data(e);
    int sign = mode == 2 ? 1 : mode;
    Stat st = mode == 2 ? Stat::Poison : Stat::Life;
    long v;
    if (!calc_eval(&v) || v <= 0 || !s_targets) return;
    Game &g = session_game();
    int done = 0;
    for (int i = 0; i < g.num_players(); i++) {
        if (!(s_targets & (1u << i))) continue;
        g.seal();   // its own history line
        Change c{(uint8_t)i, (uint8_t)st, 0, (int16_t)(sign * v)};
        if (session_apply(c)) { done++; ui_refresh_player(i); }
    }
    g.seal();
    if (mode == 1) ui_sound_up(); else ui_sound_down();
    lv_label_set_text_fmt(s_msg_lbl, "%s %ld: %d player%s", mode == 1 ? "Healed" : mode == 2 ? "Poison" : "Damage", v, done, done == 1 ? "" : "s");
    s_expr[0] = 0;
    calc_refresh();
}

// Commander damage: pick whose commander dealt it, then it goes to every
// target (except that player). Lowers life too when the rule setting says so.
static void cmd_pick_close()
{
    if (s_cmd_pick) { lv_obj_del(s_cmd_pick); s_cmd_pick = nullptr; }
}

static void cmd_cancel_cb(lv_event_t *) { ui_sound_click(); cmd_pick_close(); }

static void cmd_from_cb(lv_event_t *e)
{
    int src = (int)(uintptr_t)lv_event_get_user_data(e);
    cmd_pick_close();
    long v;
    if (!calc_eval(&v) || v <= 0 || !s_targets) return;
    Game &g = session_game();
    int done = 0;
    for (int i = 0; i < g.num_players(); i++) {
        if (!(s_targets & (1u << i)) || i == src) continue;
        g.seal();
        Change c{(uint8_t)i, (uint8_t)Stat::CmdDmg, (uint8_t)src, (int16_t)v};
        if (session_apply(c)) { done++; ui_refresh_player(i); }
    }
    g.seal();
    ui_sound_down();
    lv_label_set_text_fmt(s_msg_lbl, "%ld cmdr dmg from %s: %d player%s", v, g.player(src).name, done, done == 1 ? "" : "s");
    if (done) s_expr[0] = 0;
    calc_refresh();
}

static void cmd_cb(lv_event_t *)
{
    long v;
    if (!calc_eval(&v) || v <= 0 || !s_targets) return;
    ui_sound_click();
    cmd_pick_close();
    const Game &g = session_game();
    int n = g.num_players();
    s_cmd_pick = lv_obj_create(lv_layer_top());
    theme::plain(s_cmd_pick);
    lv_obj_set_size(s_cmd_pick, 320, 480);
    lv_obj_set_style_bg_color(s_cmd_pick, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_cmd_pick, LV_OPA_60, 0);
    lv_obj_add_flag(s_cmd_pick, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *box = lv_obj_create(s_cmd_pick);
    theme::plain(box);
    lv_obj_set_width(box, 290);
    lv_obj_set_height(box, LV_SIZE_CONTENT);
    lv_obj_center(box);
    lv_obj_set_style_bg_color(box, theme::surface(), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(box, theme::rad(16), 0);
    lv_obj_set_style_pad_all(box, 12, 0);
    theme::trim(box);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_gap(box, 8, 0);
    lv_obj_t *t = theme::label(box, "", &lv_font_montserrat_18, theme::text());
    lv_label_set_text_fmt(t, "%ld commander damage from", v);
    lv_obj_set_width(t, lv_pct(100));
    for (int i = 0; i < n; i++) {
        bool only_self = s_targets == (1u << i);   // would hit nobody
        lv_obj_t *b = theme::button(box, nullptr, 129, 44, cmd_from_cb, (void *)(uintptr_t)i);
        lv_obj_set_style_bg_color(b, theme::player(g.player(i).color), 0);
        lv_obj_t *l = theme::label(b, g.player(i).name, &lv_font_montserrat_16,
                                   only_self ? theme::text() : theme::on(theme::player(g.player(i).color)));
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_set_width(l, 120);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(l);
        if (only_self) { lv_obj_add_state(b, LV_STATE_DISABLED); lv_obj_set_style_bg_opa(b, LV_OPA_30, LV_STATE_DISABLED); }
    }
    theme::button(box, "Cancel", 266, 40, cmd_cancel_cb, nullptr);
}

static void build_calc(lv_obj_t *tab)
{
    const Game &g = session_game();
    int n = g.num_players();
    s_targets &= (uint8_t)((1u << n) - 1);

    // Display: the sum, and its result
    lv_obj_t *disp = lv_obj_create(tab);
    theme::plain(disp);
    lv_obj_set_size(disp, lv_pct(100), n > 4 ? 62 : 74);
    lv_obj_set_style_bg_color(disp, theme::bg(), 0);
    lv_obj_set_style_bg_opa(disp, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(disp, theme::rad(12), 0);
    theme::trim(disp);
    lv_obj_set_style_pad_hor(disp, 12, 0);
    s_expr_lbl = theme::label(disp, "", &lv_font_montserrat_16, theme::text_dim());
    lv_obj_set_width(s_expr_lbl, lv_pct(100));
    lv_label_set_long_mode(s_expr_lbl, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(s_expr_lbl, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(s_expr_lbl, LV_ALIGN_TOP_RIGHT, 0, 3);
    s_res_lbl = theme::label(disp, "0", n > 4 ? &lv_font_montserrat_32 : &lv_font_montserrat_36, theme::text());
    lv_obj_align(s_res_lbl, LV_ALIGN_BOTTOM_RIGHT, 0, -2);
    s_msg_lbl = theme::label(disp, "", &lv_font_montserrat_12, theme::good());
    lv_obj_align(s_msg_lbl, LV_ALIGN_BOTTOM_LEFT, 0, -6);

    // Who it goes to (any number of players)
    lv_obj_t *tr = lv_obj_create(tab);
    theme::plain(tr);
    lv_obj_set_size(tr, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(tr, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_gap(tr, 5, 0);
    lv_obj_add_flag(tr, LV_OBJ_FLAG_OVERFLOW_VISIBLE);   // selection ring sits just outside the buttons
    int per_row = n <= 4 ? n + 1 : (n + 2) / 2;   // + the All button
    int bw = (300 - 5 * (per_row - 1)) / per_row;
    for (int i = 0; i < n; i++) {
        lv_obj_t *b = theme::button(tr, nullptr, bw, 34, target_cb, (void *)(uintptr_t)i);
        lv_obj_set_style_bg_color(b, theme::player(g.player(i).color), 0);
        lv_obj_set_style_border_color(b, theme::light() ? lv_color_black() : lv_color_white(), 0);
        lv_obj_set_style_pad_hor(b, 2, 0);
        lv_obj_t *l = theme::label(b, g.player(i).name, &lv_font_montserrat_12, theme::text());
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_set_width(l, bw - 4);
        lv_obj_set_height(l, lv_font_get_line_height(&lv_font_montserrat_12));
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(l);
        s_tgt_btn[i] = b;
    }
    lv_obj_t *ab = theme::button(tr, "All", bw, 34, all_cb, nullptr);
    lv_obj_set_style_text_font(lv_obj_get_child(ab, 0), &lv_font_montserrat_14, 0);

    // Keypad
    static const char KEYS[16] = {'7', '8', '9', '/', '4', '5', '6', '*', '1', '2', '3', '-', 'C', '0', '<', '+'};
    lv_obj_t *kp = lv_obj_create(tab);
    theme::plain(kp);
    lv_obj_set_size(kp, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(kp, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_gap(kp, 6, 0);
    int kh = n > 4 ? 36 : 42;
    for (int i = 0; i < 16; i++) {
        char k = KEYS[i];
        char t[8];
        const char *txt = t;
        if (k == '*') txt = "x";
        else if (k == '<') txt = LV_SYMBOL_BACKSPACE;
        else { t[0] = k; t[1] = 0; }
        lv_obj_t *b = theme::button(kp, txt, 70, kh, key_cb, (void *)(uintptr_t)k);
        lv_obj_set_style_text_font(lv_obj_get_child(b, 0), &lv_font_montserrat_22, 0);
        if (is_op(k)) lv_obj_set_style_bg_color(b, theme::surface_hi(), 0);
        if (k == 'C') lv_obj_set_style_text_color(lv_obj_get_child(b, 0), theme::bad(), 0);
    }

    // Apply
    lv_obj_t *ar = lv_obj_create(tab);
    theme::plain(ar);
    lv_obj_set_size(ar, lv_pct(100), 48);
    lv_obj_set_flex_flow(ar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ar, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    bool cmdr = g.is_commander() && n > 1;
    int aw = cmdr ? 82 : 96, aw2 = cmdr ? 62 : 96;   // short words get less room
    s_lose_btn = theme::button(ar, "Damage", aw, 46, apply_cb, (void *)(intptr_t)-1);
    theme::set_fill(s_lose_btn, theme::bad());
    s_gain_btn = theme::button(ar, "Heal", aw2, 46, apply_cb, (void *)(intptr_t)1);
    theme::set_fill(s_gain_btn, theme::good());
    s_cmd_btn = cmdr ? theme::button(ar, "CMD DMG", aw, 46, cmd_cb, nullptr) : nullptr;
    if (s_cmd_btn) theme::set_fill(s_cmd_btn, lv_color_hex(0x7B55C7));
    s_inf_btn = theme::button(ar, "Infect", aw2, 46, apply_cb, (void *)(intptr_t)2);
    theme::set_fill(s_inf_btn, theme::poison());
    lv_obj_t *ab2[4] = {s_lose_btn, s_gain_btn, s_cmd_btn, s_inf_btn};
    for (lv_obj_t *b : ab2) {
        if (!b) continue;
        lv_obj_set_style_pad_hor(b, 0, 0);
        lv_obj_set_style_text_font(lv_obj_get_child(b, 0), cmdr ? &lv_font_montserrat_14 : &lv_font_montserrat_16, 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_30, LV_STATE_DISABLED);
        lv_obj_set_style_text_opa(lv_obj_get_child(b, 0), LV_OPA_50, LV_STATE_DISABLED);
    }
    calc_refresh();
}

// ---------------------------------------------------------------- menu tabs

void ui_dice_build(lv_obj_t *tab) { build_dice(tab); }
void ui_calc_build(lv_obj_t *tab) { build_calc(tab); }

void ui_tools_close()
{
    if (s_anim) { lv_timer_del(s_anim); s_anim = nullptr; }
    if (s_plane_timer) { lv_timer_del(s_plane_timer); s_plane_timer = nullptr; }
    s_roll_btn = s_minus = s_plus = s_reset_btn = nullptr;
    s_area = s_big = s_sub = s_count_lbl = s_more = s_set_box = s_set_lbl = s_set_nums = nullptr;
    if (s_dig) { lv_mem_free(s_dig); s_dig = nullptr; }
    s_expr_lbl = nullptr;
    cmd_pick_close();
}
