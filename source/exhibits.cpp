#include "exhibits.h"
#include "audio.h"
#include "limbs.h"
#include "tank.h"
#include <algorithm>
#include <cmath>
using namespace limbs;
namespace {
int dice(int n) { static sand::Rng r(77); return r.below(n); }
float any() { return dice(200) / 100.f - 1; }     // -1 to 1
float size(const Stall& s) { return .64f + .14f * s.live.x; }                        // what is chosen comes nearer
float deep(const Stall& s) { return 288 - 14 * s.live.x; }
float unit(const Stall& s) { return deep(s) / 320; }                                 // a pixel, that deep in the room
// A line from the ceiling to the end of a limb; rolled up into a bend when it is tied. aside: of several, which one.
template <int N> void hang(V3 (&p)[N], const Stall& s, float aside = 0, float shorter = 0, float sway = 2.2f) {
    for (int i = 0; i < N; i++) {
        const float u = i / (N - 1.f), wave = std::sin(s.t * 1.7f + s.home + aside + u * 2.4f) * sway * u * (1 - .6f * s.tied.x), roll = 12 * s.tied.x * std::sin(u * 6.2f) * (1 - u * .4f);
        p[i] = room(s.home + aside + (s.x.x - s.home) * u * u + wave + roll, -10 + (s.y.x - shorter + 10) * u, deep(s));
    }
}
float across(const Stall& s) { return s.x.v * -.05f + .04f * std::sin(s.t * 1.7f + s.home + 2.4f); }      // what hangs on the end swings a little
void aim(Stall& s, float x, float y) { s.toX = x; s.toY = y; }

// BAG FULL: eats the top of the heap, holds it, and blows it out again, mixed.
void hose(Stall& s, Bed& b) {
    const int k = s.n % 250;
    const float mouth = s.y.x + 9;
    aim(s, s.home + 9 * std::sin(s.n * .05f), b.surface(s.home) - (k < 120 ? 24 : 36));
    if (k == 12) snd::play(SFX_SIP, .5f);
    if (k == 160) snd::play(SFX_GUSH, .4f, 1.2f);
    if (k > 12 && k < 120) {
        for (int q = 0; q < 2 && s.nheld < 150; q++) { const float x = s.x.x + any() * 13; if (const int c = b.take(x)) { s.held[s.nheld++] = (u8)c; b.suck(x, b.surface(x), s.x.x, mouth, c); } }
        s.v[0] = std::fmod(s.v[0] + .035f, 1.f);
    } else if (k >= 160 && s.nheld) {
        s.v[0] = 1 - std::fmod((k - 160) * .035f, 1.f);
        for (int q = 0; q < 3 && s.nheld; q++) { std::swap(s.held[dice(s.nheld)], s.held[s.nheld - 1]); b.toss(s.x.x + any() * 8, mouth, any() * 1.1f, .8f, s.held[--s.nheld]); }
    }
}
void drawHose(const Stall& s) {
    V3 p[7];
    hang(p, s);
    const float w = unit(s), z = size(s), full = std::min(1.f, s.nheld / 40.f);
    auto thick = [&](float u) { return w * (9.4f * z + ribs(u, 15) * .7f + 4.5f * z * full * bump(u, 1 - s.v[0], .16f)); };
    limb(p, 7, 46, 7, thick, [&](float u) { return u > .97f ? INK : ribs(u, 15) < -1 ? GROOVE : ENAMEL; }, .12f);
    put(brush, p[6] + V3{0, -3 * z, -2}, across(s), -.12f, z * .72f * w * 1.1f);
}

// PUSH: its water carries the heap away to both sides.
void shower(Stall& s, Bed& b) {
    aim(s, s.home + 5 * std::sin(s.n * .035f), 96);
    if (s.n % 90 == 8) snd::play(SFX_DRIP, .5f);
    if (s.n > 8 && s.n % 3) b.water(s.x.x + any() * 9, s.y.x + 5, any() * .12f, 1.4f);
}
void drawShower(const Stall& s) {
    V3 p[6];
    hang(p, s);
    const float w = unit(s), z = size(s), f = s.live.x;
    limb(p, 6, 26, 7, [&](float u) { return w * z * (4.4f + 1.6f * f * bump(u, part(s.t * 1.4f), .12f)); }, [](float) { return CHROME; }, 1.3f);
    ringRound(p, 6, .34f, [&](float) { return w * z * 5; }, .02f);
    put(plate, p[5] + V3{0, -4 * z, 0}, across(s), -.35f, z * w * 1.25f, .8f);
}

// KEEP DRY: three thin tubes that take the colour out.
constexpr float TUBE[3] = {-11, 0, 11}, SHORT[3] = {14, 0, 21};
void tubes(Stall& s, Bed& b) {
    aim(s, s.home + 3 * std::sin(s.n * .04f), 100);
    if (s.n % 22 == 10) { const int k = s.n / 22 % 3; b.bleach(s.x.x + TUBE[k], s.y.x - SHORT[k] + 6); if (k == 0) snd::play(SFX_DRIP, .4f, 1.3f); }
}
void drawTubes(const Stall& s) {
    const float w = unit(s), z = size(s);
    for (int k = 0; k < 3; k++) {
        V3 p[6];
        hang(p, s, TUBE[k], SHORT[k] * (1 - s.tied.x), 3.2f);
        limb(p, 6, 20, 4, [&](float) { return w * z * 2.2f; }, [&](float u) { return part(u * 4 + 90 - s.t * (.3f + s.live.x) + k * .4f) < .42f ? 0xFF9CF6E2 : 0xFFE8E0C8; }, .2f, 1, false);
        limb(p, 6, 20, 6, [&](float u) { return w * z * (u > .93f ? 5 : 4.2f); }, [](float) { return 0xFFFFFCF0; }, 1.2f, .42f);
        capOn(p, 6, 1.25f * z * w);
    }
}

// DO NOT SQUEEZE: goes in up to the wrist and mixes.
void arm(Stall& s, Bed& b) {
    const int k = s.n % 170;
    const float in = smooth(10, 46, k) * (1 - smooth(130, 160, k));
    aim(s, s.home + 11 * std::sin(s.n * .07f) * in, 104 + 52 * in);
    s.v[0] = in;
    if (k == 34) snd::play(SFX_SLAP, .45f);
    if (in > .7f) b.stir(s.x.x, std::min(168.f, s.y.x - 4), 17, 14);
}
void drawArm(const Stall& s) {
    V3 p[8];
    hang(p, s, 0, 0, 5);
    const float w = unit(s), z = size(s);
    auto thick = [&](float u) { return w * z * (15 - 8.5f * u) * (1 + .22f * s.v[0] * bump(u, part(s.t * .9f), .16f)) * (1 - .13f * bump(std::min(part(u * 12), 1 - part(u * 12)), 0, .1f)) * (u > .94f ? std::sqrt(std::max(.02f, (1 - u) * 16.6f)) : 1); };
    limb(p, 8, 49, 8, thick, [](float u) { return part(u * 6 + .2f) < .36f ? RED : ENAMEL; }, .45f);
    cups(p, 8, 11, .24f, .90f, thick);
}

// LOST PROPERTY: drops something in, thinks better of it, and hauls it out.
void rope(Stall& s, Bed& b) {
    const int k = s.n % 210;
    const float in = smooth(16, 44, k) * (1 - smooth(130, 170, k));
    aim(s, s.home + 4 * std::sin(s.n * .03f), 92 + 52 * in * in);
    if (k == 40 || k == 146) {
        snd::play(k == 40 ? SFX_TOSS : SFX_TUMBLE, .4f);
        for (int q = 0; q < 26; q++) { const float x = s.x.x + any() * 17, y = b.surface(x) - 2; b.toss(x, y, (x - s.x.x) * .06f + any() * .3f, -1.2f - dice(12) * .1f, b.take(x)); }
    }
}
void drawRope(const Stall& s) {
    V3 p[7];
    hang(p, s);
    const float w = unit(s), z = size(s);
    floats(p, 7, 13, w * z * 7.4f);
    put(model(8 + 1), p[6] + V3{0, -11 * z * w, -4}, across(s) * 2 + .1f, .3f, z * w * 1.15f, .5f);
}

// BACKWASH: a lump of air comes down it, and the sand jumps.
void pipe(Stall& s, Bed& b) {
    const int k = s.n % 84;
    aim(s, s.home, b.surface(s.home) - 26 - 8 * smooth(60, 66, k) * (1 - smooth(66, 84, k)));
    s.v[0] = smooth(12, 62, k) * (k < 66);
    if (k == 62) {
        snd::play(SFX_BURST, .3f, 1.3f);
        for (int q = 0; q < 46; q++) { const float d = any() * 17, x = s.x.x + d, y = b.surface(x) - 2; b.toss(x, y, d * .055f + any() * .25f, -(2.6f - std::fabs(d) * .07f) - dice(10) * .07f, b.take(x)); }
    }
}
void drawPipe(const Stall& s) {
    V3 p[6];
    hang(p, s, 0, 0, 1.2f);
    const float w = unit(s), z = size(s);
    auto thick = [&](float u) { return w * z * ((u > .955f ? 8.2f : 10) + 5 * (s.v[0] > 0) * std::min(1.f, s.v[0] * 6) * bump(u, s.v[0], .14f)); };
    limb(p, 6, 26, 8, thick, [](float u) { return u > .975f ? INK : ENAMEL; }, .55f);
    for (float u : {.5f, .9f}) ringRound(p, 6, u, thick, .05f);
}

// WET PAINT: up and down its column, a new colour every time.
void roller(Stall& s, Bed& b) {
    const int k = s.n % 130;
    const float on = smooth(12, 30, k) * (1 - smooth(106, 124, k)), goes = smooth(30, 104, k) * 2 - 1, side = s.n / 130 % 2 ? -1 : 1;
    const float x = s.home + 17 * goes * side, nap = 12 * .78f;
    if (k == 6 || !s.v[1]) s.v[1] = 1 + (s.n / 130 + 1) % 4;
    if (k == 28) snd::play(SFX_FLAKE, .4f);
    aim(s, x, mixf(92, b.surface(s.x.x) - nap + 2, on));
    if (on > .95f && k > 30 && k < 104) b.paint(s.x.x, 5, 3, (int)s.v[1]);
    s.v[0] -= s.x.v / nap * on;
}
void drawRoller(const Stall& s) {
    const float w = unit(s), z = size(s);
    const V3 at = room(s.x.x, s.y.x, deep(s)), from = room(s.home + 6, -8, deep(s) + 10);
    brushed(nap, at, from, across(s), s.v[0], kInk[s.v[1] ? (int)s.v[1] : 3], 1, .25f * s.tied.x, z * w * 1.0f, false, 0, .16f);
}

// HEATING OFF: blows on the sand until it is ice, every grain in its own colour. It thaws again.
void cold(Stall& s, Bed& b) {
    const int k = s.n % 220;
    const float on = smooth(14, 40, k) * (1 - smooth(120, 150, k)), x = s.home + 15 * std::sin(s.n * .05f) * on;
    aim(s, x, mixf(92, b.surface(s.home) - 34, on));
    s.v[0] = on;
    if (k == 24) snd::play(SFX_FROST, .4f);
    if (on > .5f) for (int q = 0; q < 3; q++) b.frost(s.x.x + any() * 5, s.y.x + 4 + dice(6), any() * .45f + s.x.v * .3f, 3 + .01f * dice(60));
    if (k == 152) b.glint(s.home), snd::play(SFX_CLANK, .25f, 1.9f);
}
void drawCold(const Stall& s) {
    V3 p[6];
    hang(p, s, 0, 0, 1.6f);
    heating(p, 6, unit(s) * size(s) * .92f, .35f + .65f * s.v[0], 0, [&](float u) { return .4f * s.v[0] * std::sin(u * 22 - s.t * 26); });
}

// RUNS FAST: a hand on a hub in the ceiling. With each of five ticks a pinch of sand comes down; then it runs back, and out they come again, the last one first.
void tickTock(Stall& s, Bed& b) {
    constexpr int ONE = 26, UP = 11, HOLD = 5 * ONE + 14, ALL = HOLD + 5 * UP + 24;
    const int k = std::max(0, s.n - 20) % ALL;
    aim(s, s.home, 84);
    const bool back = k >= HOLD;
    const int n = back ? std::max(0, 5 - (k - HOLD) / UP - 1) : std::min(5, k / ONE);      // ticks it is on by
    s.v[1] = 17 - 6.8f * n;                                                 // where its tip is going, from the middle of its column
    if (s.n > 20 && !back && k % ONE == 0 && n) {
        snd::play(SFX_TICK, .3f, .84f + .05f * n);
        for (int q = 0; q < 26; q++) b.toss(s.home + s.v[1] + any() * 4, s.y.x + 10 + any() * 4, any() * .12f, .6f, 1 + (n * 3 + 1) % 4);
    }
    if (back && (k - HOLD) % UP == 0 && (k - HOLD) / UP < 5) {
        snd::play(SFX_FLICK, .3f, 1.5f - .08f * n);
        const float from = s.home + 17 - 6.8f * (n + 1);
        for (int q = 0; q < 26; q++) { const float x = from + any() * 6, y = b.surface(x); if (const int c = b.take(x)) b.suck(x, y, s.home + s.v[0], s.y.x + 4, c); }
    }
    s.v[2] = (s.v[2] + (s.v[1] - s.v[0]) * .26f) * .62f; s.v[0] += s.v[2];
}
void drawTick(const Stall& s) {
    const float w = unit(s), z = size(s), a = s.live.x > .02f ? s.v[0] : 0;
    V3 p[4];
    for (int i = 0; i < 4; i++) { const float u = i / 3.f; p[i] = room(s.home + a * u + 13 * s.tied.x * std::sin(u * 3.1f), 12 + (s.y.x - 12) * u, deep(s) - 4 * u); }
    hand(p, 4, w * z * 1.15f, ENAMEL);
    put(knob, room(s.home, 14, deep(s) - 10), a * .02f, 0, w * z * 1.1f, .5f);
}
}
const Exhibit EXHIBIT[sand::BOSSES] = {           // in the order of sand::BossKind
    {"BAG FULL", "HOSE", "IT SUCKS UP SAND AND BLOWS IT BACK.", "DRAIN WHILE IT SUCKS TO CHOKE IT.", hose, drawHose},
    {"PUSH", "SHOWER", "ITS WATER WASHES YOUR PILES FLAT.", "KEEP A SHOWER HEAD BURIED IN SAND.", shower, drawShower},
    {"KEEP DRY", "TUBES", "ITS WHITE SAND LINKS WITH NOTHING.", "COLOUR IT WITH A PIECE, THEN DRAIN.", tubes, drawTubes},
    {"DO NOT SQUEEZE", "ARM", "IT SQUEEZES AND MIXES YOUR SAND.", "DROP PIECES HARD ON THE BULGE.", arm, drawArm},
    {"LOST PROPERTY", "ROPE", "IT THROWS THINGS INTO YOUR SAND.", "DRAIN TWO OF THEM TO LAND A HIT.", rope, drawRope},
    {"BACKWASH", "PIPES", "THEY BLOW THE SAND BACK UP.", "WHILE UPSIDE DOWN, BURY THE PIPE.", pipe, drawPipe},
    {"WET PAINT", "ROLLER", "IT PAINTS WITH WHAT YOU DRAINED LAST.", "FILL ITS GAP WITH THAT COLOUR.", roller, drawRoller},
    {"HEATING OFF", "HEATER", "IT FREEZES YOUR SAND.", "DRAIN BELOW THE ICE, OR SLAM ICE ON IT.", cold, drawCold},
    {"RUNS FAST", "HANDS", "IT TAKES BACK THE COLOUR YOU DRAINED.", "DRAIN A DIFFERENT ONE TO HIT IT.", tickTock, drawTick},
};
