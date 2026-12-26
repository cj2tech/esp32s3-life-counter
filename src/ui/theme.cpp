#include "theme.h"
#include "touch_guard.h"

LV_FONT_DECLARE(font_num_retro_24);
LV_FONT_DECLARE(font_num_retro_28);
LV_FONT_DECLARE(font_num_retro_32);
LV_FONT_DECLARE(font_num_retro_36);
LV_FONT_DECLARE(font_num_retro_40);
LV_FONT_DECLARE(font_num_retro_48);
LV_FONT_DECLARE(font_num_retro_64);
LV_FONT_DECLARE(font_num_retro_96);
LV_FONT_DECLARE(font_num_retro_140);
LV_FONT_DECLARE(font_num_arcade_24);
LV_FONT_DECLARE(font_num_arcade_28);
LV_FONT_DECLARE(font_num_arcade_32);
LV_FONT_DECLARE(font_num_arcade_36);
LV_FONT_DECLARE(font_num_arcade_40);
LV_FONT_DECLARE(font_num_arcade_48);
LV_FONT_DECLARE(font_num_arcade_64);
LV_FONT_DECLARE(font_num_arcade_96);
LV_FONT_DECLARE(font_num_arcade_140);
LV_FONT_DECLARE(font_num_neon_24);
LV_FONT_DECLARE(font_num_neon_28);
LV_FONT_DECLARE(font_num_neon_32);
LV_FONT_DECLARE(font_num_neon_36);
LV_FONT_DECLARE(font_num_neon_40);
LV_FONT_DECLARE(font_num_neon_48);
LV_FONT_DECLARE(font_num_neon_64);
LV_FONT_DECLARE(font_num_neon_96);
LV_FONT_DECLARE(font_num_neon_140);
LV_FONT_DECLARE(font_num_fantasy_24);
LV_FONT_DECLARE(font_num_fantasy_28);
LV_FONT_DECLARE(font_num_fantasy_32);
LV_FONT_DECLARE(font_num_fantasy_36);
LV_FONT_DECLARE(font_num_fantasy_40);
LV_FONT_DECLARE(font_num_fantasy_48);
LV_FONT_DECLARE(font_num_fantasy_64);
LV_FONT_DECLARE(font_num_fantasy_96);
LV_FONT_DECLARE(font_num_fantasy_140);
LV_FONT_DECLARE(font_num_code_24);
LV_FONT_DECLARE(font_num_code_28);
LV_FONT_DECLARE(font_num_code_32);
LV_FONT_DECLARE(font_num_code_36);
LV_FONT_DECLARE(font_num_code_40);
LV_FONT_DECLARE(font_num_code_48);
LV_FONT_DECLARE(font_num_code_64);
LV_FONT_DECLARE(font_num_code_96);
LV_FONT_DECLARE(font_num_code_140);
LV_FONT_DECLARE(font_num_glass_24);
LV_FONT_DECLARE(font_num_glass_28);
LV_FONT_DECLARE(font_num_glass_32);
LV_FONT_DECLARE(font_num_glass_36);
LV_FONT_DECLARE(font_num_glass_40);
LV_FONT_DECLARE(font_num_glass_48);
LV_FONT_DECLARE(font_num_glass_64);
LV_FONT_DECLARE(font_num_glass_96);
LV_FONT_DECLARE(font_num_glass_140);
LV_FONT_DECLARE(font_num_grad_24);
LV_FONT_DECLARE(font_num_grad_28);
LV_FONT_DECLARE(font_num_grad_32);
LV_FONT_DECLARE(font_num_grad_36);
LV_FONT_DECLARE(font_num_grad_40);
LV_FONT_DECLARE(font_num_grad_48);
LV_FONT_DECLARE(font_num_grad_64);
LV_FONT_DECLARE(font_num_grad_96);
LV_FONT_DECLARE(font_num_grad_140);
LV_FONT_DECLARE(font_num_candy_24);
LV_FONT_DECLARE(font_num_candy_28);
LV_FONT_DECLARE(font_num_candy_32);
LV_FONT_DECLARE(font_num_candy_36);
LV_FONT_DECLARE(font_num_candy_40);
LV_FONT_DECLARE(font_num_candy_48);
LV_FONT_DECLARE(font_num_candy_64);
LV_FONT_DECLARE(font_num_candy_96);
LV_FONT_DECLARE(font_num_candy_140);
LV_FONT_DECLARE(font_num_hc_24);
LV_FONT_DECLARE(font_num_hc_28);
LV_FONT_DECLARE(font_num_hc_32);
LV_FONT_DECLARE(font_num_hc_36);
LV_FONT_DECLARE(font_num_hc_40);
LV_FONT_DECLARE(font_num_hc_48);
LV_FONT_DECLARE(font_num_hc_64);
LV_FONT_DECLARE(font_num_hc_96);
LV_FONT_DECLARE(font_num_hc_140);
LV_FONT_DECLARE(font_num_dark_24);
LV_FONT_DECLARE(font_num_dark_28);
LV_FONT_DECLARE(font_num_dark_32);
LV_FONT_DECLARE(font_num_dark_36);
LV_FONT_DECLARE(font_num_dark_40);
LV_FONT_DECLARE(font_num_dark_48);
LV_FONT_DECLARE(font_num_dark_64);
LV_FONT_DECLARE(font_num_dark_96);
LV_FONT_DECLARE(font_num_dark_140);
LV_FONT_DECLARE(font_num_stained_24);
LV_FONT_DECLARE(font_num_stained_28);
LV_FONT_DECLARE(font_num_stained_32);
LV_FONT_DECLARE(font_num_stained_36);
LV_FONT_DECLARE(font_num_stained_40);
LV_FONT_DECLARE(font_num_stained_48);
LV_FONT_DECLARE(font_num_stained_64);
LV_FONT_DECLARE(font_num_stained_96);
LV_FONT_DECLARE(font_num_stained_140);
LV_FONT_DECLARE(font_num_blood_24);
LV_FONT_DECLARE(font_num_blood_28);
LV_FONT_DECLARE(font_num_blood_32);
LV_FONT_DECLARE(font_num_blood_36);
LV_FONT_DECLARE(font_num_blood_40);
LV_FONT_DECLARE(font_num_blood_48);
LV_FONT_DECLARE(font_num_blood_64);
LV_FONT_DECLARE(font_num_blood_96);
LV_FONT_DECLARE(font_num_blood_140);
LV_FONT_DECLARE(font_num_sea_24);
LV_FONT_DECLARE(font_num_sea_28);
LV_FONT_DECLARE(font_num_sea_32);
LV_FONT_DECLARE(font_num_sea_36);
LV_FONT_DECLARE(font_num_sea_40);
LV_FONT_DECLARE(font_num_sea_48);
LV_FONT_DECLARE(font_num_sea_64);
LV_FONT_DECLARE(font_num_sea_96);
LV_FONT_DECLARE(font_num_sea_140);
LV_FONT_DECLARE(font_num_forest_24);
LV_FONT_DECLARE(font_num_forest_28);
LV_FONT_DECLARE(font_num_forest_32);
LV_FONT_DECLARE(font_num_forest_36);
LV_FONT_DECLARE(font_num_forest_40);
LV_FONT_DECLARE(font_num_forest_48);
LV_FONT_DECLARE(font_num_forest_64);
LV_FONT_DECLARE(font_num_forest_96);
LV_FONT_DECLARE(font_num_forest_140);
LV_FONT_DECLARE(font_num_blueprint_24);
LV_FONT_DECLARE(font_num_blueprint_28);
LV_FONT_DECLARE(font_num_blueprint_32);
LV_FONT_DECLARE(font_num_blueprint_36);
LV_FONT_DECLARE(font_num_blueprint_40);
LV_FONT_DECLARE(font_num_blueprint_48);
LV_FONT_DECLARE(font_num_blueprint_64);
LV_FONT_DECLARE(font_num_blueprint_96);
LV_FONT_DECLARE(font_num_blueprint_140);
LV_FONT_DECLARE(font_num_artificer_24);
LV_FONT_DECLARE(font_num_artificer_28);
LV_FONT_DECLARE(font_num_artificer_32);
LV_FONT_DECLARE(font_num_artificer_36);
LV_FONT_DECLARE(font_num_artificer_40);
LV_FONT_DECLARE(font_num_artificer_48);
LV_FONT_DECLARE(font_num_artificer_64);
LV_FONT_DECLARE(font_num_artificer_96);
LV_FONT_DECLARE(font_num_artificer_140);
LV_FONT_DECLARE(font_num_lava_24);
LV_FONT_DECLARE(font_num_lava_28);
LV_FONT_DECLARE(font_num_lava_32);
LV_FONT_DECLARE(font_num_lava_36);
LV_FONT_DECLARE(font_num_lava_40);
LV_FONT_DECLARE(font_num_lava_48);
LV_FONT_DECLARE(font_num_lava_64);
LV_FONT_DECLARE(font_num_lava_96);
LV_FONT_DECLARE(font_num_lava_140);
LV_FONT_DECLARE(font_num_handheld_24);
LV_FONT_DECLARE(font_num_handheld_28);
LV_FONT_DECLARE(font_num_handheld_32);
LV_FONT_DECLARE(font_num_handheld_36);
LV_FONT_DECLARE(font_num_handheld_40);
LV_FONT_DECLARE(font_num_handheld_48);
LV_FONT_DECLARE(font_num_handheld_64);
LV_FONT_DECLARE(font_num_handheld_96);
LV_FONT_DECLARE(font_num_handheld_140);

