// PC tests of the rules and of versus play over a bad network. Usage: test_core [name]   (all when no name is given)
#include <vector>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <memory>
#include <vector>

#include "../core/lessons.h"
#include "../core/keys.h"
#include "../core/shows.h"
#include "../core/purse.h"
#include "../core/release.h"
#include "../core/release_key.h"
#include "note_sample.h"
#include "../core/websocket.h"
#include "../core/club.h"
#include "../core/session.h"
#include "../core/boss.h"
#include "../core/puzzle.h"
#include "../core/puzzles.h"
#include "../core/shelf.h"
#include "../core/reel.h"
#include "../core/things.h"

using namespace sand;

static int g_fail = 0, g_checks = 0;
#define CHECK(c) do { g_checks++; if (!(c)) { g_fail++; std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

static int count(const Board& b, int color = 0) {
    int n = 0;
    for (int i = 0; i < NCELLS; i++) { int c = b.cells()[i] & COLOR; n += color ? c == color : c != 0; }
    return n;
}
static std::unique_ptr<Board> fresh(u32 seed = 5, bool vs = false) { auto b = std::make_unique<Board>(); b->start(seed, vs); return b; }

static void falls() {
    auto b = fresh();
    b->put(60, 100, 1);                                   // nothing below: must fall (it does not on main)
    for (int i = 0; i < 130; i++) b->tick(0);
    CHECK(b->cell(60, H - 1) == 1);
    auto c = fresh();
    for (int y = 200; y < 260; y++) c->put(60, y, 2);     // a column becomes a heap
    for (int i = 0; i < 200; i++) c->tick(0);
    int tall = 0;
    for (int y = 0; y < H; y++) tall += (c->cell(60, y) & COLOR) == 2;
    CHECK(count(*c, 2) == 60);
    CHECK(tall < 12);
    int left = 0, right = 0;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if ((c->cell(x, y) & COLOR) == 2) { left += x < 60; right += x > 60; }
    CHECK(abs(left - right) <= 6);                        // no lean to one side
}

static void bridges() {
    auto b = fresh();
    for (int x = 0; x < W; x++) for (int y = H - 4; y < H; y++) b->put(x, y, x == 77 ? 2 : 3);
    for (int i = 0; i < 80; i++) b->tick(0);
    CHECK(b->clears == 0);                                // one column of another colour breaks it
    auto c = fresh();
    for (int x = 0; x < W; x++) for (int y = H - 4; y < H; y++) c->put(x, y, 3);
    for (int i = 0; i < 80; i++) c->tick(0);
    CHECK(c->clears == 0);                                // 480 grains are less than one piece: a film, and it holds
    for (int x = 0; x < W; x++) for (int y = H - 8; y < H - 4; y++) c->put(x, y, 3);
    c->put(5, H - 9, 1);
    bool ordered = true, saw = false;
    for (int i = 0; i < 80; i++) {
        c->tick(0);
        if (c->clearT == 1) {
            saw = true;
            for (int k = 1; k < c->orderN; k++) if (c->order[k] % W + 4 < c->order[k - 1] % W) ordered = false;
        }
    }
    CHECK(saw && ordered);                                // the sand goes from the left wall to the right one
    CHECK(c->clears == 1 && c->grains == W * 8);
    CHECK((c->cell(5, H - 1) & COLOR) == 1);              // and what stood on it comes down
}

static void wet() {
    auto b = fresh(9, true);
    for (int x = 0; x < W; x++) if (x < 50 || x > 70) for (int y = H - 6; y < H; y++) b->put(x, y, 2);
    CHECK(b->addPour({2, 60, 500, 0}));
    int maxTall = 0;
    bool clearedWhileWet = false;
    for (int i = 0; i < POUR_WAIT + 260; i++) {
        b->tick(0);
        int tall = 0;
        for (int x = 48; x < 72; x++) for (int y = RIM; y < H; y++) tall += wetness(b->cell(x, y)) > 0;
        tall /= 24;                                       // on average over the middle of the stream
        if (tall > maxTall) maxTall = tall;
        if (b->clears) clearedWhileWet = true;
    }
    std::printf("  the wet block stood %d high\n", maxTall);
    CHECK(maxTall > 12);                                  // it stands up, a good bit higher than dry sand would
    CHECK(!clearedWhileWet);                              // it fills the gap but does not count yet
    for (int i = 0; i < 900 && !b->over; i++) b->tick(0);
    CHECK(b->clears >= 1);                                // dried, it does
}

// Three full buckets over the middle of a tank that is a third full, and nobody at the buttons: the buckets themselves must
// leave the way in open. Pieces are taken away as they come, so only the poured sand counts.
static void buckets() {
    for (int seed = 1; seed <= 12; seed++) {
        auto b = fresh(seed * 17, true);
        for (int x = 0; x < W; x++) for (int y = H - VISIBLE / 3; y < H; y++) b->put(x, y, (u8)(1 + (x / 12 + y / 12) % 4));
        for (int k = 0; k < MAX_POURS; k++) CHECK(b->addPour({(u8)(1 + k % 4), W / 2, 5000, 0}));
        CHECK(!b->addPour({1, W / 2, 100, 0}));           // no more than that at once
        int waits = 0;
        for (int i = 0; i < POUR_WAIT + MAX_POURS * (POUR_GAP + 90) && !b->over; i++) {
            b->piece.color = 1; b->py = 0;
            b->tick(0);
            waits += b->npours > 0;
        }
        CHECK(waits > POUR_WAIT + 2 * POUR_GAP);          // one after another, with time between
    }
}

// The stick: single grains, and any speed made of single and sliding ticks.
static void fine() {
    auto b = fresh(3);
    while (!b->pieceLive) b->tick(0);
    int x = b->px;
    b->tick(IN_RIGHT | IN_FINE); CHECK(b->px == x + 1);
    b->tick(0); CHECK(b->px == x + 1);
    b->tick(IN_LEFT | IN_FINE); CHECK(b->px == x);
    b->tick(IN_LEFT); CHECK(b->px == x - 3);              // from creeping straight into sliding
    b->tick(0);
    x = b->px;
    b->tick(IN_LEFT); CHECK(b->px == x - 6);              // the +Control Pad is as it was
    b->tick(0);
    int moves = 0;
    x = b->px;
    for (int i = 0; i < 24; i++) { b->tick(IN_RIGHT | IN_FINE); for (int e = 0; e < b->nevents; e++) moves += b->events[e].type == Ev::Move; }
    CHECK(b->px == x + 24 && moves == 4);                 // one sound to half a block, not one to a tick
}

// Toys in the odd moments: two at once, the plug over a pile of them, a copy halfway through, the end of a game.
static void toyEdges() {
    auto cells = [](const Board& b) { int n = 0; for (int i = 0; i < NCELLS; i++) n += solid(b.cells()[i]); return n; };
    auto floor = [](Board& b, int high) { for (int x = 0; x < W; x++) for (int y = H - high; y < H; y++) if (!solid(b.cell(x, y))) b.put(x, y, 1); };
    static u8 buf[70000];
    {   // both won by one clear: each works, one after the other, and a copy made at any tick goes on alike
        auto b = fresh(5), c = fresh(1);
        b->addToy(PLUG, 1, 30, H - 7); b->addToy(NET, 1, 80, H - 7);
        for (int x = 0; x < W; x++) for (int y = H - 60; y < H - 20; y++) b->put(x, y, 2 + (x / 6 + y / 6) % 3);
        floor(*b, 20);
        int won = 0, plug = 0, net = 0, bad = 0;
        for (int i = 0; i < 160 + 2 * WARN; i++) {
            b->tick(0);
            for (int e = 0; e < b->nevents; e++) won += b->events[e].type == Ev::ToyWon;
            plug += b->workT && b->work == PLUG; net += b->workT && b->work == NET;
            const size_t n = b->save(buf, sizeof buf);
            if (!n || !c->load(buf, n)) { bad++; continue; }
            auto on = std::make_unique<Board>(*b);
            for (int k = 0; k < 3; k++) { on->tick(0); c->tick(0); }
            bad += on->hash() != c->hash();
        }
        CHECK(won == 2 && plug > 0 && net > 0 && b->ntoys == 0 && !b->workT && cells(*b) == 0 && bad == 0);
    }
    {   // the plug under two toys on top of each other: neither goes into the other
        auto b = fresh(5);
        b->addToy(NET, 3, 60, H - 6); b->addToy(DYE, 4, 60, H - 18);
        b->work = PLUG; b->workT = PLUG_ROWS;
        int bad = 0, won = 0;
        for (int i = 0; i < 160; i++) { b->tick(0); bad += cells(*b) != b->ntoys * 97; for (int e = 0; e < b->nevents; e++) won += b->events[e].type == Ev::ToyWon; }
        CHECK(bad == 0 && won == 2 && b->ntoys == 0 && !b->workT);       // and both go out at the bottom, which wins them
    }
    {   // after the end they go down the drain with the sand, and the next game starts without them
        auto b = fresh(5);
        floor(*b, 60);
        b->addToy(NET, 3, 60, H - 70); b->addToy(DYE, 4, 20, H - 6);
        b->over = true;
        b->drain(4);
        CHECK(b->toys[0].y == H - 66 && solid(b->cell(60, H - 66)));
        for (int i = 0; i < 60; i++) b->drain(4);
        CHECK(b->ntoys == 0 && cells(*b) == 0);
        b->addToy(NET, 3, 60, H - 6); b->work = NET; b->workT = 9; b->workColor = 3;
        b->start(6, false);
        CHECK(b->ntoys == 0 && !b->work && !b->workT && cells(*b) == 0);
    }
    // whole games with a toy thrown in every second: none is ever lost, doubled or in another
    int bad = 0, won = 0, games = 0;
    for (u32 seed = 1; seed <= 12; seed++) {
        auto b = fresh(seed, seed & 1);
        Bot bot; bot.start(2, seed);
        Rng r; r.s = seed * 77;
        for (int i = 0; i < 5000 && !b->over; i++) {
            b->tick(bot.think(*b));
            for (int e = 0; e < b->nevents; e++) won += b->events[e].type == Ev::ToyWon;
            if (!b->clearT && b->pieceLive) b->piece.toy = (u8)(1 + (b->pieces + seed) % 3);
            int want = 0;
            for (int k = 0; k < b->ntoys; k++) want += b->toys[k].y >= TOY ? 97 : 0;
            if (!b->clearT && cells(*b) != want) bad++;
        }
        games++;
    }
    std::printf("toyEdges: %d games, %d toys won, %d ticks with a damaged toy\n", games, won, bad);
    CHECK(won > 10 && bad == 0);
}

// Dive toys: won by a clear of their own colour that touches them, or nearly; and what each does.
static void toys() {
    auto lay = [](Board& b, int color, int up = 7) {                  // a low heap, and a thick bridge at the bottom with a hole for the last grains
        for (int x = 0; x < W; x++) for (int y = H - 16; y < H; y++) if (x != 60) b.put(x, y, 1);
        for (int x = 20; x < 90; x++) for (int y = H - 16 - (35 - std::abs(x - 55)); y < H - 16; y++) b.put(x, y, 2);
        b.addToy(PLUG, color, 30, H - up);
    };
    auto run = [](Board& b, int n, int& won) { for (int i = 0; i < n; i++) { b.tick(0); for (int e = 0; e < b.nevents; e++) won += b.events[e].type == Ev::ToyWon; } };
    auto heap = [](const Board& b) { int n = 0; for (int i = 0; i < NCELLS; i++) n += b.cells()[i] != 0; return n; };
    int before[4] = {}, after[4] = {}, stray = 0, left = 0, seenWon = 0;
    for (int kind = PLUG; kind <= DYE; kind++) {
        auto b = fresh(5);
        lay(*b, 1);
        for (int x = 50; x < 60; x++) b->put(x, H - 24, 1);      // some that is not part of the bridge
        b->toys[0].kind = (u8)kind;
        int won = 0;
        for (int y = H - 16; y < H; y++) b->put(60, y, 1);
        while (!b->clears) run(*b, 1, won);               // up to the end of the clear, before the toy starts
        CHECK(won == 1 && b->ntoys == 0);
        before[kind] = heap(*b);
        auto ones = [&] { int n = 0; for (int i = 0; i < NCELLS; i++) n += (b->cells()[i] & COLOR) == 1; return n; };
        if (kind == NET) stray = ones();
        CHECK((b->workT > 0) == (kind != DYE));
        if (kind == DYE) CHECK(b->next[0].color == 1 && b->next[1].color == 1 && b->next[2].color == 1);
        while (b->workT) run(*b, 1, won);
        after[kind] = heap(*b);
        if (kind == NET) left = ones();
        CHECK(b->load(nullptr, 0) == false);
    }
    CHECK(after[NET] == before[NET] - stray && left == 0);       // all of its colour, nothing else
    CHECK(after[PLUG] < before[PLUG]);
    // no other colour will do; its own may miss it by a few grains, but no more
    struct { int color, up; bool wins; } near[] = {{3, 34, false}, {3, 22, false}, {1, 22, true}, {1, 32, true}, {1, 42, false}};
    for (auto& c : near) {
        auto b = fresh(5);
        lay(*b, c.color, c.up);
        for (int y = H - 16; y < H; y++) b->put(60, y, 1);
        int won = 0;
        while (!b->clears) run(*b, 1, won);
        if (won != c.wins) std::printf("  colour %d, %d up: won %d\n", c.color, c.up, won);
        CHECK(won == c.wins && b->ntoys == !c.wins);
        const int was = c.wins ? 0 : b->toys[0].y;
        run(*b, 90, won);
        if (!c.wins) CHECK(b->ntoys == 1 && b->toys[0].y > was + 4);      // and sinks to where the sand was
    }
    // a toy is sand of its colour: it closes a gap in the line, also with a few grains between, and at the wall
    struct { int color, at, from, to; bool clears; } link[] = {{1, 60, 55, 65, true}, {1, 60, 53, 67, true}, {1, 60, 48, 72, false}, {2, 60, 55, 65, false}, {1, 7, 0, 14, true}, {1, W - 8, W - 15, W - 1, true}};
    for (auto& c : link) {
        auto b = fresh(5);
        for (int x = 0; x < W; x++) for (int y = H - 14; y < H; y++) b->put(x, y, x >= c.from && x <= c.to ? 3 : 1);
        b->addToy(NET, c.color, c.at, H - 7);
        int won = 0, most = 0;
        for (int i = 0; i < 12; i++) { run(*b, 1, won); most = std::max(most, b->orderN); }
        if ((b->clearT > 0) != c.clears) std::printf("  colour %d at %d, gap %d-%d: clear %d\n", c.color, c.at, c.from, c.to, b->clearT);
        CHECK((b->clearT > 0) == c.clears);
        if (c.clears) CHECK(most > 14 * (W - (c.to - c.from + 1)) - 60);      // and all of it goes, on both sides
        if (c.clears) { while (!b->clears) run(*b, 1, won); CHECK(won == 1); }
    }
    {   // on the floor any colour will do: the grate opens under it
        auto b = fresh(5);
        lay(*b, 3);
        for (int y = H - 16; y < H; y++) b->put(60, y, 1);
        int won = 0;
        run(*b, 90, won);
        CHECK(b->clears == 1 && won == 1 && b->ntoys == 0);
    }
    {   // it stays where it was in its block when that lands
        for (u32 seed = 1; seed <= 40; seed++) for (int kind = PLUG; kind <= DYE; kind++) {
            auto b = fresh(seed);
            for (int x = 0; x < W; x++) for (int y = H - 30; y < H; y++) b->put(x, y, 1 + (x / 6 + y / 6) % 4);
            while (!b->pieceLive) b->tick(0);
            b->piece.toy = (u8)kind;
            const Piece p = b->piece;
            const int x = b->px, to = b->ghostY();
            int r, c;
            p.toyAt(r, c);
            b->tick(IN_SLAM);
            CHECK(b->ntoys == 1 && b->toys[0].x == x + c * CELL + CELL / 2 && std::abs(b->toys[0].y - (to + r * CELL + CELL / 2)) <= 3);
        }
    }
    {   // solid: sand lies on it and none is lost, it rolls down a slope, and a piece slammed beside it makes it jump
        auto b = fresh(9);
        auto grains = [&] { int n = 0; for (int i = 0; i < NCELLS; i++) n += b->cells()[i] && !solid(b->cells()[i]); return n; };
        auto toyCells = [&] { int n = 0; for (int i = 0; i < NCELLS; i++) n += solid(b->cells()[i]); return n; };
        for (int x = 0; x < 60; x++) for (int y = H - 60 + x; y < H; y++) b->put(x, y, 1 + (x / 6 + y / 6) % 4);
        b->addToy(NET, 4, 12, H - 70);
        const int n = grains();
        for (int i = 0; i < 75; i++) b->tick(0);
        CHECK(b->ntoys == 1 && b->toys[0].x > 40 && b->toys[0].y > H - 24);
        CHECK(grains() == n && toyCells() == 97);
        const Sunk was = b->toys[0];
        for (int i = 0; i < 30; i++) b->tick(0);
        CHECK(b->toys[0].x == was.x && b->toys[0].y == was.y);            // and then it lies still
        for (int y = H - 60; y < H - 40; y++) for (int x = was.x - 8; x < was.x + 8; x++) b->put(x, y, 2);
        const int more = grains();
        for (int i = 0; i < 75; i++) b->tick(0);
        CHECK(grains() == more && toyCells() == 97);
    }
    {
        auto b = fresh(9);
        while (!b->pieceLive) b->tick(0);
        b->addToy(NET, 4, 92, H - 6);
        int high = H;
        b->tick(IN_SLAM);
        for (int i = 0; i < 40; i++) { b->tick(0); high = std::min<int>(high, b->toys[0].y); }
        CHECK(high < H - 12);
    }
    {   // under a heap of sand they all stay where they are
        int from[4], to[4];
        for (int kind = PLUG; kind <= DYE; kind++) {
            auto b = fresh(9);
            b->addToy(kind, 4, 60, H - 50);
            for (int x = 0; x < W; x++) for (int y = H - 90; y < H; y++) if (!solid(b->cell(x, y))) b->put(x, y, 1 + (x / 6 + y / 6) % 3);
            const int n = count(*b);
            from[kind] = b->toys[0].y;
            for (int i = 0; i < 1200; i++) { b->base = 0; b->ramp = 0; b->tick(0); }
            to[kind] = b->toys[0].y;
            CHECK(count(*b) == n);
        }
        CHECK(to[PLUG] == from[PLUG] && to[DYE] == from[DYE] && to[NET] == from[NET]);
        std::printf("  from row %d: plug to %d, net to %d, dye to %d\n", from[1], to[PLUG], to[NET], to[DYE]);
    }
    {   // nothing goes before it has been shown what will
        auto b = fresh(5);
        lay(*b, 1);
        while (!b->clearT) run(*b, 1, seenWon);
        while (!b->clears) run(*b, 1, seenWon);
        const int n = heap(*b);
        for (int i = 0; i < WARN; i++) { b->tick(0); CHECK(heap(*b) == n); }
        for (int i = 0; i < PLUG_ROWS; i++) b->tick(0);
        CHECK(n - heap(*b) > 500);                                     // sand goes, not the hole the clear left
    }
    // they come along now and then, the same for both players
    auto a = fresh(21), c = fresh(21, true);
    int seen = 0;
    for (int i = 0; i < 6000 && !a->over; i++) { const bool had = a->pieceLive; a->tick(i % 60 ? 0 : IN_SLAM); if (had && !a->pieceLive) seen += a->piece.toy > 0; }
    CHECK(seen >= 1);
    for (int i = 0; i < 400; i++) c->tick(i % 60 ? 0 : IN_SLAM);
    static u8 buf[70000];
    auto d = fresh(1);
    const size_t n = c->save(buf, sizeof buf);
    CHECK(n && d->load(buf, n) && d->hash() == c->hash());
}

static void sameSeed() {
    auto a = fresh(77), b = fresh(77), v = fresh(77, true);
    v->addPour({1, 30, 900, 0});
    Rng r; r.s = 4;
    u8 in = 0;
    for (int i = 0; i < 6000; i++) {
        if (i % 7 == 0) in = (u8)(r.next() & 127);
        a->tick(in); b->tick(in);
        if (a->hash() != b->hash()) { CHECK(!"diverged"); return; }
    }
    CHECK(a->pieces > 8);
    // buckets must not change what a player is dealt
    auto x = fresh(3, true), y = fresh(3, true);
    x->addPour({1, 10, 300, 0});
    bool same = true;
    for (int i = 0; i < 1500; i++) {
        x->tick(0); y->tick(0);
        if (x->pieces == y->pieces && x->pieceLive && y->pieceLive && x->next[2].shape != y->next[2].shape) same = false;
    }
    CHECK(same);
}

