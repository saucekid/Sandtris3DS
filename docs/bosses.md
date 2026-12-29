# Boss fights

All nine are playable: REPAIRS in the solo menu, and in Endless every fifth depth. The first half of this page describes them as they are. The second half is the plan they were built from, kept for the reasoning; where the two differ, the first half is right.

## As built

| Known as | What it does | How you hurt it |
|---|---|---|
| BAG FULL | the hose sucks up the top of the highest sand, then comes back and blows it all out again, mixed | drain any colour while it is there |
| PUSH | two showers (three after the first hit) wet the sand under them and wash the tops off towers, the harder the closer a tower gets | keep one shower head buried for three seconds |
| KEEP DRY | the tubes bleach sand white over up to 88 columns, and white joins with nothing | paint white sand with a piece (one paints about 1500 grains), then drain that colour |
| DO NOT SQUEEZE | two attacks in turn: the arm pushes the right wall in and mixes the colours beside it, or its end comes up through the grate and swells under the sand | drop two pieces hard on the bulge (in Endless one will do for the first hit). Nothing hurts it while it squeezes; a drain then costs it one second |
| LOST PROPERTY | the rope throws up to five solid things in, aiming for the gap your widest colour still has to close | drain next to a thing so it drops out below; two of them make a hit, and three the last one |
| BACKWASH | pipes blow the sand up, then gravity turns over and another pipe keeps blowing | while down is up, pile sand on the ceiling over the open pipe, down to the dashed line: it gets too heavy, gravity gives in and it all drops down the pipe |
| WET PAINT | a paint roller dips into the tray in the pump room, then lays one coat over the top 11 grains of your sand, in the colour you drained last; every other time it pulls one stripe from top to bottom instead, which cuts the sand in two | coat: put that colour in the 26 columns it leaves open before it dries. Stripe: bridge it with any colour and drain |
| HEATING OFF | the heating pipe blows cold and freezes a sheet of your sand solid. Ice joins with nothing and holds up what lies on it. Between its attacks the pipe aims at the piece you are steering and freezes it in the air; land it sooner and it misses | drain the sand under the sheet until it falls, or drop a frozen piece hard on it (the first sheet breaks at once, later ones take two) |
| RUNS FAST | in turn: a loop in time, in which the hand goes on a notch with each of six pieces and then runs back and takes them all out again, or time runs in jumps, and every tick shakes the heap | the first drain makes it turn back at once, and its hand takes on that colour; drain another colour, with the same pieces, before the hand is round |

**What a thing does to the sand.** Where it lands the sand goes up on both sides in its own layers, as deep as the thing is heavy
(`HEAVY`, `Board::aside`). One that has been let go never stays: after 8 ticks without getting lower it slides sideways, after 36 it takes
what lies under it along. Each drain loosens the others; five free one, three if it lies on the floor. In the tests the longest wait is 36 ticks.
With sand up to the brim the rope used to wait with its arm out until its place was empty. Now it starts higher, always screws the
thing in when it would stick out of the tank, and holds the next piece back until there is room for it.

**LOST PROPERTY screws things in.** Every other attack, and every one before the last hit, the rope hangs straight down through the
hatch, winds itself up until it lies in coils, and lets that twist go into the sand: the thing turns its way down into the middle of
your widest colour, where it is thickest. Then the rope comes out with a jerk and the sand closes. What it buries is packed in, so a
drain has to touch it (3 grains; 9 for what only lies there). Two ways to stop it: drain beside the thing while it goes in and it is
torn off the rope, or hold a piece under it, and after 80 ticks it lets go. If the sand is not deep enough it throws. In Endless the
second hit takes two things. Measured over 40 fights with the computer players: 8 won in REPAIRS (14 before), and 5 repaired in
Endless (15 before). In the sand the rope is drawn in grains, above it in 3D (`Fight::lane`, `Fight::things`, `Boss::bore`).

**The box is the health.** LOST PROPERTY's box stands under the grate, so what you drain falls into it and piles up there
(`Pump::bin`, `Fight::inBox`). Its lid has three leaves. Each hit brings one down on the rope; the rope tears itself out, the leaf falls
shut and its clasp turns from red to green. The next leaf sags with everything you bring back. Sand that falls on a shut leaf rolls on to an
open one. In Endless nothing is counted, so there the leaves open again.

**Its name has a letter missing.** In the intro the rope lets the box down, drops it the last hand's breadth, and flicks the three leaves
open. The title says L ST: the mould of the O stays empty (`Tank::lose`). The rope rummages, throws a flip-flop back, finds the swim ring and
hangs it in the gap. Then it swings the ring through both words, and their sand falls into the box. When you win, the O rolls home by itself.