// Skull and crossbones, one drawing per theme (img_bones_*.c). Some have parts in
// a second color: sunglasses, a crown, a bow.
#define BONES_IMG(n)   LV_IMG_DECLARE(img_bones_##n##_56) LV_IMG_DECLARE(img_bones_##n##_76) LV_IMG_DECLARE(img_bones_##n##_96) LV_IMG_DECLARE(img_bones_##n##_140)
#define BONES_IMG_A(n) LV_IMG_DECLARE(img_bones_##n##_56_a) LV_IMG_DECLARE(img_bones_##n##_76_a) LV_IMG_DECLARE(img_bones_##n##_96_a) LV_IMG_DECLARE(img_bones_##n##_140_a)
BONES_IMG(modern)
BONES_IMG(retro) BONES_IMG_A(retro)
BONES_IMG(arcade) BONES_IMG_A(arcade)
BONES_IMG(neon) BONES_IMG_A(neon)
BONES_IMG(fantasy) BONES_IMG_A(fantasy)
BONES_IMG(code) BONES_IMG_A(code)
BONES_IMG(glass)
BONES_IMG(grad) BONES_IMG_A(grad)
BONES_IMG(candy) BONES_IMG_A(candy)
BONES_IMG(dark)
BONES_IMG(stained) BONES_IMG_A(stained)
BONES_IMG(blood) BONES_IMG_A(blood)
BONES_IMG(sea) BONES_IMG_A(sea)
BONES_IMG(forest) BONES_IMG_A(forest)
BONES_IMG(blueprint) BONES_IMG_A(blueprint)
BONES_IMG(artificer) BONES_IMG_A(artificer)
BONES_IMG(lava) BONES_IMG_A(lava)
BONES_IMG(handheld) BONES_IMG_A(handheld)

