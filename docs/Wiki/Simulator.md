The simulator runs the life counter in a window on Windows or Linux, with the mouse as
touch. It needs neither a board nor a PlatformIO build.

## Start it

[Download the code](https://github.com/cj2tech/signetboard-tcg-life-counter) (**Code > Download
ZIP**) and unpack it. Then run this in the unpacked folder:

Windows (PowerShell):

```powershell
.\tools\simulator\start-simulator.bat
```

Linux:

```sh
sh tools/simulator/start-simulator.sh
```

On Windows you can also double-click `start-simulator.bat` in the `tools/simulator` folder.

It needs Python 3.8 or newer, which PlatformIO already includes on Windows.

The first start downloads about 110 MB and takes a few minutes.

## Keys

| Key | What it does |
|---|---|
| F5 | Rebuild and restart |
| F6 | Next battery level |
| F12 | Save a picture of the screen |

## Try linked boards

Add `--boards 2` to open two boards that can link. Up to eight work.

Windows (PowerShell):

```powershell
.\tools\simulator\start-simulator.bat --boards 2
```

Linux:

```sh
sh tools/simulator/start-simulator.sh --boards 2
```

## What is different

- Wi-Fi shows made-up networks. Their password is `goblin123`.
- It can look for updates, but not install or share them.
- It runs at your PC's speed, so it can look smoother than the board.

More options are on the
[simulator's own page](https://github.com/cj2tech/signetboard-tcg-life-counter/blob/main/tools/simulator/README.md).
