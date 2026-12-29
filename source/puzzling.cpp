// The puzzles: core/puzzle.h at the tank, core/shelf.h on the wall below it. Choosing one and playing it are the same place: the tank upstairs
// always holds the heap that is chosen, and the wall goes up out of the way when it is played.
#include "play.h"
#include "audio.h"
#include "lanes.h"
#include "save.h"
#include "selftest.h"
#include "shelf.h"
#include "stick.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace sand;

namespace {
constexpr float TX = 140;
constexpr int SAID = 24, STANDS = 118;            // frames from the last grain to the word, and to the wall coming down again
float ease(float u) { u = std::clamp(u, 0.f, 1.f); return u * u * (3 - 2 * u); }
int firstOpen() { for (int i = 0; i < SHELF; i++) if (!solved::has(i)) return i; return 0; }
}

void Play::openPuzzles() {
    size_t n; void* room = again_.room(n);
    quest.give(room, n);
#ifdef SELFTEST
    if (const int k = test::value("puzzle", 0)) no = std::min(k, SHELF) - 1; else
#endif
    if (solved::has(no)) no = firstOpen();
    choosing = true; wallUp = 0; swapV = -1; eager = quits = false; flood = 0; verdict = 0;
    quest.put(b, kShelf[no]);
    while (quest.state == Solving::LAY) quest.lay(b);                       // behind the curtain
    b.nevents = 0;
    basins.open(no, true);
}
void Play::choose() { if (mode == PUZZLE && !choosing) { choosing = true; eager = false; tank.hush(); basins.open(no); verdict = 0; swapV = 0; } }
void Play::startOver() {
    if (!quest.canBack()) return;
    quest.back(b); tank.hush(); tank.loose = 0; verdict = 0;
    snd::play(SFX_VALVE, .8f, 1.1f);
}

// Once a frame. What comes back goes into the next tick; `freeze`: there is none.
u8 Play::puzzle(u32 down, u8 in) {
    Mii& mii = below->mii[0];
    wallUp = std::clamp(wallUp + (choosing ? -.045f : .045f), 0.f, 1.f);
    if (choosing) {
        freeze = true;
        if (b.pieceLive && (b.py = std::max(0, b.py - std::max(4, b.py / 8))) == 0) b.pieceLive = false;      // what hung there goes up and out
        const bool rinsed = basins.rinsing();
        const int k = basins.update(wallUp > .3f ? 0 : down);
        if (k == Basins::BACK) { quits = true; return 0; }
        if (basins.pick != no && !basins.rinsing() && swapV < 0) swapV = 0;
        if (k >= 0) eager = true; else if (basins.pick != no && !rinsed && down) eager = false;
        // The heap that is there drops out through the grate; the next comes in from above, still in blocks, and crumbles where it lands
        if (swapV >= 0) {
            swapV += tank.sunk < 0 ? 1.9f : 1.5f;
            const int was = tank.sunk;
            tank.sunk += (int)swapV;
            if (was >= 0) {
                flood = std::max(0.f, flood - .09f);
                if (tank.sunk < 60 && quest.dropped + 1 && std::rand() % 2) for (int i = 0; i < 14; i++) { const int x = std::rand() % W; if (const u8 c = colorOf(b.cell(x, H - 1 - std::rand() % 8)); c && c < 5) below->pump.drop(x, c, 2); }
                if (tank.sunk >= VISIBLE && !b.pieceLive) {
                    no = basins.pick; flood = 0;
                    quest.put(b, kShelf[no]);
                    tank.sunk = -Puzzle::ROWS * CELL * 2; swapV = 2;
                }
            } else if (tank.sunk >= 0) {
                tank.sunk = 0; swapV = -1; tank.bump(2.2f); snd::play(SFX_LAND, .9f, .8f);
                if (basins.pick != no) swapV = 0;
            }
            tank.stir();
        } else if (quest.state == Solving::LAY) {
            for (int i = 0; i < 3 && quest.state == Solving::LAY; i++) quest.lay(b), tank.tick(b);
        } else if (eager && quest.state == Solving::READY && basins.pick == no) { eager = choosing = false; quest.go(b); snd::play(SFX_HEAVE, .7f); b.nevents = 0; }
        b.nevents = 0;
        return 0;
    }
    if (quest.state == Solving::BACK) {
        freeze = true;
        const int was = quest.winding();
        if (quest.wind(b)) snd::play(SFX_LATCH, .7f);
        else if (was / 24 != quest.winding() / 24) snd::play(SFX_TICK, .5f, 1.2f);
        tank.stir();
        b.nevents = 0;
        return 0;
    }
    if (down & KEY_SELECT || (verdict > SAID && !solved() && down & KEY_A)) { startOver(); if (quest.state == Solving::BACK) { freeze = true; return 0; } }
    if (verdict > SAID && down & KEY_B && !solved()) { snd::play(SFX_BACK); choose(); freeze = true; return 0; }
    if (quest.state >= Solving::WON && ++verdict == SAID) {
        tank.say(solved() ? "SOLVED!" : "NOT YET", W / 2, 30, solved() ? 4 : 2, Tank::STAY, 22, 9999);
        snd::play(solved() ? SFX_BEST : SFX_NO);
        if (solved()) mii.hop(2.2f), snd::play(SFX_SLURP, .7f, .9f);
    }
    if (quest.state == Solving::WON) {                                      // what comes through the open drain now is water
        if (verdict > SAID) flood = std::min(1.f, flood + .013f);
        if (verdict > STANDS || (verdict > SAID + 20 && down & (KEY_A | KEY_START | KEY_B | KEY_TOUCH))) {
            const bool fresh = solved::add(no);
            if (fresh) settle(), storeSave();                                // ten of them, or all
            choose(); swapV = -1;
            if (fresh) basins.rinse(no); else { basins.pick = no; basins.rinse(no); basins.hurry(); }
        }
    }
    return quest.step(b, in);
}