namespace theme {

// One palette per theme. Players keep their color slot (0-7) across themes,
// only the shade changes, so a game reads the same after switching.
struct Palette {
    const char *name;
    uint32_t bg, surface, surface_hi, text, text_dim, accent, good, bad, poison;
    uint32_t players[8];
    uint8_t  radius_pct;    // corner radius, % of the Modern value
    uint8_t  tile_border;   // tile frame width (0 = none)
    uint32_t frame;         // tile frame color; 0 = derived from the player color
    int8_t   frame_mix;     // derived frame: >0 mix toward white, <0 toward black (0-100)
    bool     outline;       // colored boxes: black inside, thick colored border
    bool     trim;          // gold trim on every box and button (Fantasy)
    uint32_t num;           // outline look: number color (0 = the box's own color)
    uint32_t tint;          // outline look: box fill base (0 = black)
    bool     scanlines;     // CRT scan lines over the whole screen
    uint8_t  grad;          // box fill: 0 plain, 1 glass, 2 color gradient
    uint32_t bg2;           // screen background bottom color for a gradient (0 = plain)
    bool     light;         // light theme: dark text, light widgets
    uint32_t edge;          // outline look: border + symbol color for every box (0 = the box's own)
    uint8_t  tint_mix;      // outline look: how much box color goes into the fill (0 = 20)
    uint32_t plate;         // name plate / badge color (0 = black)
    uint8_t  plate_opa;     // its opacity (0 = 40%)
};

static const Palette PALETTES[NUM_THEMES] = {
    {"Modern", 0x0B0E12, 0x161B22, 0x262E3A, 0xF2F4F7, 0x9AA4B2, 0x4C8DFF, 0x5BD68A, 0xFF5A5A, 0x9BE15D,
     {0xB8363A, 0x2F6FB5, 0x2A8A55, 0x7445A8, 0xC0661F, 0x15848A, 0xA83A72, 0x8C7A1E}, 100, 0, 0, 0, false, false, 0, 0, false},
    // 70s/80s home computer: warm browns, mustard, rust; small corners
    {"Retro", 0x1C1814, 0x2A241D, 0x3E352A, 0xF3E9D2, 0xBBA98C, 0xE8A33D, 0x9CC25E, 0xE0574F, 0xB5D35A,
     {0xB0482A, 0x2F6E8C, 0x5E7A2C, 0x7A4A6E, 0xC8862A, 0x2E7D70, 0x9C4A3A, 0x8E7A2A}, 30, 0, 0, 0, false, false, 0, 0, false},
    // Arcade cabinet: pure black, loud primaries, square corners, bevel frame
    {"Arcade", 0x000000, 0x0B0B1A, 0x1E1E3C, 0xFFFFFF, 0xA8A8D0, 0xFFD400, 0x00E05A, 0xFF2A2A, 0x7CFF00,
     {0xE0201B, 0x1E50FF, 0x00A83C, 0xB000E0, 0xFF7A00, 0x00A8C0, 0xFF2E8C, 0xD8B400}, 0, 3, 0, -45, false, false, 0, 0, false},
    // Synthwave: deep violet night, hot pink / cyan, glowing tile edges
    {"Neon Wave", 0x000000, 0x0A0614, 0x1C1030, 0xF8F0FF, 0xB9A2DC, 0xFF2E97, 0x2DE2E6, 0xFF3864, 0xB8FF3C,
     {0xFF2E97, 0x4D7CFF, 0x2DE2E6, 0xA45CFF, 0xFF7A2E, 0x39FF9E, 0xFF4FD8, 0xFFD23F}, 110, OUTLINE_W, 0, 15, true, false, 0, 0, false},
    // Fantasy: parchment text on dark wood, gold trim, jewel tones
    {"Fantasy", 0x14100B, 0x241C13, 0x3A2E1F, 0xF2E6C9, 0xC2AB84, 0xD4AF37, 0x86B86A, 0xC8423A, 0x93B85A,
     {0x7E1F2C, 0x24467A, 0x2F5E3A, 0x5B3478, 0x8A5A24, 0x2F6670, 0x8E2F55, 0x806418}, 60, 2, 0xC9A227, 0, false, true, 0, 0, false},
    // Code Rain: green terminal text raining on black, square corners, glowing
    // outlines in the player colors, every number in phosphor green
    {"Code Rain", 0x000000, 0x020A04, 0x0A2412, 0x8CFFA8, 0x3FA35C, 0x00FF41, 0x00FF41, 0xFF3B3B, 0xB8FF3C,
     {0xFF3B5C, 0x3BA0FF, 0x00E03A, 0xB060FF, 0xFF9A2E, 0x2EF0E0, 0xFF4FD8, 0xE8E83A}, 0, 3, 0, 10, true, false, 0x00FF41, 0x00301A, true},
    // Glass: frosted panes on a deep blue-violet backdrop, light top edge, pale rims
    {"Glass", 0x14203A, 0x1E2B48, 0x34446A, 0xF4F8FF, 0xA9B8D6, 0x7FD3FF, 0x6FE0A8, 0xFF6B7A, 0xA8E063,
     {0xC8506A, 0x4A7FD0, 0x3A9C7C, 0x8664C8, 0xD08A4A, 0x3AA0B0, 0xC05A9C, 0xB8A048}, 140, 2, 0, 55,
     false, false, 0, 0, false, 1, 0x3A1E5A},
    // Gradient: every tile fades between two vivid colors, dark plum backdrop
    {"Gradient", 0x0E0A1F, 0x1A1430, 0x2E2550, 0xFFFFFF, 0xB7AED6, 0xFF6AD5, 0x4BE38A, 0xFF5468, 0xB8FF3C,
     {0xFF416C, 0x4776E6, 0x11998E, 0x8E2DE2, 0xF7971E, 0x00B4DB, 0xEC008C, 0xE0B000}, 120, 0, 0, 0,
     false, false, 0, 0, false, 2, 0x2A0B2E},
    // Bubblegum: candy colors, extra round corners, soft pink rims
    {"Bubblegum", 0x2A0F24, 0x3A1733, 0x5A2550, 0xFFF0F8, 0xE0A8CC, 0xFF6FB5, 0x7FE3B8, 0xFF5C8A, 0xC6F06B,
     {0xFF5C9D, 0x8E7CFF, 0x3CC9A8, 0xC86BFA, 0xFF9E6B, 0x56C2F0, 0xF25FD0, 0xE8B83A}, 200, 3, 0, 55,
     false, false, 0, 0, false, 0, 0x45123A},
    // Light: Dark turned around (user). White boxes, black outlines and numbers, grays
    // (grays ending in 7 or F have no color cast on the 16-bit screen)
    {"Light", 0xFFFFFF, 0xEFEFEF, 0xDFDFDF, 0x000000, 0x575757, 0xAFAFAF, 0x007A2E, 0xC8001E, 0x2E7D00,
     {0xE0203C, 0x1E5BD8, 0x109A4A, 0x7A3CD0, 0xE07A10, 0x0E8CA0, 0xD02A90, 0xB89A00}, 100, 3, 0x000000, 0,
     true, false, 0x000000, 0xEFEFEF, false, 0, 0, true, 0x000000, 1, 0x000000, LV_OPA_10},
    // Dark: black boxes, white outlines and white numbers, gray accent
    {"Dark", 0x000000, 0x0E0E0E, 0x262626, 0xFFFFFF, 0x9A9A9A, 0x6A6A6A, 0x5BD68A, 0xFF5A5A, 0x9BE15D,
     {0xE0203C, 0x2F6FE0, 0x18A050, 0x8A4CE0, 0xE08A20, 0x10A0B0, 0xD03A9A, 0xC0A010}, 100, 3, 0xFFFFFF, 0,
     true, false, 0xFFFFFF, 0x141414, false, 0, 0, false, 0xFFFFFF, 18, 0xFFFFFF, LV_OPA_10},
    // Stained Glass: jewel-colored panes fading into each other, lead lines around them
    {"Stained Glass", 0x08080C, 0x15151D, 0x2C2C3A, 0xFFF6E0, 0xB9B2C8, 0xF2B632, 0x5BD68A, 0xFF5A5A, 0xA8E063,
     {0xC2182E, 0x1C4FC4, 0x0E8A4A, 0x7A1FB0, 0xE07B12, 0x0A8F9E, 0xC21E78, 0xC9A010}, 40, 5, 0x3C3C46, 0, false, false, 0, 0, false, 2, 0},
    // Blood Moon: dried blood, bone white and night blues, thin red rims
    {"Blood Moon", 0x0C0406, 0x1A090C, 0x35131A, 0xF1E4D3, 0xB08C86, 0xC4162B, 0x7FA65A, 0xFF4A4A, 0x9BC45A,
     {0x7D0F1C, 0x2B3350, 0x33452F, 0x46204E, 0x7A3A16, 0x24474A, 0x6E1C42, 0x5E4B16}, 50, 2, 0x8E1A28, 0, false, false, 0, 0, false, 0, 0x2A060C},
    // Deep Sea: aqua glow in dark water, very round corners
    {"Deep Sea", 0x03141F, 0x08222F, 0x12394A, 0xE6FBFF, 0x86B4C2, 0x1FD1C2, 0x4BE39A, 0xFF6F61, 0xB8F05A,
     {0xD9534A, 0x1668B0, 0x128A72, 0x5A4FB5, 0xD98A3A, 0x0F8FA8, 0xC05088, 0xA8963A}, 160, 2, 0, 35, false, false, 0, 0, false, 0, 0x06405A},
    // Old Forest: moss, bark and mushroom colors, bark-brown frames
    {"Old Forest", 0x10140C, 0x1C2316, 0x313D26, 0xF0EBD6, 0xA9B08E, 0xB5C04A, 0x8CCB5E, 0xD9583A, 0xB4DB4A,
     {0x8E3B2A, 0x3C6478, 0x3F6B34, 0x654A78, 0xA8682A, 0x2F6E60, 0x8C4660, 0x80762C}, 120, 3, 0x5A4428, 0, false, false, 0, 0, false, 0, 0x2A2416},
    // Blueprint: white lines on drafting blue, almost square corners
    {"Blueprint", 0x0B3A78, 0x0D438A, 0x1B57A8, 0xFFFFFF, 0xB4CDF0, 0x7FC4FF, 0x8CF0B0, 0xFFB0A8, 0xD8FF8C,
     {0xFF9A9A, 0x9CCBFF, 0x9CF0C0, 0xD2B4FF, 0xFFC890, 0x90ECF0, 0xFFACE0, 0xFFF09A}, 10, 2, 0, 0, true, false, 0xFFFFFF, 0x0D438A, false, 0, 0, false, 0, 30},
    // Artificer: copper frames and polished metal (the glass look on warm colors)
    {"Artificer", 0x15110E, 0x241D18, 0x43362B, 0xF6E3C0, 0xB99F7E, 0xD98A3D, 0x8FBF6A, 0xE0533A, 0xB5D35A,
     {0x8C3A22, 0x3A5566, 0x4C6440, 0x5E4258, 0xB06A24, 0x2F6A66, 0x86404A, 0x8A7428}, 30, 4, 0xB8783A, 0, false, false, 0, 0, false, 1, 0x2B1C10},
    // Lava: glowing cracks in black rock, hot orange numbers
    {"Lava", 0x0A0504, 0x170B08, 0x34150C, 0xFFF0E0, 0xC99A84, 0xFF6A13, 0xA8D84A, 0xFF3A2A, 0xC8F04A,
     {0xFF3A1E, 0x4A9CFF, 0x4AD06A, 0xB868FF, 0xFF9A1E, 0x2ED8D0, 0xFF5AA8, 0xFFD23A}, 60, 4, 0, 10, true, false, 0xFFB03A, 0x1E0A06, false, 0, 0x4A1204, false, 0, 40},
    // Handheld: the four greens of an old pocket game screen; players differ only a little (their names tell them apart)
    {"Handheld", 0x0F380F, 0x1C481C, 0x306230, 0xE0F0A0, 0x9BBC0F, 0x8BAC0F, 0x9BBC0F, 0xE0F0A0, 0xC8E050,
     {0x306230, 0x3E7032, 0x4A7A2C, 0x567F24, 0x306230, 0x3E7032, 0x4A7A2C, 0x567F24}, 0, 4, 0x9BBC0F, 0, false, false, 0, 0, false, 0, 0},
};

static int s_theme = 0;
static const Palette &P() { return PALETTES[s_theme]; }

void set_theme(int i)      { s_theme = (i >= 0 && i < NUM_THEMES) ? i : 0; }
int current()              { return s_theme; }
const char *name(int i)    { return PALETTES[(i >= 0 && i < NUM_THEMES) ? i : 0].name; }
lv_color_t preview_bg(int i)     { return lv_color_hex(PALETTES[i].surface_hi); }
lv_color_t preview_accent(int i)
{
    const Palette &p = PALETTES[i];
    const bool dim = i == THEME_BLOOD || i == THEME_HANDHELD;    // accent too close to the button color
    return lv_color_hex(p.light || p.edge || dim ? p.text : p.accent);   // mono themes: their text color reads best
}

lv_color_t bg()         { return lv_color_hex(P().bg); }
lv_color_t surface()    { return lv_color_hex(P().surface); }
lv_color_t surface_hi() { return lv_color_hex(P().surface_hi); }
lv_color_t text()       { return lv_color_hex(P().text); }
lv_color_t text_dim()   { return lv_color_hex(P().text_dim); }
lv_color_t accent()     { return lv_color_hex(P().accent); }
lv_color_t good()       { return lv_color_hex(P().good); }
// (Neon Wave's "good" color is cyan)
lv_color_t go()         { return lv_color_mix(s_theme == THEME_NEON ? lv_color_hex(0x2FE07A) : good(), lv_color_black(), P().light ? 255 : 155); }
lv_color_t bad()        { return lv_color_hex(P().bad); }
lv_color_t poison()     { return lv_color_hex(P().poison); }

lv_color_t player(int i) { return lv_color_hex(P().players[i & 7]); }
lv_color_t player_dark(int i) { return lv_color_mix(player(i), lv_color_hex(0x202020), 70); }

int rad(int px) { return px * P().radius_pct / 100; }

int tile_frame_width() { return P().tile_border; }
bool outline() { return P().outline; }
bool gold_trim() { return P().trim; }
bool scanlines() { return P().scanlines; }

void paint(lv_obj_t *o, lv_color_t c)
{
    lv_obj_set_style_bg_color(o, c, 0);
    gloss(o);
    if (P().grad == 1) {          // glass: brighter top fading into a deeper bottom
        lv_obj_set_style_bg_color(o, lv_color_mix(lv_color_white(), c, 70), 0);
        lv_obj_set_style_bg_grad_color(o, lv_color_mix(c, lv_color_black(), 200), 0);
        lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_VER, 0);
    } else if (P().grad == 2) {   // gradient: into the color 50 degrees further round the wheel
        lv_color_hsv_t h = lv_color_to_hsv(c);
        lv_color_t c2 = lv_color_hsv_to_rgb((h.h + 50) % 360, h.s, LV_MIN(100, h.v + 5));
        lv_obj_set_style_bg_grad_color(o, c2, 0);
        lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_VER, 0);
    } else {
        lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_NONE, 0);
    }
}

