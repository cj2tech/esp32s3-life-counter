# How the code is organized

PlatformIO, Arduino core 3.2 and LVGL 8.3. The PlatformIO environment is
`esp32s3`; see the [README](../README.md#build-and-flash) for the build commands.

```
platformio.ini        board, flash and PSRAM settings
include/lv_conf.h     LVGL settings
lib/board_bsp/        display, touch and audio drivers (adapted)
src/main.cpp          start-up
src/hal/              screen, sound, battery and pins
src/game/game.*       game rules, history and undo (no Arduino code)
src/game/session.*    the running game and settings
src/game/storage*     saving to flash
src/net/link*         linking boards over ESP-NOW
src/net/wlan*         Wi-Fi
src/ui/               screens, menus, themes and tools
src/ui/fonts/         generated fonts, icons and pictures
```

## Good to know

- Every change goes through `Game::apply(Change)`, a small fixed-size record.
  Undo, history and linked boards all build on it.
- On linked boards the host keeps the real game. The others apply their own taps
  right away, then follow the host.
- ESP-NOW and Wi-Fi share one radio, so a table uses the channel of the host's
  Wi-Fi network.
- LVGL runs in its own task. From `loop()` or another task, wrap LVGL calls in
  `screen_lock()` and `screen_unlock()`. LVGL timers and event callbacks are
  already locked.
- Touch and the audio chip share one I2C bus, which `screen_init()` creates. Call
  it before `audio_init()`.
- Turned tiles are drawn once to an image and then rotated (`rot_view.cpp`),
  because LVGL's own rotation is too slow here.
- Use `touch_guard()` and `touch_slider()` on new controls so scrolling does not
  press them.
- The game is saved about 1.5 seconds after the last change.
