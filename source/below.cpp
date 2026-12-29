#include "below.h"
#include "tag.h"
#include "audio.h"
#include "fight.h"
#include "tank.h"
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace { constexpr float SPOT[2] = {82, 258}; }

bool Below::init(const MiiParts& p) {
    parts = &p;
    if (!works.init() || !pump.init() || !pail.init() || !floats.init()) return false;
    cast(1);
    return true;
}
void Below::cast(int k) {
    n = k;
    beside = turned = works.slid = 0; byHand = false; wall = nullptr;      // (a game can be left in the middle of a replay)
    works.ready(0, false); works.ready(1, false);
    floats.hang(false, false);
    for (int j = 0; j < 2; j++) { floats.hold(j, -1); mii[j].holding = Mii::NOTHING; }
    works.place(k, SPOT[0], SPOT[1]);
    works.clock = k == 1;
    works.plumbing = true;
    guest = nullptr;
    aside = false; up = 0; sun = 0; lone = false; high = fast = 0;
    pump.bounds(113, k == 1 ? 306 : 226);
    for (auto& f : fly) f.t = 0;
}
void Below::toss(bool away, int c) {
    for (auto& f : fly) if (!f.t) { f = {1, away, (u8)c}; break; }
    mii[away ? 0 : 1].hop(1.7f);
}
// Where a thrown bucket is: from one pair of hands, over in an arc, a little nearer to us than either.
V3 Below::flight(int k, bool away) const {
    const float u = k / 46.f, x0 = SPOT[!away] + (away ? 14 : -14), x1 = SPOT[away], px = x0 + (x1 - x0) * u, py = 112 - 170 * u * (1 - u), z = 278;
    return {(px - 160) * z / 320, (100 - py) * z / 320, z};
}
// At the valve it stands in front of the pipes, turned to them. (Beside them, its hair was in the pipe and a foot in the air.)
V3 Below::feet(int k) const { return works.stand(k) + (k ? V3{0, high, 0} : V3{-15.1f * beside, leap, -9 * beside}); }
float Below::yaw(int k) const { return (k ? .30f : n == 2 ? -.30f : 0) + (k ? 0 : .9f * beside); }
// Hand over hand. One pulls the rim up its near side while the other comes back down in front of it; for a moment both have hold of it.
void Below::nearer(bool on) {
    const float to = on ? 1 : 0;
    if (std::fabs(works.slid - to) < .001f) return;
    if (works.slid == 1 - to) snd::play(SFX_KNOCK, .5f, .6f, -.5f);
    works.slid = std::clamp(works.slid + (on ? .05f : -.05f), 0.f, 1.f);
    if (on && works.slid == 1) pump.bounds(103, 306);                    // the heap leans on it
    if (!on && works.slid == 0) pump.bounds(113, 306);
}
void Below::reach() {
    constexpr float LOW = -.35f, HIGH = 1.40f, HOLDS = .6f, ROUND_ = (HIGH - LOW) / HOLDS;
    const float at = (wheel + turned) / ROUND_;
    for (int k = 0; k < 2; k++) {
        const float u = at + k * .5f - std::floor(at + k * .5f), v = std::max(0.f, (u - HOLDS) / (1 - HOLDS)), e = v * v * (3 - 2 * v), off = std::sin(v * (float)M_PI);
        mii[0].grasp[k] = mii[0].toBody(Works::rim(u < HOLDS ? LOW + u * ROUND_ : HIGH + (LOW - HIGH) * e, 5 * off, 1 + 6 * off), feet(0), Works::SIZE, yaw(0));
    }
    mii[0].pull = at - std::floor(at);
    mii[0].near_ = beside > .8f;
}
void Below::update(bool running) {
    t++;
    busy = running;
    if (running && !byHand) wheel += .12f;
    if (mii[0].holding == Mii::TURN) reach();
    up += ((aside ? 1.f : 0.f) - up) * .05f;
    pump.step();
    works.step();
    floats.step();
    hooks.step();
    if (high > 0 || fast < 0) {
        fast += .42f; high -= fast;
        if (high <= 0) { high = 0; fast = 0; mii[1].hop(1.4f); snd::play(SFX_KNOCK, .8f, .8f, .4f); }
    }
    for (int k = 0; k < who(); k++) mii[k].update();
    for (auto& f : fly) {
        if (!f.t) continue;
        const V3 p = flight(f.t, f.away);
        const float x = 160 + p.x * 320 / p.z, y = 100 - p.y * 320 / p.z;
        auto& b = bit[next = (next + 1) % 80];
        b = {x, y, (f.away ? -.5f : .5f) + (std::rand() % 10 - 5) * .06f, .2f, f.c, 40};
        if (++f.t > 46) f.t = 0;
    }
    for (auto& b : bit) if (b.life) { b.life--; b.vy += .14f; b.x += b.vx; b.y += b.vy; if (b.y > 224) b.life = 0; }
}
// Pokes whoever it lands on. Anybody else looks at it.
bool Below::finger(bool down, bool held, int x, int y) {
    if (!held || leap > 4) return false;
    bool hit = false;
    for (int k = 0; k < who(); k++) {
        const float dx = x - SPOT[k] + (k ? 0 : 26 * beside), neck = 165.5f - 59 * mii[k].height(), hip = 165.5f - 26 * mii[k].height();
        const bool head = y < neck, on = y > neck - 54 && y < 172 && std::fabs(dx) < (head ? 27 : 22);
        if (down && on) {
            hit = true;
            const auto spot = head ? Mii::HEAD : y < hip ? Mii::BELLY : Mii::FEET;
            const bool was = mii[k].sulking();
            mii[k].poke(spot, dx < 0 ? -1 : 1);
            const float pan = k ? .4f : -.4f;
            if (!was && mii[k].sulking()) snd::play(SFX_NO, .7f, 1.1f, pan);
            else snd::play(spot == Mii::FEET && !was ? SFX_HOP : SFX_KNOCK, .6f, was ? .8f : spot == Mii::HEAD ? 1.5f : 1.1f, pan);
        } else if (!on) mii[k].watch(std::clamp(dx * .28f, -42.f, 42.f), std::clamp((y - neck + 26) * .16f, -20.f, 24.f));
    }
    return hit;
}
// The depth is painted on the wall, as in any pool, and the wall climbs as the sand goes down the drain: the next number comes up
// to the marker. The quarters have the colours of the pace clock's.
void Below::scale() const {
    constexpr float X = 288, Y = 142, STEP = 56, TOP = 86;
    const float LOW = std::min(206, pump.height(290) - 8);                 // the heap lies in front of it
    auto paint = [&](float y) { return std::clamp(std::min(y - TOP, LOW - y) / 16, 0.f, 1.f); };        // worn away towards the ends
    const int first = (int)deep - 1;
    for (int q = first * 4; q < first * 4 + 16; q++) {
        const float y = Y + (q / 4.f - deep) * STEP;
        const int d = q / 4;
        if (q < 4 || paint(y) <= 0) continue;
        const float strong = 225 - 105 * std::clamp((Y - 1 - y) / 11, 0.f, 1.f);
        const bool taken = omen.kind >= 0 && (d == omen.at || (d == omen.at - 1 && q % 4));             // something comes to lie where this is: it fades under it
        const u32 a = (u32)(paint(y) * strong * (taken ? std::clamp(1 - omen.reach * 4, 0.f, 1.f) : 1)) << 24;                             // what is behind you is fainter
        if (omen.kind >= 0 && d == omen.at - 1) {                                                   // the last stretch before it is striped, as a rope is
            const float on = std::clamp(omen.reach * 4, 0.f, 1.f);
            for (int j = 0; j < 4; j++) { const float yy = std::floor(y) + (q % 4 ? 0 : 3) + j * 3.5f; if (yy > TOP && yy < LOW) gfx::rect(265, std::floor(yy), 6, 4, (j & 2 ? 0xF4F8F6 : 0x3A3AE0) | (u32)(on * paint(yy) * 210) << 24); }
        }
        if (q % 4) { gfx::rect(265, std::floor(y), 9, 3, (kInk[q % 4 == 1 ? 3 : q % 4 == 2 ? 2 : 1] & 0xFFFFFF) | a); continue; }
        if (d == omen.at && omen.kind >= 0 && omen.reach > .01f) {           // no number: something lies over it
            gfx::rect(265, std::floor(y), 13, 3, 0x3A3AE0 | (u32)(paint(y) * strong * std::min(1.f, omen.reach * 4)) << 24);
            omen.draw(276, std::floor(y) - Omen::H / 2 + 1, 44, omen.reach * 2.4f, std::min(1.f, paint(y) * 2.4f) * .92f);
        }
        char s[12];
        std::snprintf(s, sizeof s, "%d", d);
        const float hop = lit && d == (int)(want + .001f) ? lit / 50.f : 0, k = (1 + .35f * hop * std::fabs(std::sin((1 - hop) * 9))) * (d > 99 ? std::min(1.f, 33 / gfx::width(FONT_HEAD, s)) : 1);      // three digits stay between their mark and the edge
        const float gold = std::clamp(std::min((1 - hop) * 8, hop * 3), 0.f, 1.f);                        // it glows up and dies away
        gfx::rect(265, std::floor(y), 13, 3, 0xFFFFFF | a);
        gfx::text(FONT_HEAD, s, X + 6, y - 11 * k + 1, (0xFF | (u32)(255 - 57 * gold) << 8 | (u32)(255 - 224 * gold) << 16) | a, .5f, k);
    }
    const float nod = 2.5f * std::sin(deep * 2 * (float)M_PI) + std::clamp(rush * 90, -4.f, 4.f) + (omen.reach > .86f ? std::sin(t * .9f) * (omen.reach - .86f) * 8 : 0), y = Y - nod * .5f + 1;       // the marks brush past it
    gfx::rect(219, y - 6, 37, 14, 0x50342606);
    gfx::rect(217, y - 8, 37, 14, 0xFF241CB4);
    gfx::rect(217, y - 8, 37, 12, 0xFF3A3AE0);
    gfx::tri(254, y - 8, 254, y + 6, 262, y - 1, 0xFF3A3AE0);
    gfx::text(FONT_SMALL, "DEPTH", 236, y - 6, gfx::WHITE, .5f);
}
void Below::draw() {
    const int was = (int)(deep + .02f);
    rush = (rush + (want - deep) * .012f) * .86f;
    deep += rush;
    if (lit) lit--;
    if ((int)(deep + .02f) > was) lit = 50;
    pump.step();
    works.step();
    works.lifted = 242 * up * up;                                          // here: it is drawn before the first step of a game, too
    works.view(t / 60.f);
    const V3 feet[2] = {this->feet(0), this->feet(1)};
    const float yaw[2] = {this->yaw(0), this->yaw(1)};
    Works::shading(true);
    pump.heap(&Works::shadow());
    for (int k = 0; k < who(); k++) mii[k].draw(feet[k], Works::SIZE, yaw[k], &Works::shadow());
    for (const auto& f : fly) if (f.t) pail.tumble(f.c, flight(f.t, f.away), (f.away ? -1 : 1) * f.t * .19f, 1.15f, &Works::shadow());
    if (n == 2) floats.draw(mii, feet, yaw, &Works::shadow()), hooks.draw(pail, &Works::shadow());
    Works::shading(false);
    works.draw(wheel + turned, needle, busy ? std::sin(t * 1.9f) : 0);
    for (int k = 0; k < who(); k++) mii[k].draw(feet[k], Works::SIZE, yaw[k]);
    for (const auto& f : fly) if (f.t) pail.tumble(f.c, flight(f.t, f.away), (f.away ? -1 : 1) * f.t * .19f, 1.15f);
    if (n == 2) floats.draw(mii, feet, yaw, nullptr), hooks.draw(pail, nullptr);
    pump.heap(nullptr);
    if (guest) guest->bottom();
    scene::end();
    if (wall) gfx::over(), wall();
    if (hung) hung->draw();                                                // behind the sand that falls
    gfx::over();
    if (guest) guest->flat();
    if (n == 2) hooks.flat();
    if (works.clock && up < .995f) { gfx::shake(-250 * up * up); scale(); gfx::shake(0); }
    if (sun > .01f) {                                                      // askew, from the grate to the starting block, and it fades as it goes
        const float low = 172 * std::min(1.f, sun * 1.6f);
        for (int g = 0; g < 2; g++) {
            const float w0 = g ? 34.f : 58.f, w1 = g ? 20.f : 42.f, y0 = 8;
            for (int k = 0; k < 12; k++) {
                const float a = k / 12.f, b = (k + 1) / 12.f, xa = 160 - (160 - SPOT[0]) * a, xb = 160 - (160 - SPOT[0]) * b, wa = w0 + (w1 - w0) * a, wb = w0 + (w1 - w0) * b, ya = y0 + low * a, yb = y0 + low * b;
                const u32 c = 0xB8EEFF | (u32)((g ? 66 : 54) * sun * (1 - .55f * a)) << 24;
                gfx::tri(xa - wa, ya, xa + wa, ya, xb - wb, yb, c);
                gfx::tri(xa + wa, ya, xb + wb, yb, xb - wb, yb, c);
            }
        }
    }
    pump.grate.draw(100, 4, true);
    pump.draw();
    for (const auto& b : bit) if (b.life) gfx::rect((int)b.x, (int)b.y, 2, 2, kInk[b.c]);
}