bool light() { return P().light; }
bool mono() { return P().light || P().edge; }
lv_color_t active_frame() { return P().light || P().edge ? lv_color_hex(0xFFC800) : lv_color_white(); }
// Code Rain's text is light green, which disappears on its bright fills. The
// themes from Stained Glass on have bright accents: dark text on those.
lv_color_t on(lv_color_t c)
{
    if (s_theme >= THEME_STAINED) return lv_color_brightness(c) > 125 ? bg() : text();
    if (s_theme != THEME_CODE) return text();
    return lv_color_brightness(c) > 115 ? lv_color_black() : lv_color_white();
}
lv_color_t on_accent() { return on(accent()); }
lv_color_t plate() { return lv_color_hex(P().plate); }
lv_opa_t plate_opa() { return P().plate_opa ? P().plate_opa : LV_OPA_40; }

void screen_bg(lv_obj_t *scr)
{
    lv_obj_set_style_bg_color(scr, bg(), 0);
    lv_obj_set_style_bg_grad_color(scr, lv_color_hex(P().bg2), 0);
    lv_obj_set_style_bg_grad_dir(scr, P().bg2 ? LV_GRAD_DIR_VER : LV_GRAD_DIR_NONE, 0);
}
// Glass: a glossy highlight over the top of a box, drawn after its
// background but before its children, so text stays crisp on top.
static void gloss_cb(lv_event_t *e)
{
    lv_obj_t *o = lv_event_get_target(e);
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    const lv_coord_t h = lv_area_get_height(&a), w = lv_area_get_width(&a);
    if (h < 12 || w < 12) return;
    const lv_coord_t bw = lv_obj_get_style_border_width(o, 0);
    const lv_coord_t in = LV_MAX(bw, 2) + LV_MIN(w, h) / 40;   // inset, like a reflection on the pane
    a.x1 += in; a.x2 -= in; a.y1 += LV_MAX(bw, 1);
    a.y2 = a.y1 + h * 45 / 100;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    lv_coord_t r = lv_obj_get_style_radius(o, 0);
    d.radius = LV_MIN(r, lv_area_get_height(&a) / 2);
    d.bg_color = lv_color_white();
    d.bg_opa = LV_OPA_20;
    lv_draw_rect(ctx, &d, &a);
    // brighter thin streak along the very top
    a.y2 = a.y1 + LV_MAX(2, h / 14);
    d.bg_opa = LV_OPA_20;
    lv_draw_rect(ctx, &d, &a);
}