**The hose chokes.** What you drain while BAG FULL is there goes up its hose as one lump, heaves through to the bag on the lower screen,
and the bag swells until a seam gives way. Each hit costs it a seam. In the intro it brings up what it ate: the bag fills blue and yellow, like the title, and the same two colours come out again.

**Ice keeps its colour.** Frozen sand is the same colour as before, seen through tinted ice with needles of frost (`icing_`, `iceInk`), in the
fight, the title, the end word and the REPAIRS menu. Only the sheet you have to break is pale, so nobody takes it for a frozen piece.

**The menu.** REPAIRS shows all nine (the row scrolls; `PITCH` in `source/repairs.h`) hanging out of one duct above a bed of sand. The chosen one comes down and does to that sand
what it will do to yours: the hose eats and spits, the arm stirs, the roller paints. Broken ones leak sand; the grains come out of
the grate under the highest heap, so the bed never grows or runs out. A repaired one hangs rolled up under a FIXED plate, and the
plate comes down the first time you are back from a win. Left and right (or L and R, or a tap) choose, A or a second tap starts.

It is made of parts that do not know each other:

| File | What it is |
|---|---|
| `source/limbs.*` | tubes, collars, cups and props; the fights and the menu both draw with it |
| `source/bed.*` | the sand and what can be done to it: take, toss, suck, water, bleach, paint, stir, leak |
| `source/exhibits.*` | one row per boss: its words, a function that moves it, one that draws it |
| `source/repairs.*` | the page: columns, buttons, plates |

To add a boss to the menu, add a row to `EXHIBIT`, in the order of `sand::BossKind`. The row has room for eight (`static_assert` in `source/repairs.h`).

**The stripe**. The roller aims, snaps round, stamps in, pulls down faster and faster and tears itself off. Nothing joins through
the paint, not even its own colour, so the way over the top is the only one; a dashed line shows where. The layers beside it are dragged
down a few rows, never in the paint's colour, and that colour cannot drain until the stripe is down, so the attack never finishes a join.
Beaten, the roller has to wind the stripe up again and your layers come back. While it touches the sand the roller is on the row the paint
has got to, within half a pixel, and the stamp, the knock on the floor and the tear each happen on the tick of the contact
(`set trace 1` prints it). The paint is thick at the top and runs; near the floor the roller is dry and the layers show through.

**WET PAINT comes back once you have hurt it.** While its coat is wet the roller fetches your next colour and pulls a short stripe through the coat (`Boss::touchAt`, about five seconds after it starts painting). The coat is then in two parts, and the gap alone no longer does it: the stripe has to be closed in the coat's colour as well. Whoever fills the gap first is spared it.

**WET PAINT paints with what you give it.** What comes through the grate lands in its tray, so the colour you drained last is the
colour of the next coat (nothing drained yet: the colour of your next piece). The first gap is along one wall, the second in the
middle, the third along both walls, with 960 ticks to close them. A dashed line shows where the colour is missing. The coat is wet
sand that counts as a join (`Board::paint`), and its colour cannot drain until a piece of that colour has landed (`Board::only`), so
it never drains for nothing: tested over 24 fights with 96 coats left alone. Wet paint shines, turns chalky, cracks, and crumbles into
plates that fall off one by one, over 72 ticks (`core/crack.h`). Paint does not count towards the next depth. In 900 visits with the
computer players 819 got past or repaired it, against 824 of 900 with nobody there. Its badge is ROLLER, in the fifth row of the towel. The roller's axle runs straight back towards the middle of the tank, as everything drawn in it does (`held` in
`source/fight.cpp`); the tray lies flat on the pump room's floor, and an old heap is pumped away before it slides in. In the intro the roller waits for it: no dip before the tray is there.

Three hits, then one last move on the touch screen or with A. In REPAIRS pieces fall slower than in any other mode and do not speed up (`PACE` in `core/boss.h`). In Endless they fall at three quarters of the speed of the depth you came with (`Boss::pace`), and never slower than in REPAIRS. The faster they fall the shorter PUSH washes and BACKWASH blows; from about depth 13 PUSH opens one shower only.

