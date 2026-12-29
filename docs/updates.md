# Updates

The game looks for a newer version once at the start and shows the answer on the tag that hangs on the title's lower screen. Nothing is
downloaded until the player presses DOWNLOAD.

## In the game

- When there is a newer version, a yellow plate slides down the chain onto the tag (`source/tag.cpp`).
- Tap the tag, or press X: the installed version, then UP TO DATE, CHECKING, CANNOT CONNECT or UPDATE AVAILABLE with its version, size and
  up to two notes. CANNOT CONNECT comes with curl's error number (100 and up: the server's), and NO WI-FI takes its place without a connection. DOWNLOAD fills the tank with sand until it spells the version (`source/spell.cpp`), and STOP ends it.
- An installed game (.cia) installs the update over itself and asks to restart. A .3dsx is replaced on the card and has to be opened again.
- The change log hangs on the same ring, one plate for each version (`source/changes.h`).

## How it works (`source/updater.cpp`)

1. The game fetches `sandtris.txt` from the newest GitHub release. It is one small file with a fixed address, so the GitHub API and its
   limits are not involved.
2. The last line of that note is a signature. The game has the public key (`core/release_key.h`) and ignores a note that does not match.
   This is why the server's certificate is not checked: the console's list of authorities is old and its clock is often wrong, and a
   false server cannot sign anything.
3. The file is fetched with curl and mbedTLS, as the console's own web service can no longer talk to GitHub. It comes in four parts
   over four connections at once, as in 3dsDL, because the small receive buffer limits each one. A part that breaks goes on where it stopped.
   If the server does not hand out parts, or they keep breaking, the file is fetched over one connection, five attempts in all. More bytes
   than announced are refused.
4. Its SHA-256 has to be the one in the note. It is read back from the card for this before anything is installed. A .cia is checked
   again while it is installed, and the installation is cancelled if it differs. Its title has to be the one that is running.
5. The installed copy is never deleted first. A .3dsx is written beside the old one and swapped when the game closes. The old one comes back if
   that fails.

A console differs from the emulator, which uses the PC's network (`source/sockets.cpp`, compared with ankushKun/3dsDL, which measured it on a
New 3DS): a receive buffer of 64 KB or more breaks connections during the TLS greeting, so it is 48 KB. No thread may wait inside the network
service, so every `poll()` asks with no waiting time and sleeps outside. Versions up to 1.2.1 asked for 64 KB.

HOME and sleep are blocked while it installs. What a broken download left behind is removed at the next start.

## The note

`core/release.h` refuses anything that is not exactly this:

```
sandtris release 2
version 1.2.0
cia 37106624 <64 digits of the SHA-256> https://...
3dsx 36946908 <64 digits> https://...
note 2 new rooms
sign <512 digits: RSA, 2048 bits, SHA-256>
```

At most three notes of 28 characters.

## Making a release

1. Set `VERSION` in the Makefile, add a plate to `source/changes.h`, then `make cia`.
2. `python tools/release.py --key release-key.pem "2 new rooms" "Bug fixes"` checks both builds and writes the files to `build/release`.
3. Upload `sandtris.cia`, `sandtris.3dsx`, `sandtris.txt` and `scan-to-download.png` to a GitHub release, and put `scan.md` under its change log. The tag is `v1.2.0`. The note's addresses depend on that tag.

The private key is not in the repository. Without it no console will accept another update, so it needs a backup.
`make UPDATE=` builds a game that never looks. A fork needs its own key (`--public`) and its own `UPDATE` address.

## Trying it

`python tools/updates.py FOLDER [fault]` serves a release on the same PC and can break it in nine ways. A test build looks there with
`set local 1`, with the key in `sdmc:/sandtris/test-key.bin`. Without a server: `set update 0` to `4`, `set fetch 4` and `set breaks 500`.
