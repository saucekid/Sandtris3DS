#include "controls.h"
#include "audio.h"
#include "foam.h"
#include "limbs.h"
#include "save.h"
#include "selftest.h"
#include "stick.h"
#include "tank.h"
#include <algorithm>
#include <cmath>
#include <cstring>
using namespace sand;

namespace {
constexpr int LINE[Controls::ROWS + 1] = {0, 38, 76, 114, 152, 184, 216};      // where the ropes are
constexpr int INKS[Controls::ROWS] = {1, 2, 3, 4, 3, 1};
constexpr const char* NAME[Controls::ROWS] = {"TURN RIGHT", "TURN LEFT", "HOLD", "DROP", "MENUS", "CIRCLE PAD"};
constexpr float SIZE = .37f, RIGHT_ = 300;
float middle(int row) { return (LINE[row] + LINE[row + 1]) / 2.f; }
float ease(float u) { u = std::clamp(u, 0.f, 1.f); return u * u * (3 - 2 * u); }
}

// Where a button belongs: in its lane, from the right, beside the others that do the same.
void Controls::home(int i, float& x, float& y) const {
    const int n = keys::there(stick::second()), lane = save.keys.job[i];
    int before = 0, all = 0;
    for (int k = 0; k < n; k++) if (save.keys.job[k] == lane) { all++; before += k < i; }
    const float gap = std::min(36.f, 178.f / std::max(1, all + (asks && lane == pick)));
    x = RIGHT_ - (all - 1 - before) * gap - (asks && lane == pick ? gap * slot : 0);
    y = middle(lane) + 1;
}
void Controls::open() {
    pick = 0; asks = false; wait = slot = cross = 0; quiet = 0; grab = -1; hops = 0;
    foam::cut();
    for (float& a : act) a = 0;
    for (Ring& r : ring) r.t = 99;
    for (int i = 0; i < keys::BUTTONS; i++) { float x, y; home(i, x, y); f[i] = {x + 150 + 26 * i, y, 0, 0, 0, 0, save.keys.job[i]}; }      // they come in from the deep end
}
void Controls::splash(float x, float y) { ring[rings = (rings + 1) % 8] = {x, y, 0}; }
void Controls::show(int j) { if (act[j] <= 0 || act[j] > .5f) act[j] = .001f; quiet = 0; }
void Controls::give(int i, int j) {
    const int other = save.keys.give(i, j, stick::second());
    f[i].vy -= 1.5f; f[i].press = 1;
    if (other >= 0) f[other].press = 1;
    snd::play(SFX_HOP); snd::play(SFX_SPLAT, .4f, 1.3f);
    asks = false; wait = 0; hops = 1;
    show(j);
}
void Controls::swim() {
    t++; quiet++;
    const int n = keys::there(stick::second());
    slot += ((asks ? 1.f : 0.f) - slot) * .2f;
    for (int i = 0; i < n; i++) {
        Float& b = f[i];
        float x, y; home(i, x, y);
        if (i != grab) {
            const float dx = x - b.x, dy = y - b.y;
            b.vx = (b.vx + std::clamp(dx, -60.f, 60.f) * .045f) * .80f;
            b.vy = (b.vy + std::clamp(dy, -60.f, 60.f) * .045f) * .80f;
            b.x += b.vx; b.y += b.vy;
        }
        const int over = b.y < LINE[1] ? 0 : b.y < LINE[2] ? 1 : b.y < LINE[3] ? 2 : 3;
        if (over != b.lane) { b.lane = over; splash(b.x, b.y); snd::play(SFX_STEP, .5f, 1.4f); }      // under a rope, and up again
        b.roll += (std::clamp(b.vx * .07f, -.6f, .6f) - b.roll) * .3f;
        b.press = std::max(0.f, b.press - .07f);
    }
    for (Ring& r : ring) r.t++;
    for (int j = 0; j < ROWS; j++) if (act[j] > 0) {
        act[j] += j == keys::DROP ? 1 / 46.f : j == keys::HOLD ? 1 / 54.f : 1 / 26.f;
        if (act[j] >= 1) { act[j] = 0; if (j < 2) turns[j] = (turns[j] + (j ? 3 : 1)) & 3; }
    }
    if (pick < keys::JOBS && quiet > 80) show(pick);                               // the block of your lane does it again now and then
    cross += ((save.keys.swap ? 1.f : 0.f) - cross) * .16f;
}
void Controls::idle() { swim(); }