static void saves() {
    static u8 buf[MSG_MAX];
    Bot bot; bot.start(2, 3);
    auto a = fresh(21, true);
    size_t most = 0;
    for (int i = 0; i < 9000 && !a->over; i++) {
        if (i % 1500 == 1400) a->addPour({(u8)(1 + i / 1500 % 4), 60, 120, 0});
        a->tick(bot.think(*a));
        if (i % 97 == 0 || a->clearT == 20) {
            size_t n = a->save(buf, sizeof buf);
            CHECK(n > 0);
            if (n > most) most = n;
            auto b = std::make_unique<Board>();
            CHECK(b->load(buf, n));
            CHECK(b->hash() == a->hash());
            auto c = std::make_unique<Board>(*a);
            for (int k = 0; k < 60; k++) { b->tick(k & 3); c->tick(k & 3); }
            CHECK(b->hash() == c->hash());
        }
    }
    std::printf("  largest snapshot %u bytes\n", (unsigned)most);
    // nonsense must be refused or harmless, never crash
    size_t n = a->save(buf, sizeof buf);
    std::vector<u8> good(buf, buf + n);
    Rng r; r.s = 99;
    int ok = 0;
    for (int i = 0; i < 1500; i++) {
        auto bad = good;
        for (int k = 0; k < 1 + r.below(6); k++) bad[r.below(i % 2 ? 600 : (int)n)] = (u8)r.next();
        auto b = std::make_unique<Board>();
        b->start(1, true);
        if (b->load(bad.data(), r.below(4) ? n : r.below((int)n))) { ok++; for (int k = 0; k < 50; k++) b->tick((u8)(r.next() & 127)); }
    }
    std::printf("  %d of 1500 damaged snapshots were still valid boards\n", ok);
}

// A link that loses, delays and (within a direction) keeps order, like UDS; order can be broken too.
struct Bad : Link {
    struct P { u32 at; std::vector<u8> d; };
    std::deque<P> in; Bad* other = nullptr; u32* now; Rng* r; int loss, delay, jitter; bool cut = false;
    bool send(const u8* p, size_t n) override {
        if (n > MTU) { CHECK(!"packet too big"); return false; }
        if (cut || r->below(100) < loss) return true;
        P k{*now + (u32)delay + (jitter ? (u32)r->below(jitter) : 0), {p, p + n}};
        other->in.push_back(k);
        if (r->below(100) < loss / 4) other->in.push_back(k);
        return true;
    }
    int recv(u8* p, size_t cap) override {
        for (size_t i = 0; i < in.size(); i++)
            if ((s32)(*now - in[i].at) >= 0) {
                int n = (int)in[i].d.size();
                if ((size_t)n > cap) return 0;
                std::memcpy(p, in[i].d.data(), n);
                in.erase(in.begin() + i);
                return n;
            }
        return 0;
    }
};

static void versusOver(int loss, int delay, int jitter, u32 seed) {
    u32 now = 1000;
    Rng r; r.s = seed;
    Bad la, lb;
    la.other = &lb; lb.other = &la;
    for (Bad* l : {&la, &lb}) { l->now = &now; l->r = &r; l->loss = loss; l->delay = delay; l->jitter = jitter; }
    auto a = std::make_unique<Session>(), b = std::make_unique<Session>();
    Profile pa, pb;
    for (size_t i = 0; i < MII_SIZE; i++) pa.mii[i] = (u8)(i + 1);
    pa.wins = 3; pa.wear[0] = 4; pa.wear[3] = 200; pa.wear[8] = 2;
    a->online(&la, true, pa, seed, now);
    b->online(&lb, false, pb, seed + 1, now);
    Bot ba, bb;
    int matches = 0, attacks = 0, worst = 0;
    for (int f = 0; f < 60 * 60 * 14 && matches < 2; f++) {
        now += f % 3 ? 17 : 16;
        a->update(now); b->update(now);
        if (a->phase == Phase::Lobby || a->phase == Phase::Result) a->setReady(true);
        if ((b->phase == Phase::Lobby || b->phase == Phase::Result) && a->phase != Phase::Playing) b->setReady(true);
        if (a->phase == Phase::Countdown && a->count == Session::COUNTDOWN) { ba.start(2, r.next()); bb.start(1, r.next()); }
        a->tick(ba.think(a->mine));
        if (f % 5 != 4 || loss == 0) b->tick(bb.think(b->mine));   // one console runs slower
        attacks += a->theirs.npours;
        if (a->behind > worst) worst = a->behind;
        if (a->phase == Phase::Lost || b->phase == Phase::Lost) { CHECK(!"connection given up"); std::printf("  why %d %d\n", (int)a->why, (int)b->why); return; }
        if (a->outcome != Outcome::None && b->outcome != Outcome::None) {
            CHECK((a->outcome == Outcome::Draw && b->outcome == Outcome::Draw) || (a->outcome == Outcome::Win) == (b->outcome == Outcome::Lose));
            CHECK(a->mine.ticks >= b->theirs.ticks);
            if (b->theirs.ticks == a->mine.ticks) CHECK(b->theirs.hash() == a->mine.hash());
            matches++;
            a->outcome = b->outcome = Outcome::None;
        }
    }
    CHECK(matches == 2);
    CHECK(attacks > 0);
    CHECK(a->repairs == 0 && b->repairs == 0);
    CHECK(b->them.wear[0] == 4 && b->them.wear[1] == 0xff && b->them.wear[3] == 200 && b->them.wear[8] == 2);
    CHECK(b->them.wins == 3 && b->them.mii[0] == 1 && b->them.mii[4] == 0 && b->them.mii[21] == 0 && b->them.mii[80] == 0);
    std::printf("  loss %d%% delay %d+%d ms: %d matches, worst backlog %d ticks, %u bytes/s each way\n", loss, delay, jitter,
                matches, worst, (unsigned)(a->stream.bytesOut / ((now - 1000) / 1000 + 1)));
}
static void clean() { versusOver(0, 15, 0, 101); }
static void lossy() { versusOver(12, 60, 50, 12); }
static void awful() { versusOver(30, 200, 200, 13); }

static void endings() {
    u32 now = 1000;
    Rng r; r.s = 5;
    Bad la, lb;
    la.other = &lb; lb.other = &la;
    for (Bad* l : {&la, &lb}) { l->now = &now; l->r = &r; l->loss = 0; l->delay = 20; l->jitter = 0; }
    auto a = std::make_unique<Session>(), b = std::make_unique<Session>();
    auto run = [&](int frames) { for (int i = 0; i < frames; i++) { now += 17; a->update(now); b->update(now); a->tick(0); b->tick(0); } };
    auto begin = [&] {
        la.in.clear(); lb.in.clear(); la.cut = lb.cut = false;
        a->online(&la, true, {}, 1, now); b->online(&lb, false, {}, 2, now);
        run(20); a->setReady(true); b->setReady(true); run(300);
        CHECK(a->phase == Phase::Playing && b->phase == Phase::Playing);
    };
    begin();
    b->leave(); run(20);
    CHECK(a->phase == Phase::Lost && a->why == Why::Left);
    begin();
    la.cut = lb.cut = true; run(700);
    CHECK(a->phase == Phase::Lost && a->why == Why::Silent && b->why == Why::Silent);
    begin();                                              // out of range for four seconds, then back
    la.cut = lb.cut = true; run(240);
    la.cut = lb.cut = false; run(400);
    CHECK(a->phase != Phase::Lost && b->phase != Phase::Lost && a->repairs == 0 && a->behind < 30);
    begin();                                              // a board that went wrong is repaired
    a->theirs.put(3, H - 1, 2); a->theirs.put(4, H - 1, 1);
    run(500);
    CHECK(a->repairs == 1 && a->phase != Phase::Lost);
    run(200);
    CHECK(a->repairs == 1);
    // a READY that is still on its way when the match starts says nothing about the next one
    la.in.clear(); lb.in.clear();
    a->online(&la, true, {}, 1, now); b->online(&lb, false, {}, 2, now);
    run(20); a->setReady(true); b->setReady(true); run(1); b->setReady(false); run(1); b->setReady(true); run(6);
    CHECK(a->phase == Phase::Countdown && b->phase == Phase::Countdown);
    run(300);
    CHECK(a->phase == Phase::Playing && !a->theirReady);
    // and a board (message 10) that was asked for before a rematch does no harm when it comes after it
    static u8 snap[MSG_MAX];
    b->stream.put(10, snap, b->mine.save(snap, sizeof snap)); run(20);
    CHECK(a->phase == Phase::Playing && b->phase == Phase::Playing);
    // random bytes from the other side
    for (int k = 0; k < 400; k++) {
        a->online(&la, k & 1, {}, 1, now);
        la.in.clear();
        for (int i = 0; i < 40; i++) {
            std::vector<u8> d(11 + r.below(60));
            for (auto& c : d) c = (u8)r.next();
            if (r.below(8)) { d[0] = 0x5D; std::memset(&d[1], 0, 8); d[9] = (u8)(d.size() - 11); d[10] = 0; if (d.size() > 14) { d[11] = (u8)r.below(14); d[12] = (u8)r.below(12); d[13] = 0; } }
            la.in.push_back({now, d});
            now += 5; a->update(now); a->tick((u8)r.next());
        }
    }
}

// A match ends when a tank is full, however far apart the two consoles have drifted, and both say the same.
static void ends() {
    int most = 0, wins[3] = {};
    for (int q = 0; q < 24; q++) {
        u32 now = 1000;
        Rng r; r.s = 40 + q;
        Bad la, lb;
        la.other = &lb; lb.other = &la;
        for (Bad* l : {&la, &lb}) { l->now = &now; l->r = &r; l->loss = q % 3 * 6; l->delay = 40 + q % 4 * 40; l->jitter = q % 3 * 30; }
        auto a = std::make_unique<Session>(), b = std::make_unique<Session>();
        a->online(&la, true, {}, 1 + q, now); b->online(&lb, false, {}, 2, now);
        const bool slowB = q & 1, both = q % 8 >= 6, wrong = q % 8 == 4 || q % 8 == 5;        // which console is slow; both fill up at about the same time; a copy that filled up by mistake
        Bot ba, bb; ba.start(2, q); bb.start(2, q + 50);
        int died = 0, late = 0;
        for (int f = 0; f < 60 * 400 && !late; f++) {
            now += f % 3 ? 17 : 16;
            a->update(now); b->update(now);
            if (a->phase == Phase::Lobby) a->setReady(true), b->setReady(true);
            const bool full = f > 60 * 90;
            if (wrong && f == 60 * 90 - 30) a->theirs.over = b->theirs.over = true;
            if (!a->mine.over) a->tick(full ? IN_SLAM * (f & 1) : ba.think(a->mine)); else a->tick(0);
            if (!slowB || f % 4) b->tick(full && both ? IN_SLAM * (f >> 1 & 1) : b->mine.over ? 0 : bb.think(b->mine));
            CHECK(a->phase != Phase::Lost && b->phase != Phase::Lost);
            if (a->phase == Phase::Lost || b->phase == Phase::Lost) return;
            if (!died && (a->mine.over || b->mine.over)) died = f;
            if (a->phase == Phase::Result && b->phase == Phase::Result) late = f - died + 1;
        }
        CHECK(died && late);
        std::printf("  %d: slow %d, both %d, wrong copy %d: over after %d frames, outcomes %d %d\n", q, slowB, both, wrong, late, (int)a->outcome, (int)b->outcome);
        CHECK(a->outcome == Outcome::Draw ? b->outcome == Outcome::Draw : (a->outcome == Outcome::Win) == (b->outcome == Outcome::Lose));
        CHECK(late && late < 90);
        most = std::max(most, late); wins[(int)a->outcome - 1]++;
    }
    std::printf("  over at most %d frames after a tank was full\n", most);
    // the loser walks out the moment it is over, or the line goes dead: the other has still won, and sees it for a while
    for (int q = 0; q < 4; q++) {
        u32 now = 1000;
        Rng r; r.s = 3;
        Bad la, lb;
        la.other = &lb; lb.other = &la;
        for (Bad* l : {&la, &lb}) { l->now = &now; l->r = &r; l->loss = 0; l->delay = 60; l->jitter = 0; }
        auto a = std::make_unique<Session>(), b = std::make_unique<Session>();
        a->online(&la, true, {}, 1, now); b->online(&lb, false, {}, 2, now);
        int f = 0, shown = 0;
        bool out = false;
        for (; f < 60 * 90 && b->phase != Phase::Lost; f++) {
            now += 17; a->update(now); b->update(now);
            if (a->phase == Phase::Lobby) a->setReady(true), b->setReady(true);
            if (!out) a->tick(IN_SLAM * (f & 1));
            if (q < 2 || f % 3) b->tick(0);
            if (a->mine.over && !out && (q & 1 ? a->phase == Phase::Result : true)) { out = true; a->leave(); }
            if (b->phase == Phase::Result) { CHECK(b->outcome == Outcome::Win && b->myWins == 1); shown++; }
        }
        CHECK(out && b->phase == Phase::Lost && b->why == Why::Left && shown > 200 && shown < 400);
        b->online(&lb, false, {}, 2, now); CHECK(b->phase == Phase::Hello);
    }
}

// The room's rules: the host's word, both under the same ones, and nobody ready for rules they have not seen.
static void rooms() {
    int thrown[3] = {}, won[3] = {};
    for (int q = 0; q < 9; q++) {                                  // on one board: what each rule does
        auto b = std::make_unique<Board>(); Bot bot; bot.start(2, 5);
        b->buckets = (u8)(q % 3); b->gives = (u8)(q / 3);
        b->start(77 + q / 3, true);
        for (int i = 0; i < 9000 && !b->over; i++) { b->tick(bot.think(*b)); Pour p; while (b->takeAttack(p)) thrown[q % 3]++; for (int e = 0; e < b->nevents; e++) won[q / 3] += b->events[e].type == Ev::ToyWon; if (b->gives == 0) CHECK(!b->ntoys && !b->piece.toy); }
        CHECK(b->buckets == q % 3 && b->gives == q / 3);
    }
    std::printf("  buckets thrown: %d, %d, %d; toys won: %d, %d, %d\n", thrown[0], thrown[1], thrown[2], won[0], won[1], won[2]);
    CHECK(!thrown[0] && thrown[1] > 0 && thrown[2] > thrown[1] && !won[0] && won[1] > 0 && won[2] > won[1]);
    u32 now = 1000;
    Rng r; r.s = 9;
    Bad la, lb;
    la.other = &lb; lb.other = &la;
    for (Bad* l : {&la, &lb}) { l->now = &now; l->r = &r; l->loss = 10; l->delay = 80; l->jitter = 60; }
    auto a = std::make_unique<Session>(), b = std::make_unique<Session>();
    Bot ba, bb; ba.start(1, 4); bb.start(1, 6);
    auto run = [&](int frames) { for (int i = 0; i < frames; i++) { now += 17; a->update(now); b->update(now); a->tick(ba.think(a->mine)); b->tick(bb.think(b->mine)); CHECK(a->phase != Phase::Lost && b->phase != Phase::Lost); } };
    a->rules = 2 | 0 << 2;                                          // as it was left the last time
    a->online(&la, true, {}, 1, now); b->online(&lb, false, {}, 2, now);
    run(60);
    CHECK(b->rules == a->rules && b->buckets() == 2 && b->toys() == 0 && !b->setRules(Session::USUAL) && !a->setRules(3) && !a->setRules(12));
    b->setReady(true); run(1);                                      // ready for the old ones, and the host changes them before it hears of it
    a->setRules(0 | 2 << 2); a->setReady(true); run(80);
    CHECK(a->phase == Phase::Lobby && !a->theirReady && a->ready && !b->ready && b->theirReady && b->rules == (2 << 2));
    b->setReady(true); run(80);
    CHECK(a->phase != Phase::Lobby && b->phase != Phase::Lobby && !a->setRules(Session::USUAL));
    CHECK(a->mine.gives == 2 && a->theirs.gives == 2 && b->mine.gives == 2 && b->theirs.gives == 2 && !a->mine.buckets && !b->theirs.buckets);
    run(3000);
    CHECK(!a->repairs && !b->repairs);
    for (int i = 0; i < 60 * 600 && (a->phase != Phase::Result || b->phase != Phase::Result); i++) run(1);
    CHECK(a->phase == Phase::Result && b->phase == Phase::Result);
    b->setReady(true); run(80); CHECK(a->theirReady);
    a->setRules(Session::USUAL); CHECK(!a->theirReady); run(80);
    CHECK(!b->ready && b->rules == Session::USUAL && a->phase == Phase::Result);
    a->setReady(true); b->setReady(true); run(80); CHECK(a->phase == Phase::Countdown || a->phase == Phase::Playing); CHECK(b->mine.gives == 1 && b->mine.buckets == 1);
    auto c = std::make_unique<Session>(); c->computer(0, {}, 3); CHECK(c->setRules(0) && c->theirReady); c->setReady(true); CHECK(c->phase == Phase::Countdown && !c->mine.buckets && !c->theirs.gives);
}

// A toy goes down with the sand its piece has turned into, a little at a time, and ends up in it; no grain is lost over it.
static void sinks() {
    int n = 0, bare = 0, far = 0;
    for (u32 seed = 1; seed <= 60; seed++) {
        auto b = fresh(seed * 7);
        while (!b->pieceLive) b->tick(0);
        b->piece.toy = (u8)(1 + seed % 3);
        b->tick(IN_SLAM);
        CHECK(b->ntoys == 1);
        const int sand0 = count(*b);
        int y = b->toys[0].y, x = b->toys[0].x;
        for (int i = 0; i < 70 && !b->clears && b->pieces == 1; i++) {
            b->tick(0);
            far = std::max({far, std::abs(b->toys[0].y - y), std::abs(b->toys[0].x - x)});
            CHECK(b->toys[0].y >= y);
            y = b->toys[0].y; x = b->toys[0].x;
        }
        CHECK(count(*b) == sand0);
        n++; bare += !b->cell(x, y - TOY - 1);
    }
    std::printf("  %d toys, at most %d grains in a tick, %d still bare\n", n, far, bare);
    CHECK(far <= 3 && bare <= n / 4);
}
// What the plug and the net take out counts towards the next depth at once.
static void depthOfTools() {
    auto b = fresh(5);
    for (int x = 0; x < W; x++) for (int y = H - 60; y < H; y++) b->put(x, y, y >= H - 20 ? 1 : 2 + (x / 12 + y / 12) % 3);
    b->addToy(PLUG, 1, 30, H - 7);
    b->grains = 900;                                                   // the clear alone does not get there
    int before = 0;
    for (int i = 0; i < 400; i++) { b->tick(0); if (b->clears && b->workT && !before) before = b->level; if (!b->clearT && !b->workT) CHECK(b->level == 1 + b->grains / 3600); }
    CHECK(b->clears == 1 && before == 1 && b->level == 2);
}

// While sand drains the piece in the air goes on falling and does as it is told; a drop waits until the sand moves again.
static void hanging() {
    static Board b;
    int drains = 0, turned = 0, dropped = 0;
    for (u32 seed = 1; seed <= 40; seed++) {
        b.start(seed, seed & 1);
        while (!b.pieceLive) b.tick(0);
        for (int x = 0; x < W; x++) for (int y = H - 30; y < H; y++) b.put(x, y, 1 + (seed & 3));
        while (!b.clearT && b.ticks < 60) b.tick(0);
        CHECK(b.clearT && b.pieceLive);
        const int y0 = b.py, x0 = b.px, rot = b.piece.rot, made = b.pieces;
        const u32 before = b.ticks;
        bool rotated = false;
        while (b.clearT) {
            const u32 n = b.ticks - before;
            b.tick(n == 3 ? IN_CW : n == 9 ? IN_LEFT : n == 20 && seed % 3 == 0 ? IN_SLAM : 0);
            for (int i = 0; i < b.nevents; i++) { if (b.events[i].type == Ev::Rotate) rotated = true; CHECK(b.events[i].type != Ev::Slam && b.events[i].type != Ev::Land); }
        }
        drains++;
        turned += rotated && b.piece.rot != rot && b.px < x0;
        CHECK(b.py > y0 + 25 && b.pieces == made);
        static u8 snap[MSG_MAX];
        static Board c;
        CHECK(c.load(snap, b.save(snap, sizeof snap)) && c.hash() == b.hash());
        b.tick(0); c.tick(0);
        CHECK(c.hash() == b.hash());
        if (seed % 3 == 0) dropped += b.pieces == made + 1; else CHECK(b.pieces == made);
    }
    CHECK(turned == drains && dropped == 13);
}

