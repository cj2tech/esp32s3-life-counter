#pragma once
// "Modern" look: colors, fonts and small widget helpers. Later themes
// (Retro, Arcade, Neon Wave, Fantasy) will plug in here.
#include <lvgl.h>

LV_FONT_DECLARE(font_life_64);
LV_FONT_DECLARE(font_life_96);
LV_FONT_DECLARE(font_life_140);
LV_FONT_DECLARE(font_icons_16);
LV_FONT_DECLARE(font_counters_16);   // two-color counter icons, use counter_icon()
LV_FONT_DECLARE(font_counters_17);   // initiative only
LV_FONT_DECLARE(font_counters_18);   // initiative only
LV_FONT_DECLARE(font_counters_20);   // initiative only
LV_FONT_DECLARE(font_counters_24);
LV_FONT_DECLARE(font_icons_24);
LV_IMG_DECLARE(img_warn_red);     // warning sign: red shape + white parts (alpha masks)
LV_IMG_DECLARE(img_warn_white);
LV_FONT_DECLARE(font_bold_19);   // Montserrat Bold, ASCII: warnings

// Icon glyphs in font_icons_16 / font_icons_24 (Font Awesome 5)
#define ICON_UNDO     "\xEF\x83\xA2"
#define ICON_POISON   "\xEF\x95\x8C"   // skull
#define ICON_CMD      "\xEF\x8F\xAD"   // shield
#define ICON_HISTORY  "\xEF\x87\x9A"
#define ICON_USER     "\xEF\x80\x87"
#define ICON_DICE     "\xEF\x94\xA2"
#define ICON_MENU     "\xEF\x83\x89"
#define ICON_OUT      "\xEF\x9C\x94"   // skull and crossbones
#define ICON_CROWN    "\xEF\x94\xA1"   // monarch
#define ICON_DUNGEON  "\xEF\x9B\x99"   // initiative
#define ICON_RAD      "\xEF\x9E\xB9"   // radiation
#define ICON_ENERGY   "\xEF\x83\xA7"   // bolt
#define ICON_STAR     "\xEF\x80\x85"   // experience
#define ICON_TICKET   "\xEF\x8F\xBF"
#define ICON_COINS    "\xEF\x94\x9E"   // commander tax
#define ICON_STORM    "\xEF\x9D\x80"   // cloud with heavy rain
#define ICON_CLUE     "\xEF\x80\x82"   // magnifying glass
#define ICON_FOOD     "\xEF\x9B\x97"   // drumstick
#define ICON_TREASURE "\xEF\x8E\xA5"   // gem
#define ICON_SPEED    "\xEF\x8F\xBD"   // tachometer
#define ICON_COUNTERS "\xEF\x97\xBD"   // layer group
#define ICON_MAP      "\xEF\x89\xB9"   // dungeon tracker
#define ICON_FLAG     "\xEF\x84\x9E"   // checkered flag: dungeon completed
#define ICON_LEAVE    "\xEF\x8B\xB5"   // sign out: leave dungeon
#define ICON_NEXT     "\xEF\x81\x91"   // step forward: end turn
#define ICON_PLAY     "\xEF\x81\x8B"   // play: start turns
#define ICON_CALC     "\xEF\x87\xAC"   // calculator (menu tab)
#define ICON_COG      "\xEF\x80\x93"   // settings (menu tab)
#define ICON_SYNC     "\xEF\x80\xA1"   // two round arrows: Settings > Sync (link boards)
#define ICON_WIFI     "\xEF\x87\xAB"   // Settings > Wi-Fi
#define ICON_DOWNLOAD "\xEF\x80\x99"  // Settings > Update (24 px only)
#define ICON_LOCK     "\xEF\x80\xA3"   // network with a password
#define ICON_TOOLS    "\xEF\x9F\x99"   // wrench + screwdriver (menu Tools group)
#define ICON_USERS    "\xEF\x83\x80"   // game: players, format (menu tab)
#define ICON_MANA     "\xEE\x98\x80"   // white mana sun, from the Mana font (menu tab, 24 px only)