**How it is doing** is told by the two lane ropes the tank hangs between (`source/tally.cpp`). On the right rope three red floats sit
at the top. A hit sends one down to the floor, where it flashes and turns green. The next one creeps down while a hit is building
(`Boss::near`) and climbs back if that is lost: a shower head that gets free, a pipe whose pile slumps. In Endless a blue float with
the next depth on it sinks on the left rope; when it is down the boss leaves. The plate shows REPAIRED for two seconds after a hit
there. (Since protocol 14 Endless shows only the blue float: nothing has to be repaired there, so nothing is counted.) The ropes' own red beads go plain meanwhile, because they were counted along with the floats.

**Endless.** A boss arrives at depth 5, 10, 15 and so on. It does not have to be repaired: it leaves when you reach the next depth. Repairing it before then earns 5000 points and its FIXED mark. Three Minutes and versus have no bosses.

**Whose turn it is** is drawn by lot (`Turns` in `core/boss.cpp`), and nobody comes back within three visits. The odds follow the games the computer players lost to each boss. At depth 5 it is WET PAINT, RUNS FAST, KEEP DRY or LOST PROPERTY 72 times in 100, and PUSH or BACKWASH 5 times. The odds even out by depth 20, and from about depth 40 the hard ones come a little more often than the kind ones. The test `turns` prints the table.

**In Endless nobody has to repair anything.** A boss goes when you reach the next depth. While it is there only three grains in five count towards that (`guard` in `core/board.h`), so it takes about 6,000 grains, not 3,600. The computer players then need 50 seconds to get past, not 39. Three hits still make it give up, for 5,000 points, and nothing asks you to press anything.

**No boss can hold you up, and none is out of reach.** If you leave a boss alone, the next depth comes as soon as it is drained. Once you
have hit it, the next depth waits just short of the line so you can finish the job, and the blue float hangs above the floor. It stops
waiting 20 seconds after your last hit (30 for HEATING OFF and RUNS FAST), when the boss gets its attacks through, or after 40 seconds in
all (`stays`, `held`, `waited` in `core/boss.cpp`). It never waits in a tank that is filling up. In Endless some rules are lighter: one
lost thing or one crack is a hit, RUNS FAST begins its next loop right after a hit, PUSH opens two showers instead of three and is
choked in 2 seconds instead of 3, and BACKWASH blows less. The test `swim` plays 96 visits to each boss, once just playing on and once by somebody who goes
for it, and fails if fewer than half get past, or if nobody can repair it.

| 96 visits | past, just playing | lost, just playing | repaired, going for it |
|---|---|---|---|
| BAG FULL | 70 | 15 | 11 |
| PUSH | 68 | 21 | 7 |
| KEEP DRY | 82 | 10 | 4 |
| DO NOT SQUEEZE | 86 | 9 | 26 |
| LOST PROPERTY | 81 | 13 | 2 |
| BACKWASH | 72 | 24 | 45 |
| WET PAINT | 85 | 8 | 1 (3 just playing) |
| HEATING OFF | 77 | 19 | 20 |
| RUNS FAST | 87 | 8 | 2 |

PUSH lost 26 of 48 before this, BACKWASH 19 of 48.

**Gravity turns over by weight.** The lightest things go first: the flags, then loose grains off the top of the heap, then your Mii. The heap goes last and crumbles from its surface down to its base (`HANG` in `core/board.h`). BACKWASH used to lose by itself: sand that happened to join while the tank turned counted as a hit, and any landing plugged a pipe. Now only sand that came down into the open mouth chokes it. From the second hit on, the open pipe ducks after a while and another opens.

**After a game the wall is clear.** The glasses that count what you drained come down where a boss has its things (`takings.cpp`). So 100 frames after the end the
button, the bucket, the box, the heater and the gears slide out to the right, won or lost. Only the paint tray stays: it lies below them.

**The arm goes from one screen into the other.** Its end on the lower screen widens to the width of the bulge, crosses the edge of the upper screen in the same stripes, and carries on as grains of the tank's own picture. The edge of the bulge is ragged, so sand sticks into it. A gulp of air runs along the arm first, and the bulge grows when it arrives.

**The bulge lifts the sand.** Every column over it goes up by a grain for each row it grows, so the layers bend over it like a hill and stay whole. (Until 1.2.8 it took the lowest grains out and laid them on top, which scattered the bottom colours over the heap.) It waits while a colour drains.

**An attack must never help.** Two did, at first. PUSH only made sand wet, and wet sand stands up, so towers got easier. Now the jet digs. DO NOT SQUEEZE made the tank narrower, which made joining easier, and sometimes its push finished a join by itself. Now it mixes the sand, and only a colour you have just landed can drain while it holds on.

**What a hit looks like.** Each reaction comes from what the player did, and leaves a mark:

- The hose chokes on the colour that was drained, coughs it up three times, and keeps a lump of that colour.
- The buried neck swells, the swelling climbs, and a joint bursts. The others shy away.
- The tubes drink the colour, let go one by one, and a third of them stay stained.
- The arm's suckers pop off from the hand upwards, then the air goes out of it. It stays thinner.
- The thing lands in the box, the rope dives after it, and the lid shuts on its end. It tugs three times.
- Grains of the pile leave it, drop over the rim and go down the open pipe in lumps. The lumps get slower, one sticks, and from then on the sand stands over the rim and spills. The plugged pipe heaves three times, then the pressure runs back down behind your Mii and turns the wheel.

**Cause before effect.** An attack only touches the sand once the limb is seen to: the brush, the tubes and the arm have to arrive first, and sand gets wet when the water has had time to fall that far.

**Room to see.** The limbs keep about 15 rows off the sand and reach for it with suction, drops or a push, so a low pile stays in view. Only the pipes, and some tubes after the second hit, go into it.

**Lost things.** There are nine: diving brick, flip-flop, goggles, locker key, armband, swimming cap, snorkel, water bottle and rolled towel. `tools/things.py` draws them grain by grain, and `thingGrains` turns that picture for the rules and for the screen alike, so what you see is exactly what the sand lies against. The armband and the bottle work their way up, the brick and the towel sink, and the towel does not slide.

**Water.** Each drop in the tank falls, breaks on the sand or the falling piece, runs down the slope and soaks in. It is only for show and never changes the rules.

**Sound.** Every boss has its own effects and one sustained sound that follows what it is doing (suction, spray, leaking air, a rush of water). `python tools/sound.py fx` makes the effects without redoing the music.

**Turning things.** What the rope throws really turns in the rules, in sixteenths of a circle. Power-up toys turn only in how they are drawn, so versus is unaffected.

The computer players do not know how to fight a boss; they just play. That still tells whether a fight can be won and whether it ends:

| Boss | Won | Lost | Hits on average | Seconds |
|---|---|---|---|---|
| BAG FULL | 8 | 16 | 1.8 | 76 |
| PUSH | 8 | 16 | 2.3 | 72 |
| KEEP DRY | 13 | 11 | 2.3 | 71 |
| DO NOT SQUEEZE | 0 | 24 | 0.2 | 53 |
| LOST PROPERTY | 8 | 16 | 1.6 | 70 |
| BACKWASH | 0 | 24 | 1.5 | 100 |

DO NOT SQUEEZE and BACKWASH are beaten by aiming, which these players never do. Two others do aim: one goes for the bulge and wins 14 of 72, one piles over the open pipe and wins 19 of 24.

Processor time for one frame at old 3DS speed in the emulator, 3D on, while the computer plays. A frame lasts 16.7 ms.

| Boss | Rules, average | Rules, worst | Drawing, average | Drawing, worst |
|---|---|---|---|---|
| BAG FULL | 2.6 | 7.5 | 5.2 | 5.6 |
| PUSH | 2.8 | 7.7 | 6.2 | 7.1 |
| KEEP DRY | 2.7 | 8.0 | 8.1 | 9.8 |
| DO NOT SQUEEZE | 2.9 | 5.8 | 6.4 | 7.6 |
| LOST PROPERTY | 2.8 | 8.0 | 5.6 | 6.1 |
| BACKWASH | 3.2 | 8.1 | 5.8 | 6.8 |

The worst rules step comes from the sand after a big landing, as in any other mode. The very first frame of a fight takes longer, before anything is shown. Graphics chip time and real speakers can only be judged on a console.

To film a fight: `make dev=1`, then the self-test script `set start 12;set boss 1` (1 to 9). `set foe 1` starts an attack, `2` gives a hit and `3` goes to the last move. The rules are in `core/boss.cpp`, everything you see in `source/fight.cpp`.

### HEATING OFF and RUNS FAST

Rules: `Boss::chill` and `Boss::clock` in `core/boss.cpp`. Drawing: `source/heating.cpp` and `source/paceclock.cpp`.

- Ice is your own grains, marked as fixed, with their colours kept in the shade bits; `whose()` says which floe a grain is in. A sheet
  falls when no more than 36% of it lies on something (44% in REPAIRS; sand on top of it and cracks help), and breaks if it falls 4 rows.
  A falling piece is ice after 52 ticks in the jet (`AIMS`, `ICES`), starts again for a new piece, and can still be steered.
  If you do nothing it thaws. No grain is made or lost: test `ice` counts them on every tick.