// A rival that sends nonsense: whole messages of random kinds and sizes, well packed, so they reach the match itself.
struct Liar : Link {
    Rng r{1};
    Stream s;
    struct Pipe : Link { std::vector<std::vector<u8>> q; bool send(const u8* p, size_t n) override { q.emplace_back(p, p + n); return true; } int recv(u8*, size_t) override { return 0; } } pipe;
    size_t at = 0;
    bool send(const u8*, size_t) override { return true; }
    int recv(u8* p, size_t cap) override {
        if (at >= pipe.q.size()) return 0;
        const auto& m = pipe.q[at++];
        const size_t n = std::min(cap, m.size());
        std::memcpy(p, m.data(), n);
        return (int)n;
    }
};
static void liar() {
    static Session a;
    static Liar l;
    static u8 junk[MSG_MAX];
    int into = 0;
    for (u32 seed = 1; seed <= 400; seed++) {
        l.r.s = seed * 2654435761u | 1; l.pipe.q.clear(); l.at = 0;
        l.s.reset(&l.pipe);
        u32 t = 0;
        a.online(&l, false, {}, seed, t);
        u8 hello[3 + MII_SIZE + sizeof(Profile::wear)] = {PROTOCOL};
        for (int i = 3; i < 3 + (int)MII_SIZE; i++) hello[i] = (u8)l.r.next();
        l.s.put(1, hello, sizeof hello);
        const u8 start[5] = {(u8)seed, 1, 2, 3, (u8)(seed % 3 | seed / 3 % 3 << 2)};
        l.s.put(3, start, 5);
        for (int k = 0; k < 300; k++) {
            t += 50;
            if (k > 8) {
                static const u8 size[13] = {0, 95, 1, 4, 3, 4, 4, 8, 4, 0, 0, 1, 0};
                int kind = 4 + l.r.below(8);
                if ((kind == 8 || kind == 10) && l.r.below(12)) kind = 4;                 // these end a match, so not too often
                size_t n = size[kind];
                if (kind == 10) n = l.r.below(3000);
                if (l.r.below(900) == 0) n = l.r.below(40), kind = l.r.below(16);
                for (size_t i = 0; i < n; i++) junk[i] = (u8)l.r.next();
                if (kind == 4) { junk[1] = (u8)l.r.below(60); junk[2] = 0; if (!junk[1]) junk[1] = 1; }
                if (kind == 5 || kind == 6) { junk[0] = (u8)(1 + l.r.below(4)); junk[1] = (u8)l.r.below(W); junk[2] = (u8)(1 + l.r.below(200)); junk[3] = (u8)l.r.below(2); }
                if (kind == 10 && !l.r.below(2)) { n = a.mine.save(junk, sizeof junk); for (int i = 0; i < 3; i++) junk[l.r.below((int)n)] ^= (u8)(1 << l.r.below(8)); }
                l.s.put((u8)kind, junk, n);
            }
            l.s.update(t);
            a.update(t);
            for (int i = 0; i < 3; i++) a.tick((u8)l.r.next());
            if (a.phase == Phase::Lost) break;
            into++;
        }
    }
    CHECK(into > 400 * 20);
    std::printf("  %d rounds of nonsense survived\n", into);
}

static void bots() {
    for (int skill = 0; skill < 3; skill++) {
        s32 total = 0; int clears = 0, secs = 0;
        for (u32 s = 1; s <= 6; s++) {
            auto b = fresh(s * 31); Bot bot; bot.start(skill, s);
            int i = 0;
            for (; i < 60 * 180 && !b->over; i++) b->tick(bot.think(*b));
            total += b->score; clears += b->clears; secs += i / 60;
        }
        std::printf("  skill %d: average %d points, %.1f clears, %d s\n", skill, (int)(total / 6), clears / 6.0, secs / 6);
        CHECK(clears >= (skill == 0 ? 6 : 18));
    }
}

// Dropping everything down the middle used to earn ten times what good play did.
static void middle() {
    s32 total = 0, good = 0;
    for (u32 s = 1; s <= 40; s++) {
        auto b = fresh(s * 31), c = fresh(s * 31);
        Bot bot; bot.start(2, s * 31);
        for (int i = 0; i < 60 * 180 && !b->over; i++) b->tick(b->pieceLive && !b->clearT ? IN_DOWN : 0);
        for (int i = 0; i < 60 * 180 && !c->over; i++) c->tick(bot.think(*c));
        total += b->score / 40; good += c->score / 40;
    }
    std::printf("  only down the middle %d points, the best computer player %d\n", (int)total, (int)good);
    CHECK(total < good && total < 36000);                 // it was 546,000 before thin sand held
}

// A piece on a steep heap sinks with it, a grain at a time. That used to start its rest again each time, for seconds.
static void peak() {
    int worst = 0, sum = 0, n = 0;
    for (u32 s = 1; s <= 60; s++) for (int slams = 14; slams <= 26; slams += 4) {
        auto b = fresh(s * 17);
        for (int i = 0; i < slams * 23 && !b->over; i++) b->tick(i % 23 == 0 ? IN_SLAM : 0);
        for (int i = 0; i < 60 && !b->pieceLive && !b->over; i++) b->tick(0);
        int touched = 0;
        const int before = b->pieces;
        for (int i = 0; i < 1500 && b->pieceLive && b->pieces == before && !b->over; i++) { touched += !b->clearT && !b->workT && (touched || b->ghostY() == b->py); b->tick(0); }        // a drain holds everything up, so it is not counted
        worst = std::max(worst, touched); sum += touched; n++;
    }
    std::printf("  a piece crumbles %d ticks after it touches a heap, %d at the longest\n", sum / n, worst);
    CHECK(worst < 90);
}

// DO NOT SQUEEZE against somebody who goes for the bulge while there is one.
static void squeezer() {
    int won = 0, hits = 0, flat = 0; long ticks = 0;
    for (u32 s = 1; s <= 72; s++) {
        auto b = fresh(s * 31); Bot bot; bot.start(1 + s % 2, s);
        auto q = std::make_unique<Boss>();
        q->start(COIL, s); q->prepare(*b); q->begin();
        int i = 0;
        for (; i < 60 * 60 * 6 && !b->over && q->phase < Boss::LAST; i++) {
            u8 in = bot.think(*b);
            if (q->blow && q->phase == Boss::ACT && q->blobH > 3 && b->pieceLive && !b->clearT) {
                const int d = q->blobX - (b->px + 24);
                in = d > 9 ? IN_RIGHT : d < -9 ? IN_LEFT : IN_SLAM;
            }
            b->tick(in); q->tick(*b);
            hits += q->hit; flat += q->hit && q->squeezed;
        }
        won += q->phase >= Boss::LAST; ticks += i;
    }
    std::printf("  going for the bulge: won %d of 72, %.1f hits, squeezed flat %d times, %.0f s on average\n", won, hits / 72.0, flat, ticks / 60.0 / 72);
    CHECK(won >= 14 && won <= 60);                        // the computer drops faster than is good for it here; one that waits wins two in three
}

// By somebody who knows what to do: a frozen piece hard onto the ice. No grain is lost by it.
static void aimed(BossKind k) {
    int won = 0, hits = 0, cracks = 0, lost = 0; long ticks = 0;
    for (u32 s = 1; s <= 48; s++) {
        auto b = fresh(s * 31); Bot bot; bot.start(1 + s % 2, s);
        auto q = std::make_unique<Boss>();
        q->start(k, s); q->prepare(*b); q->begin();
        int i = 0; bool bad = false;
        for (; i < 60 * 60 * 6 && !b->over && q->phase < Boss::LAST; i++) {
            u8 in = bot.think(*b);
            const bool ice = k == CHILL && q->phase == Boss::ACT && q->cold && !q->blow && q->floe[0].id && q->t > Boss::FROZEN;
            if (ice && b->pieceLive && !b->clearT) {
                int to = q->x;                                    // where the ice has the least on it
                                { int best = 999; for (int c = q->floe[0].x0 + 20; c < q->floe[0].x1 - 20; c += 6) { int r = H - 1; while (r > 0 && Boss::whose(c, r) != 1) r--; while (r > 0 && Boss::whose(c, r) == 1) r--; int on = 0; while (r > 0 && b->cell(c, r)) r--, on++; if (on < best) best = on, to = c; } }
                const int d = to - (b->px + 24);
                in = d > 9 ? IN_RIGHT : d < -9 ? IN_LEFT : q->iced() ? IN_SLAM : 0;      // it has to be ice by then
            }
            b->tick(in);
            int before = 0, after = 0, ice_ = 0, own = 0;
            const bool look = !b->clearT && !b->workT;
            if (look) for (int c = 0; c < NCELLS; c++) before += b->cells()[c] != 0;
            q->tick(*b);
            if (look && !bad) {
                for (int c = 0; c < NCELLS; c++) after += b->cells()[c] != 0, ice_ += Boss::icy(b->cells()[c]), own += Boss::whose(c % W, c / W) != 0;
                if (before != after || ice_ != own || (ice_ != 0) != (q->floes != 0)) { bad = true; std::printf("  tick %d: %d and %d grains, %d frozen, %d known, %d floes\n", i, before, after, ice_, own, q->floes); }
            }
            hits += q->hit; cracks += q->cracked;
        }
        CHECK(!bad);
        won += q->phase >= Boss::LAST; lost += b->over; ticks += i;
    }
    std::printf("  %s: won %d of 48, lost %d, %.1f hits, %d cracks, %.0f s on average\n", "ice on ice", won, lost, hits / 48.0, cracks, ticks / 60.0 / 48);
    CHECK(won >= 8 && won <= 40);
}

// The clock's loop. Somebody who drains nothing gets every grain back where it was and the same pieces again, and then rows of what had been
// drained from below, never from wall to wall; after three times it lets go. A drain breaks it.
static void loop() {
    int most = 0, longest = 0, went = 0, rows = 0, let = 0;
    for (u32 s = 1; s <= 24; s++) {
        auto b = fresh(s * 7); auto q = std::make_unique<Boss>(); Rng r; r.s = s * 11 + 3;
        q->start(CLOCK, s); q->prepare(*b); q->begin(); q->hits = s % 3; q->visit = s % 4 == 3;
        for (int x = 0; x < W; x++) for (int y = H - 34 - (int)(s * 5 % 40); y < H; y++) b->put(x, y, (u8)(1 + (x / 11 + y / 9) % 4 | r.below(4) << 3));
        q->lastDrain = s % 2 ? 2600 : 0; q->lastColor = 3;
        static u8 was[NCELLS]; std::vector<Piece> first, second; int back = 0, since = 0, sand0 = 0, fell = 0; bool had = false, over = false, held = false;
        for (int i = 0; i < 60 * 200 && !b->over && !over; i++) {
            u8 in = 0;
            if (b->pieceLive && !had) { (back % 2 ? second : first).push_back(b->piece); held = false; }
            had = b->pieceLive;
            if (b->pieceLive && !b->clearT && b->py > 30) { in = !held && s % 5 == 0 && first.size() == 2 && back == 0 ? IN_HOLD : IN_SLAM; held = true; b->only = 0; if (in == IN_SLAM) b->px = std::clamp(b->px + r.below(60) - 30, 0, W - 48); if (b->collides(b->piece, b->px, b->py)) b->px = 36; }
            const u8 keep = b->only; b->only = 0; b->tick(in); b->only = keep;
            CHECK(!b->clearT);
            q->tick(*b); b->only = 0;
            if (q->began) { std::memcpy(was, b->cells(), NCELLS); (back % 2 ? second : first).clear(); sand0 = count(*b); }
            if (q->loop == Boss::FLIES && q->loopT == 0) {
                CHECK(!std::memcmp(was, b->cells(), NCELLS)); CHECK(q->out == q->down && q->down == q->notches);
                since = i; went++;
            }
            if (q->rose) { rows++; fell++; CHECK(count(*b) == sand0 + fell * W); }
            if (q->phase == Boss::ACT && q->loop == Boss::READY && since) { const bool enough = fell >= 12 || b->topRow() < RIM + 80; CHECK(enough); fell = 0; back++; since = 0; most = std::max(most, Boss::taped()); }
            if (q->loop >= Boss::WIND) longest = std::max(longest, q->loopT);
            if (first.size() == (size_t)q->notches && second.size() == first.size() && s % 5) for (size_t k = 0; k < first.size(); k++) CHECK(first[k].shape == second[k].shape && first[k].color == second[k].color);
            over = q->phase == Boss::AWAY && q->misses;
        }
        CHECK(over || b->over); let += over;
        if (over) { CHECK(q->fails == q->tries() && !b->keeps); int n = b->pieces; for (int i = 0; i < 200; i++) b->tick(IN_SLAM); CHECK(b->pieces > n || b->over); }
    }
    std::printf("  went back %d times, %d rows came up again, it let go %d times of 24; at most %d K\n", went, rows, let, most / 1024);
    CHECK(went > 40 && most > 0);
    // the first drain of all does not: it is what sends time back, and all of it is there again
    for (int hits = 0; hits < 3; hits++) {
        auto b = fresh(9); auto q = std::make_unique<Boss>();
        q->start(CLOCK, 4); q->prepare(*b); q->begin(); q->hits = hits;
        for (int x = 0; x < W; x++) for (int y = H - 40; y < H; y++) b->put(x, y, (u8)(y > H - 13 ? 1 + x / 20 % 3 : x < W - 14 ? 4 : 2));
        static u8 was[NCELLS]; int n = 0, snaps = 0; bool back = false;
        for (int i = 0; i < 60 * 40 && !back; i++) {
            if (b->pieceLive && q->loop == Boss::COUNT && q->phase == Boss::ACT && b->py > 20) { if (q->down == 1 && !n) b->piece = {1, 4, 0}, b->px = W - 36, n = 1; b->tick(IN_SLAM); } else b->tick(0);
            q->tick(*b); snaps += q->snapped; CHECK(!q->hit);
            if (q->began) std::memcpy(was, b->cells(), NCELLS);
            back = q->loop == Boss::FLIES;
        }
        CHECK(n == 1 && snaps == 1 && back && b->clears == 1); CHECK(!std::memcmp(was, b->cells(), NCELLS));
        CHECK(q->hits == hits && q->fails == 1 && q->down <= 3);
        for (int k = 0; k < 60; k++) { b->tick(0); q->tick(*b); CHECK(!q->rose); if (q->began) std::memcpy(was, b->cells(), NCELLS); }
        CHECK(q->loop == Boss::COUNT && !q->provoked && q->knows == 4);
        int shrugs = 0; n = snaps = 0; back = false;                                      // the same thing again is no use, however often
        for (int i = 0; i < 60 * 40 && !back; i++) {
            if (b->pieceLive && q->loop == Boss::COUNT && b->py > 20) { if (q->down == 1 && !n) b->piece = {1, 4, 0}, b->px = W - 36, n = 1; b->tick(IN_SLAM); } else b->tick(0);
            q->tick(*b); snaps += q->snapped; shrugs += q->shrugs; CHECK(!q->hit);
            if (q->began) std::memcpy(was, b->cells(), NCELLS);
            back = q->loop == Boss::FLIES;
        }
        CHECK(n == 1 && !snaps && shrugs == 1 && back && b->clears == 2 && q->hits == hits); CHECK(!std::memcmp(was, b->cells(), NCELLS));
    }
    // another colour breaks it, whichever hit it is
    for (int hits = 0; hits < 3; hits++) {
        auto b = fresh(9); auto q = std::make_unique<Boss>();
        q->start(CLOCK, 4); q->prepare(*b); q->begin(); q->hits = hits;
        for (int x = 0; x < W; x++) for (int y = H - 40; y < H; y++) b->put(x, y, (u8)(y > H - 13 ? 1 + x / 20 % 3 : x < W - 14 ? 4 : 2));
        int n = 0;
        for (int i = 0; i < 60 * 40 && !q->hit && q->loop < Boss::WIND; i++) {
            if (b->pieceLive && q->loop == Boss::COUNT && q->phase == Boss::ACT && b->py > 20) { if (q->down == 1 && !n) b->piece = {1, 4, 0}, b->px = W - 36, n = 1; b->tick(IN_SLAM); } else b->tick(0);
            q->tick(*b); if (q->began) q->knows = 1;
        }
        CHECK(n == 1 && q->hit && q->hits == hits + 1 && !b->keeps);
    }
}

// Chains. The one that sets it off teaches it two colours at the most; later on one that comes to a third is a hit, whatever it began with.
static void learns() {
    for (int first = 1; first < 5; first++) for (int then = 1; then < 5; then++) for (int last = 1; last < 5; last++) {
        auto b = fresh(9); auto q = std::make_unique<Boss>();
        q->start(CLOCK, 4); q->prepare(*b); q->begin();
        for (int x = 0; x < W; x++) for (int y = H - 40; y < H; y++) b->put(x, y, (u8)(1 + (x / 20 + y / 14) % 4));
        auto until = [&](int loop) { for (int i = 0; i < 60 * 40 && !(q->loop == loop && q->phase == Boss::ACT && !q->blow && (loop != Boss::COUNT || q->down == 1)); i++) { b->only = 0; b->tick(q->loop == Boss::COUNT && q->phase == Boss::ACT && b->py > 20 ? IN_SLAM : 0); q->tick(*b); } };
        auto drains = [&](int c) { b->only = 0; b->tick(0); b->nevents = 1; b->events[0] = {}; b->events[0].type = Ev::Clear; b->events[0].a = 1500; b->clearColor = (u8)c; q->tick(*b); };
        until(Boss::COUNT);
        CHECK(q->loop == Boss::COUNT && q->down == 1);
        drains(first); CHECK(!q->hit && q->snapped);
        drains(then); drains(last); CHECK(!q->hit && !q->snapped && q->gone == 4500);
        const int second = then != first ? then : last != first ? last : 0;
        CHECK(q->knows == first && q->also == second);
        until(Boss::FLIES); until(Boss::COUNT);
        CHECK(q->loop == Boss::COUNT && q->down == 1 && q->knows == first);
        drains(first); CHECK(!q->hit && q->shrugs);
        if (second) { drains(second); CHECK(!q->hit && q->shrugs); }
        int other = 1; while (q->known(other)) other++;
        drains(other); CHECK(q->hit && q->hits == 1);
    }
}

// However well you play, no hit without having been sent back first.
static void rewinds() {
    for (int skill = 2; skill < 4; skill++) {                             // the second one keeps off the colour it knows
        int won = 0, lost = 0, hits = 0, back = 0, quick = 999; long ticks = 0;
        for (u32 s = 1; s <= 24; s++) {
            auto b = fresh(s * 31); Bot bot; bot.start(2, s);
            auto q = std::make_unique<Boss>(); q->start(CLOCK, s); q->prepare(*b); q->begin();
            int i = 0, since = 0;
            for (; i < 60 * 60 * 6 && !b->over && q->phase < Boss::LAST; i++) {
                bot.shun = skill == 3 && q->phase == Boss::ACT && !q->blow ? q->knows : 0;
                b->tick(bot.think(*b)); q->tick(*b);
                if (q->loop == Boss::FLIES && q->loopT == 0 && q->phase == Boss::ACT) back++, since++;
                if (q->hit) { hits++; CHECK(since > 0); since = 0; }
            }
            ticks += i; if (q->phase >= Boss::LAST) won++, quick = std::min(quick, i / 60); else lost++;
        }
        std::printf("  %s: won %d of 24, %d hits, sent back %d times, %ld s on average, the quickest %d s\n", skill == 2 ? "just plays       " : "keeps off colour", won, hits, back, ticks / 24 / 60, quick);
        CHECK(back >= hits);
    }
}

