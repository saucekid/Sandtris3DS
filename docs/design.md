# 3DS port: design

## The idea

The 3DS has one screen above another. So the board is a glass tank, and **the sand you clear drains out of the bottom of
the top screen and lands on the bottom screen**, in the pump room where your Mii is standing. That is the one decision
everything else serves.

The default here was a desert at sunset (the original's own menu, and what "sand game" suggests). Rejected. The place is
a **public swimming pool that has been drained and filled with coloured sand**: the tank is the deep end.

## Look

- **One lit room.** Every backdrop is traced from the same tiled room (`tools/room.py`): sun comes through windows on the
  left, glazed tile reflects, corners go dark, and things throw shadows down and to the right. The 3DS draws the baked
  pictures, so this costs nothing per frame.
- **It gets later as you go deeper:** morning at depth 1, low evening sun from depth 4, night with the pool lamps on
  from depth 8.
- **The tank is a shaft let into the wall,** dark at the back, so sand is always the brightest thing on screen. Hold,
  next and score sit in shallow niches cut into the same wall, which also keeps small text above 4.5:1.
- **Lane ropes** divide menus in full red and white. Around the tank they are faded, or they shout over the sand.
- **Menus are swimming lanes.** The chosen lane fills with sand; the others are empty tile.
- **The main menu is a rack of tanks.** Four games with their names in the glass, four smaller places with their names on a
  plate below it: a word that crosses the sand line cannot be read on either side. Counters keep off the hatch, and the A
  button has the top right corner to itself. The four small
  places have models in their tanks (`source/icons.cpp`): a clipboard with today's ticks on it, a sewn badge, a kiosk, and three beads on
  rods. They stand a little askew; only the chosen one turns about.
- **Used, and looked after.** A few hairline cracks, a replaced tile here and there, one snapped cable on the sign. No
  grime, no rust. Wear stays off the sand, the pieces and small text.
- **Even light.** Every tile has one flat brightness, so a wall is a grid of glazed squares. Nothing on it is as
  bright or as dark as the sand.
- **Props are set in pixels** (`tools/props.py`): flat tones, hard edges, a dark outline in the prop's own colour, light
  from the upper left. The bottom screen's dial is a swimmer's pace clock.
- **Something always moves**: backstroke flags sway in front of the tank's top edge, ripples of light drift over the tiles,
  clouds pass the windows, and the valve turns while the pump runs.
- **Two real 3D scenes.** The title hall (`source/hall.cpp`) and the pump room's furniture and Mii (`source/works.cpp`,
  `source/mii.cpp`) are models under one light. The board stays flat so it is easy to read. Shadows on the pump room wall
  are the models themselves, flattened.
- **The hall is a municipal bath** with a sunken basin, a ribbed vault and a fan window. At its far end, around the diving
  tower, lies **every grain this console has ever drained**. The dune grows from game to game.
- **Points are plain lettering:** they snap out where the clear was and fly to the score, which counts up when they land.
- **Big words are made like sandcastles** (`Tank::say`). The outline of the word is a mould. Sand is poured in from above, heaps up
  and runs into the corners by the tank's own rules. The mould comes off, the word stands for a moment, and gives way from
  below: a grain lets go once there is nothing under it. A result is poured slowly from side to side and stays; a record gets
  the four colours one on top of the other.
- **Signs of the building carry the text:** a mosaic whose tiles flip, enamel plates on chains, a yellow tag for records.
  Buttons float in a strip of water and dunk when pressed.
- **The sign's letters hold real sand** with its own small simulation. It leans when the console is tilted.
- **Names are towels** pegged to the flag line in versus, in the colour of that player's Mii's shirt, with pegs in the colour of
  their side. They stir in the wind the flags have, and jerk with a slam.
- **One shake.** A slam moves the tank, numbers, plates and words together. The flags hang from the wall and stay put. It
  is one push down, harder the further the piece fell (3 pixels at most), and a slow return that never goes up past the start.
- **The tank is a lift in a tiled shaft** (`source/shaft.cpp`): drained sand lets it down with a lurch and the tiles go by.
  One lamp hangs over the hatch, out of sight. Its light sways after a slam, takes the colour of a clear, turns amber when the
  sand stands high and falls upwards when gravity does. A ladder, painted depths and a visible lamp were tried and taken out
  in review: they were brighter than the pieces, and the ladder looked like the landing outline. The sand stays flat.