void gloss(lv_obj_t *o)
{
    if (P().grad != 1) return;
    lv_obj_remove_event_cb(o, gloss_cb);   // never twice
    lv_obj_add_event_cb(o, gloss_cb, LV_EVENT_DRAW_MAIN_END, nullptr);
}

void no_gloss(lv_obj_t *o) { lv_obj_remove_event_cb(o, gloss_cb); }

void trim(lv_obj_t *o, lv_style_selector_t sel, int w)
{
    if (sel == 0) gloss(o);   // every box gets the trim call: glass gloss rides along
    if (!P().trim) return;
    lv_obj_set_style_border_color(o, lv_color_hex(P().frame), sel);
    lv_obj_set_style_border_width(o, w, sel);
    lv_obj_set_style_border_side(o, LV_BORDER_SIDE_FULL, sel);
}
lv_color_t glow(lv_color_t c) { return P().edge || P().light ? lv_color_hex(P().edge) : lv_color_mix(lv_color_white(), c, 90); }
lv_color_t num_color(lv_color_t box) { return P().num ? lv_color_hex(P().num) : glow(box); }
lv_color_t dark_tint(lv_color_t c) { return lv_color_mix(c, lv_color_hex(P().tint), P().tint_mix ? P().tint_mix : P().tint ? 20 : 40); }   // a touch of c on the base

