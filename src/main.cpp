// MTG Life Counter - step 2: core life counter.
// Display + touch (ST77922 over QSPI/I2C), LVGL 8, speaker (ES8311), battery ADC.
#include <Arduino.h>
#include "hal/screen.h"
#include "hal/audio.h"
#include "hal/battery.h"
#include "game/session.h"
#include "net/update.h"
#include "ui/ui.h"

static constexpr int SCREEN_ROTATION = 0;   // 0 = portrait (320x480)

void setup()
{
    Serial.begin(115200);
    Serial.println("\n[boot] MTG life counter");

    battery_init();
    session_init();                    // loads the saved game from flash
    const Settings &st = session_settings();
    const game::Game &g = session_game();
    Serial.printf("[boot] game: %d players, %s, %d history entries\n", g.num_players(),
                  g.is_commander() ? "commander" : "20 life", g.history_count());

    screen_init(SCREEN_ROTATION);
    if (screen_lock(0)) {
        ui_init();
        // Light on once the title page is drawn and sent, so nothing else shows first:
        // the first run can only come after drawing, the second leaves time for sending.
        lv_timer_t *t = lv_timer_create([](lv_timer_t *) {
            static bool drawn = false;
            if (drawn) {
                screen_set_brightness(session_settings().brightness);
                Serial.printf("[boot] title page on after %lu ms\n", (unsigned long)millis());
            }
            drawn = true;
        }, 40, nullptr);
        lv_timer_set_repeat_count(t, 2);
        screen_unlock();
    }

    // The title page is being drawn now; sound and touch start meanwhile
    audio_set_volume(st.volume);
    bool audio_ok = audio_init();
    Serial.printf("[boot] audio %s\n", audio_ok ? "ok" : "FAILED");
    if (audio_ok && st.sound) audio_boot();   // the theme's start-up jingle
    screen_touch_init();
    if (screen_lock(0)) { ui_touch_ready(); screen_unlock(); }
    Serial.println("[boot] ready");
}

void loop()
{
    static uint32_t last = 0;
    if (millis() - last > 1000) {
        last = millis();
        battery_update();
        static bool ok = false;
        if (!ok && last > 6000) { ok = true; update_boot_ok(); }   // it started fine: keep this version
    }
    delay(50);
}
