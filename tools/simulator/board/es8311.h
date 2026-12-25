#pragma once
// The sound chip: only its volume matters on a PC.
#include <stdint.h>
typedef struct Es8311 *es8311_handle_t;
typedef struct {
    bool mclk_inverted, sclk_inverted, mclk_from_mclk_pin;
    int  mclk_frequency, sample_frequency;
} es8311_clock_config_t;
enum { ES8311_RESOLUTION_16 = 16 };
es8311_handle_t es8311_create(void *bus, int address);
int es8311_voice_volume_set(es8311_handle_t h, int volume, int *volume_set);
inline int es8311_init(es8311_handle_t, const es8311_clock_config_t *, int, int) { return 0; }
inline int es8311_sample_frequency_config(es8311_handle_t, int, int) { return 0; }