// DO NOT SQUEEZE: its end swells under the sand. No grain is lost by that, it leaves nothing behind, and two hard drops squeeze it flat.
static void bulge() {
    for (int slams = 0; slams < 2; slams++) {
        auto b = fresh(3);
        auto q = std::make_unique<Boss>();
        q->start(COIL, 3); q->prepare(*b); q->begin();
        for (int x = 0; x < W; x++) for (int y = H - 50 + x % 9; y < H; y++) b->put(x, y, (u8)(1 + (x / 3 + y / 3) % 4));
        q->turnB = false;
        int high = 0, squeezes = 0, i = 0;
        auto sand = [&] { int n = 0; for (int k = 0; k < NCELLS; k++) n += b->cells()[k] && !fixed(b->cells()[k]); return n; };
        for (; i < 1500 && !((q->phase == Boss::AWAY || q->hits) && high && !q->blobH); i++) {
            u8 in = 0;
            if (slams && b->pieceLive && q->phase == Boss::ACT && q->blobH > (squeezes ? 3 : 14)) { const int d = q->blobX - (b->px + 24); in = d > 9 ? IN_RIGHT : d < -9 ? IN_LEFT : IN_SLAM; }
            b->tick(in);
            const int n = sand();
            q->tick(*b);
            CHECK(sand() == n);
            high = std::max(high, q->blobH); squeezes += q->squeezed;
            int cells = 0, want = 0;
            for (int r = 0; r < H; r++) for (int c = 0; c < W; c++) cells += fixed(b->cell(c, r)), want += q->blob(c, r, q->blobH);
            CHECK(cells == want);
        }
        std::printf("  bulge %d high, squeezed %d times, over after %d ticks\n", high, squeezes, i);
        CHECK(high >= (slams ? 14 : 24)); CHECK(i < 1500);
        CHECK(slams ? squeezes == 2 && q->hits == 1 : squeezes == 0 && !q->hits);
    }
    // Once it has been hurt it pokes up here and there: never twice in one place, and no grain is lost by it.
    for (int hits = 1; hits < 3; hits++) {
        auto b = fresh(3);
        auto q = std::make_unique<Boss>();
        q->start(COIL, 3); q->prepare(*b); q->begin(); q->hits = hits;
        for (int x = 0; x < W; x++) for (int y = H - 50 + x % 9; y < H; y++) b->put(x, y, (u8)(1 + (x / 3 + y / 3) % 4));
        q->turnB = false;
        auto sand = [&] { int n = 0; for (int k = 0; k < NCELLS; k++) n += b->cells()[k] && !fixed(b->cells()[k]); return n; };
        int places = 0, last = -99, high = 0; bool up = false, seen = false;
        for (int i = 0; i < 2000 && !(seen && q->phase == Boss::AWAY && !q->blobH); i++) {
            b->pieceLive = false; b->tick(0);
            const int n = sand();
            q->tick(*b);
            CHECK(sand() == n);
            seen |= q->blow && q->phase == Boss::ACT;
            if (q->blobH && !up) { CHECK(std::abs(q->blobX - last) >= 34); last = q->blobX; places++; }
            up = q->blobH > 0; high = std::max(high, q->blobH);
            int cells = 0, want = 0;
            for (int r = 0; r < H; r++) for (int c = 0; c < W; c++) cells += fixed(b->cell(c, r)), want += q->blob(c, r, q->blobH);
            CHECK(cells == want);
        }
        std::printf("  after %d hits: up in %d places, %d high\n", hits, places, high);
        CHECK(seen); CHECK(places >= 4); CHECK(high >= 14); CHECK(!q->blobH);
    }
    // It lifts the sand: over the middle of it the layers lie in the order they lay in, and are as thick as they were.
    auto b = fresh(3);
    auto q = std::make_unique<Boss>();
    q->start(COIL, 3); q->prepare(*b); q->begin();
    for (int x = 0; x < W; x++) for (int y = H - 40; y < H; y++) b->put(x, y, (u8)(1 + (H - 1 - y) / 10 + (x < 6 ? 1 : 0) - (x < 6 && y < H - 30 ? 4 : 0)));
    q->turnB = false;
    for (int i = 0; i < 900 && q->blobH < 12; i++) b->tick(0), q->tick(*b);
    CHECK(q->blobH >= 12);
    int many[6] = {}, changes = 0; u8 was = 0;
    for (int r = H - 1 - q->blobH; r >= H - q->blobH - 40; r--) { const u8 k = b->cell(q->blobX, r) & COLOR; if (k < 6) many[k]++; changes += k != was && was; was = k; }
    std::printf("  layers over the bulge: %d %d %d %d, %d changes\n", many[1], many[2], many[3], many[4], changes);
    CHECK(many[1] == 10 && many[2] == 10 && many[3] == 10 && changes <= 4);
}

// The wall of DO NOT SQUEEZE comes in and goes out again: no grain is lost, layers stay layers, and nothing is left standing where the wall was.
static void walls() {
    for (int deep : {32, 80, 128}) for (int wet = 0; wet < 2; wet++) {
        auto b = fresh(5);
        auto q = std::make_unique<Boss>();
        q->start(COIL, 3); q->prepare(*b); q->begin(); q->turnB = true;
        for (int x = 0; x < W; x++) for (int y = H - deep; y < H; y++) b->put(x, y, (u8)(1 + ((H - 1 - y) / 16 + (x < 8 ? 2 : 0)) % 4));
        if (wet) for (int x = 60; x < W; x++) b->put(x, H - deep - 1, (u8)(1 + x / 20 % 4));
        auto count = [&](int* by) { std::fill(by, by + 5, 0); for (int k = 0; k < NCELLS; k++) { const u8 c = b->cells()[k]; if (c && !fixed(c)) by[c & 7]++; } };
        int was[5], is[5], narrow = W, own = 0, all = 0, act = 0; const int gone = b->grains;
        count(was);
        for (int i = 0; i < 1600 && act < 700; i++) {
            b->pieceLive = false; b->tick(0); q->tick(*b);
            count(is);
            for (int c = 1; c < 5; c++) CHECK(is[c] <= was[c]);
            if (q->phase == Boss::ACT || act) act++;
            narrow = std::min(narrow, q->wide);
            if (act == 110) for (int x = 12; x < q->wide - 40; x++) { int top = 0; while (top < H && !b->cell(x, top)) top++; for (int y = top; y < std::min(H, top + 6); y++) all++, own += (b->cell(x, y) & 7) == 1 + (deep - 1) / 16 % 4; }
            if (act == 230) q->t = q->len - 1;
        }
        for (int c = 1; c < 5; c++) CHECK(is[c] + b->by[c] == was[c]);                           // what is not there any more has drained
        int steep = 0, foot = 0, last = -1;
        for (int x = 0; x < W; x++) { int top = 0; while (top < H && !b->cell(x, top)) top++; if (last >= 0) steep = std::max(steep, std::abs(top - last)); last = top; foot += b->cell(x, H - 1) != 0; }
        std::printf("  %d deep%s: down to %d wide, %d of 100 on top are of the top layer, %d drained, afterwards steps of %d and %d of the floor covered\n", deep, wet ? ", more on one side" : "", narrow, own * 100 / std::max(1, all), (int)b->grains - gone, steep, foot);
        CHECK(narrow < W); CHECK(q->wide == W); if (!wet) CHECK(own * 10 > all * 8); CHECK(steep <= 4); CHECK(foot > W * 9 / 10);
    }
}

// BACKWASH against somebody who aims: while down is up its pieces go over the open pipe, and are played as usual otherwise.
static void plugger() {
    int won = 0, hits = 0, shut = 0, flips = 0; long ticks = 0;
    for (u32 s = 1; s <= 24; s++) {
        auto b = fresh(s * 31); Bot bot; bot.start(1 + s % 2, s);
        auto q = std::make_unique<Boss>();
        q->start(PIPES, s); q->prepare(*b); q->begin();
        int i = 0;
        bool up = false;
        for (; i < 60 * 60 * 6 && !b->over && q->phase < Boss::LAST; i++) {
            u8 in = bot.think(*b);
            const bool open = q->upside && q->mark && !q->tilt;
            if (open && b->pieceLive && !b->clearT) {
                int c0 = 4, c1 = 0;
                for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (b->piece.at(r, c)) c0 = std::min(c0, c), c1 = std::max(c1, c);
                const int mid = b->px + (c0 + c1 + 1) * CELL / 2, d = PIPE_X[q->pipe] - mid;
                in = std::abs(d) <= 6 ? (u8)(b->py > RIM ? IN_SLAM : 0) : (u8)((d < 0 ? IN_LEFT : IN_RIGHT) | IN_FINE);
            }
            b->tick(in); q->tick(*b);
            hits += q->hit; shut += q->heavy; flips += q->turned;
            if (q->turned) up = q->upside;
            CHECK(q->upside == up);
            if (q->heavy) CHECK(up && q->mark);
            if (q->hit) CHECK(!up && q->gulped > 250);                     // it only ever chokes on what came down into it
        }
        won += q->phase >= Boss::LAST; ticks += i;
    }
    std::printf("  aiming at the pipes: won %d of 24, %.1f hits, %d piles too heavy, turned over %d times, %.0f s on average\n", won, hits / 24.0, shut, flips, ticks / 60.0 / 24);
    CHECK(won >= 8 && won <= 20);
}

// Lost in the middle of whatever a boss is at: it stops, and by the time the tank is empty nothing of it is left, and no sand in the air.
static void midway() {
    for (int k = 0; k < BOSSES; k++) {
        int early = 0, late = 0, busy = 0;
        for (u32 s = 1; s <= 24; s++) {
            auto b = fresh(s * 17); Bot bot; bot.start(1 + s % 2, s);
            auto q = std::make_unique<Boss>();
            q->start((BossKind)k, s); q->prepare(*b); q->begin();
            q->dig = s & 1;
            if (k == PIPES && s % 3 == 0) q->primed = true;
            for (int i = 0, at = 300 + (int)s * 53; (i < at || b->clearT || b->workT) && !b->over && q->phase < Boss::LAST; i++) b->tick(bot.think(*b)), q->tick(*b);
            busy += q->phase == Boss::WARN || q->phase == Boss::ACT;
            b->over = true; b->pieceLive = false;
            q->lose(*b);
            CHECK(q->phase >= Boss::LAST && !q->upside);
            for (int i = 1; i < 170; i++) {
                if (i <= 50) q->ebb(*b); else b->sift();
                CHECK(b->over && !b->pieceLive && !b->clearT);
                CHECK(!q->thrown && !q->hit && !q->blew);
                if (i == 50) { early += b->wide != W || q->wide != W || q->blobH; for (int c = 0; c < q->nthings; c++) CHECK(!q->things[c].led); }
                if (i > 50) b->drain(1 + (i - 50) / 24);
            }
            for (int c = 0; c < NCELLS; c++) late += b->cells()[c] != 0;
        }
        std::printf("  boss %d: %d of 24 lost while it was at it, %d still in the way after a second, %d grains left at the end\n", k + 1, busy, early, late);
        CHECK(!late && !early && busy > (k == PIPES ? 1 : 4));
    }
}

// The computer players against every boss: nothing may break, and what each boss does to the sand has to add up.
static void bosses(int k) {
    static const char* const name[BOSSES] = {"hose", "necks", "tubes", "coil", "lane", "pipes", "roller", "chill", "clock"};
    {
        int won = 0, lost = 0, open = 0, ghosts = 0; long ticks = 0, hits = 0, n = 0;
        for (u32 s = 1; s <= 24; s++) {
            auto b = fresh(s * 31); Bot bot; bot.start(1 + s % 2, s);
            auto q = std::make_unique<Boss>();
            q->start((BossKind)k, s); q->prepare(*b); q->begin(); CHECK(b->ramp == 0 && b->base == PACE);
            int i = 0, last = 0, mine = -1000;
            for (; i < 60 * 60 * 6 && !b->over && q->phase < Boss::LAST; i++) {
                b->tick(bot.think(*b));
                int before = 0;
                if (k == COIL || k == LANE) for (int c = 0; c < NCELLS; c++) before += b->cells()[c] && !fixed(b->cells()[c]);
                q->tick(*b);
                if (i % 40 == 0) { int g = 0; for (int c = 0; c < NCELLS; c++) g += b->cells()[c] && !(b->cells()[c] & COLOR); if (g) { ghosts++; std::printf("  %d grains nobody can see, game %u, tick %d\n", g, (unsigned)s, i); break; } }
                if (k == COIL || (k == LANE && i % 7 == 0)) {
                    int after = 0;
                    for (int c = 0; c < NCELLS; c++) after += b->cells()[c] && !fixed(b->cells()[c]);
                    if (k == COIL && before != after) last += before - after;
                }
                if (k == LANE) {
                    int cells = 0, want = 0;
                    for (int c = 0; c < NCELLS; c++) cells += fixed(b->cells()[c]);
                    for (int c = 0; c < q->nthings; c++) for (int r = 0; r < 40; r++) if (q->things[c].y + r < H) want += thingRow(q->things[c].kind, q->things[c].rot, r);
                    for (int c = 0; c < q->nthings; c++) { const Thing& z = q->things[c]; CHECK(z.x >= 0 && z.x + thingW(z.kind, z.rot) <= W); }
                    if (!b->clearT && cells != want) { CHECK(cells == want); break; }
                }
                hits += q->hit;
                if (k == ROLLER && q->phase == Boss::ACT && !q->answered) for (int e = 0; e < b->nevents; e++) CHECK(b->events[e].type != Ev::Clear || b->clearColor != q->coat);      // its own coat never drains for nothing
                if (k == COIL && !b->clearT) {
                    mine++;
                    for (int e = 0; e < b->nevents; e++) if (b->events[e].type == Ev::Land || b->events[e].type == Ev::Slam) mine = 0;
                } else if (k == COIL) { if (b->clearT == 1 && q->wide < W) CHECK(mine <= 112); mine = 0; }      // the arm never finishes a join for you
            }
            if (k == COIL) CHECK(last >= 0 && last < 400);
            if (k == COIL) for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (fixed(b->cell(x, y)) != (x >= q->wide || q->blob(x, y, q->blobH))) { CHECK(!"the wall is where it should be"); y = H; break; }
            if (k != TUBES) CHECK(count(*b, WHITE) == 0);
            ticks += i; n++;
            (b->over ? lost : q->phase >= Boss::LAST ? won : open)++;
            if (q->phase == Boss::LAST) {                              // the end: no new piece comes, and nothing it brought is left behind
                for (int j = 0; j < 400; j++) { b->tick(IN_DOWN); q->tick(*b); }
                CHECK(!b->pieceLive || b->over);
                q->finish();
                for (int j = 0; j < 300; j++) { b->tick(0); q->tick(*b); }
                CHECK(count(*b, WHITE) == 0); CHECK(!q->upside); CHECK(k != COIL || q->wide == W);
            }
        }
        CHECK(!ghosts);
        std::printf("  %-6s won %2d, lost %2d, still going after six minutes %2d; %.0f s on average, %.1f hits\n", name[k], won, lost, open, ticks / 60.0 / n, hits / (double)n);
    }
}

// In an endless game a boss turns up in a full tank with toys in it, stays for a depth and goes. Afterwards the tank is an ordinary one.
static void visits() {
    int met = 0, left = 0, past = 0, beaten = 0, lost = 0; long took = 0;
    for (int k = 0; k < BOSSES; k++) for (u32 s = 1; s <= 10; s++) {
        auto b = fresh(s * 71 + k); Bot bot; bot.start(1, s);
        auto q = std::make_unique<Boss>();
        int stage = 0, at = 900 + s * 37, stay = 700 + s * 330, free = 0;
        for (int i = 0; i < 60 * 150 && !b->over; i++) {
            b->tick(bot.think(*b));
            if (stage == 0 && i > at && !b->pieceLive && !b->clearT && !b->workT) { q->start((BossKind)k, s); q->prepare(*b); q->begin(); stage = 1; at = i; met++; CHECK(b->ntoys == 0 && count(*b, SOLID) == 0); }
            if (stage == 1 && i > at + stay) { q->dismiss(); if (q->going) stage = 2; }
            if (stage == 1 && q->phase == Boss::LAST) { q->finish(); stage = 2; }
            if (stage == 1 || stage == 2) q->tick(*b);
            if (stage == 2 && q->settled(*b)) { q->release(*b); b->base = 256; b->ramp = 30; stage = 3; left++; free = b->pieces; }
            if (stage == 3) for (int c = i % 5; c < NCELLS; c += 5) if (const int v = b->cells()[c] & COLOR; v == WHITE || v == FIXED) { CHECK(!"something of it is still there"); break; }
        }
        if (stage == 3 && !b->over) CHECK(b->pieces > free);
        CHECK(stage != 2 || b->over);
    }
    // and as it really goes: from the fourth depth on, until the next one is reached
    for (int k = 0; k < BOSSES; k++) for (u32 s = 1; s <= 8; s++) {
        auto b = fresh(s * 53 + k); Bot bot; bot.start(1 + s % 2, s);
        auto q = std::make_unique<Boss>();
        b->grains = 3600 * 4; b->guard(false);
        const int from = b->level, start = b->grains;
        do b->tick(0); while (b->pieceLive);
        q->start((BossKind)k, s); q->prepare(*b); b->guard(true); q->begin();
        int i = 0;
        for (; i < 60 * 240 && !b->over && b->level == from && q->phase < Boss::LAST; i++) { b->tick(bot.think(*b)); q->tick(*b); }
        if (b->over) lost++; else if (b->level > from) { past++; took += i; CHECK(b->grains - start >= 6000 - 8); } else beaten += q->phase >= Boss::LAST;
    }
    std::printf("  until the next depth: %d got past, %d beat it, %d lost, %.0f s to get past\n", past, beaten, lost, past ? took / 60.0 / past : 0);
    std::printf("  %d visits, %d ended with the game still going\n", met, left);
}

// Somebody who knows what each boss wants, and otherwise plays on.
static u8 knowing(Bot& bot, Board* b, Boss* q) {
    const BossKind k = q->kind;
    bot.shun = k == CLOCK && q->phase == Boss::ACT && !q->blow ? q->knows : 0;
    u8 in = bot.think(*b);
    const bool ice = k == CHILL && q->phase == Boss::ACT && q->cold && !q->blow && q->floe[0].id && q->t > Boss::FROZEN;
    if (ice && b->pieceLive && !b->clearT) {
        int to = q->x;                                    // where the ice has the least on it
                { int best = 999; for (int c = q->floe[0].x0 + 20; c < q->floe[0].x1 - 20; c += 6) { int r = H - 1; while (r > 0 && Boss::whose(c, r) != 1) r--; while (r > 0 && Boss::whose(c, r) == 1) r--; int on = 0; while (r > 0 && b->cell(c, r)) r--, on++; if (on < best) best = on, to = c; } }
        const int d = to - (b->px + 24);
        in = d > 9 ? IN_RIGHT : d < -9 ? IN_LEFT : q->iced() ? IN_SLAM : 0;      // it has to be ice by then
    }
    if (k == PIPES) {
    const bool open = q->upside && q->mark && !q->tilt;
    if (open && b->pieceLive && !b->clearT) {
        int c0 = 4, c1 = 0;
        for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (b->piece.at(r, c)) c0 = std::min(c0, c), c1 = std::max(c1, c);
        const int mid = b->px + (c0 + c1 + 1) * CELL / 2, d = PIPE_X[q->pipe] - mid;
        in = std::abs(d) <= 6 ? (u8)(b->py > RIM ? IN_SLAM : 0) : (u8)((d < 0 ? IN_LEFT : IN_RIGHT) | IN_FINE);
    }
    }
    if (k == COIL) {
    if (q->blow && q->phase == Boss::ACT && q->blobH > 3 && b->pieceLive && !b->clearT) {
        const int d = q->blobX - (b->px + 24);
        in = d > 9 ? IN_RIGHT : d < -9 ? IN_LEFT : IN_SLAM;
    }
    }
    if (k == ROLLER && q->phase == Boss::ACT && q->laid() && q->drying() < 0 && !q->blow && b->pieceLive && !b->clearT && b->piece.color == q->coat) {      // the wet colour into the gap
        const int to = q->open == 0 ? W - 12 : q->open == 1 ? 12 : q->open == 2 ? W / 2 : W - 12, d = to - (b->px + 24);
        in = d > 16 ? IN_RIGHT : d < -16 ? IN_LEFT : IN_SLAM;
    }
    return in;
}