void fill(lv_obj_t *o, lv_color_t c)
{
    if (P().outline) {
        lv_obj_set_style_bg_color(o, dark_tint(c), 0);
        lv_obj_set_style_bg_color(o, lv_color_mix(c, lv_color_black(), 90), LV_STATE_PRESSED);
        lv_obj_set_style_border_color(o, glow(c), 0);
        lv_obj_set_style_border_width(o, OUTLINE_W, 0);
    } else {
        paint(o, c);
        lv_obj_set_style_bg_color(o, lv_color_darken(c, 60), LV_STATE_PRESSED);
        lv_obj_set_style_bg_grad_color(o, lv_color_darken(c, 90), LV_STATE_PRESSED);
        trim(o);
    }
}
lv_color_t tile_frame(int i)
{
    const Palette &p = P();
    if (p.edge || p.light) return lv_color_hex(p.edge);   // monochrome themes
    if (p.frame) return lv_color_hex(p.frame);
    if (p.frame_mix > 0) return lv_color_mix(lv_color_white(), player(i), (uint8_t)(p.frame_mix * 255 / 100));
    return lv_color_mix(lv_color_black(), player(i), (uint8_t)(-p.frame_mix * 255 / 100));
}

// Number fonts per theme (Modern = Montserrat). All free fonts, SIL OFL:
// Retro = Righteous, Arcade = Press Start 2P, Neon Wave = Orbitron Bold,
// Fantasy = Cinzel Bold, Code Rain = Share Tech Mono,
// Glass = Outfit Light, Gradient = Poppins Bold, Bubblegum = Fredoka SemiBold,
// Light and Dark = Inter SemiBold, Stained Glass = Grenze Gotisch Bold,
// Blood Moon = Pirata One, Deep Sea = Comfortaa Bold, Old Forest = Amarante,
// Blueprint = Architects Daughter, Artificer = Limelight, Lava = Saira Stencil One,
// Handheld = Handjet Bold. Generated with lv_font_conv, glyphs + - 0-9 only.
static const int NUM_SIZES[] = {24, 28, 32, 36, 40, 48, 64, 96, 140};
#define NUM_SET(t) {&font_num_##t##_24, &font_num_##t##_28, &font_num_##t##_32, &font_num_##t##_36, &font_num_##t##_40, \
                    &font_num_##t##_48, &font_num_##t##_64, &font_num_##t##_96, &font_num_##t##_140}
