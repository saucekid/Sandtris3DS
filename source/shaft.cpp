#include "shaft.h"
#include "pail.h"
#include "pump.h"
#include "scene.h"
#include "tank.h"
#include "views.h"
#include <algorithm>
#include <cmath>
using namespace scene;
using namespace sand;
namespace {
constexpr float FRONT = 400, BACK = 474, STEP = 176;                      // the glass is the screen itself; one depth is so far down the shaft
gfx::Canvas tile;
Mesh out;
int nv, ni;
u32 mul(u32 c, float k) { auto f = [&](int at) { return (u32)std::min(255.f, (c >> at & 255) * k) << at; }; return (c & 0xFF000000) | f(0) | f(8) | f(16); }
void four(V3 a, V3 b, V3 c, V3 d, u32 ca, u32 cb, float ua = 0, float va = 0, float ub = 0, float vb = 0) {      // a, b along the top; c, d below them
    if (nv + 4 > out.nv || ni + 6 > out.ni) return;
    const V3 n = {0, 0, -1};
    out.v[nv] = {a, n, ua, va, ca}; out.v[nv + 1] = {b, n, ub, va, ca}; out.v[nv + 2] = {c, n, ua, vb, cb}; out.v[nv + 3] = {d, n, ub, vb, cb};
    for (int k : {0, 1, 2, 1, 3, 2}) out.i[ni++] = (u16)(nv + k);
    nv += 4;
}
bool open(int v, int i) { out = scene::fresh(v, i); nv = ni = 0; return out.nv; }
}

bool Shaft::init() {
    if (!views::init()) return false;
    if (tile.w) return true;
    if (!tile.init(64, 64, 64, 64)) return false;
    C3D_TexSetWrap(&tile.tex, GPU_REPEAT, GPU_REPEAT);
    C3D_TexSetFilter(&tile.tex, GPU_LINEAR, GPU_LINEAR);
    for (int y = 0; y < 32; y++) for (int x = 0; x < 64; x++) {
        const u32 h = (u32)(x / 16 * 7 + y / 16 * 13 + 3) * 2654435761u;
        const int cx = x % 16, cy = y % 16;
        float v = .84f + .07f * (h >> 28) / 15.f;                         // no two tiles are quite the same
        if (cx == 0 || cy == 0) v = .72f;
        else if (cx == 1 || cy == 1) v += .04f;
        else if (cx == 15 || cy == 15) v -= .03f;
        const u16 c = (u16)(v * 31);
        // eight lines of tile, then eight with nothing in them: the wall is laid in bands
        tile.data()[gfx::swizX[x] + (y >> 3) * 2 * 64 * 8 + gfx::swizY[0][y & 7]] = (u16)(c << 11 | c << 6 | c << 1 | 1);
    }
    tile.flush();
    return true;
}

void Shaft::move(const Board& b, float deep, float jolt, float gravity, bool busy) {
    clock++;
    quiet += ((busy ? 1.f : 0.f) - quiet) * .04f;
    if (at < 0 || std::fabs(deep - at) > 3) { at = deep; fall = 0; }
    const float before = fall;
    fall = (fall + (deep - at) * .012f) * .88f;                          // a little past it, and back
    at += fall;
    // A pendulum. A slam kicks it away from where the piece came down, a drop of the tank shakes it, and it always hangs the way things fall.
    if (std::fabs(jolt) > knocked + .5f) spin += (b.px + 24 < W / 2 ? 1 : -1) * std::min(std::fabs(jolt), 6.f) * .011f;
    knocked = std::fabs(jolt);
    spin += (fall - before) * 1.6f * (swing < 0 ? -1 : 1) - .012f * std::cos(gravity * (float)M_PI) * std::sin(swing) + (gravity > .5f ? .0006f : 0);
    spin = std::clamp(spin * .982f, -.2f, .2f);
    swing = std::remainder(swing + spin, 2 * (float)M_PI);
    // Its light: clear, or the colour that is being cleared, or a slow amber when the sand stands high.
    const bool high = b.topRow() < RIM + 40 && !b.over;
    alarm += ((high ? 1.f : 0.f) - alarm) * .04f;
    const float beat = alarm * (.65f + .35f * std::sin(b.ticks * .09f));
    float to[3] = {.72f + .28f * beat, .95f - .30f * beat, .84f - .66f * beat};
    if (b.clearT && b.clearColor && b.clearColor < 5) for (int q = 0; q < 3; q++) to[q] = .25f + .95f * (kInk[b.clearColor] >> 8 * q & 255) / 255.f;
    static constexpr float day[3] = {1.75f, 1.62f, 1.25f};
    for (int q = 0; q < 3; q++) to[q] += (day[q] - to[q]) * sun;
    for (int q = 0; q < 3; q++) light[q] += (to[q] - light[q]) * (b.clearT ? .22f : .06f);
}