namespace theme {

// Themes (Menu > Settings > Theme). Index is saved in Settings::theme.
// Add new ones at the end, so saved choices stay the same.
enum : uint8_t { THEME_MODERN, THEME_RETRO, THEME_ARCADE, THEME_NEON, THEME_FANTASY, THEME_CODE, THEME_GLASS, THEME_GRADIENT, THEME_CANDY, THEME_LIGHT, THEME_DARK,
                 THEME_STAINED, THEME_BLOOD, THEME_SEA, THEME_FOREST, THEME_BLUEPRINT, THEME_ARTIFICER, THEME_LAVA, THEME_HANDHELD, NUM_THEMES };
void        set_theme(int i);
int         current();
const char *name(int i);
lv_color_t  preview_bg(int i);       // for the theme picker buttons
lv_color_t  preview_accent(int i);
int         rad(int modern_px);      // corner radius in the current theme
int         tile_frame_width();      // player tile frame (0 = none)
// Outline look (Neon Wave): colored boxes are black with a thick border in
// their color. fill() sets either that or a plain color fill (+ pressed shade).
bool        outline();
// Gold trim look (Fantasy): every box and button gets a gold border.
// trim() does nothing in other themes; button() and fill() call it.
bool        gold_trim();
bool        scanlines();     // Code Rain: CRT scan lines over the screen
// Box / tile fill in the theme's style: plain, glass (light top fading
// down) or a two-color gradient. fill() uses it; so do the player tiles.
void        paint(lv_obj_t *obj, lv_color_t color);
void        gloss(lv_obj_t *obj);      // Glass: glossy top highlight (trim() and paint() call it)
void        no_gloss(lv_obj_t *obj);   // for whole-screen panels
void        screen_bg(lv_obj_t *scr);
bool        light();                 // light background (Light): dark text
bool        mono();                  // black-and-white themes (Light, Dark)
lv_color_t  on(lv_color_t fill);     // text on a solid colored fill (Code Rain: black or white, whichever reads)
lv_color_t  on_accent();             // text on an accent-colored fill
lv_color_t  active_frame();          // active turn / lethal frame (white, yellow on mono themes)
lv_color_t  plate();                 // name plate / badge backing color
lv_opa_t    plate_opa();   // screen background (may be a gradient)
void        trim(lv_obj_t *obj, lv_style_selector_t sel = 0, int width = 2);
constexpr int OUTLINE_W = 4;
void        fill(lv_obj_t *obj, lv_color_t color);
lv_color_t  glow(lv_color_t color);   // outline color for a fill color
lv_color_t  dark_tint(lv_color_t color);   // outline look: box fill
lv_color_t  num_color(lv_color_t box);    // outline look: number color in a box of this color
lv_color_t  tile_frame(int color_idx);

lv_color_t bg();            // screen background
lv_color_t surface();       // panels, menus
lv_color_t surface_hi();    // buttons on panels
lv_color_t text();
lv_color_t text_dim();
lv_color_t accent();
lv_color_t good();          // gains
lv_color_t go();            // green button fill, dark enough for white text
lv_color_t bad();           // losses, lethal
lv_color_t poison();

lv_color_t player(int color_idx);        // tile color
lv_color_t player_dark(int color_idx);   // tile color when the player is out

// Largest life font whose "-88" fits in w x h (in the theme's number font).
const lv_font_t *life_font(int w, int h);
// The theme's number font (digits, + and - only) at a size of 24, 28, 32, 36,
// 40, 48, 64, 96 or 140 px. Use only for labels that show nothing but numbers.
const lv_font_t *num_font(int px);
// Empty pixels below the digits inside a label line of this font (fonts
// differ a lot), so numbers can be placed by where the digits really end.
int digit_bottom_gap(const lv_font_t *f);

// The theme's skull and crossbones (a player who is out), 56, 76, 96 or 140 px
// square. Takes no touches.
lv_obj_t *bones(lv_obj_t *parent, int px);

// Plain helpers used across screens
lv_obj_t *label(lv_obj_t *parent, const char *txt, const lv_font_t *font, lv_color_t color);
lv_obj_t *button(lv_obj_t *parent, const char *txt, int w, int h, lv_event_cb_t cb, void *user);
void      set_fill(lv_obj_t *btn, lv_color_t color);   // solid color for a button() + text that reads on it
void      dropdown_text(lv_obj_t *dd);   // readable selected row in a dropdown's list
void      plain(lv_obj_t *obj);          // no padding/border/scroll, transparent
void      scroll_page(lv_obj_t *page);  // scroll bar beside the content (needs 8 px of right padding) + touch_page()
void      no_press_anim(lv_obj_t *btn);  // pressed look without animation or grow

}  // namespace theme