- **Bodies on springs.** A Mii's hips, head, hands and feet each chase their own target, so hands trail and landings
  squash. The sign's letters are pendulums tied together by a wire, so the word never comes apart.
- **Lettering:** our own stencil alphabet (`tools/font.py`), like depth marks painted on a pool's edge. Small text uses
  the same skeleton without the breaks. Mii names use the console's font, for its full character set.
- **Transitions:** sand pours down over both screens and drains away again.
- **Depth (3D slider):** tiles behind, sand at the glass, HUD slightly in front. Never more than 4 px.

| Sand | RGB | Mark on blocks |
|---|---|---|
| Tomato | `FF4B3A` | bar |
| Sun | `FFC61F` | ring |
| Cobalt | `3D6DFF` | cross |
| Lime | `3CD65A` | dot |

The four differ in brightness as well as hue, and each block carries a mark, so colour is not the only cue.

**Title to menu** is one move driven by one clock (`way` in `main.cpp`), and runs backwards on the way out: the strip of water
rises and brings the lanes, your Mii leaps out of the lower screen and lands on the block above, the sign is winched up.

## The title's tag and logo

- A version tag hangs from a chain on the lower screen. It swings with the console and can be flicked. X or a tap turns it round:
  the state of the update is on one plate, the change log on the others. See `updates.md`. Its text is plain facts only.
- The logo follows where down is. The gyroscope gives the quick turns, the accelerometer corrects them (`Hall::feel`). Letters lean,
  twist and nod by that, a shove swings them, and the sand inside slides to the lower side.

## Rules

- Board: 10 x 18 cells of 12 x 12 grains, one grain per pixel: 120 x 216, plus 48 hidden rows. The original had 80 x 144.
- Pieces fall in the original's proportions, land, and crumble. A colour joining both walls clears.
- **The grate is twelve enamel flaps** in six pairs, each as wide as ten columns of sand. They sag under what lies on them, the
  sand that drains pushes open the ones it falls on, daylight comes through into the pump room, and they clap shut behind it.
  Both screens show the same flaps, from above and from below (`source/grate.cpp`). They change nothing in the rules.
- **The depth is painted on the pump room's wall**, as in a real pool, and climbs past a red marker as sand drains. The quarters
  between two depths have the colours of the pace clock's.
- Endless starts at 216/256 grain a tick (it was 256) and gets faster by 17/256 with each depth (`START` and `SWIM` in `source/play.cpp`), Three Minutes by 62 (`Board::ramp`).
- **A toy sinks in where its piece lands.** It goes down with the crumbling block and digs itself 13 rows into the sand, which
  closes over it. A hard landing nearby can still knock a bare one loose. What the plug and the net take out counts towards the depth.
- **A drain never takes the piece out of your hands.** The sand stands still for the 40 ticks a clear takes, but the piece in
  the air goes on falling, moving and turning. It cannot crumble during that time, and a drop or a hold pressed meanwhile is
  done on the first tick after it. (Until protocol 7 the piece hung in the air and ignored the buttons, which felt like a freeze.)
- Clearing: the board holds its breath, a white flash runs *along the bridge* from the left wall to the right, and the
  sand goes in that order. Everything above collapses, which can chain.
- **An emptied tank lets the daylight in.** When a drain of 1,500 grains or more leaves at most 1% of the tank (259 grains), those
  go too, whatever their colour (`Board::dregs`, protocol 15). Nothing is in the way of the skylight then: a beam falls through
  the hatch and the open grate into the pump room and onto your Mii, who looks up and then jumps. It lasts about four seconds, or
  ends early when new sand lies on the grate. No words and no extra points. In versus the light is only in the tank that earned it.
  The best computer player managed it about once in 90 clears of a tank that full.