const char* Play::wish() const {
    static char s[32];
    static Puzzle q; static int was = -1;
    const int k = choosing ? basins.pick : no;                              // (the tank may still be on its way there)
    if (k != was) q.read(kShelf[was = k]);
    static const char* const sand[5] = {"", "RED", "YELLOW", "BLUE", "GREEN"};
    const Puzzle& p = q;
    if (p.goal == Puzzle::EMPTY) return "EMPTY THE TANK";
    if (p.goal == Puzzle::CHAIN) std::snprintf(s, sizeof s, "MAKE A CHAIN OF %d", p.what); else std::snprintf(s, sizeof s, "DRAIN ALL THE %s", sand[p.what]);
    return s;
}
// It has been solved: clear water stands in the tank.
void Play::drawFlood() const {
    if (flood <= 0) return;
    const float h = std::round(ease(flood) * (VISIBLE - 46)), top = 232 - h;
    gfx::rect(TX, top, W, h, 0x70DCC050);
    for (int k = 0; k < W; k += 4) gfx::rect(TX + k, top - 1 + std::round(1.6f * std::sin(k * .09f + clock * .07f)), 4, 2, 0xE0FFFFFF);
    for (int k = 0; k < 9; k++) {                                           // it comes in with bubbles
        const float u = std::fmod(clock * .011f * (1 + k % 3 * .3f) + k * .37f, 1.f), y = 230 - u * h;
        if (h > 20 && y > top + 4) gfx::rect(TX + 8 + (k * 37) % 104 + std::round(2 * std::sin(clock * .08f + k)), y, 2 + k % 2, 2 + k % 2, 0x90FFFFFF);
    }
}
void Play::drawPuzzle() {
    if (wallUp > .02f) {
        gfx::over();
        const float k = std::min(.8f, 226 / gfx::width(FONT_BIG, wish()));      // between the pipe and the edge, over your head
        gfx::label(FONT_BIG, wish(), 194, 14, gfx::WHITE, .5f, k);
        const char* s = quest.p.goal == Puzzle::CHAIN ? "ONE DRAIN SETS OFF THE NEXT." : quest.p.n == 2 ? "WITH TWO PIECES." : quest.p.n == 3 ? "WITH THREE PIECES." : "WITH FOUR PIECES.";
        gfx::label(FONT_TEXT, s, 194, 48, gfx::WHITE, .5f, std::min(1.f, 200 / gfx::width(FONT_TEXT, s)));
    }
    if (wallUp < 1) {
        basins.say(wish());
        const float u = wallUp;
        const float up = std::round(248 * u * u * (3 - 2 * u));             // out of the way, or down again
        gfx::above(240 - up);
        gfx::shake(-up);
        basins.draw();
        gfx::shake(0);
        gfx::above(240);
        if (up > 0 && up < 240) gfx::rect(0, 238 - up, 320, 2, 0xFF402A06), gfx::rect(0, 240 - up, 320, 5, 0x50281400);
    }
    if (choosing) bar(basins.rinsing() ? "" : "\1PLAY", "\2BACK");
    else if (verdict > SAID && !solved()) bar("\1START OVER", "\2OTHERS");
    else if (verdict > SAID) bar("\1NEXT");
    else quest.dropped ? bar("\12START OVER", "\11MENU") : bar("", "\11MENU");
}