- The cold follows the ground: the bell keeps its distance to the sand below it, what splashes runs downhill and falls over edges, and
  crystals shoot up where the frost arrives, longer on a peak and leaning out from a slope. Drawing only, no rules. `set hill 1` to `4`
  starts on low, sloped, peaked or high ground.
- The loop: `Boss::looping`. From the moment it begins, the sand is written down on the same tape the puzzles wind back on (`core/puzzle.h`,
  220 KB at the most in the tests, of 430). After the last notch it waits for the sand to come to rest, so a slow drain or a late chain still counts. Then
  each piece gets 22 ticks to come out again and flies back to NEXT, which gives the same ones in the same order, and falls a quarter faster every time.
- It winds on too far: what you had drained before the loop comes back up through the grate, 12 to 24 rows of it, in patches that never
  reach from wall to wall. Points are kept, and it stops while there is still room for a piece. After three times it lets go (two in Endless).
- The first drain of an attack does not hurt it: the hand goes straight to the last notch, takes that drain back and soaks up its colour from the
  tip (`knows`). That colour is no use from then on: it drains, the hand shrugs, and it is taken back with the rest. Another colour breaks the
  loop, and what has landed stays. So the drain that worked cannot simply be repeated, and no hit comes without a rewind (test `rewinds`).
- Chains count link by link. If the drain that sets it off goes on into another colour, it learns that one as well, two at the most: the head of the hand
  takes the first and its shaft the second. Later on a chain that comes to a colour it does not know is a hit, whatever it began with. A chain
  that is still running when a loop is due is over before the loop begins. Test `learns`.
- A colour it knows is struck out: grey with dark stripes, in the tank and on every piece, also in HOLD and NEXT, on the studs, in the spray and in the outline of where a piece lands. It drains without a flash, and the hand swings to and fro: no.
- Going back takes everything along: the flaps of the grate lift for the sand, and a piece that was put aside flies from HOLD to its place in NEXT.
- The jumps in time follow Endless (`usual`, `leap`): on average pieces fall at least a third faster than they do at that depth, with 20 ticks a beat; in REPAIRS a fifth faster than before.
- The hand is white until it has learned a colour, and turns white again before the next attack. While it runs, only a colour you have just landed can drain. Test `loop`.
- In Endless it learns only once: after the first hit any drain breaks it, and the loops are eight pieces long.
- The studs under the hand take the colour of the piece that lit them.
- Lower screen of HEATING OFF: a radiator with nine ribs, frozen into three blocks of clear ice, one for each hit still to do. A hit sends a lump of heat along the pipe; when it gets there a block cracks, falls and breaks, and that part of the radiator warms up. The last block holds until the player opens the valve. Icicles grow on the pipe with the cold and fall when it is hit; blocks and icicles answer to a touch.
- FIXED! is drawn from only the part of each letter's square that the letter covers: 12.3 ms a frame down to 5.6 in Azahar, same picture to the pixel.
- Intro of RUNS FAST: the big gear rolls in, the two small ones drop into its teeth, the spring opens. The hand ticks its name away, down through the grate. Then time goes back: the grains rise from the floor and every one is in its letter as the hand passes. The second time the ticks get quicker and quicker, and the hand cannot stop and swings out over the top.
- Lower screen of RUNS FAST: gears turn a tooth with each tick, and each hit costs
  the clock one of them. You can tap both. That is only for fun.

| Computer players | Endless, games lost | REPAIRS, won by one who only plays | won by one who knows the trick |
|---|---|---|---|
| nobody there | 25 of 240 | | |
| HEATING OFF | 20 of 96 | 2 of 24 | 19 of 48 |
| RUNS FAST | 11 of 96 | 8 of 24 | 6 of 24 |

The one who knows RUNS FAST is a strong player who keeps off the colour of the hand; the same strong player without that wins 8 of 24. DO NOT SQUEEZE lost 113 of 240 in Endless and now 98 of 480. PUSH lost 118 of 240, and now 24 of 96.

### The warning

One depth before a boss, the last stretch of the scale on the pump room's wall turns into red and white stripes. The number at its end is
gone: the shadow of the boss's limb reaches in over it from the side, further the closer you get, and the marker trembles just before.
Nothing says which boss it is; the shadow does (`source/omen.cpp`, drawn by `tools/shades.py`). While a boss is in the tank the depth board
on the top screen shows a skull. It keeps still, because a moving shadow there drew the eye away from the sand.

### The word at the end

Each word is made by the thing that was broken, doing its job properly for once (`Fight::sign`):