bool Controls::update(u32 raw, u32 held, Lanes& lanes) {
    const int n = keys::there(stick::second());
    const u32 down = save.keys.menu(raw);
    const keys::Kept before = save.keys;
    bool out = false, yes = false;
    int hit = -1;
    for (int i = 0; i < n; i++) {
        if (raw & keys::BIT[i]) hit = i;
        if (held & keys::BIT[i]) f[i].press = 1;
    }
    touchPosition p;
    const bool finger = held & KEY_TOUCH && test::touch(p);
    static float lx, ly;
    int touched = -1, row = -1;
    if (finger) {
        lx = p.px; ly = p.py;
        if (raw & KEY_TOUCH) {
            for (int i = 0; i < n; i++) if (std::fabs(p.px - f[i].x) < 16 && std::fabs(p.py - f[i].y) < 16) touched = i;
            for (int r = 0; r < ROWS; r++) if (p.py >= LINE[r] && p.py < LINE[r + 1]) row = r;
        }
    }
    const int was = pick;
    if (grab >= 0) {                                                               // a finger has one: it goes into the lane it is let go over
        if (finger) f[grab].vx = (lx - f[grab].x) * .4f, f[grab].vy = (ly - f[grab].y) * .4f, f[grab].x += f[grab].vx, f[grab].y += f[grab].vy;
        else {
            const int to = ly < LINE[1] ? 0 : ly < LINE[2] ? 1 : ly < LINE[3] ? 2 : ly < LINE[4] ? 3 : -1;
            if (to >= 0 && to != save.keys.job[grab]) { pick = to; give(grab, to); } else snd::play(SFX_STEP, .6f);
            grab = -1;
        }
    } else if (asks) {
        wait += 1 / 60.f;
        if (touched >= 0) hit = touched;
        if (hit >= 0) {
            if (save.keys.job[hit] == pick) { asks = false; show(pick); snd::play(SFX_STEP); }      // it is there already
            else give(hit, pick);
        } else if (raw & KEY_START || row >= 0 || wait > 12) { asks = false; snd::play(SFX_BACK); }
        else if (raw & (KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT)) snd::play(SFX_NO, .7f);              // these always steer
    } else {
        if (down & KEY_UP) pick = (pick + ROWS - 1) % ROWS;
        if (down & KEY_DOWN) pick = (pick + 1) % ROWS;
        int by = down & KEY_LEFT ? -1 : down & KEY_RIGHT ? 1 : 0;
        yes = down & (KEY_A | KEY_START);
        if (touched >= 0) grab = touched, f[grab].press = 1, pick = save.keys.job[grab];
        else if (row >= 0) { if (row == pick) yes = true; pick = row; if (row == STICK && lx > 196) by = lx > 250 ? 1 : -1, yes = false; }
        if (hit >= 0 && !(down & (KEY_A | KEY_B | KEY_UP))) show(save.keys.job[hit]), snd::play(SFX_KNOCK, .5f, 1.3f);
        if (pick < keys::JOBS) { if (yes) { asks = true; wait = 0; snd::play(SFX_FLICK); } }
        else if (pick == MENUS) { if (yes || by) { save.keys.swap ^= 1; snd::play(SFX_FLICK, 1, save.keys.swap ? .9f : 1.1f); } }
        else if (by || yes) { const int v = std::clamp(save.keys.speed + (by ? by : 1), 1, 5); if (v != save.keys.speed) save.keys.speed = (u8)v, snd::play(SFX_FLICK, 1, by < 0 ? .9f : 1.1f); }
        if (raw & KEY_SELECT) { if (!save.keys.usual()) { save.keys.first(); for (Float& b : f) b.press = 1; snd::play(SFX_HOP); } else snd::play(SFX_NO, .6f); }
        else if (down & KEY_B) { snd::play(SFX_BACK); out = true; }
    }
    if (pick != was) { lanes.spill(); quiet = 60; snd::play(SFX_STEP, 1, 1 + .05f * (ROWS - pick)); }
    lanes.pour(LINE[pick] / 2, LINE[pick + 1] / 2, INKS[pick], pick < keys::JOBS ? 92 : 80);
    if (std::memcmp(&before, &save.keys, sizeof before)) storeSave();              // at once: the console may be shut
    swim();
    return out;
}

