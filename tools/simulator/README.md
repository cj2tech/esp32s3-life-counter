# Simulator

Runs the life counter in a window on Windows or Linux. It compiles the code in
this project's `src` folder for your PC, so it always shows the latest version.
You don't need to build in PlatformIO first.

Run this in the project folder:

Windows (PowerShell):

```powershell
.\tools\simulator\start-simulator.bat
```

Linux:

```sh
sh tools/simulator/start-simulator.sh
```

On Windows you can also double-click `start-simulator.bat`. It needs Python 3.8 or
newer, which PlatformIO already includes on Windows.

The first start downloads about 110 MB and compiles everything, which takes a few
minutes. After that it only compiles what changed.

## Using it

| | |
|---|---|
| Click, hold, drag | Touch |
| Save a file in `src` | The window rebuilds and restarts by itself |
| F5 | Rebuild and restart now |
| F6 | Next battery level: 75%, 9%, 4%, plugged into a computer |
| F12 | Save a picture of the screen (the text window shows where) |

The game and settings are kept between starts. If the code has a mistake, the
window keeps running the version before, and the text window shows the mistake.

Options go behind the command. For example, to open two boards, run this in the
project folder:

Windows (PowerShell):

```powershell
.\tools\simulator\start-simulator.bat --boards 2
```

Linux:

```sh
sh tools/simulator/start-simulator.sh --boards 2
```

| Option | |
|---|---|
| `--boards 2` | Opens 2 boards (up to 8) that can link with each other |
| `--zoom 2` | Window size, 1 = as many pixels as the board |
| `--reset` | Forgets the saved game and settings first |

## What is different from the board

- Wi-Fi shows made-up networks. The password is always `goblin123`.
- Updates can be checked for, but not installed or shared.
- Speed and memory are the PC's. A smooth simulator does not prove that the board
  is smooth or has enough memory, so try important changes on the board too.

## How it works

`simulator.py` compiles `src` and `board` into one library with the
[Zig](https://ziglang.org) compiler and shows it with [SDL](https://libsdl.org).
`board/board.cpp` stands in for the hardware. If the firmware starts using a new
part of the board, add it there.

Downloads, build results and saved games are in
`%LOCALAPPDATA%\life-counter-simulator` on Windows and
`~/.local/share/life-counter-simulator` on Linux. Delete that folder to remove
everything.
