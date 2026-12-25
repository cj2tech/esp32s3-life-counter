#pragma once
#include <lvgl.h>

// Starts the panel and the LVGL task. Call once from setup(). The light
// stays off until screen_set_brightness().
// rotation_deg: 0 / 90 / 180 / 270 (0 = portrait 320x480).
lv_disp_t *screen_init(int rotation_deg);

// Starts the touch panel (takes about 0.15 s). Call after screen_init(), without the lock.
void screen_touch_init();

// LVGL is not thread safe. Wrap any LVGL call made outside LVGL callbacks
// (timers and event handlers already hold the lock).
bool screen_lock(uint32_t timeout_ms = 0);
void screen_unlock();

void screen_set_brightness(int percent);  // 0..100
void screen_black();   // before a restart, so the old picture does not show up again. LVGL task only
