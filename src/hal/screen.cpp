#include "screen.h"
#include "esp_bsp.h"
#include "display.h"   // vendor: panel resolution + backlight API
#include <driver/gpio.h>

// The Arduino core calls this before setup(). While the chip restarts, the light
// is on and the panel still shows its old picture: switch the light off right away.
extern "C" void initVariant()
{
    gpio_reset_pin(EXAMPLE_PIN_NUM_QSPI_BL);
    gpio_set_direction(EXAMPLE_PIN_NUM_QSPI_BL, GPIO_MODE_OUTPUT);
    gpio_set_level(EXAMPLE_PIN_NUM_QSPI_BL, 0);
}

static lv_disp_rot_t to_rot(int deg)
{
    switch (deg) {
    case 90:  return LV_DISP_ROT_90;
    case 180: return LV_DISP_ROT_180;
    case 270: return LV_DISP_ROT_270;
    default:  return LV_DISP_ROT_NONE;
    }
}

static bsp_display_cfg_t s_cfg;

lv_disp_t *screen_init(int rotation_deg)
{
    lvgl_port_cfg_t port = ESP_LVGL_PORT_INIT_CONFIG();
    port.task_stack = 8192;   // UI code + flash saves run in the LVGL task
    port.timer_period_ms = 2; // LVGL's clock; fine enough for 16 ms frames
    port.task_max_sleep_ms = 10;   // the default (500) could hold back the first picture
    s_cfg = {
        .lvgl_port_cfg = port,
        .buffer_size = EXAMPLE_LCD_QSPI_H_RES * EXAMPLE_LCD_QSPI_V_RES,
        .rotate = to_rot(rotation_deg),
    };
    return bsp_display_start_with_config(&s_cfg);   // the light stays off
}

void screen_touch_init() { bsp_display_start_touch(&s_cfg); }

bool screen_lock(uint32_t timeout_ms) { return bsp_display_lock(timeout_ms); }
void screen_unlock() { bsp_display_unlock(); }
void screen_black()
{
    lv_obj_t *o = lv_obj_create(lv_layer_sys());
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, LV_HOR_RES, LV_VER_RES);
    lv_obj_set_style_bg_color(o, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_refr_now(nullptr);
    vTaskDelay(pdMS_TO_TICKS(80));   // until it is sent to the panel
}
void screen_set_brightness(int percent) { bsp_display_brightness_set(percent); }
