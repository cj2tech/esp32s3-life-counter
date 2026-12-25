#pragma once
#include <stdint.h>

void battery_init();
// Call regularly (e.g. once a second). Returns smoothed battery voltage in mV.
uint32_t battery_update();
uint32_t battery_mv();
int  battery_percent();     // 0..100, rough Li-Po curve
bool battery_usb_host();    // plugged into a computer (a wall charger can't be seen this way)

// Approximate Li-Po discharge curve (mV -> %)
inline int battery_percent_of(uint32_t v)
{
    const uint16_t mv[]  = {3300, 3500, 3600, 3700, 3750, 3800, 3900, 4000, 4100, 4200};
    const uint8_t  pct[] = {   0,    5,   10,   25,   35,   45,   60,   75,   90,  100};
    if (v <= mv[0]) return 0;
    for (int i = 1; i < 10; i++) {
        if (v <= mv[i])
            return pct[i - 1] + (int)(v - mv[i - 1]) * (pct[i] - pct[i - 1]) / (mv[i] - mv[i - 1]);
    }
    return 100;
}
