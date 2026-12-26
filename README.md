<p align="center">
  <a href="#features">Features</a> •
  <a href="#hardware">Hardware</a> •
  <a href="#requirements">Requirements</a> •
  <a href="#build-and-upload">Build and Upload</a> •
  <a href="#running-the-simulator">Simulator</a> •
  <a href="#license-and-credit">License</a> •
  <a href="https://github.com/cj2tech/signetboard-tcg-life-counter/wiki"><b>Wiki</b></a>
</p>

<h1 align="center"><img src="docs/images/logo.svg" alt="SignetBoard" width="560"></h1>

SignetBoard is a tabletop life counter for Magic: The Gathering that runs on a 3.5"
ESP32-S3 touchscreen. It seats one to eight players around a single board, or links up
to eight boards into one game.

![Four players on one board](docs/images/device.png)

> This is a working prototype and still changing.

## Features

- **1 to 8 players**, with every tile turned to face its player
- **Commander damage, poison, monarch, initiative** and ten more counters
- **Dungeons** with a map of each room
- **Undo and full history** for every change
- **Turn tracker** with a timer and an optional time alert
- **Tools:** 3D dice and coins, planar die, calculator, floating mana, and "who goes first?"
- **Linked boards** over ESP-NOW, with no Wi-Fi network needed
- **19 themes**, each with its own colors, numbers and sounds
- **Updates** from GitHub over Wi-Fi, or straight from another board
- **Battery level** with low-battery warnings
- Games and settings are saved and survive a restart

![Dice, floating mana, calculator, dungeons, history and linked boards](docs/images/features.png)

![All nineteen themes](docs/images/themes.png)

The [wiki](https://github.com/cj2tech/signetboard-tcg-life-counter/wiki) explains how to set it up
and use it, with pictures. [How to use it](docs/how-to-use.md) is a short version, and the
[releases page](https://github.com/cj2tech/signetboard-tcg-life-counter/releases) lists what changed.

## Hardware

| Part | Details |
|---|---|
| Board | 3.5" ESP32-S3 touch module: [buy on Amazon](https://link.amazon/B043h3rm9), [specs and pinout](https://www.lcdwiki.com/3.5inch_ESP32-S3_Display) |
| Chip | ESP32-S3, 16 MB flash, 8 MB PSRAM |
| Screen | 320x480 IPS with touch (ST77922) |
| Sound (optional) | Speaker on the board's connector |
| Power | USB-C, or a 3.7 V Li-Po battery on the board's connector |
| Battery (optional) | 4000 mAh: [MakerHawk](https://link.amazon/B03Y4XyPb) or [MakerNova](https://link.amazon/B0alv6lrw) |

Before plugging in a battery, check that the plug fits and that + and - match the
board. Batteries with the same plug can be wired the other way around, which can
damage the board.

Other boards need changes to `lib/board_bsp/` and `src/hal/`.

## Requirements

**Windows**

- [VS Code](https://code.visualstudio.com/) with
  [PlatformIO IDE](https://platformio.org/install/ide?install=vscode) installed

**Linux**

- git
- Python 3 (3.9 or newer)
- python3-pip
- python3-venv
- [VS Code](https://code.visualstudio.com/) with
  [PlatformIO IDE](https://platformio.org/install/ide?install=vscode) installed

On Debian or Ubuntu, this installs everything except VS Code:

```sh
sudo apt install git python3 python3-pip python3-venv
```

To use `pio` in the Linux terminal after installing PlatformIO IDE, see
[Install shell commands](https://docs.piolabs.com/core/install/shell-commands).

## Build and Upload

Download or clone this repository and connect the board by USB-C.

**In VS Code:** open the project folder and click **Upload** in the PlatformIO toolbar.

**With a command:** run this in the project folder.

Windows and Linux (with PlatformIO IDE set up):

```sh
pio run -e esp32s3 -t upload
```

If `pio` is not recognized, use its full path.

Windows (PowerShell):

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -e esp32s3 -t upload
```

Linux:

```sh
~/.platformio/penv/bin/pio run -e esp32s3 -t upload
```

This builds the firmware and puts it on the board. The first time, it downloads about
1 GB of tools.

If the board is not found, hold **BOOT**, tap **RESET**, release **BOOT**, and upload
again. Boards that link together should all run the same version.

To work on the code, start with [How the code is organized](docs/code.md).

## Running the simulator

No board yet? The simulator runs the same code in a window on Windows or Linux,
with the mouse as touch. It needs neither a board nor a PlatformIO build, only
Python, which PlatformIO already includes on Windows. Run it in the project folder:

Windows (PowerShell):

```powershell
.\tools\simulator\start-simulator.bat
```

Linux:

```sh
sh tools/simulator/start-simulator.sh
```

On Windows you can also double-click `start-simulator.bat` in `tools/simulator`.

The first start downloads about 110 MB and takes a few minutes.

| Key | What it does |
|---|---|
| F5 | Rebuild and restart |
| F6 | Next battery level |
| F12 | Save a picture of the screen |

See the [simulator's own page](tools/simulator/README.md) for options, such as
opening several boards that can link.

## License and credit

Copyright (C) 2026 The Blue Portal

The project's own code is licensed under the
[GNU General Public License v3.0](LICENSE), with an added term that requires
keeping the credit. If you share this project or a version based on it:

- keep it under the GPL 3.0 and provide the source code
- say that you changed it
- keep the credit to The Blue Portal and the link to
  <https://github.com/cj2tech/signetboard-tcg-life-counter>

The exact wording is in [NOTICE.md](NOTICE.md). Drivers, fonts and icons made by
others keep their own licenses, listed in
[THIRD_PARTY.md](THIRD_PARTY.md).

This is unofficial Fan Content permitted under the
[Fan Content Policy](https://company.wizards.com/en/legal/fancontentpolicy).
Not approved/endorsed by Wizards. Portions of the materials used are property of
Wizards of the Coast. ©Wizards of the Coast LLC.