// What the job is, shown by a block no bigger than the lane.
void Controls::block(int j, float x, float y) const {
    const float u = act[j];
    constexpr float K = 6;
    auto cells = [&](float cx, float cy, float a, int color, const signed char (*c)[2], float alpha) {      // four squares, turned about their middle
        const float s = std::sin(a), q = std::cos(a);
        for (int k = 0; k < 4; k++) for (int in = 0; in < 2; in++) {
            const float h = in ? K / 2 - 1.4f : K / 2 + .2f, mx = c[k][0] * K / 2, my = c[k][1] * K / 2;
            float px[4], py[4];
            for (int e = 0; e < 4; e++) { const float ex = mx + (e & 1 ? h : -h), ey = my + (e & 2 ? h : -h); px[e] = cx + ex * q - ey * s; py[e] = cy + ex * s + ey * q; }
            const u32 col = (in ? limbs::blend(kInk[color] | 0xFF000000, 0xFFFFFFFF, .35f) : kInk[color] | 0xFF000000) & (0xFFFFFF | (u32)(alpha * 255) << 24);
            gfx::tri(px[0], py[0], px[1], py[1], px[2], py[2], col); gfx::tri(px[1], py[1], px[3], py[3], px[2], py[2], col);
        }
    };
    static constexpr signed char T[4][2] = {{-2, 1}, {0, 1}, {2, 1}, {0, -1}}, O[4][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    // a dark window in the tiles, so that it can be seen on any sand
    gfx::rect(x - 15, y - 15, 30, 30, 0xFFF0F6F0); gfx::rect(x - 13, y - 13, 26, 26, 0xFF4A3410);
    if (j < 2) {
        const float s = j ? -1.f : 1.f, g = u > 0 ? 1 - std::exp(-u * 7) * std::cos(u * 9) : 0;
        cells(x, y, (turns[j] + s * g) * 1.570796f, j ? 2 : 1, T, 1);
    } else if (j == keys::HOLD) {                                                  // one is put on the shelf, and the one from the shelf comes down
        const float g = ease(u * 2);
        gfx::rect(x - 11, y - 1, 22, 1, 0xFF8C7038);
        const float a = u > 0 ? g : 0;
        cells(x - 5 * std::sin(a * 3.14159f), y + 6 - 13 * a, 0, 3, O, 1);
        cells(x + 5 * std::sin(a * 3.14159f), y - 7 + 13 * a, 0, 2, O, 1);
    } else {
        const float g = u > 0 ? std::min(1.f, u * u * 60) : 0, back = u > .8f ? ease((u - .8f) * 5) : 0;
        if (g >= 1) for (int k = 0; k < 6; k++) { const float q = std::min(1.f, (u - .13f) * 3), dx = (k - 2.5f) * 4.4f * q; gfx::rect(x + dx - 1, y + 11 - 14 * q * (1 - q) * (1 + k % 3 * .4f), 2, 2, kInk[4] | 0xFF000000); }
        if (g < 1) cells(x, y - 7 + 14 * g, 0, 4, O, 1);
        else { cells(x, y + 7, 0, 4, O, 1 - back); if (back > 0) cells(x, y - 7 - 4 * (1 - back), 0, 4, O, back); }
    }
}

void Controls::draw(const Lanes& lanes) const {
    lanes.backdrop();
    lanes.sand_();
    for (const Ring& r : ring) if (r.t < 30) {                                    // where one went under
        const float w = 8 + r.t * .9f, v = 1 - r.t / 30.f;
        const u32 c = 0xFFFFFF | (u32)(v * 170) << 24;
        for (int k = 0; k < 12; k++) { const float a = k * .5236f, e = a + .5236f; gfx::line(r.x + std::cos(a) * w, r.y + std::sin(a) * w * .5f, r.x + std::cos(e) * w, r.y + std::sin(e) * w * .5f, 1.5f, c); }
    }
    for (int j = 0; j < ROWS; j++) {
        const bool on = j == pick;
        const float y = middle(j);
        if (j < keys::JOBS) block(j, 24, y);
        const float x = j < keys::JOBS ? 47 : 12, k = .74f;
        if (on && INKS[j] != 2 && INKS[j] != 4) gfx::label(FONT_HEAD, NAME[j], x, y - 9, gfx::WHITE, 0, k);
        else gfx::text(FONT_HEAD, NAME[j], x, y - 9, gfx::INK, 0, k);
    }
    for (int i = 1; i <= ROWS; i++) gfx::rope(0, 320, LINE[i], t / 60.f, i * 1.9f, .7f);
    // A and B in the menus: they trade places
    {
        const float y = middle(MENUS), c = ease(cross), hop = 7 * std::sin(c * 3.14159f);
        const float ax = 176 + 70 * c, bx = 246 - 70 * c;
        gfx::sprite(SPR_BIG_B, bx, y - 9 + hop * .6f); gfx::sprite(SPR_BIG_A, ax, y - 9 - hop);
        gfx::text(FONT_TEXT, "YES", 198, y - 5, gfx::INK); gfx::text(FONT_TEXT, "BACK", 268, y - 5, gfx::INK);
    }
    {
        const float y = middle(STICK);
        gfx::rect(200, y - 1, 104, 2, 0xFF38302A);
        for (int b = 0; b < 5; b++) if (b < save.keys.speed) gfx::sprite(SPR_BEAD_RED, 206 + b * 20, y - 8 + 1.6f * std::sin(t * .06f + b), 1.7f); else gfx::rect(211 + b * 20, y - 3, 4, 6, 0xFF38302A);
    }
    if (slot > .05f) {                                                             // the empty place
        const float y = middle(pick) + 1, r = 13 + 1.2f * std::sin(t * .13f);
        for (int k = 0; k < 10; k++) { const float a = k * .62832f + t * .03f, e = a + .36f; gfx::line(RIGHT_ + std::cos(a) * r, y + std::sin(a) * r, RIGHT_ + std::cos(e) * r, y + std::sin(e) * r, 2, 0xF0FCFA | (u32)(slot * 255) << 24); }
    }
    const int n = keys::there(stick::second());
    for (int i = 0; i < n; i++) { const float lift = i == grab ? 5 : 0; gfx::rect(f[i].x - 12, f[i].y + 9 + lift, 24, 4, 0x40281400); }
    foam::begin();
    for (int i = 0; i < n; i++) {
        const Float& b = f[i];
        const float bob = 1.1f * std::sin(t * .055f + i * 1.7f), nudge = asks && save.keys.job[i] != pick ? .10f * std::sin(t * .22f + i) : 0, z = 296 + 5 * b.press - (i == grab ? 14 : 0) + i * .5f;
        const V3 at = limbs::room(b.x, b.y + bob, z);
        C3D_Mtx w;
        Mtx_Identity(&w);
        Mtx_Translate(&w, at.x, at.y, at.z, true);
        Mtx_RotateZ(&w, -b.roll + nudge + .05f * std::sin(t * .04f + i * 2.1f), true);
        Mtx_RotateX(&w, .36f, true);
        Mtx_RotateY(&w, .10f * std::sin(t * .031f + i * 1.3f), true);
        const float s = SIZE * (1 + .10f * b.press);
        Mtx_Scale(&w, s, s, s);
        foam::draw(i, w, 1, foam::NORTH, t * .1f);
    }
    foam::end();
    if (asks) bar("\11NEVER MIND"); else bar(pick < keys::JOBS ? "\1CHANGE" : pick == MENUS ? "\1SWAP" : "\10SPEED", save.keys.usual() ? "\2BACK" : "\12RESET  \2BACK");
}
