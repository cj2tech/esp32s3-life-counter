The code uses PlatformIO, Arduino core 3.2 and LVGL 8.3.

To build it and put it on a board, see [[Getting Started]].

## Where to look

| | |
|---|---|
| [How the code is organized](https://github.com/cj2tech/signetboard-tcg-life-counter/blob/main/docs/code.md) | Folders, how changes and linked boards work, publishing a version |
| [Simulator](https://github.com/cj2tech/signetboard-tcg-life-counter/blob/main/tools/simulator/README.md) | Try a change on your PC. The window rebuilds when you save a file |
| [Board pinout](https://github.com/cj2tech/signetboard-tcg-life-counter/blob/main/src/hal/board_pins.h) | Pins used for touch, sound and battery |
| [Third-party parts](https://github.com/cj2tech/signetboard-tcg-life-counter/blob/main/THIRD_PARTY.md) | Drivers, fonts and icons made by others |

## Your own version

The code is under the
[GPL 3.0](https://github.com/cj2tech/signetboard-tcg-life-counter/blob/main/LICENSE). If you share a
changed version, keep the license, provide the source, say what you changed, and keep the
credit. [NOTICE.md](https://github.com/cj2tech/signetboard-tcg-life-counter/blob/main/NOTICE.md) has
the exact wording.

Boards look for updates at the address in `src/version.h`. Put your own repository there,
or they will install this project's versions over yours.

## Send a change

Pull requests are welcome. Try the change on a real board too, because the simulator does
not show speed or memory problems.
