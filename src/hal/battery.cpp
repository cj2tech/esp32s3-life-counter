#include "battery.h"
#include <Arduino.h>
#include "board_pins.h"

static uint32_t s_mv = 0;

void battery_init()
{
    analogSetPinAttenuation(PIN_BAT_ADC, ADC_11db);
    battery_update();
}

uint32_t battery_update()
{
    uint32_t sum = 0;
    for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(PIN_BAT_ADC);
    uint32_t mv = (sum / 8) * 2;                   // board has a 1/2 divider
    s_mv = s_mv ? (s_mv * 3 + mv) / 4 : mv;        // light smoothing
    return s_mv;
}

uint32_t battery_mv() { return s_mv; }

int battery_percent() { return battery_percent_of(s_mv); }

bool battery_usb_host() { return HWCDC::isPlugged(); }