// Does having a boss there make a visit easier? The same games with it, and with nobody there but the same slow pieces.
struct Sum { int past = 0, lost = 0, beaten = 0, hits = 0, blown = 0, wrong = 0; long took = 0, pieces = 0, n = 0; double high = 0; };
static const char* g_self = "";
static bool g_knows = false;
static bool g_real = false;                             // as the console does it: the next depth waits for whoever is at the boss
// Every sixth game, in a process of its own: boards share the room they work in, so two of them must never run at once.
static void some(int k, u32 games, u32 part) {
    int longest = 0;
    Sum sum;
    auto& [past, lost, beaten, hits, blown, wrong, took, pieces, n, high] = sum;
    for (u32 s = 1 + part; s <= games; s += 6) {
        auto b = fresh(s * 53); Bot bot; bot.start(1 + s % 2, s);
        auto q = std::make_unique<Boss>();
        b->grains = 3600 * 4; b->guard(false);
        const int from = b->level, from_ = b->depth() / 3600 * 3600;
        int held_ = 0;
        do b->tick(0); while (b->pieceLive);
        q->start((BossKind)(k % BOSSES), s); q->visit = true; q->usual = 216 + 17 * ((std::getenv("DEEP") ? std::atoi(std::getenv("DEEP")) : b->level) - 1); q->prepare(*b); b->guard(true); q->begin();
        const int first = b->pieces;
        int i = 0;
        for (; i < 60 * 240 && !b->over && b->level == from && q->phase < Boss::LAST; i++) {
            b->tick(g_knows && k < BOSSES ? knowing(bot, b.get(), q.get()) : bot.think(*b));
            if (b->depth() - from_ >= 3599 && b->level == from) { if (++held_ > longest) longest = held_; } else held_ = 0;
            if (k < BOSSES) { q->tick(*b); if (g_real) b->wait(q->stays(*b)); }
            hits += q->hit; blown += q->blow && q->phase == Boss::ACT && q->t == 1;
            wrong += q->belly < 0;
            high += H - b->topRow(); n++;
        }
        pieces += b->pieces - first;
        if (b->over) lost++; else if (b->level > from) past++, took += i; else beaten += q->phase >= Boss::LAST;
    }
    std::printf("%d %d %d %d %d %d %ld %ld %ld %.0f %d\n", past, lost, beaten, hits, blown, wrong, took, pieces, n, high, longest);
}
static void helpers(int boss, u32 games) {
    static const char* const name[BOSSES + 1] = {"hose", "necks", "tubes", "coil", "lane", "pipes", "roller", "chill", "clock", "nobody"};
    int alone = 0;
    for (int k : {(int)BOSSES, boss}) {
        Sum sum;
        auto& [past, lost, beaten, hits, blown, wrong, took, pieces, n, high] = sum;
        FILE* run[6];
        for (int part = 0; part < 6; part++) { char cmd[600]; std::snprintf(cmd, sizeof cmd, "\"%s\" some %d %u %d", g_self, k, games, part); run[part] = _popen(cmd, "r"); }
        int told = 0;
        for (FILE* one : run) {
            Sum o;
            if (one && std::fscanf(one, "%d %d %d %d %d %d %ld %ld %ld %lf", &o.past, &o.lost, &o.beaten, &o.hits, &o.blown, &o.wrong, &o.took, &o.pieces, &o.n, &o.high) == 10) told++;
            if (one) _pclose(one);
            past += o.past; lost += o.lost; beaten += o.beaten; hits += o.hits; blown += o.blown; wrong += o.wrong; took += o.took; pieces += o.pieces; n += o.n; high += o.high;
        }
        CHECK(told == 6);
        CHECK(wrong == 0);
        std::printf("  %-6s %2d past, %2d repaired, %2d lost of %u; %.0f s and %ld pieces each, sand %.0f high, %d hits, %d times blown\n", name[k], past, beaten, lost, games, past ? took / 60.0 / past : 0, pieces / games, high / n, hits, blown);
        if (k == BOSSES) alone = past; else CHECK(past + beaten <= alone);      // it must be no favour
    }
}

// In an endless swim no boss has to be repaired to get on, none is impossible to repair before it leaves, and none can hold up the next depth for long.
static void swim() {
    static const char* const name[BOSSES] = {"hose", "necks", "tubes", "coil", "lane", "pipes", "roller", "chill", "clock"};
    for (int k = 0; k < BOSSES; k++) for (int knows = 0; knows < 2; knows++) {
        FILE* run[6];
        for (int part = 0; part < 6; part++) { char cmd[600]; std::snprintf(cmd, sizeof cmd, "\"%s\" some %d 96 %d 1%s", g_self, k, part, knows ? " 1" : ""); run[part] = _popen(cmd, "r"); }
        int past = 0, lost = 0, beaten = 0, held = 0;
        for (FILE* one : run) {
            int v[6], h = 0, a, c, d; double e; long x, y, z;
            if (one && std::fscanf(one, "%d %d %d %d %d %d %ld %ld %ld %lf %d", &a, &c, &d, v, v + 1, v + 2, &x, &y, &z, &e, &h) == 11) past += a, lost += c, beaten += d, held = std::max(held, h);
            if (one) _pclose(one);
        }
        std::printf("  %-6s %s: %2d past, %2d repaired, %2d lost of 96; the next depth waited %d s at the most\n", name[k], knows ? "who aims " : "who plays", past, beaten, lost, held / 60);
        CHECK(past + lost + beaten == 96); CHECK(held <= 2700);
        if (knows) CHECK(beaten > 0); else CHECK(past >= 48 && lost <= 36);
    }
}

// WET PAINT: the coat's own colour in the gap takes it away, whichever way the gap lies; left alone it ends up as mixed sand.
// Its coat is touched up in another colour once it has been hurt: then the gap alone is not enough, and a way over the stripe is.
static void touches() {
    int alone = 0, both = 0, rounds = 0;
    for (u32 s = 1; s <= 24; s++) for (int way = 0; way < 2; way++) {
        auto b = fresh(s * 13); auto q = std::make_unique<Boss>();
        q->start(ROLLER, s); q->prepare(*b); q->begin(); q->hits = 1 + s % 2; q->blow = q->turnB = true;
        Rng r; r.s = s * 5 + 1; int patch[10][6]; for (auto& p : patch) for (int& c : p) c = 1 + r.below(4);
        for (int x = 0; x < W; x++) for (int y = H - 60; y < H; y++) b->put(x, y, (u8)(patch[(H - y) / 12][x / 20] | r.below(4) << 3));
        const int was = q->hits; int n = 0; bool seen = false;
        for (int i = 0; i < 60 * 25 && q->hits == was && !(seen && q->phase == Boss::AWAY); i++) {
            u8 in = 0;
            const bool time = q->phase == Boss::ACT && !q->blow && q->t > q->touchAt() + 30 && q->drying() < 0;
            seen |= time;
            if (b->pieceLive && !b->clearT) {
                b->py = std::min(b->py, 20);
                const int gaps = q->open == 3 ? 2 : 1;
                if (time && n < gaps + way) {
                    b->piece = {(u8)(n < gaps ? 1 : 0), (u8)q->coat, 0};
                    b->px = n == gaps ? std::clamp(q->touchX - 24, 0, W - 48) : q->open == 2 ? 36 : n ? -12 : W - 36;
                    in = IN_SLAM; n++;
                }
            }
            b->tick(in); q->tick(*b);
        }
        CHECK(seen && q->second && q->second != q->coat);
        rounds++; (way ? both : alone) += q->hits > was;
    }
    std::printf("  touched up: %d of 24 came off with only the gap closed, %d of 24 with the stripe closed too\n", alone, both);
    CHECK(alone <= 3 && both >= 22);
}
// How far one gets with a boss without thinking: every piece as it comes, slammed at one place. Only measured.
static void spam(BossKind k) {
    static const char* const HOW[4] = {"always the middle", "in front of it", "left, middle, right", "any place"};
    for (int way = 0; way < 4; way++) {
        int won = 0, hits = 0; long ticks = 0;
        for (u32 s = 1; s <= 24; s++) {
            auto b = fresh(s * 31); auto q = std::make_unique<Boss>(); Rng r; r.s = s * 9 + 1;
            q->start(k, s); q->prepare(*b); q->begin();
            int i = 0, n = 0, to = W / 2; bool had = false;
            for (; i < 60 * 180 && !b->over && q->phase < Boss::LAST; i++) {
                if (b->pieceLive && !had) { n++; to = way == 0 ? W / 2 : way == 2 ? 20 + n % 3 * 40 : 12 + r.below(W - 24); }
                had = b->pieceLive;
                if (way == 1) to = k == COIL ? q->blobX : k == TUBES || k == PIPES ? q->mark ? W / 2 : q->x : q->x;
                const int d = std::clamp(to, 24, W - 24) - (b->px + 24);
                b->tick(!b->pieceLive || b->clearT ? 0 : d > 7 ? IN_RIGHT : d < -7 ? IN_LEFT : IN_SLAM); q->tick(*b);
            }
            won += q->phase >= Boss::LAST; hits += q->hits; ticks += i;
        }
        std::printf("  boss %d, %-20s won %2d of 24, %.1f hits, %3ld s\n", k + 1, HOW[way], won, hits / 24., ticks / 24 / 60);
    }
}
static void painter() {
    int cuts = 0;
    int answered = 0, rounds = 0, late = 0; long ticks = 0;
    for (u32 s = 1; s <= 24; s++) for (int lazy = 0; lazy < 2; lazy++) {
        auto b = fresh(s * 17 + lazy); auto q = std::make_unique<Boss>();
        q->start(ROLLER, s); q->prepare(*b); q->begin();
        Rng r; r.s = s * 5 + 1; int patch[10][6]; for (auto& p : patch) for (int& c : p) c = 1 + r.below(4);
        for (int x = 0; x < W; x++) for (int y = H - 60 - (x * (int)(s % 5) / 12); y < H; y++) b->put(x, y, (u8)(patch[(H - y) / 12][x / 20] | r.below(4) << 3));
        int filled = 0, hits = 0, before = 0;
        for (int i = 0; i < 60 * 120 && !b->over && q->phase < Boss::LAST; i++) {
            u8 in = 0;
            const bool time = q->phase == Boss::ACT && q->laid() && q->drying() < 0;
            if (q->phase != Boss::ACT) filled = 0;
            if (q->phase == Boss::ACT && q->t == COMES) { before = 0; for (int c = 1; c < 5; c++) before += count(*b, (u8)c); }
            if (b->pieceLive && !b->clearT) {
                b->py = std::min(b->py, 20);                                        // it waits up there until there is something to do
                if (!lazy && time && q->blow && filled < 3) {                       // a way over the cut, in some other colour
                    b->piece = {(u8)(filled < 2 ? 0 : 1), (u8)(1 + q->coat % 4), 0};
                    b->px = filled == 0 ? 0 : filled == 1 ? 48 : 84;
                    in = IN_SLAM; filled++; cuts += filled == 1;
                } else if (!lazy && time && !q->blow && filled < (q->open == 3 ? 2 : 1)) {
                    b->piece = {1, (u8)q->coat, 0};
                    b->px = q->open == 0 ? W - 36 : q->open == 1 ? -12 : q->open == 2 ? 36 : filled ? -12 : W - 36;
                    in = IN_SLAM; filled++;
                }
            }
            b->tick(in); q->tick(*b);
            for (int e = 0; e < b->nevents; e++) if (b->events[e].type == Ev::Clear && q->phase == Boss::ACT) CHECK(!lazy);
            if (q->hit) hits++;
            if (lazy && q->phase == Boss::ACT && q->t == q->len - 1) {
                int wet = 0, now = 0; for (int c = 0; c < NCELLS; c++) wet += wetness(b->cells()[c]) > 0; for (int c = 1; c < 5; c++) now += count(*b, (u8)c);
                CHECK(wet == 0); CHECK(now == before); late++;
            }
            ticks++;
        }
        if (!lazy) { rounds++; answered += hits; CHECK(hits == 3); }
        q->release(*b); for (int c = 0; c < NCELLS; c++) if (wetness(b->cells()[c])) { CHECK(!"it is dry"); break; }
        CHECK(b->only == 0xFF);
    }
    std::printf("  %d fights, %d hits by filling the gap; %d coats left alone, none of them drained; %d cuts bridged\n", rounds, answered, late, cuts);
    CHECK(cuts >= 24);
    CHECK(late > 20);
}

// Lost property that has been let go gets out, whatever lies under it; and pushing sand aside loses none and keeps its layers.
static void unstuck() {
    int let = 0, worst = 0, dents = 0;
    for (u32 s = 1; s <= 60; s++) {
        auto b = fresh(s * 31); Bot bot; bot.start(1 + s % 3, s);
        auto q = std::make_unique<Boss>(); q->start(LANE, s); q->prepare(*b); q->begin();
        int x[8] = {}, y[8] = {}, still[8] = {};
        for (int i = 0; i < 60 * 120 && !b->over && q->phase < Boss::LAST; i++) {
            b->tick(bot.think(*b)); q->tick(*b);
            dents += q->thud > 0;
            if (b->clearT || b->workT) continue;
            for (int k = 0; k < q->nthings; k++) {
                const Thing& a = q->things[k];
                const bool same = a.freed && a.x == x[a.id] && a.y == y[a.id];
                let += a.freed && !same && !still[a.id];
                still[a.id] = same ? still[a.id] + 1 : 0; x[a.id] = a.x; y[a.id] = a.y;
                worst = std::max(worst, still[a.id]);
            }
        }
    }
    {
        auto b = fresh(3); auto grains = [&] { int n[8] = {}, k = 0; for (int i = 0; i < NCELLS; i++) n[b->cells()[i] & COLOR]++; for (int c = 1; c < 5; c++) k = k * 7 + n[c]; return k; };
        for (int x_ = 0; x_ < W; x_++) for (int r = H - 48; r < H; r++) b->put(x_, r, (u8)(1 + (r / 6 + (x_ < 4)) % 4));
        const int n = grains();
        b->addToy(NET, 4, 60, H - 110);
        for (int i = 0; i < 90; i++) { b->pieceLive = false; b->tick(0); }
        CHECK(grains() == n);
        std::printf("  a power-up lies %d rows deep in level sand\n", b->toys[0].y + TOY + 1 - (H - 48));
        CHECK(b->toys[0].y > H - 48 - TOY + 1 && b->toys[0].y < H - 48 + TOY);      // it left a dent, and did not go under
    }
    std::printf("  let go %d times, the longest wait %d ticks; %d hard landings\n", let, worst, dents);
    CHECK(let > 100 && worst < 120 && dents > 50);
}

// Sand up to the brim: the rope still lets go of what it holds, and what it screws in goes in.
static void brimful() {
    int longest = 0, given = 0, slow = 0;
    for (u32 s = 1; s <= 40; s++) for (int top : {150, 75, 40, 12, 3}) {
        auto b = fresh(s * 13); b->pieceLive = false;
        for (int c = 0; c < W; c++) for (int r = RIM + top; r < H; r++) b->put(c, r, (u8)(1 + ((r - RIM) / 9 + (c < 4)) % 4));
        auto q = std::make_unique<Boss>(); q->start(LANE, s); q->prepare(*b); q->begin(); q->dig = s & 1;
        int wait = 0, led = 0, n = 0;
        for (int i = 0; i < 900; i++) {
            b->tick(0); b->pieceLive = false; b->over = false; q->tick(*b);      // only the rope and the sand
            wait = q->phase == Boss::WARN && q->t > q->len ? wait + 1 : 0; longest = std::max(longest, wait);
            bool any = false;
            for (int k = 0; k < q->nthings; k++) any |= q->things[k].led;
            led = any ? led + 1 : 0; slow = std::max(slow, led);
            n = std::max<int>(n, q->nthings);
        }
        given += n > 0;
    }
    int robbed = 0, went = 0;                                              // with pieces: a thing on the rope is never what ends the game
    for (u32 s = 1; s <= 400; s++) {
        auto b = fresh(s * 7);
        auto q = std::make_unique<Boss>(); q->start(LANE, s); q->prepare(*b); q->begin(); q->dig = true;
        const int brim = RIM + 29 + (int)(s % 20);
        for (int i = 0, since = -1; i < 900 && !b->over && since < 200; i++) {
            if (since < 0 && q->phase == Boss::WARN && q->t == q->len - 2) {      // just before it lets go, the tank is full, and the piece that is out comes down on it
                since = 0; q->plant = true; q->deep = RIM + 90;
                for (int c = 0; c < W; c++) for (int r = RIM; r < H; r++) b->put(c, r, r < brim ? 0 : (u8)(1 + ((r - RIM) / 9 + (c < 4)) % 4));
                if (b->pieceLive) b->px = s & 1 ? 0 : W - 4 * CELL, b->py = RIM - 4 * CELL + 6;
            }
            if (since >= 0) since++;
            bool high = false;
            for (int k = 0; k < q->nthings; k++) high |= q->things[k].led && q->things[k].y < RIM + 5;
            const int before = b->pieces;
            b->tick(since > 0 ? IN_DOWN : 0); q->tick(*b);
            robbed += b->over && high && b->pieces == before;              // no room for the next one, though the sand leaves enough
            went += high;
        }
    }
    std::printf("  %d ticks with something on the rope where pieces come in; it ended %d games\n", went, robbed);
    CHECK(went > 100 && !robbed);
    std::printf("  %d of 200 got something; it waited %d ticks at most, and %d on the rope\n", given, longest, slow);
    CHECK(given == 200 && longest < 30 && slow < 420);
}

// In an endless swim the next depth waits while somebody is at the boss, never for good, and comes at once after that.
static void waits() {
    int beat[BOSSES] = {}, past = 0, brims = 0;
    for (int k = 0; k < BOSSES; k++) for (u32 s = 1; s <= 12; s++) {
        auto b = fresh(s * 53 + k); Bot bot; bot.start(1 + s % 2, s);
        auto q = std::make_unique<Boss>();
        b->grains = 3600 * 4; b->guard(false);
        const int from = b->level;
        do b->tick(0); while (b->pieceLive);
        q->start((BossKind)k, s); q->visit = true; q->prepare(*b); b->guard(true); q->begin();
        int i = 0;
        for (; i < 60 * 300 && !b->over && b->level == from && q->phase < Boss::LAST; i++) {
            b->tick(bot.think(*b)); q->tick(*b);
            const bool brim = b->brim;
            b->wait(q->stays(*b));
            brims += b->brim;
            CHECK(!b->brim || b->depth() == from * 3600 - 1);
            if (brim && !q->stays(*b)) CHECK(b->level == from + 1);
        }
        CHECK(i < 60 * 300);
        beat[k] += q->phase >= Boss::LAST; past += b->level > from;
    }
    std::printf("  repaired of 12: %d %d %d %d %d %d %d; %d got past instead, %d s of waiting\n", beat[0], beat[1], beat[2], beat[3], beat[4], beat[5], beat[6], past, brims / 60);
    CHECK(beat[HOSE] && beat[LANE] && beat[TUBES] && past > 12 && brims);
}

// Three players of clearly different strength, and nothing to be had for playing without a thought.
static void levels() {
    int won[2] = {}; s32 points[3] = {}; long ticks = 0;
    for (int pair = 0; pair < 2; pair++) for (u32 s = 1; s <= 60; s++) {
        auto a = fresh(s * 131, true), b = fresh(s * 131, true);
        auto pa = std::make_unique<Bot>(), pb = std::make_unique<Bot>();
        pa->start(pair + 1, s); pb->start(pair, s + 500);
        for (int i = 0; i < 60 * 600 && !a->over && !b->over; i++) {
            a->tick(pa->think(*a)); b->tick(pb->think(*b));
            Pour p;
            while (a->takeAttack(p)) b->addPour(p);
            while (b->takeAttack(p)) a->addPour(p);
        }
        won[pair] += b->over && !a->over; ticks += a->ticks;
    }
    for (int k = 0; k < 3; k++) for (u32 s = 1; s <= 40; s++) {
        auto b = fresh(s * 77); auto bot = std::make_unique<Bot>(); bot->start(k, s);
        for (int i = 0; i < 60 * 180 && !b->over; i++) b->tick(bot->think(*b));
        points[k] += b->score / 40;
    }
    std::printf("  the middle one beats the easy one %d of 60 times, the hard one the middle one %d; a match lasts %ld s; alone %d, %d, %d points\n", won[0], won[1], ticks / 60 / 120, (int)points[0], (int)points[1], (int)points[2]);
    CHECK(won[0] >= 36 && won[1] >= 34 && won[1] <= 56);
    CHECK(points[1] > points[0] * 2 && points[2] > points[1]);
}
// A chain outlives one piece that lands without a drain, and not a second.
static void chains() {
    for (int idle = 0; idle < 3; idle++) {
        auto b = fresh(5);
        auto fill = [&] { for (int x = 0; x < W; x++) for (int y = H - 16; y < H; y++) b->put(x, y, 1); };
        auto drain = [&] { fill(); const int n = b->clears; for (int i = 0; i < 200 && b->clears == n; i++) b->tick(0); CHECK(b->clears == n + 1); };
        drain();
        CHECK(b->chain == 1);
        for (int k = 0; k < idle; k++) { const int n = b->pieces; for (int i = 0; i < 400 && b->pieces == n; i++) b->tick(b->pieceLive ? IN_SLAM : 0); CHECK(b->pieces == n + 1 && b->clears == 1); }
        CHECK(b->chain == (idle < 2));
        for (int x = 0; x < W; x++) for (int y = 0; y < H; y++) b->put(x, y, 0);
        drain();
        CHECK(b->chain == (idle < 2 ? 2 : 1));
    }
}

// LOST PROPERTY screws a thing into the sand: it ends up well under it, no grain is lost, and draining what is beside it gets it off the rope.
static void buries() {
    int done = 0, under = 0, off = 0;
    for (u32 s = 1; s <= 40; s++) {
        auto b = fresh(s * 7);
        do b->tick(0); while (b->pieceLive);
        for (int x = 0; x < W; x++) for (int y = H - 90; y < H; y++) b->put(x, y, (u8)(1 + (x / 12 + y / 15) % 4));
        auto q = std::make_unique<Boss>();
        q->start(LANE, s); q->prepare(*b); q->begin(); q->dig = true;
        auto grains = [&] { int n = 0; for (int i = 0; i < NCELLS; i++) n += b->cells()[i] && !fixed(b->cells()[i]); return n; };
        const bool cut = s % 4 == 0;
        bool led = false, let = false;
        for (int i = 0; i < 900 && !let && !b->over; i++) {
            b->pieceLive = false;
            b->tick(0);
            const int n = grains();
            q->tick(*b);
            if (!b->clearT) CHECK(grains() == n);
            const bool was = led;
            led |= q->nthings && q->things[0].led && q->things[0].y > H - 84;                 // it is in the sand
            if (cut && led && !was) for (int x = 0; x < W; x++) for (int y = H - 90; y < H - 60; y++) if (!fixed(b->cell(x, y))) b->put(x, y, 1);      // the player joins a colour right where it goes in
            let = q->letGo;
        }
        CHECK(let);
        if (!let || !q->nthings) continue;
        if (cut) { off += q->things[0].freed; continue; }
        done++;
        int over = 0;
        const Thing& a = q->things[0];
        for (int r = a.y - 1; r > a.y - 9; r--) over += b->cell(a.x + thingW(a.kind, a.rot) / 2, r) != 0;
        under += over >= 5;
        CHECK(!a.led && !q->plant && a.y + thingH(a.kind, a.rot) <= H);
    }
    std::printf("  %d of %d end up under the sand; %d of 10 torn off the rope by a drain\n", under, done, off);
    CHECK(done >= 26 && under >= done * 8 / 10 && off >= 6);
}

