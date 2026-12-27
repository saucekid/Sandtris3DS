# 3DS port: research

What was checked before building, and where each fact comes from. Checked December 2026.

## State of this repository

- `main` tracks `profiling results/Redundancy/03- Grid::draw calculation Optimized.png`. A colon is illegal in Windows
  file names, so a normal checkout aborts there with an empty index. The index here was loaded with
  `git -c core.protectNTFS=false read-tree HEAD` and that one path is marked `skip-worktree`.
- `libsdlgame` is external and absent, and SDL2 is not used by this port. Only rules and proportions carry over.
- **`Grid::step` on `main` is broken.** Its branchless rewrite moves a grain only if something is *below* it, so sand
  with nothing under it never falls. `origin/benchmark_old` has the real rule (down, else down-left, else down-right,
  needing the side cell free too). The port uses that one, with the left bias removed.
- The only existing test is a placeholder (`EXPECT_TRUE(true)`) that needs Conan's GoogleTest.

## How official games split the screens

Read from in-game captures on tetris.wiki (File:Tetris_Axis_ingame, Tetris_Ultimate_3DS_ingame,
Puyo_Puyo_Tetris_3DS_ingame) and reviews by Nintendo Life, Worthplaying and Nintendo World Report.

| | Tetris: Axis | Tetris Ultimate | Puyo Puyo Tetris |
|---|---|---|---|
| Board | top, centred, full height | top, centred, full height | top; both players' boards side by side |
| Hold / next | left / right of the board | left / right | hold on the board's corner, next between boards |
| Bottom | stats and a dancing Mii | stats only | the two characters, reacting |

Taken from this: everything needed while a piece falls is on the top screen, hold left and next right; versus puts both
boards on top; the bottom is for characters. Reviewers' complaints are things to avoid: Axis's Mii danced "for no known
reason", it ignored the Circle Pad, its touch power-ups pulled the eyes off the board, and its 3D added nothing.

## Libraries

Installed and used: libctru, citro3d, citro2d, tex3ds, libvorbisidec (Tremor), ndsp. Checked against the headers in
libctru's own headers, not memory. citro2d batches all flat art; citro3d draws the Miis with its own shader. A
physics or particle library is not needed: the board *is* the particle system.

## Miis

- `miiSelectorLaunch` returns a `MiiData` record, never a picture. Its layout is in libctru's `3ds/mii.h`.
- Shapes and textures are in `CFL_Res.dat`, the only file of system title `0004009B00010202`, present on every 3DS.
  Homebrew can mount it with `romfsMountFromTitle`. **We read it from the console at run time and ship none of it.**
- Format: [mii-archive-format.md](https://github.com/B3n30/citra_system_archives/blob/master/mii/mii-archive-format.md)
  (20 sections; meshes in s16 fixed point; small I4/A4/IA4/RGBA4 textures).
- Where features sit on the face (spacing, scale, rotation tables, colours) is known from research on the Wii U library
  ([aboood40091/ffl](https://github.com/aboood40091/ffl)). It has no licence, so only the numbers were used; the code
  here is our own.
- Azahar has open-source stand-in parts, so this path can be tested there. They look cruder than the console's own.
- A head is face, hair, scalp, nose, nose line, features sheet, and what is worn in the hair (section 1 with texture 9, in
  the favourite colour). Hair, scalp and hat share the hair's number and its flip. On the features sheet the moustache
  is on top, then mouth, brows, eyes and mole. Lines of the face and nose are black.
- Hair, scalps and caps have 264 entries for 132 styles, cap pictures 132. The Wii U library has two of each, one for wearing a
  hat. How the 3DS file orders them is not documented, so the game works it out from the file.
- A cap is solid cloth in the favourite colour, darkened by its picture. A style without a picture has no cap.
- Glasses, caps and the lines and colours of a face are drawn as mirrored in the renderers for the Wii U library
  ([FFL.js](https://github.com/ariankordi/FFL.js)), so a picture may hold only one half of them. The game mirrors them too.
  `tools/halfglass.py` makes such a file from our own parts to test it.
- The archive holds heads only. Bodies are ours.
- **Privacy:** a `MiiData` contains its creator's MAC address and console ID. Both, and the author's name, are blanked
  before a Mii is sent to anybody.

## The HOME Menu's 3D logo

A flat banner is a picture bannertool puts on a plain model. Ports with a real 3D one hand bannertool their own model
(`makebanner -ci banner.cgfx`), usually written from glTF by [pycgfx](https://github.com/skyfloogle/pycgfx) (MIT).
What three ports by the same author learned on a console:

- 512 KB at most, unpacked. The model and its animation are both called COMMON.
- Every part a rigid mesh at the top level with its own track. A skinned model, and one with a parent without a mesh,
  hung the HOME Menu although an emulator showed them.
- The menu turns every banner once in 10 s about the vertical. Whatever should face the player turns the other way.
- The bars of the menu cover the picture above line 40 and below line 212.

Ours (`tools/banner3d.py`) keeps to that and animates only movement and rotation. It is written to `meta/banner.cgfx`.

## Networking

- Local: libctru `uds`, frames up to 1,478 bytes (`UDS_DATAFRAME_MAXSIZE`). Unreliable, so loss is handled by us.
- Online: `soc:U` sockets to a small relay. Home routers block incoming connections, so both players connect out.