- Added: hold, three next pieces, rotation both ways with nudges off walls, colours and shapes dealt from bags.
- **Stacking in the middle must lose.** Once a heap touches both walls, a single piece slides out into a film across the whole
  tank. That used to clear by itself, and each clear extended the last one's chain: holding Down and nothing else averaged
  546,000 points in three minutes, ten times the best computer player. So now a bridge needs 720 grains (a piece has 576), a
  piece that lands without a drain costs the chain (the first is forgiven, see below), and clears under 1,500 grains are worth
  less for each grain. `middle` in the tests holds it there.
- **Planning pays.** A chain outlives one piece that lands without a drain, so whoever sets up two colours and drains them one
  after the other scores more, and sends fuller buckets. A piece lies for 20 ticks before it crumbles (it was 14): enough to
  slide it into a gap, and the better a player is the more it helps.
- Modes: Endless, Three Minutes, Versus (computer, local wireless, online). Versus is for two players.

## Does the sand reward skill?

Tried out with the three computer players, 100 games each alone, on a copy of the rules. The best one's points divided by the
easy one's say how much good play is worth.

| Change | Best / easy | Verdict |
|---|---|---|
| none | 6.4 | |
| steeper heaps, a few grains in eight hold on | 5.7 | best player down from 83,000 to 25,000 points |
| steeper heaps, all of them | 11.5 | hardly anybody drains anything (0.8 clears a game) |
| slower sand (one row a tick) | 5.0 | heaps never settle, all get worse |
| faster sand (two rows a tick) | 8.5 | also quadruples what playing without a thought earns |
| a bridge needs 1,000 grains | 6.4 | no difference |
| a piece lies 20 ticks | 11.5 with the chain rule | kept |
| a chain outlives one idle piece | 6.3 alone | kept: it rewards setting two up |

So the sand itself stays as it was. Differences of about 1 are within chance.

## The computer players

All three press the same buttons as you and see only what you see. PADDLER goes by a rule of thumb and is often off. SWIMMER tries
its six best ideas on a small copy of the sand, every third grain, and sees how far each colour still is from joining. CHAMPION
tries fourteen, and the best four again with the next piece on top; it steers while it thinks. `levels` in the tests plays them
against each other. How much they may think in one tick is capped (`Bot::LIMIT`).

## How fast sand moves

Four rows in three ticks; it was two rows a tick. A piece waits 15 ticks before the next one comes (7 in a boss fight; it was 5)
so that heaps can settle. At one row a tick heaps never settled, and the best computer player fell from 40,000 points to 9,000.

## Dive toys

- Every 9 to 15 pieces one brings a toy along, dealt from its own random numbers, so both players in versus get the same.
- It stays at the spot it had in its block, and the sand closes over it. For a long time it popped out at the top: the code
  asked whether there was room, and took the block it came in for an obstacle.
- It counts as sand of its colour. It joins sand of that colour, and a wall, up to 3 pixels away (`LINK`), so a stray grain does not break the line.
- It is won by a clear of its own colour, 1,100 grains or more, that touches it or misses it by 12 grains at most, or by going out
  at the bottom: a clear of any colour that size next to one on the floor. The first rule (1,700 grains, touching) let the
  computer players win 49 of 100; this one lets them win 51 to 63. Any colour, or half the size, gave 70, which was too loose.
- It stays where it lands and only goes down when the sand under it does. It used to dig itself in, and the plug sank to the
  floor; both pushed other colours about underneath.
- PLUG lets two blocks' worth of sand run out at the bottom. NET fishes out every grain of its colour. DYE turns the next
  three pieces to its colour. A broom that swept the heap level was tried and dropped: it broke up what you had built, and
  scores fell from 32,000 to 22,000.
- One that drops hard into level sand goes about 6 rows deep, and that sand rises beside it.
- A toy is a solid disc of 97 grains. Sand lies on it and runs off it, it rolls down slopes, a slammed piece makes it jump, and
  what it pushes aside goes to the room it leaves. It counts as sand of its colour, so it never blocks a bridge of it.
- They are painted into the sand's own picture, a pixel to a grain, in 16 positions (`toys` in `tools/art.py`).
- Before the plug or the net starts there are 36 ticks in which the sand it will take lights up and the rest settles. Without
  that the plug let out the hole the clear had just left, and next to no sand.
