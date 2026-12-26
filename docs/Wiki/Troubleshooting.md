## Installing

**PlatformIO does not find the board**

1. Try another USB-C cable. Some only charge.
2. Hold **BOOT**, tap **RESET**, release **BOOT**, and upload again.

**The computer does not recognize `pio`**

Use the **Upload** button in VS Code, or the full path. Run it in the project folder:

Windows (PowerShell):

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -e esp32s3 -t upload
```

Linux:

```sh
~/.platformio/penv/bin/pio run -e esp32s3 -t upload
```

**It doesn't work on a different board**

The firmware is made for the board in [[Getting Started]]. Others need changes to the code.

## Playing

**A tap did the wrong thing.** Tap the orange undo button, or open **Tools > History**.

**A player shows a skull.** They are out: 0 life, 10 poison, or 21 commander damage from
one opponent. Undo or **+** brings them back.

**There is no commander damage.** Turn it on in **Settings > Game** and start a new game.

**There is no sound.** The board needs a speaker. Then check **Button sounds** and the
volume in **Settings > Device**.

## Linking

**The other board does not find the game.** Check that Sync is on for both boards, that the
host shows its table code, and that both run the same version. Then move them closer.

**It says "Host lost".** Turn the host back on, or choose **Host it here** in
**Settings > Sync** on another board.

## Wi-Fi

**My network is not listed.** The board only sees 2.4 GHz networks. For a hidden one, tap
**Other network**.

**Wi-Fi says "Paused".** The board is at a table that uses another channel. Join the same
network as the host, or leave the table. See [[Linking Boards]].

## Updating

**It asks to charge the battery first.** Charge to 30%, or connect the board to a computer.

**GitHub could not be reached.** The board is on Wi-Fi, but the network has no working
internet connection.

**The update failed.** Nothing was changed. Try again, or upload over USB.

## Still stuck?

[Open an issue](https://github.com/cj2tech/signetboard-tcg-life-counter/issues) with the version
from **Settings > Update** and what you did before it went wrong.
