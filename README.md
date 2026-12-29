<div align="center">

<img src="docs/logo.gif" alt="Sandtris: glass letters full of colored sand, swinging on their strings" width="640">

**A falling-block puzzle where the blocks turn to sand, on Nintendo 3DS**

![Console](https://img.shields.io/badge/console-3DS%20%C2%B7%202DS%20%C2%B7%20New%203DS-c2185b)
![3D](https://img.shields.io/badge/3D%20slider-supported-7b1fa2)
![Toolchain](https://img.shields.io/badge/toolchain-devkitARM%20%2B%20citro3d-00897b)

<img src="docs/screenshots/endless.gif" alt="Endless: a color joins from wall to wall and drains into the pump room" width="260">
<img src="docs/screenshots/versus.gif" alt="Versus: a bucket of sand is tipped into the other tank" width="260">
<img src="docs/screenshots/lost-property.gif" alt="Boss: the lost property box drops things into the tank" width="260">
<img src="docs/screenshots/heating-off.gif" alt="Boss: the broken heating freezes the falling blocks" width="260">
<img src="docs/screenshots/results.gif" alt="After a game the tank fills with layers of everything you drained" width="260">
<img src="docs/screenshots/shop.gif" alt="Trying on goggles and gestures at the kiosk" width="260">

</div>

Pieces land in the tank and crumble with sand physics. Join a color from the left wall to the right and it drains out of the top screen into the pump room on the bottom.

- **Endless** gets faster the deeper you go. **Three Minutes** is a race for score.
- **Repairs:**  boss fights against the pool's broken equipment, which affects your sand or other aspects while you play.
- **Puzzles:**  Puzzles utilizing the sand with different goals and sets of pieces.
- **Versus:** what you drain is tipped into the other tank as a bucket of wet sand. Play the computer, a 3DS nearby, or somebody online.
- Daily tasks, badges, and a kiosk where drained sand buys hats, goggles, outfits and gestures.

## Install

<img src="docs/scan-to-download.png" alt="QR code that installs the newest version" width="260" align="right">

The console needs custom firmware and FBI/[3dsdl](https://github.com/ankushKun/3dsDL) to scan the QR code.

**By hand:** download `sandtris.cia` from the [latest release](https://github.com/saucekid/Sandtris3DS/releases/latest), put it on the SD card and install it with your software of choice. Or you can copy `sandtris.3dsx` to `/3ds/` and start it from the Homebrew Launcher.

After that the game finds new versions itself. [How updates work](docs/updates.md).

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

*Controls can be changed in settings*

## Multiplayer

Nearby play needs nothing but a second 3DS with the game. Online play needs only an internet connection: the game comes with a server. You can also run your own and set it in Options, see [multiplayer.md](docs/multiplayer.md).

## Build

Needs devkitPro with `3ds-dev` and `3ds-curl`, makerom, [bannertool](https://github.com/carstene1ns/3ds-bannertool), ffmpeg, and Python 3 with numpy (and Pillow to redraw the art).

```
make cia
```

The first build also makes the music and sound effects, which takes a little longer. `make` builds only the `.3dsx`, `make test` runs the PC tests, and `make cia BANNER3D=0` puts a flat picture on the HOME Menu.

The art, music and sound are all made by the scripts in `tools/`. Mii faces use the parts already on your console, read when the game starts; they are not in this repo.

---
*AI tools were used to create this game.*

Based on [Sandtris](https://github.com/thep1ckaxe91/Sandtris) by Nam Dao (MIT). Built with devkitPro, citro3d, citro2d, curl, mbedTLS, makerom and bannertool; the HOME Menu logo is converted with [pycgfx](https://github.com/skyfloogle/pycgfx).
Unofficial fan project; not affiliated with Nintendo or The Tetris Company.
