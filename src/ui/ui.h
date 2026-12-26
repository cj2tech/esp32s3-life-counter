#pragma once
// Life counter screens. All functions must run in LVGL context
// (event callbacks, LVGL timers, or between screen_lock()/screen_unlock()).
#include <lvgl.h>

void ui_init();                        // builds the game screen from the saved session
void ui_touch_ready();                 // once, when the touch panel has been started
void ui_rebuild();                     // after player count / view mode changes
void ui_refresh_player(int player);    // after any change to one player
void ui_refresh_all();

// Sound feedback (respects the sound setting)
void ui_sound_up();
void ui_sound_down();
void ui_sound_click();
void ui_sound_monarch();   // fanfare: a new monarch
void ui_sound_out();
void ui_sound_initiative();   // bell chimes: someone took the initiative

// Panels
void ui_player_panel_open(int player, int rot_deg);
void ui_player_panel_open_dungeon(int player, int rot_deg);   // the dungeon screen (initiative button)
void ui_player_panel_refresh();        // no-op if closed
void ui_player_panel_close();
void ui_apply_theme();                 // Settings::theme -> colors + LVGL theme (then ui_rebuild)
void ui_menu_open(int tab = 0);         // tab: index of the tab to show
void ui_menu_close();
void ui_dice_build(lv_obj_t *tab);     // Menu > Dice: dice and coin flip
void ui_calc_build(lv_obj_t *tab);     // Menu > Calculator: sums applied to players
void ui_tools_close();
void ui_mana_build(lv_obj_t *tab);     // Menu > Mana: shared floating mana pool
void ui_mana_close();

// An area of w x h on screen whose content is turned by rot_deg (0/90/180/270,
// clockwise). Returns the container to build the content in, laid out upright:
// for 90/270 it is h wide and w tall. Rotated content is drawn as a cached
// image (rot_view.cpp): after changing anything inside it, call ui_rot_dirty().
lv_obj_t *ui_rotated_box(lv_obj_t *parent, int x, int y, int w, int h, int rot_deg);
void ui_rot_dirty(lv_obj_t *obj_inside);   // re-draws just that object's area
void ui_rot_turn(lv_obj_t *obj_inside, int rot_deg);   // a view made with 180: turns it to 0 or 180
void ui_rot_only(lv_obj_t *obj_inside);    // only re-draw this view (others are covered); nullptr = all
void ui_rebuild_async();               // ui_rebuild() after the current event finishes
// "Who goes first" on the game screen, and on every linked board
void ui_pick_first_player();
void ui_pick_from_link();              // LINK_EV_PICK: the table picks
bool ui_pick_is_open();

// Link boards (link_screen.cpp)
void ui_link_init();                   // resumes a saved link; runs the link every 20 ms
void ui_link_open();                   // Link boards page (Sync tab, or over the menu)
void ui_link_build_tab(lv_obj_t *tab); // Menu > Settings > Sync
void ui_link_tab_gone();               // the menu closed
void ui_link_close();
// Wi-Fi (wifi_screen.cpp)
void ui_wifi_init();                   // after ui_link_init(); runs the connection every 50 ms
void ui_wifi_build_tab(lv_obj_t *tab); // Menu > Settings > Wi-Fi
void ui_wifi_tab_gone();               // the menu closed
void ui_wifi_close();

// Version, credits and updates from GitHub (update_screen.cpp)
void ui_update_build_tab(lv_obj_t *tab);   // Menu > Settings > Update
void ui_about_open();                  // Settings > Device > About
void ui_update_tab_gone();             // the menu closed
void ui_update_close();                // its pages over the menu
void ui_menu_open_wifi();              // the Wi-Fi tab

// Low battery warning (battery_warn.cpp)
void ui_battery_init();                // checks once a second
void ui_battery_badge();               // puts the badge back after a rebuild
int  ui_battery_percent();             // steady 0..100
lv_color_t ui_battery_color(int pct);  // red to yellow to green, a step per 10%

const char *ui_link_status_text();     // "Hosting table 47", "Not linked", ...
bool ui_menu_is_open();
void ui_menu_open_game();              // Settings > Game
void ui_menu_open_sync();              // Settings > Sync
void ui_ask(const char *title, const char *text, lv_event_cb_t cb, void *user);   // Yes / Cancel box

// Title page (title_screen.cpp)
void ui_title_open();
void ui_title_close();
void ui_title_refresh();               // after a theme change; no-op if closed
void ui_title_update();                // linked boards changed the game: game details on Resume
bool ui_title_is_open();
bool ui_game_in_progress();            // something to resume or lose
void ui_end_game();                    // clears the game, leaves the table (a host ends it for everyone), title page

// Starting a game (start_screen.cpp): how many players, starting life, who sits where, then who goes first
void ui_start_new(int life, bool commander);
void ui_start_players(int players, int life, bool commander);   // straight to who sits where
void ui_start_host(int life, bool commander, void (*done)());   // players and life of a game to host, then done()
void ui_seating_open();                // only change the seating
// Players picked for this linked board (in tile order): their seating, or Focus/Single for one of `players`.
void ui_start_link(const uint8_t *who, const uint8_t *colors, int count, int players, void (*done)());
bool ui_start_is_open();
void ui_start_close();
lv_point_t ui_menu_button_pos();
bool ui_has_side_tiles();         // center of the round menu button (link badge)
