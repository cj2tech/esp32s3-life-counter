#pragma once
// Keeps a scroll from pressing or changing what is under the finger.
#include <lvgl.h>

void touch_guard(lv_obj_t *o);         // buttons, switches, dropdowns, button rows: only a real tap counts
void touch_slider(lv_obj_t *slider);   // moves only when dragged sideways; up / down scrolls the page
bool touch_slider_moved();             // in a RELEASED callback: this touch moved the slider
void touch_page(lv_obj_t *page);       // scrolling page: a touch that stops it is not a tap
