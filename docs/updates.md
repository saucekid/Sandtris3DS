# Updates

The game can ask a server whether there is a newer version and show the answer on the tag that hangs on the title's lower screen. There is
no server yet, so `UPDATE` in the Makefile is empty and the game never touches the network for this.

## What works

- The tag: an enamel plate on a ball chain with the version on it (`source/tag.cpp`). It can be pulled, flicked and tilted. When there is
  a newer version a yellow plate slides down the chain onto it.
- Tap the tag, or press X, for the menu on its back: the installed version, and UP TO DATE, CHECKING, CANNOT CONNECT, NO UPDATE SERVER or
  UPDATE AVAILABLE with its version, size and up to two lines of notes.
- The change log: one plate for each version on the same ring. Left, right, L, R or a tap flips them. The text is `source/changes.h`. Plain facts only.
- The look at the server (`source/updater.cpp`): in the background, once at the start, https only, at most three redirects, six seconds
  for each step. Tried in the emulator against a server on the same PC with a good note, the same version, a redirect, a note cut short, one
  that is too long, a 404 and no server.
- The download screen (`source/spell.cpp`), as a rehearsal in test builds only. Sand fills a tank and the grains inside the number turn
  yellow, so a full tank spells the version. When it fails or is stopped the sand runs out. In every other build `canGet()` is false and there is no DOWNLOAD button.

## What does not exist yet

Downloading and installing. Before that is written:

1. **The note must be signed**, with the public key in the game. It has a checksum of the file, but whoever can change the note can change
   the checksum too. https alone is not enough, because the console's list of trusted certificates is old.
2. The file is written beside the old one, its size and checksum are compared, and only then does it take the old one's place.
3. A .cia is installed through the `am` service, which the .rsf does not ask for yet. A .3dsx only has to be replaced on the card.

## The note

A text file at any https address, GitHub Releases included. `core/release.h` reads it and refuses anything that is not exactly this:

```
sandtris release 1
version 1.2.0
size 36400000
sha256 <64 lowercase hexadecimal digits>
cia https://example.com/sandtris.cia
3dsx https://example.com/sandtris.3dsx
note 2 new rooms
note bug fixes
```

At most 2,048 bytes, three notes of 28 characters each, and a line break at the end. Build with
`make UPDATE=https://example.com/sandtris.txt`. `VERSION` in the Makefile is what it is compared to.

## Looking at it without a server

In a test build: `set update 0` to `4` for no server, checking, up to date, available and failed; `set fetch 4` for a download of 4
thousandths a frame; `set breaks 500` for one that fails half way.
