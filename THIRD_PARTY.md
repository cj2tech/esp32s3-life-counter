# Material made by others

These parts are not covered by this project's GPL license or its credit term.
Each keeps its own license.

## Code

| Part | Where | License |
|---|---|---|
| Display, touch and audio drivers by Espressif Systems, as shipped by the board maker | `lib/board_bsp/` | [Apache 2.0](licenses/Apache-2.0.txt); `esp_bsp.c` is CC0 1.0 |
| [LVGL](https://lvgl.io) 8.3 | downloaded when building; settings in `include/lv_conf.h` | [MIT](licenses/LVGL-MIT.txt) |
| [Arduino core for ESP32](https://github.com/espressif/arduino-esp32) | downloaded when building | LGPL 2.1 or later |

`es8311.cpp`, `esp_bsp.c` and `lv_port.c` were changed for this project: the
audio driver uses the newer I2C driver, and screen updates were made faster.

## Fonts

The files in `src/ui/fonts/` were converted to LVGL's format from the fonts
below. All are under the [SIL Open Font License 1.1](licenses/OFL-1.1.txt),
which also lists their copyright holders.

| Font | Used for |
|---|---|
| Montserrat | Menus and text, Modern numbers |
| Righteous | Retro numbers |
| Press Start 2P | Arcade numbers |
| Orbitron | Neon Wave numbers |
| Cinzel | Fantasy numbers |
| Share Tech Mono | Code Rain numbers |
| Outfit | Glass numbers |
| Poppins | Gradient numbers |
| Fredoka | Bubblegum numbers |
| Inter | Light and Dark numbers |
| Grenze Gotisch | Stained Glass numbers |
| Pirata One | Blood Moon numbers |
| Comfortaa | Deep Sea numbers |
| Amarante | Old Forest numbers |
| Architects Daughter | Blueprint numbers |
| Limelight | Artificer numbers |
| Saira Stencil One | Lava numbers |
| Handjet | Handheld numbers |

## Icons

- Rad, storm, clue, food, treasure and monarch icons by Lorc, and commander tax
  and speed icons by Delapouite, from [game-icons.net](https://game-icons.net),
  [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). Redrawn small in two
  colors.
- Poison, commander damage, energy and ticket icons, and the mana and planar die
  symbols, from the [Mana font](https://github.com/andrewgioia/mana) by Andrew
  Gioia, SIL OFL 1.1.
- Initiative and menu icons from [Font Awesome Free](https://fontawesome.com),
  icons [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), fonts SIL OFL
  1.1.

## Magic: The Gathering

Magic: The Gathering, its mana and card symbols, and its card and dungeon names
and text belong to Wizards of the Coast. They are used here as unofficial Fan
Content under the
[Fan Content Policy](https://company.wizards.com/en/legal/fancontentpolicy),
which does not allow charging for fan content. This project's license gives no
rights to them.