- Names and nothing else: rings, arrows and explanations were tried on the screen and taken off again as too much to read.
- What a won toy does is done by the pool's staff, reaching in from above with the real thing in 3D (`source/gear.cpp`). The
  plug drops to the floor, a bead chain catches it there and pulls it out, and the sand goes. A skimmer on a long pole sweeps the tank exactly where the
  rules take the sand away, and its bag fills. The bottle sails to the coming pieces and pours: each changes on the screen
  when the dye gets to it, though the rules have dyed all three at once.
- When a game ends the toys go down with the sand. A clear, a plug or a net at work when the three minutes are up is let finish.

## Versus: wet sand

Rejected first: grey garbage rows. In a sand game the thing worth attacking is *flow*.

1. What you clear fills your bucket on the bottom screen. It goes over to the rival as **wet sand of that colour**, over
   the column where your bridge was heaviest, after hanging there in plain sight for three seconds.
2. Wet sand clumps. It does not slide, so it stands as a block, and it does not count for bridges.
3. It dries in about nine seconds, or at once beside a clear, then crumbles into ordinary sand of its colour, **which the
   victim can use**. Sending a colour your rival is collecting is a mistake.
4. Clearing while buckets hang over you empties them first.
5. A clear of 1,200 grains or fewer sends nothing. Dropping everything down the middle used to win 30 of 40 matches against the
   easiest computer player and 17 of 40 against the CHAMPION; now it wins 19 and 9.
6. A bucket alone must never end a match. It holds 600 grains at most, about one piece, and pours a stream 30 wide. At most
   three wait, with two and a half seconds between them. Wet sand never stands above the fifth row, and falling sand goes
   round a piece. Before this, 55 of 60 matches between computer players ended within five seconds of a bucket on a tank
   less than 70% full. Now about 5 do, with pieces landing in between, and matches last twice as long.

## Network model

Each console owns its own board. A board is a pure function of the seed and a stream of ticks (buttons and arrived
buckets), so the rival's board is replayed from that stream, slightly late. Nobody waits for anybody; lag only makes the
picture of the *other* board older. Hashes every two seconds catch any divergence, and a snapshot repairs it. If both
top out close together, the lower tick number loses, which both consoles compute alike.

## Sound

`tools/sound.py` synthesises everything: no samples. Everyday sounds are what they show: damp sand shoved along glass, a wooden
shelf, a tile, a kickboard. Those that repeat have three to five takes. Clears climb with the chain in the key of the music.

The music is a small band of people who work at the pool: a nylon guitar with real chord shapes, an upright bass, a low wooden
flute that stops to breathe, and hands on a kickboard, a bucket and a cup of sand. Each plays a little early or late, and no hit
is used twice. They stand in one room, each with a range of its own.

**The tune is the game.** Three drips on one note, a leap that gets bigger each time (the tank fills), a slide down in half
steps (it drains), and the pipes knock back twice. It is in all five songs, in the HOME Menu banner and in the win. When you
lose, the drips come but the leap does not.

Earlier versions: the tags `music-1-first` and `music-2-band`. To hear one again:
`git checkout music-2-band -- tools/sound.py`, then `python tools/sound.py`.

A game song is five layers that play in step: what it stands on, drums, tune, more hands for clears, and the pump for danger. The
board mixes them. Drums come in when you get going, the extra hands follow a clear or chain, danger follows the height of the
sand, waiting buckets and the last thirty seconds. At the end the song slows down and fades like a record.

## Budget (Old 3DS, 268 MHz)

One frame is 4.47 million cycles. Settled sand costs nothing: each row keeps the range that may still move.
Music is decoded on the second core when the system lends some of it.

## Preview

Mockups drawn by `tools/preview.py` from captured boards, before the game drew anything itself. `preview/drain.mp4` shows a
clear falling from one screen to the other.

## After a game

The empty tank fills up again with everything that was drained, clear by clear in the order it left (`source/sample.cpp`). The height
is the score against the best score, and a lane rope hangs where the best one stands. Sand that comes higher lifts the rope: that
is the moment RECORD! is written. The biggest clear and the longest chain are marked on their own layers. Score, depth and sand
drained are on the plates beside the tank already and are not repeated. REPAIRS shows the time instead of a rope. In a match both
tanks fill to one scale, with the score riding on the sand. In a game of more than 36 clears neighbours share a layer.
