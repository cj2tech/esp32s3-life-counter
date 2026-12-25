## What you need

| Part | Details |
|---|---|
| Board | 3.5" ESP32-S3 touch module with 16 MB flash and 8 MB PSRAM: [buy on Amazon](https://link.amazon/B043h3rm9), [specs and pinout](https://www.lcdwiki.com/3.5inch_ESP32-S3_Display) |
| Cable | USB-C, able to carry data |
| Battery (optional) | 3.7 V Li-Po, for example 4000 mAh from [MakerHawk](https://link.amazon/B03Y4XyPb) or [MakerNova](https://link.amazon/B0alv6lrw) |
| Speaker (optional) | Plugs into the board's speaker connector |

> **Check the battery plug first.** The plug has to fit, and + and - have to match the
> board. Batteries with the same plug can be wired the other way around, which can damage
> the board.

## Set up

You need this once, to build the firmware and put it on the board. After that, the board can
[update itself](Updating).

1. Install [VS Code](https://code.visualstudio.com/) and the
   [PlatformIO extension](https://platformio.org/install/ide?install=vscode).
2. Download the code: on the
   [main page](https://github.com/cj2tech/esp32s3-life-counter), choose
   **Code > Download ZIP** and unpack it.
3. In VS Code, choose **File > Open Folder** and pick the folder with `platformio.ini`
   in it.

For the commands below, choose **Terminal > New Terminal** in VS Code. It opens in the right
folder.

## Build

Building turns the code into firmware. It does not need the board, so it is a good way to
check that everything is set up. You can also skip it, because Upload builds first.

Press **Build** (the check mark) in the PlatformIO toolbar at the bottom of VS Code, or run
the command.

Windows and Linux:

```sh
pio run -e esp32s3
```

If `pio` is not recognized, use its full path.

Windows (PowerShell):

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -e esp32s3
```

Linux:

```sh
~/.platformio/penv/bin/pio run -e esp32s3
```

The first build downloads about 1 GB of tools, so it takes a while. Later builds are much
faster. It worked when the last lines say **SUCCESS**.

## Upload

Uploading puts the firmware on the board. Connect the board to the computer by USB-C, then
use the button or the `pio` command.

### With the button

Press **Upload** (the arrow) in the PlatformIO toolbar.

### With the pio command

`pio` is PlatformIO's command. It comes with the PlatformIO extension.

1. In VS Code, choose **Terminal > New Terminal**. In any other terminal, first go to the
   folder with `platformio.ini` in it.
2. Copy this command, paste it into the terminal and press **Enter**. It is the same on
   Windows and Linux:

```sh
pio run -e esp32s3 -t upload
```

| Part | What it means |
|---|---|
| `pio run` | Build the project |
| `-e esp32s3` | Use the settings for this board, from `platformio.ini` |
| `-t upload` | Then put it on the board. Without this part it only builds |

If `pio` is not recognized, use its full path instead.

Windows (PowerShell):

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -e esp32s3 -t upload
```

Linux:

```sh
~/.platformio/penv/bin/pio run -e esp32s3 -t upload
```

### When it is done

Keep the board connected until it says **SUCCESS**. The board then restarts and opens the
life counter.

If the board is not found, hold **BOOT**, tap **RESET**, release **BOOT**, and upload again.
PlatformIO finds the right port by itself. If it picks the wrong one, unplug other USB
devices such as a second board. More fixes are in [[Troubleshooting]].

## First start

The board starts with a four-player Commander game at 40 life. To change that:

1. Tap the **menu button** in the middle of the screen and open **Settings > Game**.
2. Pick the starting life and the number of players.
3. Press **New game**. The board then picks who goes first.

Next: [[Playing a Game]].
