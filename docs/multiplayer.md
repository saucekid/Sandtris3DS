# Playing against somebody

Versus is for two players. There are three ways to find the other one.

| | How they meet | What it needs |
|---|---|---|
| The computer | pick one of three regulars | nothing |
| Nearby | one opens a pool, the other finds it | two consoles in the same room, wireless on |
| Online | anybody who is waiting, or a four-letter room code | internet; the game comes with a server (below) |

## Running a relay

Two consoles behind two home routers cannot reach each other, so an online match goes through a small relay.
A build can have a default one (`SERVER` in the Makefile), which is used as long as **Options > Server** is empty. Since 1.2.2 that is `sandtris.jsiv.workers.dev`.
There are two versions of the relay, and both work the same way.

### On Cloudflare

This is what a default server runs on: always on, and free within a daily limit. Everybody on the default server meets the same people.

[![Deploy to Cloudflare](https://deploy.workers.cloudflare.com/button)](https://deploy.workers.cloudflare.com/?url=https://github.com/saucekid/Sandtris3DS/tree/main/server/cloudflare)

It gets an address like `sandtris.NAME.workers.dev`. Build the game with it:

    make cia SERVER=sandtris.NAME.workers.dev

The game talks to it with a WebSocket over TLS and sends about eight messages a second. Cloudflare's free plan allows 100,000
requests a day; for billing it counts 20 messages as one. If the limit is reached, online play pauses until midnight UTC.
The code is in `server/cloudflare`, and `node --test test.mjs` there runs its tests.

### On your own machine

One Python file with no dependencies (Python 3.11 or newer).

    python server/relay.py

It listens on TCP port 29470. In the game, open **Options > Server** and type the machine's address (`192.168.1.20`,
`play.example.org`, or either with `:port`). Both players need the same server.

| Option | Default | |
|---|---|---|
| `--host` | every address | `127.0.0.1` keeps it to this machine |
| `--port` | 29470 | |
| `--most` | 500 | players at once |
| `--per-address` | 8 | connections from one address |

**At home, with the console on the same network:** run it, let it through the PC's firewall, type the PC's local address.

**For friends elsewhere:** put it on any machine with a public address, or forward TCP 29470 on your router to the PC.

**With Docker:**

    docker build -t sandtris-relay server
    docker run -d --restart unless-stopped -p 29470:29470 sandtris-relay

**With systemd**, `/etc/systemd/system/sandtris-relay.service`:

    [Service]
    ExecStart=/usr/bin/python3 /opt/sandtris/relay.py
    DynamicUser=yes
    Restart=always
    [Install]
    WantedBy=multi-user.target

A match uses about half a kilobyte a second each way, so the smallest machine will do. The relay stores nothing and never
logs names or Miis. Traffic to this one is not encrypted. Traffic to the one on Cloudflare is, but the console cannot check that it
really reached that server (its list of authorities is too old). Whoever runs the relay could read the Mii name and picture data that the
players show each other. The game sends nothing else about you.

## How a match stays in step

Each console owns its own board. A board is a pure function of the seed and a list of ticks: which buttons were held, and
which buckets arrived. So a console sends its ticks, and the other replays them. The copy you see of your rival is a
little late; your own board never waits.

- **Lost messages:** everything carries a number and is sent again until the other side confirms it. Local wireless
  drops packets, TCP does not, and the same code runs over both.
- **Buckets** take effect on a tick the *receiver* chooses and reports, so both consoles agree on it whatever the lag.
- **Checks:** every 120 ticks a hash of the board goes along. If it does not match, the owner sends a snapshot. This has
  not happened in any test; the counter is in the self-test's log as `repairs`.
- **The end:** whoever hears that the other tank is full while still playing has won, and says so at once. Until 1.2.6 the match went on
  until the slower console had played up to the same tick, which could take half a minute. The answer is a `DEAD` with the highest
  number there is, which 1.2.6 understands too, so `PROTOCOL` stayed the same.
- **Both full at nearly the same time:** the lower tick number loses. Both consoles work that out alike.
- **Leaving after the end:** whoever fills up and walks out has still lost. The result stays up for five seconds before "THEY LEFT".
- **Silence:** "WAITING" shows after 1.5 seconds, and the match ends when the other side stays quiet. Leaving is announced, so
  the other player is told at once.
- **The room's rules:** buckets and toys can be NONE, SOME or MANY. MANY buckets: every drain throws at least one, a big one two
  from both sides. MANY toys: one every 3 to 5 pieces. The host decides, between matches (`Session::setRules`, message `RULES`),
  and a change takes back both players' READY. A READY carries the rules it was given for, and the host ignores one for others, so
  nobody starts under rules they have not seen. The choice is kept in the save. Against ANYONE the usual rules (SOME of both)
  always hold and nobody can change them (`Versus::usual`). There is no board with rules then. Elsewhere the D-pad opens the rules and B puts the floats back. With no buckets, DRY and the like are not earned.
- **Waiting:** the host waits on the versus screen itself (`Versus::open`). The left tank is yours to warm up in and counts for
  nothing; the right one spells the room code in sand. SELECT hands the buttons to the rules. When somebody comes, the sand of the
  warm-up drains, their towel is let down and their Mii lands on its block; there is no curtain in between.
- **Versions:** consoles with different rules refuse each other (`PROTOCOL` in `core/session.h`). Raise it whenever a change to
  `core/` changes how sand behaves.

## Trying it without two consoles

`tools/duo.py` starts two copies of Azahar with SD cards of their own and lets a script press the buttons on each:

    python tools/duo.py --relay out "set local 1;set start 8;..." "..."     online, through server/relay.py
    python tools/duo.py --web   out "set web 1;set start 8;..." "..."       online, through server/cloudflare
    python tools/duo.py --room  out "set start 5;..." "..."                 local wireless, through azahar-room

`sh tests/run.sh` plays matches between two sessions over a simulated line that loses up to 30% of its packets and
delays the rest by up to 400 ms.
