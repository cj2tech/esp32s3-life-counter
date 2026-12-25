#pragma once
#include <lvgl.h>

// Starts the panel, touch and the LVGL task. Call once from setup(). The light
// stays off until screen_set_brightness().
// rotation_deg: 0 / 90 / 180 / 270 (0 = portrait 320x480).
lv_disp_t *screen_init(int rotation_deg);

// LVGL is not thread safe. Wrap any LVGL call made outside LVGL callbacks
// (timers and event handlers already hold the lock).
bool screen_lock(uint32_t timeout_ms = 0);
void screen_unlock();

void screen_set_brightness(int percent);  // 0..100
void screen_black();   // before a restart, so the old picture does not show up again. LVGL task only