void Shaft::fresh() {
    for (int k = 0; k < N; k++) { edge[0][k] = VISIBLE; edge[1][k] = 0; known[0][k] = known[1][k] = false; }
}

void Shaft::look(const Board& b, bool upside, const u16* grain, int front, int low) {
    over = upside;
    const int way = upside ? -W : W;
    const u8* top = b.cells() + (upside ? H - 1 : RIM) * W;
    for (int k = turn++ & 1; k < N; k += 2) for (int side = 0; side < 2; side++) {      // every other one in turn
        // From the floor (or the lid) through the sand to where it stops. A clump still in the air is not part of it, and a thing lying on it is no sand.
        const int step = side ? way : -way;
        const u8 *c = top + k * 2 + (side ? 0 : (VISIBLE - 1) * way), *last = nullptr;
        int reach = 0;
        for (int r = 0, gap = 0; r < VISIBLE && gap < 5; r++, c += step) {
            if (!*c) gap++;
            else { gap = 0; if (!fixed(*c)) { last = c; reach = r + 1; } }
        }
        if (low) { reach = side ? 0 : low < 0 ? 0 : std::max(0, reach - low); if (!reach) last = nullptr; }      // it has run out so far already
        float& e = edge[side][k];
        e += ((side ? reach : VISIBLE - reach) - e) * .45f;
        if (!last) continue;
        const u16 v = grain[(*last & ~SHADE & 127) | 8];                  // bleached and wet sand have colours of their own
        const bool light = *last & GOING && k * 2 < front;
        for (int q = 0; q < 3; q++) {
            const float now = light ? 255 : (v >> (11 - 5 * q) & 31) * 8.2f;
            float& x = ink[side][k][q];
            x += (now - x) * (known[side][k] ? .3f : 1);
        }
        known[side][k] = true;
    }
}

void Shaft::keep(const C3D_Tex* tex, bool wipe) {
    if (!ni || parts == PARTS) return;
    out.nv = nv; out.ni = ni;
    part[parts++] = {out, tex, wipe};
}

void Shaft::draw(const Board& b, float tx, float ty, float jolt, int eye, bool full) {
    C3D_Mtx v;
    Mtx_Identity(&v);
    const float slide = gfx::eyes() > 1 ? gfx::slider() * 7 : 0;
    camera(v, 2 * std::atan(120 / FRONT), 400 / 240.f, 200, view ? 2000 : 500, eye ? slide : -slide, FRONT, -jolt / 120);
    band(true);
    const int sy = (int)std::lround(ty + jolt);
    C3D_SetScissor(GPU_SCISSOR_NORMAL, std::max(0, 240 - (sy + VISIBLE)), (u32)(400 - (tx + W)), 240 - std::max(0, sy), (u32)(400 - tx));
    if (!eye) { parts = places = 0; build(b, tx, ty, full); }                     // the same shapes serve both eyes
    C3D_Mtx one;
    Mtx_Identity(&one);
    if (covers && parts) { Look l; l.wipe = true; scene::draw(part[parts - 1].m, one, l); band(true); }
    for (int k = 0; k < places; k++) {
        Look l;
        l.tex = place[k].tex; l.lit = l.rim = l.shine = 0;
        std::copy(place[k].tint, place[k].tint + 4, l.tint);
        scene::draw(place[k].m, place[k].at, l);
    }
    for (int k = 0; k < parts; k++) {
        Look l;
        l.tex = part[k].tex; l.wipe = part[k].wipe; l.lit = l.rim = l.shine = 0;
        scene::draw(part[k].m, one, l);
    }
    C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
}