| Boss | How |
|---|---|
| The hose | sneezes the letters out one at a time |
| The showers | limescale cakes over the place, and one clean rinse uncovers the word |
| The tubes | give the colours they drank back to white letters |
| The tentacle | blows the letters up in three puffs |
| Lost property | F UND! is missing its O, which drops in, rolls along the tops and falls into the gap |
| The pipes | the letters come up from below upside down and turn over |
| The roller | paints a stripe and leaves the word in it |

In the repairs menu the word then rises to the top to make room for the score. In Endless it crumbles where it stands, and the game goes on.

# The plan

## The idea

Something keeps reaching into your tank. You see a hose, or five steel necks, or a fat rubber arm. You never see what it belongs to.

There are no faces, eyes, mouths or heads anywhere, and no body in the shadows either. Each limb comes in through a real opening in the room: over the rim, out of the wall, or up through the grate. The rest of it stays off the screen.

The last fight explains why. All of it is part of the building, and all of it moves together, because it is one thing: the pool itself. You could never see its body because you were standing in it. It has only been trying to get the sand out.

The menu row is REPAIRS. Each limb is known by the words printed on it.

Each one takes over one rule of the sand, and that same rule beats it:

| # | Known as | What you see | Comes from | Rule it takes over | How it is beaten |
|---|---|---|---|---|---|
| 1 | BAG FULL | one long ribbed hose | over the rim | how much sand there is | choke it with a drain |
| 2 | PUSH | five steel necks | the back wall | how sand slides | block them with towers |
| 3 | KEEP DRY | a bunch of thin clear tubes | both sides | what colour sand is | paint what they bleach |
| 4 | DO NOT SQUEEZE | one huge inflatable tentacle | round behind the tank | how wide the tank is | squeeze the air out |
| 5 | LOST PROPERTY | one long lane rope | over the rim | what sand can get past | drain its things back out |
| 6 | BACKWASH | every pipe in the room | up through the grate | which way sand falls | run it out of sand |

## First drafts

The six limbs at the tank

The first pictures, made before there were rules. They showed that the tentacle hid too much, that the tubes need a lane down the middle for the piece, and that chrome has to be darker than enamel. A limb now builds only the half that faces the player, once for both eyes.

## How a limb shows what it feels

With no face, everything has to be said by movement:

- **Curious:** the tip hovers and turns, and taps the glass twice before it does anything.
- **About to act:** it draws back and goes stiff. All of them do this, so a player learns it once.
- **Hurt:** it snaps back out of the picture, and the rim or the wall shakes where it went.
- **Angry:** it drums on the rim, in time with the music.
- **Beaten:** it goes limp and slides out under its own weight.

The only face in the fight is your Mii's. It looks at the part you cannot see, up past the edge of the screen, and its expression tells you how big that is.

The limbs also use the depth of the screen. They pass behind the tank and come back in front of it, so with 3D on, the tank is something being held.

## Rules for all of them

- Three hits win. There is no health bar: the damage shows on the limb (a bulge, a blocked end, a sag). (The floats on the ropes came later.)
- Every attack is shown before it happens, on the spot where it will happen, for at least two seconds.
- An attack never fills the tank by itself. You lose the normal way, by reaching the top.
- Each attack is also the opening. A player who only defends survives, but cannot win.
- After each hit the limb stays away for a few seconds, so there is time to tidy up.
- The last move is on the touch screen, with your Mii. A button does the same.
- Solo only. Versus stays exactly as it is.

## 1. BAG FULL: the hose

**As built:** it takes two turns. First it eats up to 850 grains off the top of the highest sand. A few seconds later it is back at
the wall, retches twice, crosses the tank and lets all of it go again as single grains of any colour, which leaves a mixed seam
between your colours. A drain during either turn is a hit, and what it had in it then is gone for good. Before this it only took sand
away, which helped: in Endless you only have to outlast it. In 60 computer games per case (`helps` in `tests/test_core.cpp`) a visit
with nobody there is survived 39 times. With the hose, 29 are either survived or won by repairing it. It wears no sign any more.

Every grain it eats is seen to leave from where it lay, slowly at first and then faster, and goes in between the bristles; what the
rules take and what you see are the same grains. They go up the hose as lumps in their own colour. Blowing, a lump starts down 40
ticks ahead, arrives on the beat (`SPURT`), kicks the brush up and bursts out, and the grains break on the sand they hit. With 3D on
a frame takes 10.6 ms on average at old 3DS speed.

