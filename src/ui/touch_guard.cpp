// See touch_guard.h. The callbacks run before LVGL's own handling of the event
// (LV_EVENT_PREPROCESS), so they can keep an event from the widget.
#include "touch_guard.h"
#include <initializer_list>

static constexpr int TAP_MOVE = 20;     // px a finger may roll during a tap
static constexpr int SLIDE_START = 8;   // px sideways before a slider follows

static uint32_t s_caught_at;            // when a touch last stopped a moving page
static bool     s_caught;
static bool     s_sliding;

// How far the finger is from where it went down. LVGL counts this up until a
// page starts to scroll.
static lv_point_t moved(lv_indev_t *in) { return in->proc.types.pointer.scroll_sum; }

static bool is_tap(lv_indev_t *in)
{
    if (lv_indev_get_scroll_obj(in)) return false;
    // The page is stopped just before the touch is counted as a press.
    if (s_caught && in->proc.pr_timestamp - s_caught_at < 20) return false;
    lv_point_t m = moved(in);
    return LV_ABS(m.x) <= TAP_MOVE && LV_ABS(m.y) <= TAP_MOVE;
}

static void guard_cb(lv_event_t *e)
{
    lv_indev_t *in = lv_indev_get_act();
    if (!in || lv_indev_get_type(in) != LV_INDEV_TYPE_POINTER) return;
    lv_obj_t *o = lv_event_get_target(e);
    switch (lv_event_get_code(e)) {
    case LV_EVENT_PRESSING:   // scrolling: stop looking pressed
        if (!lv_indev_get_scroll_obj(in)) return;
        if (lv_obj_has_state(o, LV_STATE_PRESSED)) lv_event_send(o, LV_EVENT_PRESS_LOST, in);
        lv_event_stop_processing(e);
        return;
    case LV_EVENT_RELEASED:
        if (is_tap(in)) return;
        lv_event_send(o, LV_EVENT_PRESS_LOST, in);   // let go without doing anything
        lv_event_stop_processing(e);
        return;
    case LV_EVENT_SHORT_CLICKED:
    case LV_EVENT_CLICKED:
        if (!is_tap(in)) lv_event_stop_processing(e);
        return;
    default: return;
    }
}

void touch_guard(lv_obj_t *o)
{
    for (int c : {LV_EVENT_PRESSING, LV_EVENT_RELEASED, LV_EVENT_SHORT_CLICKED, LV_EVENT_CLICKED})
        lv_obj_add_event_cb(o, guard_cb, (lv_event_code_t)(c | LV_EVENT_PREPROCESS), nullptr);
}

static void slider_cb(lv_event_t *e)
{
    lv_indev_t *in = lv_indev_get_act();
    if (!in || lv_indev_get_type(in) != LV_INDEV_TYPE_POINTER) return;
    lv_obj_t *s = lv_event_get_target(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        s_sliding = false;
        lv_obj_add_flag(s, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
    } else if (code == LV_EVENT_PRESSING && !s_sliding) {
        // scroll_sum does not have this step yet
        lv_point_t m = moved(in), v;
        lv_indev_get_vect(in, &v);
        int dx = LV_ABS(m.x + v.x), dy = LV_ABS(m.y + v.y);
        if (!lv_indev_get_scroll_obj(in) && dx >= SLIDE_START && dx > dy) {
            s_sliding = true;                                   // the finger has the slider now:
            lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLL_CHAIN_VER);   // the page stays still
        } else {
            lv_event_stop_processing(e);   // keep the value
        }
    }
}

void touch_slider(lv_obj_t *s)
{
    for (int c : {LV_EVENT_PRESSED, LV_EVENT_PRESSING})
        lv_obj_add_event_cb(s, slider_cb, (lv_event_code_t)(c | LV_EVENT_PREPROCESS), nullptr);
}

bool touch_slider_moved() { return s_sliding; }

static void page_cb(lv_event_t *)
{
    lv_indev_t *in = lv_indev_get_act();
    s_caught = in && in->proc.state == LV_INDEV_STATE_PRESSED;
    if (s_caught) s_caught_at = lv_tick_get();
}

void touch_page(lv_obj_t *page) { lv_obj_add_event_cb(page, page_cb, LV_EVENT_SCROLL_END, nullptr); }