void Shaft::build(const Board& b, float tx, float ty, bool full) {
    const float x0 = tx - 200, x1 = x0 + W, y1 = 120 - ty, y0 = y1 - VISIBLE, run = at * STEP, T = 64;
    // Where the lamp is, and what a tile gets of its light: worked out at the corners of a coarse net, in the shader's place.
    const V3 lamp = {(x0 + x1) / 2 + W * .75f * std::sin(swing), (y0 + y1) / 2 + (VISIBLE / 2 + 4) * std::cos(swing), FRONT + 40};
    auto lit = [&](V3 p, u32 c, float least) {
        const V3 d = p - lamp;
        const float g = (1.05f - .3f * quiet) / (1 + (d.x * d.x + d.y * d.y + d.z * d.z) * (1 / 6400.f));
        u32 o = c & 0xFF000000;
        for (int q = 0; q < 3; q++) o |= (u32)std::min(255.f, (c >> 8 * q & 255) * (least + .55f * sun * reach + g * light[q])) << 8 * q;
        return o;
    };
    auto panel = [&](V3 o, V3 a, V3 d, int nu, int nv_, u32 c, float least, float u0, float ua, float v0, float vd) {      // from the corner o along a and d
        const int base = nv;
        if (nv + (nu + 1) * (nv_ + 1) > out.nv || ni + nu * nv_ * 6 > out.ni) return;
        for (int y = 0; y <= nv_; y++) for (int x = 0; x <= nu; x++) {
            const float s = x / (float)nu, t = y / (float)nv_;
            const V3 p = o + a * s + d * t;
            out.v[nv++] = {p, {0, 0, -1}, u0 + ua * s, v0 + vd * t, lit(p, c, least)};
        }
        for (int y = 0; y < nv_; y++) for (int x = 0; x < nu; x++) for (int e : {0, 1, nu + 1, 1, nu + 2, nu + 1}) out.i[ni++] = (u16)(base + y * (nu + 1) + x + e);
    };
    constexpr u32 WALL = 0xFF7C6C22, LID = 0xFF3E3410;
    const u32 SIDE = view ? 0xFF443E16 : 0xFF5E501A, FLOOR = view ? 0xFF50481C : 0xFF80722E;      // in a forest it is plain glass: courses of tiles would lie across it as stripes
    const float va = -run / T, DEEP = BACK - FRONT;
    const views::Skin* skin = views::skin(view);
    if (view) {
        float tone[3];
        static constexpr float plain[3] = {.72f, .95f, .84f};
        for (int q = 0; q < 3; q++) tone[q] = std::min(1.35f, (.88f - .26f * quiet) * (.78f + .22f * light[q] / plain[q]) + .18f * sun * reach);
        places = views::build(view, tx, ty, at, clock, tone, place);
    }
    if (covers && !view && open(4, 6)) {                                            // the tiles have gaps; nothing in the hall may show through them
        four({x0 - 90, y1 + 60, BACK + 2}, {x1 + 90, y1 + 60, BACK + 2}, {x0 - 90, y0 - 60, BACK + 2}, {x1 + 90, y0 - 60, BACK + 2}, 0xFF584610, 0xFF483A0E);
        keep(nullptr);
    }
    if (open(180, 700)) {
        if (!view) panel({x0, y1, BACK}, {W, 0, 0}, {0, -VISIBLE, 0}, 6, 9, WALL, .42f, 0, W / T, va, -VISIBLE / T);
        if (skin) {                                                       // lined like the room it goes through
            const float S = skin->size, vs = -run / S;
            panel({x0, y1, FRONT}, {0, 0, DEEP}, {0, -VISIBLE, 0}, 2, 9, skin->side, .62f, 0, DEEP / S, vs, -VISIBLE / S);
            panel({x1, y1, FRONT}, {0, 0, DEEP}, {0, -VISIBLE, 0}, 2, 9, skin->side, .62f, 0, DEEP / S, vs, -VISIBLE / S);
            panel({x0, y0, BACK}, {W, 0, 0}, {0, 0, -DEEP}, 6, 2, skin->floor, .66f, 0, W / S, 0, DEEP / S);
            panel({x0, y1, FRONT}, {W, 0, 0}, {0, 0, DEEP}, 6, 2, skin->lid, .60f, 0, W / S, 0, DEEP / S);
        } else {
        panel({x0, y1, FRONT}, {0, 0, DEEP}, {0, -VISIBLE, 0}, 2, 9, SIDE, .36f, 0, DEEP / T, va, -VISIBLE / T);
        panel({x1, y1, FRONT}, {0, 0, DEEP}, {0, -VISIBLE, 0}, 2, 9, SIDE, .36f, 0, DEEP / T, va, -VISIBLE / T);
        panel({x0, y0, BACK}, {W, 0, 0}, {0, 0, -DEEP}, 6, 2, FLOOR, .46f, 0, W / 48.f, 0, DEEP / 48);      // the tank's own floor and lid: these do not go by
        panel({x0, y1, FRONT}, {W, 0, 0}, {0, 0, DEEP}, 6, 2, LID, .40f, 0, W / 48.f, 0, DEEP / 48);
        }
        keep(skin ? skin->tex : view ? nullptr : &tile.tex);
    }
    if (open(160, 240)) {
        // one course of darker tiles at every depth, so that you see it go by
        for (float y = y1 - 28 + std::fmod(run, STEP); y > y0 && !view; y -= STEP) four({x0, y, BACK - .2f}, {x1, y, BACK - .2f}, {x0, y - 16, BACK - .2f}, {x1, y - 16, BACK - .2f}, 0x48281400, 0x48281400);
        if (skin) for (int side = 0; side < 2; side++) {                  // a post at the back of each side, and a band at every half depth
            const float x = side ? x1 - .5f : x0 + .5f;
            for (float y = y1 - 20 + std::fmod(run, STEP / 2); y > y0; y -= STEP / 2) four({x, y, FRONT}, {x, y, BACK}, {x, y - 7, FRONT}, {x, y - 7, BACK}, skin->band, skin->shade);
            four({x, y1, BACK - 9}, {x, y1, BACK}, {x, y0, BACK - 9}, {x, y0, BACK}, skin->band, skin->shade);
        }
        // where wall, floor and lid meet it is darker
        constexpr u32 DIM = 0x90180C02, NONE = 0x00180C02;
        const float z = BACK - .4f, e = 14;
        four({x0, y1, z}, {x1, y1, z}, {x0, y1 - e, z}, {x1, y1 - e, z}, DIM, NONE);
        four({x0, y0 + e, z}, {x1, y0 + e, z}, {x0, y0, z}, {x1, y0, z}, NONE, DIM);
        four({x0, y1, z}, {x0, y0, z}, {x0 + 9, y1, z}, {x0 + 9, y0, z}, DIM, NONE);
        four({x1, y1, z}, {x1, y0, z}, {x1 - 9, y1, z}, {x1 - 9, y0, z}, DIM, NONE);
        four({x0, y0 + .4f, BACK}, {x1, y0 + .4f, BACK}, {x0, y0 + .4f, BACK - 18}, {x1, y0 + .4f, BACK - 18}, DIM, NONE);
        four({x0, y1 - .4f, BACK}, {x1, y1 - .4f, BACK}, {x0, y1 - .4f, BACK - 18}, {x1, y1 - .4f, BACK - 18}, DIM, NONE);
        // a gutter across the floor
        const float ga = FRONT + 30, gb = FRONT + 42, gy = y0 + .6f;
        four({x0, gy, gb}, {x1, gy, gb}, {x0, gy, ga}, {x1, gy, ga}, 0xFF1E1004, 0xFF2C1A08);
        four({x0, gy + .3f, ga}, {x1, gy + .3f, ga}, {x0, gy + .3f, ga - 2}, {x1, gy + .3f, ga - 2}, skin ? skin->metal : 0xFF74682E, skin ? skin->shade : 0xFF5C5020);
        // the hatch in the lid the pieces come through, in a steel rim
        const float ha = x0 + 30, hb = x1 - 30, hy = y1 - .6f, h0 = FRONT + 12, h1 = BACK - 18;
        four({ha - 3, hy, h0 - 3}, {hb + 3, hy, h0 - 3}, {ha - 3, hy, h1 + 3}, {hb + 3, hy, h1 + 3}, skin ? skin->shade : 0xFF50461C, skin ? skin->metal : 0xFF6C602C);
        four({ha, hy - .3f, h0}, {hb, hy - .3f, h0}, {ha, hy - .3f, h1}, {hb, hy - .3f, h1}, 0xFF0C0602, 0xFF1C1006);
        if (sun > .01f) {                                                 // the beam: a wide one with a brighter one inside, each a little askew
            const float len = VISIBLE * reach;
            for (int g = 0; g < 2; g++) {
                const float in = g ? 14.f : 0.f, z1 = BACK - 24 - g * 8, a = x0 + 32 + in, c = x1 - 32 - in, lean = 6 * std::sin(swing), out = (g ? 10 : 24) * reach;
                const u32 hi = 0xB8EEFF | (u32)((g ? 96 : 100) * sun) << 24, low = 0xB8EEFF | (u32)((g ? 48 : 40) * sun * reach) << 24;
                four({a, y1, z1}, {c, y1, z1}, {a - out + lean, y1 - len, z1}, {c + out + lean, y1 - len, z1}, hi, low);
            }
        }
        if (sun > .01f) for (int k = 0; k < 16; k++) {                    // dust hangs in it, and turns
            const float w = b.ticks * (.006f + k % 5 * .0011f) + k * 2.4f, down = (k * 37 % 97) / 97.f * .86f + .05f + .03f * std::sin(w), half = 26 + 20 * down, z = FRONT + 14 + k * 7 % 40;
            if (down > reach) continue;
            const float x = (x0 + x1) / 2 + half * std::sin(k * 1.7f + w * .6f), y = y1 - VISIBLE * down, s = k % 3 ? 1.1f : 1.7f;
            const u32 c = 0xD0F6FF | (u32)(sun * (110 + 100 * std::sin(w * 3))) << 24;
            four({x - s, y + s, z}, {x + s, y + s, z}, {x - s, y - s, z}, {x + s, y - s, z}, c, c);
        }
        for (int g = 0; g < 2; g++) {                                     // light lying on the glass
            const float x = x0 + 34 + g * 17, w = g ? 4.f : 11.f;
            four({x, y1, FRONT + 3}, {x + w, y1, FRONT + 3}, {x - 34, y1 - 96, FRONT + 3}, {x - 34 + w, y1 - 96, FRONT + 3}, 0x14FFFFFF, 0x04FFFFFF);
        }
        keep(nullptr);
    }
    // The sand is flat, on the glass. Right behind it is its own colour in the dark, so that no gap between the grains looks through to the wall.
    if (full) for (int side = 0; side < 2; side++) {
        const float *h = edge[side], base = side ? 0 : VISIBLE, in = side ? -4 : 4;
        bool any = false;
        for (int k = 0; k < N; k++) any |= side ? h[k] > 4 : h[k] < VISIBLE - 4;
        if (!any || !open(N * 4, N * 6)) continue;
        for (int k = 0; k < N; k++) {
            float y = h[k];
            for (int q : {std::max(k - 1, 0), std::min(k + 1, N - 1)}) y = side ? std::min(y, h[q]) : std::max(y, h[q]);      // never past the edge
            y += in;
            if (side ? y < 1 : y > VISIBLE - 1) continue;
            const float* q = ink[side][k];
            auto f = [&](int i, float m) { return (u32)std::clamp(q[i] * m, 0.f, 255.f); };
            const u32 a = 0xFF000000 | f(2, .5f) << 16 | f(1, .5f) << 8 | f(0, .5f), c = mul(a, .8f);
            four({x0 + k * 2, y1 - y, FRONT + 2}, {x0 + k * 2 + 2, y1 - y, FRONT + 2}, {x0 + k * 2, y1 - base, FRONT + 2}, {x0 + k * 2 + 2, y1 - base, FRONT + 2}, a, c);
        }
        keep(nullptr);
    }
    if (full && !view && b.pieceLive && !b.over && open(16, 24)) {                // its shadow lies on the back wall
        for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (b.piece.at(r, c)) {
            const float row = b.py - RIM + r * CELL, x = x0 + b.px + c * CELL + 6, y = (over ? y0 + row + CELL : y1 - row) - 8;
            four({x, y, BACK - 1.5f}, {x + CELL, y, BACK - 1.5f}, {x, y - CELL, BACK - 1.5f}, {x + CELL, y - CELL, BACK - 1.5f}, 0x68281400, 0x68281400);
        }
        keep(nullptr);
    }
    if (open(4, 6)) {                                                    // and all that comes later is in front of it
        four({x0, y1 + 9, FRONT}, {x1, y1 + 9, FRONT}, {x0, y0 - 9, FRONT}, {x1, y0 - 9, FRONT}, ~0u, ~0u);
        keep(nullptr, true);
    }
}
void Shaft::close() { scene::end(); }