static const lv_font_t *const NUM_FONTS[NUM_THEMES][9] = {
    {&lv_font_montserrat_24, &lv_font_montserrat_28, &lv_font_montserrat_32, &lv_font_montserrat_36, &lv_font_montserrat_40,
     &lv_font_montserrat_48, &font_life_64, &font_life_96, &font_life_140},
    NUM_SET(retro), NUM_SET(arcade), NUM_SET(neon), NUM_SET(fantasy), NUM_SET(code),
    NUM_SET(glass), NUM_SET(grad), NUM_SET(candy), NUM_SET(dark), NUM_SET(dark),   // Light has the same numbers as Dark
    NUM_SET(stained), NUM_SET(blood), NUM_SET(sea), NUM_SET(forest),
    NUM_SET(blueprint), NUM_SET(artificer), NUM_SET(lava), NUM_SET(handheld),
};

const lv_font_t *num_font(int px)
{
    int i = 0;
    while (i < 8 && NUM_SIZES[i] < px) i++;
    return NUM_FONTS[current()][i];
}

int digit_bottom_gap(const lv_font_t *f)
{
    lv_font_glyph_dsc_t d;
    if (!lv_font_get_glyph_dsc(f, &d, '0', 0)) return f->base_line;
    return f->base_line + d.ofs_y;
}