// A big drain that leaves next to nothing takes that along as well, and says so once. A smaller one, or one that leaves more, does not.
static void bare() {
    struct { int rows, other; bool all; } way[] = {{40, 0, true}, {40, 100, true}, {40, Board::DREGS, true}, {40, Board::DREGS + 1, false}, {10, 100, false}, {10, 0, false}};
    for (const auto& w : way) {
        auto b = fresh(5);
        for (int x = 0; x < W; x++) for (int y = H - w.rows; y < H; y++) b->put(x, y, 1);
        for (int k = 0; k < w.other; k++) b->put(4 + k % 112, H - w.rows - 1 - k / 112, 2 + k % 3);
        int said = 0, left = 0; bool twice = false;
        for (int i = 0; i < 200 && !b->clears; i++) {
            b->tick(0);
            if (b->clearT == 1) { std::vector<u8> seen(W * H); for (int k = 0; k < b->orderN; k++) { twice |= seen[b->order[k]]; seen[b->order[k]] = 1; } }
            for (int e = 0; e < b->nevents; e++) said += b->events[e].type == Ev::Bare;
        }
        for (int i = 0; i < W * H; i++) left += b->cells()[i] != 0;
        CHECK(b->clears == 1 && !twice);
        CHECK(said == w.all);
        CHECK(left == (w.all ? 0 : w.other));
        CHECK(b->grains == w.rows * W + (w.all ? w.other : 0));
    }
}

// The purse, the counters that fill it, and a save that has to outlive every version of itself.
static void purse() {
    using namespace locker;
    Kept k; k.first(0);
    for (int c = 1; c < 5; c++) CHECK(k.sand[c] == 0);
    k.first(1 << 30); CHECK(k.sand[1] == GIFT && k.sand[4] == GIFT && k.on(ALONG) == -1);
    k.first(1600); CHECK(k.sand[2] == 100);
    for (int i = 0; i < THINGS; i++) {                 // with one grain too few, with exactly enough, and once more
        const Cost& c = COST[i];
        CHECK(c.a < 5 && c.b < 5 && (!c.b || c.b != c.a));
        k.first(0);
        if (!c.a) { for (int q = 1; q < 5; q++) k.sand[q] = FULL; CHECK(!k.buy(i) && !k.has(i)); continue; }
        if (!c.much) { CHECK(k.has(i) && !k.buy(i)); continue; }
        k.sand[c.a] = c.much - 1; if (c.b) k.sand[c.b] = c.much;
        Kept before = k;
        CHECK(!k.buy(i) && !std::memcmp(&before, &k, sizeof k));
        if (c.b) { k.sand[c.a] = c.much; k.sand[c.b] = c.much - 1; before = k; CHECK(!k.buy(i) && !std::memcmp(&before, &k, sizeof k)); }
        k.sand[c.a] = c.much; if (c.b) k.sand[c.b] = c.much;
        CHECK(k.buy(i) && k.has(i) && k.sand[c.a] == 0 && (!c.b || k.sand[c.b] == 0));
        k.sand[c.a] = FULL; CHECK(!k.buy(i) && k.sand[c.a] == FULL);
        int n = 0; for (int j = 0; j < THINGS; j++) n += k.has(j) && COST[j].much; CHECK(n == 1);
    }
    CHECK(COST[FIRST[HATS] + 12].much > 0 && FIRST[LINES + 1] - FIRST[LINES] == 11 && FIRST[ROWS] == THINGS);      // the cup is for sale, and there are eleven ropes
    CHECK(!k.buy(-1) && !k.buy(THINGS) && !k.has(-1) && !k.has(THINGS));
    k.first(0); k.get(FIRST[HEAD] + 7); k.on(HEAD) = 7; k.on2[0] = k.on2[1] = 0; k.tidy();      // a save from before there were hats
    CHECK(k.on(VIEWS) == FIRST[VIEWS] && k.on(HEAD) == 7 && k.on(HATS) == -1 && k.on(SUITS) == -1 && k.top() == 7);
    k.get(FIRST[HATS] + 2); k.on(HATS) = (s8)(FIRST[HATS] + 2); k.tidy();
    CHECK(k.on(HEAD) == -1 && k.top() == FIRST[HATS] + 2);
    for (int c = 0; c < 256; c++) for (int h = 0; h < 256; h++) CHECK(crown((u8)c, (u8)h) == (h < 13 + ODD ? 8 + h : c < 8 ? c : -1));      // whatever another console says it wears
    s32 by[5] = {7, 0x7fffffff, -5, 3, 0}; k.first(0); k.earn(by); k.earn(by);
    CHECK(k.on(ALONG) == -1 && k.sand[1] == FULL && k.sand[2] == 0 && k.sand[3] == 6);
    // from before there were twelve hats, sixteen towels or sixteen moves: every single thing is still there, and still worn
    for (int from = 1; from < 4; from++) for (int i = 0; i < (from == 1 ? 61 : from == 2 ? 69 : 79); i++) {
        // where things stood in each older kind of save, and where they stand now
        const int hats = from == 1 && i >= 49 ? i + 4 : i, towels = from == 3 ? i : hats + (hats < 35 ? 0 : hats < 61 ? 8 : 10);
        static const int OLD[ROWS + 1] = {0, 8, 13, 21, 27, 43, 49, 61, 71, 75, 79};
        int row = 0; while (towels >= OLD[row + 1]) row++;
        const int now = towels - OLD[row] + FIRST[row];
        k.first(0); k.ready = (uint8_t)from; k.on(LINES) = from == 3 ? 43 : 35; k.on(VIEWS) = from == 1 ? 57 : from == 2 ? 61 : 71; k.on(ALONG) = from == 1 ? 0 : -1;
        if (i < 64) k.have[i >> 3] |= (u8)(1 << (i & 7)); else k.seen[0] = 1 << (i - 64);
        if (row != MOVES) k.on(row) = (s8)i;
        k.key[0] = 14; k.key[1] = 13; k.key[2] = 15; k.key[3] = 18;      // two of them the other way round: that is kept as well
        k.tidy();
        CHECK(k.key[0] == FIRST[MOVES] + 1 && k.key[1] == FIRST[MOVES] && k.key[3] == FIRST[MOVES] + 5);
        CHECK(k.ready == 7 && k.has(now) && now >= FIRST[row] && now < FIRST[row + 1]);
        for (int q = 0; q < ROWS; q++) if (q != MOVES) CHECK(k.on(q) == (q == row ? now : q == LINES || q == VIEWS ? FIRST[q] : -1));
        for (int j = 0; j < THINGS; j++) CHECK(k.bit(j) == (j == now));
        Kept same = k; k.tidy(); CHECK(!std::memcmp(&same, &k, sizeof k));
    }
    for (int from = 1; from < 4; from++) {            // and all of them at once
        const int n = from == 1 ? 61 : from == 2 ? 69 : 79; k.first(0); k.ready = (uint8_t)from;
        for (int i = 0; i < n; i++) if (i < 64) k.have[i >> 3] |= (u8)(1 << (i & 7)); else k.seen[0] = (s32)((u32)k.seen[0] | 1u << (i - 64));
        k.tidy(); int got = 0; for (int j = 0; j < THINGS; j++) got += k.bit(j);
        CHECK(got == n); for (int j = 23; j < 31; j++) CHECK(!k.bit(j)); for (int j : {13, 14, 37, 54, 61, 65, 78, 89, 90, 95, 96, 97, 102, 105, 106, 107, 108}) CHECK(!k.bit(j));
    }
    for (int from = 4; from < 7; from++) for (int i = 0; i < (from < 6 ? 95 + from : 102); i++) {      // and from before the seventh room, the disguise and the drain snake, or the foam cup
        static const int WERE[3][ROWS + 1] = {{0, 8, 14, 30, 37, 54, 60, 72, 84, 90, 99}, {0, 8, 14, 30, 37, 54, 60, 72, 84, 91, 100}, {0, 8, 15, 31, 38, 55, 61, 73, 85, 92, 102}}; const int (&OLD)[ROWS + 1] = WERE[from - 4];
        int row = 0; while (i >= OLD[row + 1]) row++;
        const int now = i - OLD[row] + FIRST[row];
        k.first(0); k.ready = (u8)from; if (from < 6) for (int q = 0; q < 4; q++) k.key[q]--; k.on(LINES) = (s8)OLD[LINES]; k.on(VIEWS) = (s8)OLD[VIEWS]; k.get(i); if (row != MOVES) k.on(row) = (s8)i;
        k.tidy();
        CHECK(k.ready == 7 && k.has(now)); for (int j = 0; j < THINGS; j++) CHECK(k.bit(j) == (j == now));
        if (row != MOVES) CHECK(k.on(row) == now); CHECK(k.key[0] == FIRST[MOVES]);
    }
    Rng r; r.s = 77;
    for (int n = 0; n < 20000; n++) {                  // any rubbish comes out usable
        for (size_t i = 0; i < sizeof k; i++) ((u8*)&k)[i] = (u8)r.next();
        k.tidy();
        for (int q = 0; q < ROWS; q++) CHECK(k.on(q) == -1 ? q != LINES && q != VIEWS : k.on(q) >= FIRST[q] && k.on(q) < FIRST[q + 1] && k.has(k.on(q)));
        for (int q = 0; q < 4; q++) { CHECK(k.key[q] >= FIRST[MOVES] && k.key[q] < FIRST[MOVES + 1]); for (int j = 0; j < q; j++) CHECK(k.key[q] != k.key[j]); }
        for (int q = 0; q < ROWS; q++) CHECK(known(q, k.worn(q)) == (k.on(q) < 0 ? -1 : k.on(q) - FIRST[q]));
        CHECK(k.odd >= 0 && k.odd <= ODD && (!k.odd || (k.found >> (k.odd - 1) & 1 && k.on(HATS) < 0 && k.on(HEAD) < 0 && k.hatWorn() == 11 + k.odd)));
        CHECK(k.on(HATS) < 0 || k.on(HEAD) < 0);       // never a cap under a hat
    }
    for (int q = 0; q < ROWS; q++) for (int w = 0; w < 256; w++) CHECK(known(q, (u8)w) == (w < FIRST[q + 1] - FIRST[q] ? w : -1));
    // what is counted by colour is all that was drained, also by plugs, nets and in fights
    for (u32 s = 1; s <= 24; s++) {
        auto b = fresh(s * 71, s & 1); Bot bot; bot.start(s % 3, s);
        for (int i = 0; i < 9000 && !b->over; i++) b->tick(bot.think(*b));
        CHECK(b->by[1] + b->by[2] + b->by[3] + b->by[4] == b->grains && b->by[0] == 0);
    }
}
// The first swim: whoever does as shown gets through, and so does whoever hits every button at once.
// What how to play shows really happens: nothing drains before the piece is down, and then it does.
static void shows_() {
    using namespace shows;
    static Board b;
    for (int k = 0; k < 4; k++) for (int slam = 40; slam < 120; slam += 7) {
        b.start(3, false); b.tick(0);
        if (k) toy(b, k); else gap(b, false);
        int clears = 0, landed = 0, big = 0; bool won = false;
        for (int t = 0; t < 260; t++) {
            b.tick(t == slam ? IN_SLAM : 0);
            for (int i = 0; i < b.nevents; i++) { const Event& e = b.events[i]; if (e.type == Ev::Slam && !landed) landed = t; if (e.type == Ev::Clear) { CHECK(landed); clears++; big = std::max(big, (int)e.a); } if (e.type == Ev::ToyWon) won = true; }
        }
        CHECK(clears >= 1 && big > BUCKET && won == (k > 0));
    }
    FILE* f = std::fopen("romfs/chain.bin", "rb");
    CHECK(f);
    if (!f) return;
    static u8 file[16384]; const size_t n = std::fread(file, 1, sizeof file, f); std::fclose(f);
    Moment m;
    for (size_t cut = 0; cut < n; cut += 37) CHECK(!m.open(file, cut));
    CHECK(m.open(file, n));
    b.start(3, false); b.tick(0);
    CHECK(b.load(m.snap, m.n));
    int colour[4] = {}, clears = 0, landed = 0;
    for (int t = 0; t < 200; t++) { b.tick(m.at(t)); for (int i = 0; i < b.nevents; i++) { if (b.events[i].type == Ev::Slam && !landed) landed = t; if (b.events[i].type == Ev::Clear) { CHECK(landed); if (clears < 4) colour[clears] = b.clearColor; clears++; } } }
    CHECK(clears == 3 && b.chain == 3 && colour[0] == 1 && colour[1] == 2 && colour[2] == 3);
}
// Whatever is changed in the controls menu, every job keeps a button, and nothing else moves than what was asked for.
static void buttons() {
    using namespace keys;
    Kept k; k.first(); CHECK(k.usual());
    CHECK(k.play(BIT[A]) == IN_CW && k.play(BIT[Y]) == IN_CCW && k.play(BIT[L] | BIT[UP]) == (IN_HOLD | IN_SLAM) && k.play(1u << 7 | 1u << 3) == 0);
    CHECK(k.of(DROP, false) == UP && k.of(keys::HOLD, true) == L);
    CHECK(k.give(UP, keys::HOLD, false) == L && k.job[L] == DROP && k.job[R] == keys::HOLD && k.job[UP] == keys::HOLD);      // the last button of a job: one comes back for it
    CHECK(k.give(UP, keys::HOLD, false) == -1 && !k.usual());
    CHECK(k.menu(1) == 1); k.swap = 1; CHECK(k.menu(1) == 2 && k.menu(2) == 1 && k.menu(3) == 3 && k.menu(BIT[X] | 1) == (BIT[X] | 2));
    for (u32 v = 0; v < 4096; v++) CHECK(k.menu(k.menu(v)) == v);
    Rng r; r.s = 5;
    for (int isNew = 0; isNew < 2; isNew++) { k.first(); for (int n = 0; n < 20000; n++) {
        const Kept was = k; const int b = (int)r.below(there(isNew)), j = (int)r.below(JOBS), other = k.give(b, j, isNew);
        CHECK(k.job[b] == j); int moved = 0;
        for (int i = 0; i < BUTTONS; i++) moved += k.job[i] != was.job[i];
        CHECK(moved == (was.job[b] == j ? 0 : other < 0 ? 1 : 2));
        for (int q = 0; q < JOBS; q++) CHECK(k.of(q, isNew) >= 0);
        const Kept same = k; k.tidy(isNew); CHECK(!std::memcmp(&same, &k, sizeof k));
    } }
    k.first(); k.give(UP, keys::HOLD, true); k.job[ZL] = DROP; k.job[L] = keys::HOLD; for (int i = 0; i < ZL; i++) if (k.job[i] == DROP) k.job[i] = keys::HOLD;      // only ZL drops: no good on an old console
    { Kept o = k; o.tidy(true); CHECK(!o.usual()); o = k; o.tidy(false); CHECK(o.usual()); }
    std::memset(&k, 0, sizeof k); k.tidy(true); CHECK(k.usual());
    std::memset(&k, 0xFF, sizeof k); k.tidy(false); CHECK(k.usual());
}
static void lessons() {
    static Board b;
    {   // MOVE: a slam is not let through; held down it goes, let go it hangs
        Lessons l; b.start(5, false); l.start(b, Lessons::MOVE);
        for (int n = 0; n < 2000 && !(l.stage == Lessons::ASK && l.wants(b) == IN_DOWN); n++) b.tick(l.step(b, l.stage == Lessons::ASK && n % 12 == 0 ? l.wants(b) : 0));
        for (int n = 0; n < 30; n++) b.tick(l.step(b, 0));
        CHECK(l.wants(b) == IN_DOWN && !(l.step(b, IN_SLAM) & IN_SLAM) && l.no);
        const int y0 = b.py; for (int n = 0; n < 10; n++) b.tick(l.step(b, IN_DOWN));
        const int y1 = b.py; for (int n = 0; n < 60; n++) b.tick(l.step(b, 0));
        CHECK(y1 > y0 + 20 && b.py == y1 && b.pieceLive && b.px == l.goalX(b));
    }
    for (int way = 0; way < 2; way++) for (int off = -6; off <= 6; off++) {          // TURN: standing it never bridges the gap, wherever it comes down; lying it does
        Lessons l; b.start(5, false); l.start(b, Lessons::TURN);
        for (int n = 0; n < 2000 && l.stage != Lessons::ASK; n++) b.tick(l.step(b, 0));
        CHECK(l.stage == Lessons::ASK && l.wants(b) == IN_CW && !(l.step(b, IN_SLAM) & IN_SLAM));
        if (way) b.tick(IN_CW);
        CHECK((b.piece.rot & 1) == !way);
        int lo = 4, hi = 0; for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (b.piece.at(r, c)) lo = std::min(lo, c), hi = std::max(hi, c);
        b.px = (s16)(60 + off - (lo + hi + 1) * CELL / 2);
        const int was = b.clears;
        b.tick(IN_SLAM); for (int n = 0; n < 500; n++) b.tick(0);
        if (!way) CHECK(b.clears == was); else if (std::abs(off) < 4) CHECK(b.clears > was);
    }
    for (int run = 0; run < 400; run++) {
        Rng r; r.s = 77 + run;
        Lessons l;
        b.start(3 + run, false);
        for (int k = 0; k < Lessons::COUNT; k++) {
            const s32 was = b.grains;
            l.start(b, k, k == Lessons::MOVE && run % 4 < 2);
            int n = 0, chain = 0, presses = 0; bool down = false;
            for (; l.stage != Lessons::DONE && n < 20000; n++) {
                u8 in = 0;
                if (run == 0) { if (l.stage == Lessons::ASK && l.t % 12 == 0 && !down) in = l.wants(b), presses++, down = in == IN_DOWN; if (down) in = IN_DOWN; if (l.stage != Lessons::ASK) down = false; }
                else if (run % 2) in = r.below(3) ? 0 : (u8)r.next();
                else in = r.below(4) ? 0 : (u8)(1 << r.below(8));
                if (l.stage == Lessons::RAIN) CHECK(!b.pieceLive && !b.clearT);          // nothing drains before you have done anything
                b.tick(l.step(b, in));
                for (int i = 0; i < b.nevents; i++) if (b.events[i].type == Ev::Clear) chain = std::max<int>(chain, b.events[i].b);
                CHECK(!b.over);
            }
            CHECK(l.stage == Lessons::DONE && b.topRow() == H && b.grains > was);
            CHECK(chain == (k == Lessons::CHAIN ? 3 : 1));
            if (run == 0) CHECK(n < 460 && presses < 8 && l.t == 0);
        }
    }
}
static void grows() {
    constexpr u32 MAGIC = 0x53444E31;
    u8 file[512]; Rng r; r.s = 9;
    auto write = [&](size_t n) { for (size_t i = 0; i < n; i++) file[i] = (u8)r.next(); u32 z = (u32)n; std::memcpy(file, &MAGIC, 4); std::memcpy(file + 4, &z, 4); z = saved::sum(file, n - 4); std::memcpy(file + n - 4, &z, 4); };
    for (size_t was = 12; was <= 400; was += 4) for (size_t now : {200u, 260u, 264u, 328u}) {      // every size a save ever had or will have
        write(was);
        u8 into[328]; std::memset(into, 0xAB, sizeof into);
        CHECK(saved::unpack(file, was, MAGIC, into, now));
        const size_t both = std::min(was, now) - 4;
        u32 z; std::memcpy(&z, into + 4, 4);
        CHECK(z == now && !std::memcmp(into, file, 4) && !std::memcmp(into + 8, file + 8, both - 8));
        for (size_t i = both; i < sizeof into; i++) CHECK(into[i] == 0xAB);
    }
    for (size_t size : {200u, 260u, 264u}) {                 // cut off anywhere, or one bit wrong anywhere: refused, and nothing touched
        write(size);
        u8 into[264], same[264]; std::memset(into, 0x5C, sizeof into); std::memcpy(same, into, sizeof same);
        for (size_t n = 0; n < size; n++) CHECK(!saved::unpack(file, n, MAGIC, into, 264));
        for (size_t i = 0; i < size * 8; i++) { file[i / 8] ^= 1 << (i & 7); CHECK(!saved::unpack(file, size, MAGIC, into, 264)); file[i / 8] ^= 1 << (i & 7); }
        CHECK(!std::memcmp(into, same, sizeof same));
        CHECK(saved::unpack(file, size, MAGIC, into, 264));
    }
}

