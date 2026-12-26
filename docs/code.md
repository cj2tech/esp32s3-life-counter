# How the code is organized

PlatformIO, Arduino core 3.2 and LVGL 8.3. The PlatformIO environment is
`esp32s3`; see the [README](../README.md#build-and-upload) for the build commands.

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
src/net/update*       updates from GitHub or another board
src/ui/               screens, menus, themes and tools
src/ui/fonts/         generated fonts, icons and pictures
src/version.h         the version, credit and repository address
tools/make_update.py  makes the file boards read to find an update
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
- Touch and the audio chip share one I2C bus; whichever starts first creates it.
  `setup()` draws the first page before starting them, so it shows sooner.
- Turned tiles are drawn once to an image and then rotated (`rot_view.cpp`),
  because LVGL's own rotation is too slow here.
- Use `touch_guard()` and `touch_slider()` on new controls so scrolling does not
  press them.
- The game is saved about 1.5 seconds after the last change.
- An update goes to the other half of the flash. The board starts it only if its
  checksum is right, and goes back to the old version if the new one crashes in its
  first seconds (`update_hw.cpp`).

## Publishing an update

1. Raise `APP_VERSION` in `src/version.h` and list the changes in `whats-new.txt`,
   one per line, starting with `Added:`, `Changed:`, `Removed:` or `Fixed:`. The
   releases page groups them by that word.
2. Push to `main`. GitHub sees the new version number, builds the firmware and
   publishes the release (`.github/workflows/release.yml`). To start it by hand:
   Actions > Release > Run workflow.

Boards read the latest release of the repository in `src/version.h`. It must be
public, and copies of this project should put their own address there.