**Look.** A ribbed vacuum hose as thick as a block, with a flat brush end. It hangs over the rim like the trunk of an elephant standing on the roof.

**What it does to the tank.** It feels its way along the sand and sucks up a strip two blocks deep, which often breaks a join you were building. You can watch the sand go up inside as a bulge that travels along the hose.

**How to beat it.** Drain a colour under its end while it sucks. It gulps down far too much at once, the bulge gets stuck at the rim, and it chokes.

**It gets worse.** After the first hit it turns round at the walls. After the second it coughs a mouthful of mixed sand back when a slam startles it.

**Bottom screen.** The end flops down here at the finish, still twitching. Your Mii sits on it while you pull the brush off.

## 2. PUSH: the necks

**Look.** Five chrome shower pipes that unfold from the wall and bend over the rim. They move like a flock, one a little behind the next, and end in plain round shower plates.

**What it does to the tank.** Two or three of them spray. Wet sand does not slide, so it stays wherever it lands, in steep columns with gaps between. The ones about to spray drip first.

**How to beat it.** Use the wet sand. A wet tower stands up straight, so build one into a nozzle and block it. It has to reach almost to the top, which is also where you lose. A blocked neck swells and knots itself round the next one. Three blocked necks pull the pipe off the wall.

**It gets worse.** The necks begin to sway sideways. Near the end the water runs hot, wet sand dries sooner, and a tower only stands for a short time.

**Bottom screen.** Water rises round the block, and your Mii puts up an umbrella.

## 3. KEEP DRY: the tubes

**Look.** About a dozen thin, clear dosing tubes that creep in from both sides and spread over the glass like fingers. Drops of chlorine run along inside them, so you can see which tubes are loaded.

**What it does to the tank.** The tubes meet over one spot and drip. The sand there goes white, and white sand joins with nothing.

**How to beat it.** White sand takes the colour of the next piece that touches it, and the colour spreads through all of it. The tubes go for the highest sand, so you choose where they drip: lead them to your worst mess, then paint the whole patch with one piece. When you drain sand that used to be white, the colour is sucked up the tubes and they let go.

**It gets worse.** They split into two groups. Then some of them dig into the sand and bleach it from inside.

**Bottom screen.** A bucket of bleach stands under the grate (`source/bucket.cpp`). Before an attack its lid comes off and the tubes dip in and drink. Sand that
drains into it goes white and is gone. Sand that was bleached and then painted keeps its colour and spoils the bleach: the colour climbs the lower tubes, runs
down the upper ones, and they let go. The lid is also off for as long as painted sand counts, so it shows when a drain will hurt. Each hit leaves less in the
bucket and a stain down its side. One column of liquid runs from the bucket through both sets of tubes (`head`, `tail`, `front` in `Fight::tubes`): the upper
ends drip only once the bleach has got there, they let go when the colour does, and the lid waits until the last tube is out. The last move puts the lid on. The rules are the same as before; `foe 9` in the self-test drains painted sand.

**Colour vision.** White needs its own grain pattern, so it can be told from yellow without seeing colour.

## 4. DO NOT SQUEEZE: the tentacle

**Look.** One tentacle of an inflatable octopus from the children's session, fatter than the tank, with welded seams, rubber suckers and its warning label. It comes round behind the tank and wraps across the front, top and bottom.

**The wall and the sand.** Coming in, the wall shoves each row along to the nearest gap. Where a row is full it lifts one column by a grain,
a little more often near the wall, so layers stay layers and get thicker. (It used to scoop the grains out and strew them over the top, which
turned a planned heap into a mixed one.) Going out it moves a column every three ticks, about as fast as sand can follow. Test: `walls`.

**What it does to the tank.** It squeezes. The right wall moves inward by up to a third and the sand is pushed up. When it lets go, everything slides back. You hear the blower first and see the coil swell.

**How to beat it.** Drop pieces hard on the bulge. While it squeezes it cannot be hurt: you hold out, and a drain only makes it gasp for a moment and let go one second sooner. After the first hit the bulge no longer stays put: it pokes up in one place after another, the grate rattles there for a third of a second first, and it is up for about a second. A hard drop sends it off to the next place at once.

**It gets worse.** It shakes the tank between squeezes, which throws loose sand up a little. For the last hit it is half empty and flops over the rim, and slams push it back out.

**Bottom screen.** The tip hangs down with the air valve in it. Hold the valve open to make it let go early.

## 5. LOST PROPERTY: the lane rope

**Look.** One of the ropes that divide the lanes: blue and white floats on a dark cable. It bends like a spine, hooks a thing with its loose end and slings it.