const lv_font_t *life_font(int w, int h)
{
    for (int i = 8; i >= 1; i--) {   // 140 .. 28
        const lv_font_t *f = NUM_FONTS[current()][i];
        lv_point_t sz;
        lv_txt_get_size(&sz, "-88", f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (sz.x <= w && sz.y <= h) return f;
    }
    return NUM_FONTS[current()][0];
}

lv_obj_t *label(lv_obj_t *parent, const char *txt, const lv_font_t *font, lv_color_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    return l;
}

lv_obj_t *button(lv_obj_t *parent, const char *txt, int w, int h, lv_event_cb_t cb, void *user)
{
    lv_obj_t *b = lv_btn_create(parent);
    no_press_anim(b);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_bg_color(b, surface_hi(), 0);
    lv_obj_set_style_bg_color(b, accent(), LV_STATE_CHECKED);
    lv_obj_set_style_radius(b, rad(10), 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_pad_all(b, 4, 0);
    trim(b);
    touch_guard(b);   // before the callback, so it can block it
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
    // The label takes its color from the button, so it can follow the state.
    lv_obj_set_style_text_color(b, text(), 0);
    lv_obj_set_style_text_color(b, on_accent(), LV_STATE_CHECKED);
    if (txt) {
        lv_obj_t *l = label(b, txt, &lv_font_montserrat_20, text());
        lv_obj_remove_local_style_prop(l, LV_STYLE_TEXT_COLOR, 0);
        lv_obj_center(l);
    }
    return b;
}

void set_fill(lv_obj_t *b, lv_color_t c)
{
    lv_obj_set_style_bg_color(b, c, 0);
    lv_obj_set_style_text_color(b, on(c), 0);
    lv_obj_set_style_text_color(b, text(), LV_STATE_DISABLED);   // faded fill: normal text
}

static void scroll_bar(lv_obj_t *o)
{
    lv_obj_set_style_width(o, 5, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_right(o, 2, LV_PART_SCROLLBAR);   // near the edge, clear of the content
    lv_obj_set_style_bg_color(o, lv_color_mix(text(), surface(), 98), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, LV_PART_SCROLLBAR);
}

void scroll_page(lv_obj_t *page)
{
    scroll_bar(page);
    touch_page(page);
}

void dropdown_text(lv_obj_t *dd)
{
    scroll_bar(lv_dropdown_get_list(dd));
    if (s_theme != THEME_CODE) return;
    lv_obj_t *list = lv_dropdown_get_list(dd);
    lv_obj_set_style_text_color(list, on_accent(), LV_PART_SELECTED | LV_STATE_CHECKED);
}

void no_press_anim(lv_obj_t *b)
{
    // Drop the default theme's styles (press transition animation and "grow"):
    // turned panels are drawn as images and re-rendered once per change, so an
    // animation would freeze half-way. Call right after creating the button.
    lv_obj_remove_style_all(b);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
}

void plain(lv_obj_t *o)
{
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_radius(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
}

#define BONES(n)  {&img_bones_##n##_56, &img_bones_##n##_76, &img_bones_##n##_96, &img_bones_##n##_140}
#define BONES_A(n) {&img_bones_##n##_56_a, &img_bones_##n##_76_a, &img_bones_##n##_96_a, &img_bones_##n##_140_a}
static const lv_img_dsc_t *const BONES_MAIN[NUM_THEMES][4] = {   // theme order, by size
    BONES(modern),
    BONES(retro),
    BONES(arcade),
    BONES(neon),
    BONES(fantasy),
    BONES(code),
    BONES(glass),
    BONES(grad),
    BONES(candy),
    BONES(dark),   // Light: the same as Dark
    BONES(dark),
    BONES(stained),
    BONES(blood),
    BONES(sea),
    BONES(forest),
    BONES(blueprint),
    BONES(artificer),
    BONES(lava),
    BONES(handheld),
};
static const lv_img_dsc_t *const BONES_ACCENT[NUM_THEMES][4] = {
    {},
    BONES_A(retro),
    BONES_A(arcade),
    BONES_A(neon),
    BONES_A(fantasy),
    BONES_A(code),
    {},
    BONES_A(grad),
    BONES_A(candy),
    {},
    {},
    BONES_A(stained),
    BONES_A(blood),
    BONES_A(sea),
    BONES_A(forest),
    BONES_A(blueprint),
    BONES_A(artificer),
    BONES_A(lava),
    BONES_A(handheld),
};

lv_obj_t *bones(lv_obj_t *parent, int px)
{
    lv_obj_t *box = lv_obj_create(parent);
    plain(box);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(box, px, px);
    const int size = px >= 140 ? 3 : px >= 96 ? 2 : px >= 76 ? 1 : 0;
    const lv_img_dsc_t *const LAYER[2] = {BONES_MAIN[current()][size], BONES_ACCENT[current()][size]};
    for (int i = 0; i < 2; i++) {
        if (!LAYER[i]) continue;
        lv_obj_t *im = lv_img_create(box);
        lv_img_set_src(im, LAYER[i]);
        lv_obj_set_style_img_recolor(im, !i ? text() : current() == THEME_ARCADE ? bad() : accent(), 0);
        lv_obj_set_style_img_recolor_opa(im, LV_OPA_COVER, 0);
        lv_obj_clear_flag(im, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_center(im);
    }
    return box;
}

}  // namespace theme
