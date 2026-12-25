#pragma once
#include <stdint.h>

// Speaker output through the ES8311 codec. Sounds are generated in code,
// so no SD card or files are needed. Calls never block: notes are queued
// and played by a background task.
bool audio_init();
void audio_set_volume(int percent);   // 0..100, also saved for later sounds
int  audio_get_volume();

void audio_tone(uint16_t freq_hz, uint16_t ms);  // freq 0 = rest
// UI sounds follow the theme (voice + tunes): call audio_set_style(theme)
void audio_set_style(int theme);
void audio_boot();    // start-up jingle
void audio_click();   // short tick for button presses
void audio_up();      // life / counter up
void audio_down();    // life / counter down
void audio_alert();   // turn timer alert
void audio_chime();   // = audio_boot()
void audio_fanfare(); // cartoon royal fanfare: someone became the monarch
void audio_treasure();// bell chimes: someone took the initiative
void audio_coin();    // coin toss: flick, ring, landing (cut short by any newer sound)
void audio_out();     // death bell: a player is out of the game (cut short by any newer sound)