// Badges and the training plan: what every day asks for, what is paid and when, and that nothing is ever paid twice.
// The note about the newest version comes from a server: whatever it says, it is taken as a whole or not at all.
static void frames() {
    using namespace websocket;
    std::vector<u8> d(3000), f(3000 + EXTRA), g;
    for (size_t k = 0; k < d.size(); k++) d[k] = (u8)(k * 7);
    for (size_t n : {0u, 1u, 125u, 126u, 127u, 255u, 256u, 3000u}) {
        const size_t w = wrap(f.data(), BYTES, d.data(), n, 0xA1B2C3D4);
        CHECK(w <= n + EXTRA && f[0] == 0x82 && f[1] & 0x80);
        const size_t h = n < 126 ? 2 : 4; CHECK((n < 126 ? f[1] & 127u : (unsigned)(f[2] << 8 | f[3])) == n);
        bool same = true; for (size_t k = 0; k < n; k++) same &= (f[h + 4 + k] ^ f[h + (k & 3)]) == d[k];
        CHECK(same);
        Frame o; CHECK(unwrap(f.data(), w, 4000, o) == -1);              // a server never masks
        g.assign(f.begin(), f.begin() + h); g[1] &= 127; g.insert(g.end(), d.begin(), d.begin() + n);
        CHECK(unwrap(g.data(), g.size(), 4000, o) == (int)g.size() && o.op == BYTES && o.size == n && (!n || !std::memcmp(o.data, d.data(), n)));
        for (size_t k = 0; k < g.size(); k += 1 + k / 9) CHECK(unwrap(g.data(), k, 4000, o) == 0);
        if (n) CHECK(unwrap(g.data(), g.size(), n - 1, o) == -1);
    }
    Frame o; const u8 huge[10] = {0x82, 127}, odd[2] = {0xC2, 0}, bye[4] = {0x88, 2, 3, 232}; CHECK(unwrap(huge, 10, 4000, o) == -1 && unwrap(odd, 2, 4000, o) == -1 && unwrap(bye, 4, 4000, o) == 4 && o.op == CLOSE);
    u32 seed = 3; for (int n = 0; n < 100000; n++) { u8 r[64]; for (u8& b : r) { seed = seed * 1664525 + 1013904223; b = (u8)(seed >> 24); } const int k = unwrap(r, 64, 4000, o); CHECK(k <= 64 && (k <= 0 || o.data + o.size == r + k)); }
}
static void notes() {
    using namespace release;
    const std::string sha(64, 'a'), good = "sandtris release 2\nversion 1.2.10\ncia 35853248 " + sha + " https://example.com/a.cia\n3dsx 1234 " + std::string(64, 'b') + " https://example.com/a.3dsx\n";
    auto ok = [](const std::string& s) { Release r; return read(s.data(), s.size(), r); };
    auto with = [&](const char* a, const char* b) { std::string s = good; const size_t at = s.find(a); CHECK(at != std::string::npos); return s.replace(at, std::strlen(a), b); };
    Release r; CHECK(read(good.data(), good.size(), r) && r.v.a == 1 && r.v.b == 2 && r.v.c == 10 && r.cia.size == 35853248 && r.dsx.size == 1234 && r.cia.sha[31] == 0xaa && r.dsx.sha[0] == 0xbb && !std::strcmp(r.cia.url, "https://example.com/a.cia") && !std::strcmp(r.dsx.url, "https://example.com/a.3dsx"));
    CHECK(ok(with("sandtris release 2\n", "sandtris release 2\nlater something new\n\n")));
    { Release q; const std::string s = good + "note two new rooms\nnote B\n"; CHECK(read(s.data(), s.size(), q) && q.notes == 2 && !std::strcmp(q.note[0], "TWO NEW ROOMS") && !std::strcmp(q.note[1], "B")); CHECK(!ok(s + "note c\nnote d\n") && !ok(good + "note \n") && !ok(good + "note \x7f\n") && !ok(good + "note " + std::string(29, 'a') + "\n") && ok(good + "note " + std::string(28, 'a') + "\n")); }
    { std::string s; for (char c : good) { if (c == '\n') s += '\r'; s += c; } CHECK(ok(s)); }
    for (auto [a, b] : {std::pair{"release 2", "release 1"}, {"1.2.10", "1.2"}, {"1.2.10", "1.2.10x"}, {"1.2.10", "01.2.1"}, {"1.2.10", "1.2.100"}, {"1.2.10", "-1.2.1"}, {"35853248", "0"}, {"35853248", "999999999999"}, {"35853248", "12 "}, {"35853248 ", ""},
        {"aaaa", "aaa"}, {"aaaa", "AAAA"}, {"aaaa", "aaaaa"}, {"https", "http"}, {"example.com/a.cia", "me@example.com"}, {" https://example.com/a.cia\n", "\n"}, {"3dsx", "cia"}, {"3dsx", "4dsx"}}) CHECK(!ok(with(a, b)));
    CHECK(!ok(with("example.com/a.cia", ("e.com/" + std::string(230, 'a')).c_str())) && !ok(with("example.com/a.cia", ("e.com/" + std::string(400, 'a')).c_str())));
    for (size_t n = 0; n < good.size(); n++) { Release q; q.cia.size = 7; const bool y = read(good.data(), n, q); CHECK(!y && q.cia.size == 7); }      // cut off anywhere
    u32 seed = 5; for (int n = 0; n < 200000; n++) { std::string s = good; for (int k = 0; k < 3; k++) { seed = seed * 1664525 + 1013904223; s[seed % s.size()] = (char)(seed >> 24); } Release q; if (read(s.data(), s.size(), q)) CHECK(q.cia.size && q.cia.size <= MOST && std::strlen(q.cia.url) < 200 && !std::strncmp(q.cia.url, "https://", 8)); }
    // the checksum against known ones, whole and in pieces
    auto hash = [](const std::string& s, size_t piece) { Sha256 h; for (size_t k = 0; k < s.size(); k += piece) h.add(s.data() + k, std::min(piece, s.size() - k)); uint8_t o[32]; h.end(o); std::string t; char c[3]; for (uint8_t b : o) { std::snprintf(c, sizeof c, "%02x", b); t += c; } return t; };
    CHECK(hash("", 1) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" && hash("abc", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    for (size_t k : {1u, 7u, 63u, 64u, 65u, 1000000u}) CHECK(hash(std::string(1000000, 'a'), k) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    // the signature: this note is good, and with anything changed, moved, cut off or added it is not
    const std::string note(SAMPLE_NOTE);
    auto mine = [](const std::string& s) { size_t n = s.size(); return genuine(s.data(), n, SAMPLE_KEY); };
    { size_t n = note.size(); Release q; CHECK(genuine(note.data(), n, SAMPLE_KEY) && n == note.rfind("sign ") && read(note.data(), n, q) && q.v.c == 10 && q.cia.size == 1000 && q.notes == 2); }
    { size_t n = note.size(); CHECK(!genuine(note.data(), n, OURS) && n == note.size()); }
    for (size_t k = 0; k < note.size() - 1; k += k < note.rfind("sign ") ? 1 : 5) { std::string s = note; s[k] ^= 1; CHECK(!mine(s)); }
    for (size_t k = 0; k < note.size(); k += 3) CHECK(!mine(note.substr(0, k)) && !mine(note.substr(k + 1)));
    CHECK(!mine(note + "note more\n") && !mine(note + note) && !mine("note x\n" + note) && !mine(std::string(5000, '\n')) && !mine(note.substr(0, note.rfind("sign ")) + "sign " + std::string(512, '0') + "\n") && !mine(note.substr(0, note.rfind("sign ")) + "sign " + std::string(512, 'f') + "\n"));
    auto v = [](const char* s) { Version q; CHECK(version(s, q)); return q; };
    CHECK(order(v("1.0.1"), v("1.0.0")) > 0 && order(v("1.0.10"), v("1.0.9")) > 0 && order(v("2.0.0"), v("1.99.99")) > 0 && order(v("1.0.0"), v("1.0.0")) == 0 && order(v("0.9.9"), v("1.0.0")) < 0);
}
static void clubs() {
    using namespace club;
    for (int p = 0; p < PARTS; p++) {                  // sixty years of days
        const int n = FIRSTOF[p + 1] - FIRSTOF[p];
        int seen[TASKS] = {};
        for (u32 d = 40000; d < 62000; d++) {
            const int t = taskOf(d, p);
            CHECK(t >= FIRSTOF[p] && t < FIRSTOF[p + 1] && t != taskOf(d + 1, p) && t == taskOf(d, p));
            seen[t]++;
        }
        for (int i = FIRSTOF[p]; i < FIRSTOF[p + 1]; i++) CHECK(std::abs(seen[i] - 22000 / n) < 3);
        for (u32 d = 40000 / n * n; d < 40000 / n * n + n * 400u; d += n) { int had = 0; for (int i = 0; i < n; i++) had |= 1 << (taskOf(d + i, p) - FIRSTOF[p]); CHECK(had == (1 << n) - 1); }
    }
    int color[5] = {}; for (u32 d = 40000; d < 44000; d++) color[colorOf(d)]++;
    for (int c = 1; c < 5; c++) CHECK(color[c] > 800);
    Known none = {};
    auto empty = [] { Kept k; std::memset(&k, 0, sizeof k); return k; };
    // every secret comes only from what it is for, once, with its hat on; and the count of badges does not tell
    for (int q = 0; q < 14; q++) {
        Kept k = empty(); locker::Kept purse; purse.first(0); purse.get(3); purse.on(locker::HEAD) = 3;
        Game g; g.start(q < 6 ? ENDLESS : VERSUS); g.ended = true; g.tipped = 1;
        int want = -1;
        switch (q) {
        case 0: g.pieces = 25; want = DRYRUN; break;
        case 1: g.pieces = 24; break;
        case 2: g.pieces = 40; g.clears = 1; break;
        case 3: g.clears = 3; g.by[2] = 900; want = ONECOLOR; break;
        case 4: g.clears = 3; g.by[2] = 900; g.by[3] = 1; break;
        case 5: g.pieces = 40; g.ended = false; break;                              // left, not lost
        case 6: g.won = true; g.tipped = 3; want = THREE; break;
        case 7: g.tipped = 3; break;
        case 8: g.won = true; g.tipped = 2; break;
        case 9: g.pieces = 40; break;
        case 10: g.clears = 2; g.by[1] = 900; break;
        case 11: g.clears = 5; g.by[1] = 900; want = ONECOLOR; break;
        case 12: g.kind = ENDLESS; g.level = 100; want = AROUND; break;
        case 13: g.kind = ENDLESS; g.level = 99; break;
        }
        const int badges = k.count();
        Report r = settle(k, purse, g, none);
        int found = 0; for (int i = 0; i < r.count; i++) found += r.n[i].what == News::SECRET;
        CHECK(k.secrets() == (want < 0 ? 0u : 1u << want) && found == (want >= 0) && k.count() >= badges && k.count() <= BADGES);
        CHECK(purse.odd == want + 1 && purse.found == k.secrets() && (want < 0 ? purse.on(locker::HEAD) == 3 : purse.on(locker::HEAD) == -1 && purse.hatWorn() == 12 + want));
        const auto before = purse; k.tidy(); purse.tidy(); CHECK(!std::memcmp(&before, &purse, sizeof purse));
        Report again; CHECK(want < 0 || (!k.find(want, purse, again) && !again.count));
        if (want >= 0) { CHECK(purse.put(want) && !purse.odd && !purse.put((want + 1) % SECRETS) && !purse.put(-1) && !purse.put(SECRETS)); }
    }
    // every badge, one at a time, and none that was not earned
    for (int b = 0; b < BADGES; b++) {
        Kept k = empty(); locker::Kept purse; purse.first(0);
        Game g; g.start(ENDLESS); Known w = none;
        uint64_t also = 0;                                  // what comes along with it
        switch (b) {
        case DROP: g.clears = 1; break;
        case BATHTUB: w.drained = 500000; also = 1 << DROP; break;
        case WHOLEPOOL: w.drained = 3000000; also = 1 << DROP | 1 << BATHTUB; break;
        case SEABED: w.drained = 10000000; also = 1 << DROP | 1 << BATHTUB | 1 << WHOLEPOOL; break;
        case SPLOSH: g.biggest = 8000; also = 1 << FLUSH; break;
        case TRENCH: g.level = 35; g.holds = 1; also = 1 << DEEPEND | 1 << NIGHT; break;
        case PRESSURE: g.level = 50; g.holds = 1; also = 1ull << DEEPEND | 1ull << NIGHT | 1ull << TRENCH; break;
        case BAREHANDS: g.level = 20; also = 1 << DEEPEND | 1 << NIGHT | 1 << POCKETS; break;
        case TIDE: g.chain = 7; also = 1 << RIPPLE | 1 << WAVE; break;
        case UNTOUCHED: g.kind = VERSUS; g.won = true; g.skill = 2; also = 1 << BONEDRY | 1 << BEAT2; break;
        case TENTANKS: w.solved = 10; w.puzzles = 11; break;
        case CLEARWATER: w.solved = w.puzzles = 9; break;                          // however many there are
        case OPENING: w.fixed = (1 << sand::BOSSES) - 1; for (int i = 0; i < sand::BOSSES; i++) also |= 1ull << (i < 6 ? FIX0 + i : FIX6 + i - 6); break;
        case HANDY: g.fixed = 0x111; g.holds = 1; break;
        case REGULAR: k.days = 10; break;
        case EGGTIMER: g.kind = TIMED; g.by[2] = 45000; g.by[4] = 15000; also = 1 << DROP; break;
        case FIX6: case FIX7: case FIX8: w.fixed = 1 << (b - FIX6 + 6); break;
        case FLUSH: g.biggest = 5000; break;
        case DEEPEND: g.level = 10; g.holds = 1; break;
        case NIGHT: g.level = 20; g.holds = 1; also = 1 << DEEPEND; break;
        case RIPPLE: g.chain = 4; break;
        case WAVE: g.chain = 5; also = 1 << RIPPLE; break;
        case GASP: g.gasp = true; break;
        case SPOTLESS: g.bare = true; break;
        case POCKETS: g.level = 8; break;
        case TOOLBOX: g.tools = 14; break;
        case BONEDRY: g.kind = VERSUS; g.won = true; break;
        case NOTHANKS: g.kind = VERSUS; g.refused = 3; break;
        case SHARED: g.kind = VERSUS; g.person = g.ended = true; break;
        default: if (b >= BEAT0) { g.kind = VERSUS; g.won = true; g.skill = b - BEAT0; g.tipped = 1; } else w.fixed = 1 << (b - FIX0);
        }
        Report r = settle(k, purse, g, w);
        const uint64_t all = k.badges | (uint64_t)k.more << OLD; const int prize = prizeOf(b);
        CHECK(all == ((1ull << b) | also) && k.fresh == k.badges && k.moreFresh == k.more && r.count == k.count() + (prize >= 0) + (b == PRESSURE));
        for (const Prize& p : PRIZE) CHECK(purse.has(p.thing) == (p.thing == prize || (b == PRESSURE && p.badge == TRENCH)));      // whoever is down there came past the trench
        r = settle(k, purse, g, w); CHECK(r.count == 0);
        for (int c = 1; c < 5; c++) CHECK(purse.sand[c] == 0);
    }
    { Kept k = empty(); locker::Kept purse; purse.first(0); Game g; g.start(ENDLESS); g.level = 2; g.tools = 6; g.biggest = 2999; g.chain = 2; Report r = settle(k, purse, g, {99999 * 0, 2, 2999, 9, 0}); CHECK(!k.badges && !k.more && !r.count && !purse.has(WINCAP)); }
    { Kept k = empty(); locker::Kept purse; purse.first(0); Game g; Report r = settle(k, purse, g, {3000000, 5, 5000, 10, 511}); CHECK(purse.has(WINCAP) && purse.has(FIXTOWEL) && k.count() == 16 && r.count == 18); }
    for (int miss = 0; miss < sand::BOSSES; miss++) { Kept k = empty(); locker::Kept purse; purse.first(0); Game g; settle(k, purse, g, {0, 0, 0, 0, 511 & ~(1 << miss)}); CHECK(!purse.has(FIXTOWEL)); }      // eight of nine are not all
    // the list of puzzles grows: a badge that is sewn on stays, and there is more to do; whoever has not got it yet needs the new ones too
    { Kept k = empty(), late = empty(); locker::Kept purse; purse.first(0); Game g; int now, of;
      settle(k, purse, g, {0, 0, 0, 0, 0, 16, 16}); CHECK(k.has(CLEARWATER) && k.has(TENTANKS) && purse.has(prizeOf(CLEARWATER)));
      settle(k, purse, g, {0, 0, 0, 0, 0, 16, 20}); CHECK(k.has(CLEARWATER)); toward(CLEARWATER, {0, 0, 0, 0, 0, 16, 20}, 0, now, of); CHECK(now == 16 && of == 20);
      settle(late, purse, g, {0, 0, 0, 0, 0, 19, 20}); CHECK(!late.has(CLEARWATER) && late.has(TENTANKS)); settle(late, purse, g, {0, 0, 0, 0, 0, 20, 20}); CHECK(late.has(CLEARWATER));
      late = empty(); settle(late, purse, g, {0, 0, 0, 0, 0, 9, 20}); CHECK(!late.count()); settle(late, purse, g, {0, 0, 0, 0, 0, 0, 0}); CHECK(!late.count()); }
    // the hard ones, missed by one
    for (int q = 0; q < 10; q++) {
        Kept k = empty(); locker::Kept purse; purse.first(0); Game g; g.start(ENDLESS); g.holds = 1; Known w = none;
        switch (q) {
        case 0: g.level = 34; break;
        case 1: g.level = 19; g.holds = 0; break;
        case 2: g.level = 20; break;
        case 3: g.chain = 6; break;
        case 4: g.biggest = 7999; break;
        case 5: g.kind = VERSUS; g.won = true; g.skill = 2; g.tipped = 1; break;
        case 6: g.kind = VERSUS; g.won = true; g.skill = 1; break;
        case 7: w.drained = 9999999; break;
        case 8: g.fixed = 3; k.days = 9; break;
        case 9: g.kind = TIMED; g.by[1] = 59999; break;
        }
        settle(k, purse, g, w);
        CHECK(!k.more);
        for (const Prize& p : PRIZE) CHECK(!purse.has(p.thing));
    }
    // three weeks of plans: each part pays once, the tenth finished day fills the card
    {
        Kept k = empty(); locker::Kept purse; purse.first(0);
        long long owed = 0; Known w = none;
        for (int d = 0; d < 21; d++) {
            CHECK(k.today(50000 + d) && !k.today(50000 + d));
            for (int n = 0; n < 6; n++) {
                Game g; g.start(VERSUS); g.ended = g.won = true; g.level = 20; g.clears = 50; g.holds = 20; g.pieces = 100; g.chain = 4; g.toys = 4; g.biggest = 5000; g.hits = 4; g.skill = 0; g.tipped = 1;
                for (int c = 1; c < 5; c++) g.by[c] = 16000;
                const bool was = k.finished();
                Report r = settle(k, purse, g, w);
                int cards = 0; for (int i = 0; i < r.count; i++) { if (r.n[i].what == News::TASK) owed += PAYS[r.n[i].which]; if (r.n[i].what == News::CARD) cards++, owed += 4 * CARD; }
                CHECK(cards == (!was && k.finished() && k.days % HOLES == 0));
                if (was) CHECK(r.count == 0);
            }
            CHECK(k.finished() && k.days == d + 1);
            long long got = 0; for (int c = 1; c < 5; c++) got += purse.sand[c];
            CHECK(got == owed);
        }
        CHECK(k.cards == 2 && k.holes == 1);
        CHECK(k.today(50003) && !k.finished() && k.holes == 1 && k.days == 21);      // the clock set back: a new plan, nothing lost
    }
    // every task: just short of it pays nothing, and just enough pays
    for (int want = 0; want < TASKS; want++) for (int more = 0; more < 2; more++) {
        Kept k = empty(); locker::Kept purse; purse.first(0);
        const int part = want < FIRSTOF[1] ? 0 : want < FIRSTOF[2] ? 1 : 2;
        u32 day = 50000; while (taskOf(day, part) != want) day++;
        k.today(day);
        auto play = [&](bool all) {
            Game g; g.start(want == 10 ? VERSUS : ENDLESS); g.ended = want == 0 && all; g.tipped = 1; g.skill = 0;
            switch (want) {
            case 1: g.clears = all ? 20 : 19; break;
            case 2: g.holds = all ? 34 : 33; break;
            case 3: g.pieces = all ? 167 : 166; break;
            case 4: case 5: case 6: case 7: g.by[want - 3] = all ? 26667 : 26666; g.by[want == 7 ? 1 : want - 2] = 90000; break;
            case 8: g.by[1] = g.by[3] = all ? 50000 : 49999; break;
            case 9: g.level = all ? 20 : 19; break;
            case 10: g.won = all; break;
            case 11: g.chain = all ? 4 : 3; break;
            case 12: g.toys = all ? 7 : 6; break;
            case 13: g.biggest = all ? 5000 : 4999; break;
            case 14: g.hits = all ? 6 : 5; break;
            case 15: g.clears = all ? 50 : 49; break;
            }
            settle(k, purse, g, none);
        };
        const int games = want == 0 || want == 10 ? 5 : 3;
        for (int n = 0; n < games; n++) play(more || (want == 9 && !n) || (games == 5 && n));      // short by one
        CHECK((k.paid >> part & 1) == more);
        CHECK(purse.sand[colorOf(day)] == (more ? PAYS[part] : 0));
    }
    // no plan yet, or a full purse
    { Kept k = empty(); locker::Kept purse; purse.first(0); for (int c = 1; c < 5; c++) purse.sand[c] = locker::FULL; k.today(50001); Game g; g.start(ENDLESS); g.ended = true; g.level = 20; g.clears = 60; g.holds = 100; g.chain = 4; g.toys = 20; g.biggest = 5000; g.hits = 18; g.pieces = 500; for (int c = 1; c < 5; c++) g.by[c] = 90000; settle(k, purse, g, none); for (int c = 1; c < 5; c++) CHECK(purse.sand[c] == locker::FULL); }
    // boards that are really played: the notes agree with the board
    int cleared = 0, held = 0, refused = 0, tipped = 0;
    for (u32 s = 1; s <= 16; s++) {
        auto b = fresh(s * 37, s & 1); Bot bot; bot.start(s % 3, s); Game g; g.start(s & 1 ? VERSUS : ENDLESS); Rng r; r.s = s;
        for (int i = 0; i < 9000 && !b->over; i++) { if (s & 1 && r.below(700) == 0) b->addPour({(u8)(1 + r.below(4)), 60, (u16)(100 + r.below(500)), 0}); b->tick(bot.think(*b)); g.see(*b); }
        g.drained(b->by);
        CHECK(g.sand() == b->grains && g.clears >= b->clears && g.clears <= b->clears + 1 && g.biggest == b->biggest && g.level == b->level && g.pieces == b->pieces);
        cleared += g.clears; held += g.holds; refused += g.refused; tipped += g.tipped;
    }
    CHECK(cleared > 50 && refused > 0 && tipped > 0); (void)held;
    Rng r; r.s = 5;
    for (int n = 0; n < 20000; n++) { Kept k; for (size_t i = 0; i < sizeof k; i++) ((u8*)&k)[i] = (u8)r.next(); k.tidy(); CHECK(k.badges < 1u << (OLD + SECRETS) && !(k.fresh & ~k.badges) && k.more < 1u << (BADGES - OLD) && !(k.moreFresh & ~k.more) && k.holes < HOLES && k.count() <= BADGES); for (int p = 0; p < PARTS; p++) CHECK(k.done[p] >= 0 && k.done[p] <= k.goal(p) && (!(k.paid >> p & 1) || k.done[p] == k.goal(p))); }
}

// What is kept of the biggest clear can be wound back to its beginning and forth again, and every tick is as it was. Whatever room there is.
static void reels() {
    using std::vector;
    static Board b; static Reel r; static u8 c[NCELLS];
    for (int size : {600000, 1200000, 3000000}) for (int seed = 1; seed < 5; seed++) {
        vector<u32> mem(size / 4);
        r.give(mem.data(), size);
        b.start(seed, false); r.start(b);
        Bot bot; bot.start(3 + seed % 3, seed);
        vector<vector<u8>> all; int big = 0, bigFrom = 0, bigTo = 0, lit = 0;
        for (int t = 0; t < 7000 && !b.over; t++) {
            b.tick(bot.think(b)); r.see(b);
            all.emplace_back(b.cells(), b.cells() + NCELLS);
            if (b.clearT == 1) lit = t;
            if (b.biggest > big) big = b.biggest, bigFrom = lit, bigTo = t;
        }
        r.stop();
        CHECK(!big || r.have() || size < 1000000);
        if (!r.have()) continue;
        r.load(c);
        const int off = bigTo - r.cleared();                   // from its count to ours
        CHECK(bigFrom - r.clear() == off && r.first() <= r.clear() && r.last() >= r.cleared() && r.last() + off < (int)all.size());
        if (size > 2000000) CHECK(r.clear() - r.first() >= std::min(bigFrom, 40));
        int wrong = 0, grains = 0, ticks = 0;
        const auto same = [&] { wrong += !!std::memcmp(c, all[r.now() + off].data(), NCELLS); ticks++; };
        same(); while (r.back(c)) same();
        CHECK(r.now() == r.first());
        while (r.forth(c)) { same(); if (r.now() >= r.clear() && r.now() <= r.cleared()) grains += r.at(r.now()).gone; }
        CHECK(!wrong && r.now() == r.last() && ticks == 2 * (r.last() - r.first()) + 1);
        CHECK(grains == big);
        std::printf("reel %7d seed %d: %d ticks kept, %d before the clear of %d, %u K\n", size, seed, r.last() - r.first(), r.clear() - r.first(), big, r.used() / 256);
    }
}
// The longest chain, from its first drain to its last.
static void links() {
    using std::vector;
    static Board b; static Reel r(Reel::CHAIN); static u8 c[NCELLS];
    int found = 0, cut = 0;
    for (int size : {600000, 1600000, 3000000, 8000000}) for (int seed = 1; seed < 9; seed++) {
        vector<u32> mem(size / 4);
        r.give(mem.data(), size, size > 4000000 ? 4096 : size > 2000000 ? 2048 : 460);
        b.start(seed, false); r.start(b);
        Bot bot; bot.start(4 + seed % 2, seed);
        vector<vector<u8>> all; vector<Reel::Mark> run, long_; vector<vector<Reel::Mark>> every; int lit = 0, was = 0;
        for (int t = 0; t < 9000 && !b.over; t++) {
            b.tick(bot.think(b)); r.see(b);
            all.emplace_back(b.cells(), b.cells() + NCELLS);
            if (b.clearT == 1) lit = t;
            if (b.clears == was) continue;
            was = b.clears;
            if (b.chain == 1) run.clear();
            run.push_back({lit, t, b.chain});
            every.push_back(run);
            if (run.size() > std::max<size_t>(1, long_.size())) long_ = run;
        }
        r.stop();
        if (size > 4000000) CHECK(r.have() == (long_.size() > 1));
        if (!r.have()) continue;
        const auto fits = [&](const vector<Reel::Mark>& a) {
            const int n = r.marks(), k = (int)a.size() - n, o = k < 0 ? 0 : a.back().done - r.cleared();
            bool ok = k >= 0;
            for (int i = 0; ok && i < n; i++) ok = r.mark(i).clear + o == a[i + k].clear && r.mark(i).done + o == a[i + k].done && r.mark(i).link == a[i + k].link;
            if (ok) r.load(c), ok = !std::memcmp(c, all[r.last() + o].data(), NCELLS);      // (two chains can keep the same time)
            return ok;
        };
        if (size < 2000000 && !fits(long_)) for (auto& a : every) if (fits(a)) long_ = a;      // no room for that one: another one it is
        const int n = r.marks(), more = (int)long_.size() - n, off = long_.back().done - r.cleared();
        found++; cut += more > 0;
        CHECK(n > 1 && (size < 4000000 || !more || n == Reel::MARKS));

        for (int i = 0; i < n; i++) CHECK(r.mark(i).clear + off == long_[i + more].clear && r.mark(i).done + off == long_[i + more].done && r.mark(i).link == long_[i + more].link);
        CHECK(r.first() <= r.clear() && r.last() >= r.cleared());
        r.load(c);
        int wrong = 0, ticks = 0;
        const auto same = [&] { wrong += !!std::memcmp(c, all[r.now() + off].data(), NCELLS); ticks++; };
        same(); while (r.back(c)) same();
        while (r.forth(c)) same();
        if (wrong) std::printf("   %d of %d wrong, from %d clear %d last %d, off %d, link %d\n", wrong, ticks, r.first(), r.clear(), r.last(), off, r.mark(n - 1).link);
        CHECK(!wrong && r.now() == r.last() && ticks == 2 * (r.last() - r.first()) + 1);
        std::printf("links %7d seed %d: a chain of %d, %d of it kept, %d ticks, %u K\n", size, seed, (int)long_.size(), n, r.last() - r.first(), r.used() / 256);
    }
    CHECK(found > 16 && cut);
    std::printf("%d lost their beginning\n", cut);
}
// Every puzzle can be done the way it says, and not before its last piece; and it is always the same sand.
static void puzzles() {
    static Board b; int last = -10000;
    for (auto& k : kPuzzles) {
        Puzzle z; char s[96];
        CHECK(z.read(k.code));
        z.write(s); CHECK(!std::strcmp(s, k.code));
        CHECK(k.hard >= last); last = k.hard;
        u32 was = 0;
        for (int again = 0; again < 2; again++) {
            CHECK(z.lay(b) && !z.met(b));
            for (int i = 0; i < z.n; i++) { CHECK(z.drop(b, i, z.best[i])); CHECK(z.met(b) == (i == z.n - 1)); }
            if (again) CHECK(b.hash() == was);
            was = b.hash();
        }
    }
    CHECK(PUZZLES >= 30);
    // And with the buttons, as somebody would: turned, pushed there, now dropped and now pulled down, after thinking for as long as they like.
    int same = 0, slow = 0;
    for (auto& k : kPuzzles) for (int way = 0; way < 3; way++) {
        static Solving s; static Board c;
        CHECK(s.start(b, k.code));
        c = b;
        CHECK(s.p.lay(c)); slow = std::max(slow, (int)c.ticks);
        for (int i = 0; i < s.p.n; i++) {
            const Puzzle::Move m = s.p.best[i];
            CHECK(s.state == Solving::ASK && b.pieceLive && b.piece.color == s.p.color[i]);
            for (int t = 0; t < (way ? 30 : 0); t++) b.tick(s.step(b, 0));      // (way 0 does not wait for it to come in)
            if (way) CHECK(b.py >= Solving::HANGS);
            for (int t = 0; way && t < way * 37 + i * 5; t++) { const int y = b.py; b.tick(s.step(b, t % 9 ? 0 : IN_HOLD)); CHECK(b.py == y && b.pieceLive); }
            for (int r = 0; r < m.rot; r++) b.tick(s.step(b, IN_CW)), b.tick(s.step(b, 0));
            for (int t = 0; t < 60 && b.px != m.x * CELL; t++) b.tick(s.step(b, (u8)(b.px < m.x * CELL ? IN_RIGHT : IN_LEFT))), b.tick(s.step(b, 0));
            CHECK(b.px == m.x * CELL && b.piece.rot == m.rot);
            for (int t = 0; t < 900 && s.state == Solving::ASK; t++) b.tick(s.step(b, way == 1 ? IN_DOWN : IN_SLAM));
            for (int t = 0; t < 1500 && s.state == Solving::WAIT; t++) b.tick(s.step(b, 0));
            CHECK(s.p.drop(c, i, m));
            same += !std::memcmp(b.cells(), c.cells(), NCELLS);
        }
        CHECK(s.state == Solving::WON);
    }
    std::printf("  played with buttons: the sand is the same after %d landings; a heap takes up to %d ticks to lie still\n", same, slow);
    Puzzle z; const std::string heap(59, '.');
    CHECK(z.read((heap + "1C1101d0").c_str()));
    for (const char* bad : {"", "1", "xC1100d0", "1C1900d0", "1C11", "1C1190d0", "1C1105d0", "1C1110z0", "1Q1111d0"}) CHECK(!z.read((heap + bad).c_str()));
}
// The ones in the game: each can be solved, none is there twice, and starting over leaves everything as it was.
static void shelf() {
    static Board b, c; static Solving s; static std::vector<uint64_t> mem(3072 * 1024 / 8);
    s.give(mem.data(), 3072 * 1024);
    u32 most = 0; int longest = 0;
    CHECK(SHELF > 0);
    for (int n = 0; n < SHELF; n++) {
        for (int o = 0; o < n; o++) CHECK(std::strcmp(kShelf[n], kShelf[o]));
        CHECK(s.start(b, kShelf[n]));
        auto land = [&](int x, int rot, bool wait = true) {
            for (int t = 0; t < 30; t++) b.tick(s.step(b, 0));
            for (int r = 0; b.piece.rot != rot && r < 4; r++) b.tick(s.step(b, IN_CW)), b.tick(s.step(b, 0));
            for (int t = 0; t < 60 && b.px != x * CELL; t++) b.tick(s.step(b, (u8)(b.px < x * CELL ? IN_RIGHT : IN_LEFT))), b.tick(s.step(b, 0));
            b.tick(s.step(b, IN_SLAM));
            for (int t = 0; t < (wait ? 1500 : 23) && s.state == Solving::WAIT; t++) b.tick(s.step(b, 0));
            most = std::max(most, s.used());
        };
        // No piece may be gone from one frame to the next: it has to be out of sight before it is taken away, and the sand may only go little by little.
        auto undo = [&] { CHECK(s.canBack()); s.back(b); int t = 0; while (s.state == Solving::BACK && t < 400) { const bool live = b.pieceLive; const int y = b.py; s.wind(b); t++; if (live && !b.pieceLive) CHECK(y <= 12); if (live && b.pieceLive) CHECK(std::abs(b.py - y) <= 12); } longest = std::max(longest, t); CHECK(s.state == Solving::ASK && b.pieceLive); };
        for (int i = 0; i < s.p.n; i++) {
            c = b;
            if (!i) { land(3, 0, n % 2); undo(); CHECK(!std::memcmp(b.cells(), c.cells(), NCELLS) && !s.at && !s.dropped && b.score == c.score); }      // somewhere else first, and back: once before it lies still
            land(s.p.best[i].x, s.p.best[i].rot);
        }
        CHECK(s.state == Solving::WON && s.p.met(b));
        CHECK(s.start(b, kShelf[n])); c = b;                            // and all of it at once, after it went wrong
        for (int i = 0; i < s.p.n && s.state == Solving::ASK; i++) land(s.p.best[0].x == 0 ? 5 : 0, 0);
        if (s.state == Solving::WON) { std::printf("  shelf %d is solved by dropping everything at one side\n", n + 1); continue; }
        undo();
        CHECK(!std::memcmp(b.cells(), c.cells(), NCELLS) && s.at == 0);
        for (int i = 0; i < s.p.n; i++) land(s.p.best[i].x, s.p.best[i].rot);
        CHECK(s.state == Solving::WON);
    }
    std::printf("  %d in the game; going back takes %u K and at most %d frames\n", SHELF, most / 1024, longest);
}
static void bench() {
    using clk = std::chrono::steady_clock;
    auto b = fresh(8, true); Bot bot; bot.start(2, 3);
    double worst = 0, sum = 0; int n = 0;
    for (int i = 0; i < 20000 && !b->over; i++) {
        u8 in = bot.think(*b);
        auto t = clk::now(); b->tick(in);
        double us = std::chrono::duration<double, std::micro>(clk::now() - t).count();
        sum += us; n++; if (us > worst) worst = us;
    }
    std::printf("  %d ticks, average %.1f us, worst %.0f us on this PC\n", n, sum / n, worst);
}

// Who comes in an endless swim: the kind ones first, the hard ones seldom, everybody in the end, nobody twice in four visits.
static void turns() {
    static const char* const name[BOSSES] = {"hose", "necks", "tubes", "coil", "lane", "pipes", "roller", "chill", "clock"};
    constexpr int GAMES = 20000, VISITS = 14;
    static int met[VISITS][BOSSES];
    int again = 0, all = 0;
    for (u32 s = 0; s < GAMES; s++) {
        Turns a, b; a.start(s); b.start(s);
        int was[VISITS]; u32 seen = 0;
        for (int v = 0; v < VISITS; v++) {
            const int k = was[v] = a.next();
            CHECK(k >= 0 && k < BOSSES); CHECK(k == b.next());
            met[v][k]++; seen |= 1u << k;
            for (int o = 1; o < 4 && o <= v; o++) again += was[v - o] == k;
        }
        all += seen == (1u << BOSSES) - 1;
    }
    CHECK(!again);
    std::printf("  %% of visits  "); for (auto n : name) std::printf("%7s", n); std::printf("\n");
    for (int v = 0; v < VISITS; v++) { std::printf("  depth %-7d ", (v + 1) * 5); for (int k = 0; k < BOSSES; k++) std::printf("%7.1f", met[v][k] * 100. / GAMES); std::printf("\n"); }
    std::printf("  all nine met by depth %d: %.0f%%\n", VISITS * 5, all * 100. / GAMES);
    auto hard = [&](int v) { return met[v][PIPES] + met[v][NECKS]; };
    auto kind = [&](int v) { return met[v][ROLLER] + met[v][CLOCK] + met[v][TUBES] + met[v][LANE]; };
    CHECK(kind(0) > GAMES * 65 / 100); CHECK(hard(0) < GAMES * 8 / 100 && hard(0) > 0);
    CHECK(hard(3) > hard(0)); CHECK(hard(12) > 2 * hard(0)); CHECK(kind(12) < kind(0));
    for (int k = 0; k < BOSSES; k++) CHECK(met[12][k] > GAMES * 5 / 100);
}

int main(int argc, char** argv) {
    g_self = argv[0];
    if (argc > 4 && !std::strcmp(argv[1], "some")) { g_real = argc > 5; g_knows = argc > 6; some(std::atoi(argv[2]), (u32)std::atoi(argv[3]), (u32)std::atoi(argv[4])); return 0; }
    struct { const char* n; void (*f)(); } all[] = {{"falls", falls}, {"buttons", buttons}, {"lessons", lessons}, {"shows", shows_}, {"bridges", bridges}, {"wet", wet}, {"buckets", buckets}, {"fine", fine}, {"toys", toys}, {"toyEdges", toyEdges}, {"sameSeed", sameSeed},
        {"saves", saves}, {"clean", clean}, {"lossy", lossy}, {"awful", awful}, {"endings", endings}, {"rooms", rooms}, {"ends", ends}, {"sinks", sinks}, {"depthOfTools", depthOfTools}, {"hanging", hanging}, {"liar", liar}, {"bots", bots}, {"middle", middle}, {"peak", peak}, {"visits", visits}, {"swim", swim}, {"turns", turns}, {"helps", [] { helpers(HOSE, 240); }}, {"favour", [] { helpers(ROLLER, 900); }}, {"plugger", plugger}, {"bulge", bulge}, {"walls", walls}, {"squeezer", squeezer}, {"midway", midway}, {"boss1", [] { bosses(0); }}, {"boss2", [] { bosses(1); }}, {"boss3", [] { bosses(2); }}, {"boss4", [] { bosses(3); }}, {"boss5", [] { bosses(4); }}, {"boss6", [] { bosses(5); }}, {"boss7", [] { bosses(6); }}, {"ice", [] { aimed(CHILL); }}, {"loop", loop}, {"rewinds", rewinds}, {"learns", learns}, {"boss8", [] { bosses(7); }}, {"boss9", [] { bosses(8); }}, {"waits", waits}, {"painter", painter}, {"touches", touches}, {"spam1", [] { spam(HOSE); }}, {"spam2", [] { spam(NECKS); }}, {"spam3", [] { spam(TUBES); }}, {"spam4", [] { spam(COIL); }}, {"spam5", [] { spam(LANE); }}, {"spam6", [] { spam(PIPES); }}, {"spam7", [] { spam(ROLLER); }}, {"spam8", [] { spam(CHILL); }}, {"spam9", [] { spam(CLOCK); }}, {"unstuck", unstuck}, {"brimful", brimful}, {"levels", levels}, {"chains", chains}, {"bare", bare}, {"buries", buries}, {"purse", purse}, {"clubs", clubs}, {"notes", notes}, {"frames", frames}, {"grows", grows}, {"reels", reels}, {"links", links}, {"puzzles", puzzles}, {"shelf", shelf}, {"bench", bench}};
    for (auto& t : all) {
        if (argc > 1 && std::strcmp(argv[1], t.n)) continue;
        std::printf("%s\n", t.n);
        t.f();
    }
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail != 0;
}
