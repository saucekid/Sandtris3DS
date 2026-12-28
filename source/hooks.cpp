#include "hooks.h"
#include "atlas.h"
#include "audio.h"
#include "limbs.h"
#include "tank.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr int SHOWS[3][3] = {{0, 0, 0}, {0, 1, 0}, {1, 1, 1}};          // some: the one in the middle
constexpr float AT[3] = {137, 171, 205};
constexpr const char* HOW[3] = {"NONE", "SOME", "MANY"};
}
void Hooks::reset(u8 r) {
    now = r; up = false; slide = sv = 0; row = 0; lamp = 0;
    for (int q = 0; q < 2; q++) { hop[q] = 0; for (int k = 0; k < 3; k++) thing[q][k] = {}, thing[q][k].on = SHOWS[level(q)][k], thing[q][k].y = thing[q][k].on ? 0 : 240; }
}
void Hooks::set(u8 r) {
    if (r == now) return;
    for (int q = 0; q < 2; q++) {
        const int was = level(q), is = q ? r >> 2 : r & 3;
        if (was == is) continue;
        hop[q] = 1;
        for (int k = 0, n = 0; k < 3; k++) {
            Thing& a = thing[q][k];
            if (a.on == (bool)SHOWS[is][k]) continue;
            a.on = !a.on;
            if (a.on) { a.y = -60; a.v = 0; a.wait = 1 + 7 * n++; } else a.wait = 1 + 5 * n++, a.v = -1.2f;
        }
    }
    now = r;
}
void Hooks::turn(int r, int by, u8& rules) const {
    const int v = (level(r) + by + 3) % 3;
    rules = r ? (u8)((now & 3) | v << 2) : (u8)((now & 12) | v);
}
bool Hooks::key(u32 down, u8& rules) {
    if (!up) return false;
    if (down & (KEY_UP | KEY_DOWN)) { row = !row; snd::play(SFX_STEP); }
    const int by = down & KEY_LEFT ? -1 : down & KEY_RIGHT ? 1 : 0;
    if (!by) return false;
    if (!mine) { snd::play(SFX_NO, .7f); return false; }
    turn(row, by, rules);
    snd::play(SFX_FLICK);
    return true;
}
bool Hooks::touch(int x, int y, u8& rules) {
    if (!up || slide < .8f || x < L - 4 || x > L + W + 4 || y < RAIL - 6 || y > SHELF + HIGH + 6) return false;
    row = y > 72;
    if (!mine) { snd::play(SFX_NO, .7f); return false; }
    turn(row, 1, rules);
    snd::play(SFX_FLICK);
    return true;
}
void Hooks::step() {
    t++;
    sv = (sv + ((up ? 1.f : 0.f) - slide) * .045f) * .78f;
    slide += sv;
    if (!up && slide < .002f) slide = sv = 0;
    lamp += ((mine && here && up ? 1.f : 0.f) - lamp) * .2f;
    frame.go(L - 5, row ? 74 : RAIL - 3, W + 10, 47);
    for (int q = 0; q < 2; q++) {
        hop[q] *= .88f;
        for (int k = 0; k < 3; k++) {
            Thing& a = thing[q][k];
            if (a.wait > 1) { a.wait--; continue; }
            if (a.on) {                                                    // in from above: it bounces once on its hook, or on the board
                a.v += .55f; a.y += a.v;
                if (a.y > 0) {
                    if (a.v > 1.2f && slide > .5f) { snd::play(q ? SFX_KNOCK : SFX_CLANK, .4f, 1.1f + .1f * k, (AT[k] - 160) / 200); a.sv += (k - 1) * .05f + .07f; }
                    a.y = 0; a.v = a.v > 1.2f ? -a.v * .34f : 0;
                }
            } else if (a.y < 240) a.v += .42f, a.y += a.v;                  // off it, and away downwards
            a.sv = (a.sv - a.sway * .035f + (q ? 0 : .0004f * std::sin(t * .05f + k * 2))) * .975f;
            a.sway += a.sv;
        }
    }
}
void Hooks::draw(const Pail& pail, const C3D_Mtx* onto) const {
    if (slide <= 0) return;
    static constexpr int DYE[3] = {2, 1, 3};
    for (int k = 0; k < 3; k++) if (const Thing& a = thing[0][k]; a.on || a.y < 240) {
        const float y = RAIL + HIGH + 5 + a.y + off();
        if (y > -40) pail.draw(DYE[k], limbs::room(AT[k], y, 300), 0, a.sway, 1.15f, onto, .9f);
    }
}
void Hooks::flat() const {
    if (slide <= 0) return;
    const float o = std::round(off());
    auto board = [&](float y, const char* name, int r) {
        y += o;
        gfx::rect(L + 2, y + 3, W, HIGH, 0x50281400);
        gfx::rect(L, y, W, HIGH, 0xFFF0FAFA); gfx::rect(L, y + HIGH - 2, W, 2, 0xFFC8D4D2);
        gfx::rect(L + 2, y + 5, 2, 2, 0xFF9C9C88); gfx::rect(L + W - 4, y + 5, 2, 2, 0xFF9C9C88);         // screwed on
        gfx::text(FONT_TEXT, name, L + 8, y + 1, gfx::INK, 0, .8f);
        const float x = L + W - 29, k = .8f * (1 + .25f * hop[r]);
        gfx::text(FONT_TEXT, HOW[level(r)], x, y + 6.5f - 7 * k, 0xFFC0501C, .5f, k);
        if (lamp > .05f && row == r) for (int s = -1; s < 2; s += 2) {                                      // it can be turned either way
            const float p = x + s * (22 + std::sin(t * .12f)), c = y + 6;
            gfx::tri(p, c - 4, p, c + 4, p + s * 4, c, (u32)(lamp * 255) << 24 | 0x3A3AE0);
        }
    };
    for (int k = 0; k < 3; k++) {                                                                           // hooks
        const float x = AT[k] - 1, y = RAIL + HIGH + o;
        gfx::rect(x, y, 2, 4, 0xFFB8BCB0); gfx::rect(x, y + 4, 4, 2, 0xFFDCE0D8); gfx::rect(x + 3, y + 2, 2, 3, 0xFFB8BCB0);
    }
    gfx::crisp(true);
    static constexpr int TOY[3] = {SPR_DYE_1 + 3, SPR_NET_1 + 2, SPR_PLUG_1};
    for (int k = 0; k < 3; k++) if (const Thing& a = thing[1][k]; a.on || a.y < 240) {
        const float y = std::round(SHELF - 22 + a.y + o);
        if (y < -24) continue;
        if (a.on && a.y > -3) gfx::rect(AT[k] - 8, SHELF - 1 + o, 20, 2, 0x50281400);
        gfx::sprite(TOY[k], AT[k] - 11, y, 2);
    }
    gfx::crisp(false);
    board(RAIL, "BUCKETS", 0);
    board(SHELF, "TOYS", 1);
    if (!mine) gfx::label(FONT_SMALL, "THE HOST SETS THESE", L + W / 2.f, SHELF + HIGH + 5 + o, gfx::WHITE, .5f);
    if (lamp > .5f) { gfx::shake(o); frame.draw(t); gfx::shake(0); }
}
