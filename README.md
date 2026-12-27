<div align="center">

<img src="docs/logo.gif" alt="Sandtris: glass letters full of coloured sand, swinging on their strings" width="640">

**A falling-block puzzle where the blocks turn to sand, on Nintendo 3DS**

![Console](https://img.shields.io/badge/console-3DS%20%C2%B7%202DS%20%C2%B7%20New%203DS-c2185b)
![3D](https://img.shields.io/badge/3D%20slider-supported-7b1fa2)
![Toolchain](https://img.shields.io/badge/toolchain-devkitARM%20%2B%20citro3d-00897b)

<img src="docs/screenshots/endless.gif" alt="Endless: a colour joins from wall to wall and drains into the pump room" width="260">
<img src="docs/screenshots/versus.gif" alt="Versus: a bucket of sand is tipped into the other tank" width="260">
<img src="docs/screenshots/lost-property.gif" alt="Boss: the lost property box drops things into the tank" width="260">
<img src="docs/screenshots/heating-off.gif" alt="Boss: the broken heating freezes the falling blocks" width="260">
<img src="docs/screenshots/results.gif" alt="After a game the tank fills with layers of everything you drained" width="260">
<img src="docs/screenshots/shop.gif" alt="Trying on goggles and gestures at the kiosk" width="260">

</div>

Pieces land in the tank and crumble. Join one colour from the left wall to the right and it drains out of the top screen into the pump room on the bottom one, where your own Mii is waiting.

- **Endless** gets faster the deeper you go. **Three Minutes** is a race for score.
- **Repairs:** nine boss fights against the pool's broken equipment, which reaches into the tank while you play.
- **Versus:** what you drain is tipped into the other tank as a bucket of wet sand. Play the computer, a 3DS nearby, or somebody online.
- Daily tasks, badges, and a kiosk where drained sand buys hats, goggles, outfits and gestures.

## Install

<img src="docs/scan-to-download.png" alt="QR code that installs the newest version" width="260" align="right">

The console needs custom firmware and FBI.

**With the QR code:** open FBI, choose Remote Install, then Scan QR Code, and point the console at the picture. It always leads to the newest version.

**By hand:** download `sandtris.cia` from the [latest release](https://github.com/saucekid/Sandtris3DS/releases/latest), put it on the SD card and install it with FBI.

Or copy `sandtris.3dsx` to `/3ds/` and start it from the Homebrew Launcher.

After that the game finds new versions itself (from 1.2.2 on; earlier ones often cannot connect on a real console, so install this one by hand): tap the tag on the title screen, or press X. [How updates work](docs/updates.md).

Sound needs the console's DSP firmware at `/3ds/dspfirm.cdc`. If Options says it is missing, run [DSP1](https://github.com/zoogie/DSP1) once.

Played on a New 3DS XL. The older 3DS and 2DS are supported but not yet tried on a real one. Online and nearby play have so far only been tried on emulated consoles.

<br clear="right">

## Controls

| | |
| --- | --- |
| Move · Faster down | D-Pad |
| Creep grain by grain · Slide | Lean the Circle Pad (or C-Stick) a little · All the way |
| Drop | Up |
| Turn | A, B, X, Y |
| Hold | L, R |
| Pause | START |

One piece alone is too thin to drain. Build a thicker bridge first: the more sand in it, the more each grain is worth. Sand that falls into the gap and joins up again makes a chain.

## Multiplayer

Nearby play needs nothing but a second 3DS with the game. Online play needs only an internet connection: the game comes with a server. You can also run your own and set it in Options, see [multiplayer.md](docs/multiplayer.md).

## Build

Needs devkitPro with `3ds-dev` and `3ds-curl`, makerom, [bannertool](https://github.com/carstene1ns/3ds-bannertool), ffmpeg, and Python 3 with numpy (and Pillow to redraw the art).

```
make cia
```

The first build also makes the music and sound effects, which takes a little longer. `make` builds only the `.3dsx`, `make test` runs the PC tests, and `make cia BANNER3D=0` puts a flat picture on the HOME Menu.

The art, music and sound are all made by the scripts in `tools/`. Mii faces use the parts already on your console, read when the game starts; they are not in this repo. How the game was designed: [design.md](docs/design.md) and [bosses.md](docs/bosses.md).

---

Based on [Sandtris](https://github.com/thep1ckaxe91/Sandtris) by Nam Dao (MIT). Built with devkitPro, citro3d, citro2d, curl, mbedTLS, makerom and bannertool; the HOME Menu logo is converted with [pycgfx](https://github.com/skyfloogle/pycgfx).
AI tools were used to create this game.
Unofficial fan project; not affiliated with Nintendo or The Tetris Company.