**What it does to the tank.** It throws in what people left behind: a rubber diving brick, a flip-flop, an armband, a pair of goggles, a locker key on its wristband. They are drawn in grains like the toys, in colours no sand has, so you can see at once that they will not join. Sand slides off them and cannot get in underneath, so each one leaves a dry hollow and cuts a colour in two. The rope swings twice before it lets go, and a shadow on the sand shows where the thing will land.

The things differ:

| Thing | What it does in the sand |
|---|---|
| Diving brick | heavy: sinks slowly and leaves the deepest hollow |
| Flip-flop | lies at a slope, so sand runs off to one side |
| Armband | full of air: rides up on top of whatever you pour |
| Goggles | wide and light: they bridge a dip, and their strap catches on the next thing |
| Locker key | small, but it hangs on to the grains around it |

**How to beat it.** Drain the sand a thing is resting on and it drops through the grate, back into the box on the bottom screen. One drain that returns two or more things counts as a hit. A slam knocks a thing loose and can tip it over. There are never more than five in the tank, and none is wide enough to close it off.

**It gets worse.** After the first hit it throws two at a time. After the second it reaches in and pulls a thing back out of the sand to throw it again, which also tears a hole you can use.

**Bottom screen.** The box stands beside your Mii, with the rope's other end feeling about in it. Touch a thing and your Mii holds on to it, so the rope cannot throw that one for a while.

**The title.** LOST and PROPERTY are poured in sand. The rope draws back with an armband on its end and swings it through PROPERTY,
then through LOST on the way back. Sand leaves the letters where the armband is at that moment, flies the way it was hit, and bounces
off the glass.

**The end.** When the box is full your Mii shuts the lid, and the rope coils itself up on top. Won or lost, what is still in the tank
goes through the grate and falls into the pump room in 3D. The rope also shakes loose what it had up there: three things after a win,
two after a loss, which fall past the tank on the upper screen first. They bounce, roll off the lid and stay on the floor. After a
visit in Endless they roll out behind the box.

## 6. BACKWASH: everything

**Look.** The pipes you have seen next to your Mii since the first game come off the wall and bend. The fight starts when the valve wheel turns by itself. The hose, the necks, the tubes and the rope come back, all growing out of the same pipes.

**What it does to the tank.** Filters are cleaned by running them backwards, which is called backwashing. The pipes push up through the grate and blow sand into the tank from the heap on the bottom screen. That heap is what you drained in this fight, so many small drains keep it armed and one big drain clogs it. The flaps rattle from below exactly where a pipe will come up.

**How to beat it.** After they have blown for a while the tank turns over, sand falls upward and you build on the ceiling. One pipe gapes up at it. Pile sand above that one until it hangs down to the dashed line: it is too heavy to stay, gravity gives in, and the load drops into the open mouth.

**The end.** Every limb goes limp at once and clean water comes up through the grate. Your Mii puts a hand on the wall and the whole room hums. The menu pool stays full until you next play Endless.

**Bottom screen.** This is the only fight where the attack starts there, around your Mii, and climbs to the top.

## How it fits the code

- One new piece does most of the work: a limb, which is a chain of springs drawn as a bending tube. The Miis' arms are already drawn that way. The hose, necks, tubes, tentacle and pipes are the same limb with other thickness, stiffness and ends.
- `core/boss.h` and `core/boss.cpp`: whole numbers only, run from `Board::tick`, and nothing at all when there is no boss. Versus therefore plays by the same rules as now and `PROTOCOL` does not change for a boss (it is 10 because of the power-ups and the slower sand). The tests must prove that. The springs are only for show and never decide anything.
- What is already there: wet sand that does not slide (boss 2), a tool that removes sand in a sweep (the net, boss 1), solid shapes in the sand (toys, which boss 5 can use as they are in larger sizes), and two unused colour values, one of which can be white (boss 3).
- What is new: a wall that moves (boss 4) and sand that falls upward (boss 6). Both touch the sand step, which is the most expensive code in the game.
- Each boss needs its own sounds and one more layer in the music.

## Risks

| Risk | What to do about it |
|---|---|
| Too slow on an old 3DS | Measure boss 1 on a real console before starting boss 2 |
| Without a face it reads as scenery | Test the five movements on the plain hose first, with nobody told what they mean |
| A limb hides the sand | It may cover the surface it is working on, never the falling piece |
| A fight goes on forever | The computer players must win or lose within five minutes |
| Upside down is confusing | Try it with plain shapes first and drop it if it is not fun |
