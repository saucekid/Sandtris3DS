#include "foam.h"
#include "gfx.h"
#include "limbs.h"
#include <algorithm>
#include <cmath>

namespace foam {
namespace {
// The buttons are cut out of two sheets of pool foam, one colour on another, with round edges. The pad has a dent for the thumb.
scene::Mesh plate, cap, pad, arrow, float_[4], corner[2], nub, letter[keys::BUTTONS];
constexpr u32 SKIN = 0xFFD8E0DA, SHEET[4] = {limbs::RED, 0xFF1FC0F6, 0xFFF07A2E, 0xFF52C832};
constexpr float LONG = 33, HALF = 12.5f, FACE = -10;
u32 shade(u32 c, float f) { u32 o = 0xFF000000; for (int k = 0; k < 24; k += 8) o |= (u32)std::min(255.f, (c >> k & 255) * f) << k; return o; }
u32 pale(u32 c, float f) { u32 o = 0xFF000000; for (int k = 0; k < 24; k += 8) { const float v = c >> k & 255; o |= (u32)(v + (245 - v) * f) << k; } return o; }
// An outline, the way out of it at each point, the sheet on top and the one under it. The middle has to see all of the outline.
void sheet(Builder& b, const V3* at, const V3* out, int n, u32 top, u32 under) {
    const u32 low = shade(under, .72f);
    const struct { float in, z, up; u32 c; } row[] = {                             // from the back over the edge: how far in, how deep, how much it faces you
        {2.5f, 8, -.6f, low}, {0, 6, 0, under}, {0, -.2f, 0, under}, {.7f, 0, 0, low}, {.7f, -.7f, 0, low}, {0, -.9f, 0, shade(top, .83f)},
        {0, -6.4f, .1f, shade(top, .92f)}, {.9f, -8.6f, .7f, pale(top, .15f)}, {2.8f, -9.8f, 1.6f, pale(top, .5f)}, {4.6f, FACE, 9, top}};
    const int rows = sizeof row / sizeof *row, base = b.v;
    for (const auto& r : row) for (int k = 0; k < n; k++) { const V3 p = at[k] - out[k] * r.in; b.m.v[b.v++] = {{p.x, p.y, r.z}, norm(out[k] + V3{0, 0, -r.up}), .5f, .5f, r.c}; }
    for (int j = 0; j < rows - 1; j++) for (int k = 0; k < n; k++) { const int a = base + j * n + k, c = base + j * n + (k + 1) % n; for (int e : {a, c, a + n, c, c + n, a + n}) b.m.i[b.i++] = (u16)e; }
    const int mid = b.v, last = base + (rows - 1) * n;
    b.m.v[b.v++] = {{0, 0, FACE}, {0, 0, -1}, .5f, .5f, top};
    for (int k = 0; k < n; k++) for (int e : {mid, last + k, last + (k + 1) % n}) b.m.i[b.i++] = (u16)e;
}
// A letter of foam rope, pressed flat: strokes with round ends, 23 high.
void rope(Builder& b, std::initializer_list<V3> way, u32 c, float x) {
    V3 p[16]; float r[16]; int n = 1;
    for (const V3 v : way) p[n] = v + V3{x, 0, FACE}, r[n++] = 2.7f;
    p[0] = p[1] - norm(p[2] - p[1]) * 1.9f; p[n] = p[n - 1] + norm(p[n - 1] - p[n - 2]) * 1.9f; r[0] = r[n] = .4f;
    b.tube(p, r, n + 1, 8, c, .5f);
}
void spell(Builder& b, char l, u32 c, float x = 0) {
    constexpr float T = 9, W_ = 7;
    switch (l) {
    case 'A': rope(b, {{-W_ - 1, -T, 0}, {0, T, 0}}, c, x); rope(b, {{W_ + 1, -T, 0}, {0, T, 0}}, c, x); rope(b, {{-5, -3.2f, 0}, {5, -3.2f, 0}}, c, x); break;
    case 'B': rope(b, {{-5.5f, -T, 0}, {-5.5f, T, 0}}, c, x); rope(b, {{-5.5f, T, 0}, {1, T, 0}, {4.6f, 7, 0}, {4.6f, 2.8f, 0}, {1, .6f, 0}, {-5.5f, .6f, 0}}, c, x); rope(b, {{1, .6f, 0}, {5.6f, -1.6f, 0}, {5.6f, -6.6f, 0}, {1.6f, -T, 0}, {-5.5f, -T, 0}}, c, x); break;
    case 'X': rope(b, {{-W_, -T, 0}, {W_, T, 0}}, c, x); rope(b, {{-W_, T, 0}, {W_, -T, 0}}, c, x); break;
    case 'Y': rope(b, {{-W_, T, 0}, {0, 0, 0}, {0, -T, 0}}, c, x); rope(b, {{W_, T, 0}, {0, 0, 0}}, c, x); break;
    case 'Z': rope(b, {{-5.5f, T, 0}, {5.5f, T, 0}}, c, x); rope(b, {{5.5f, T, 0}, {-5.5f, -T, 0}}, c, x); rope(b, {{-5.5f, -T, 0}, {5.5f, -T, 0}}, c, x); break;
    case 'L': rope(b, {{-5, T, 0}, {-5, -T, 0}}, c, x); rope(b, {{-5, -T, 0}, {6, -T, 0}}, c, x); break;
    case 'R': rope(b, {{-5.5f, -T, 0}, {-5.5f, T, 0}}, c, x); rope(b, {{-5.5f, T, 0}, {1.4f, T, 0}, {5, 6.8f, 0}, {5, 2.2f, 0}, {1.4f, -.4f, 0}, {-5.5f, -.4f, 0}}, c, x); rope(b, {{.6f, -.4f, 0}, {6, -T, 0}}, c, x); break;
    }
}
}
void cut() {
    if (pad.ni) return;
    static constexpr int STEP = 4, ROUND = 4 * 3 * STEP;
    V3 at[ROUND], out[ROUND];
    int n = 0;
    for (int q = 0; q < 4; q++) {                                                  // an arm: two round corners, then the hollow one before the next arm
        const float ca = q == 0 ? 1.f : q == 2 ? -1.f : 0, sa = q == 1 ? 1.f : q == 3 ? -1.f : 0;
        for (int c = 0; c < 3; c++) for (int k = 0; k < STEP; k++) {
            const float r = c == 2 ? 3.5f : 5.5f, a = (c == 0 ? -90 + 30 * k : c == 1 ? 30 * k : 270 - 30 * k) * .0174533f, s = c == 2 ? -1.f : 1.f;
            const V3 mid = c == 0 ? V3{LONG - r, r - HALF, 0} : c == 1 ? V3{LONG - r, HALF - r, 0} : V3{HALF + r, HALF + r, 0};
            const V3 d = {std::cos(a), std::sin(a), 0}, p = mid + d * r, o = d * s;
            at[n] = {p.x * ca - p.y * sa, p.x * sa + p.y * ca, 0}; out[n++] = {o.x * ca - o.y * sa, o.x * sa + o.y * ca, 0};
        }
    }
    pad = limbs::made([&](Builder& b) {
        sheet(b, at, out, ROUND, SKIN, limbs::RED);
        const int dent = b.v;                                                     // the dent: its far side is in the light, its near one in the shade
        for (int j = 0; j < 3; j++) for (int k = 0; k < 20; k++) { const float a = k * .314159f, r = j == 0 ? 8.f : j == 1 ? 6.6f : .1f, c = std::cos(a), s = std::sin(a); b.m.v[b.v++] = {{c * r, s * r, FACE - .25f}, j == 1 ? norm({-c, -s, -1.1f}) : V3{0, 0, -1}, .5f, .5f, j ? 0xFFB4C0BA : SKIN}; }
        for (int j = 0; j < 2; j++) for (int k = 0; k < 20; k++) { const int a = dent + j * 20 + k, c = dent + j * 20 + (k + 1) % 20; for (int e : {a, c, a + 20, c, c + 20, a + 20}) b.m.i[b.i++] = (u16)e; }
    });
    arrow = limbs::made([](Builder& b) {                                          // white, so it can be inked; it points up
        for (const V3 p : {V3{-6.4f, 17, 0}, V3{6.4f, 17, 0}, V3{0, 26, 0}}) b.m.v[b.v++] = {p, {0, 0, -1}, .5f, .5f, ~0u};
        for (int k = 0; k < 3; k++) b.m.i[b.i++] = (u16)k;
    });
    constexpr int RIM_ = 72;                                                        // A and B: ribbed at the rim, as the lane floats are
    V3 p[RIM_], o[RIM_];
    for (int k = 0; k < RIM_; k++) { const float a = k * 6.283185f / RIM_, c = std::cos(a), q = std::sin(a), R = 29 + .9f * std::cos(a * 12); p[k] = {c * R, q * R, 0}; o[k] = {c, q, 0}; }
    for (int k = 0; k < 4; k++) float_[k] = limbs::made([&](Builder& b) { sheet(b, p, o, RIM_, SHEET[k], SKIN); });
    n = 0;                                                                          // L: round at the outer corner of the console, straight on the inside
    static constexpr struct { float x, y, r; int from; } C[4] = {{38, -19, 6, -90}, {38, 19, 6, 0}, {-38, 19, 25, 90}, {-38, -19, 6, 180}};
    for (const auto& c : C) for (int k = 0; k <= 7; k++) { const float a = (c.from + 90.f * k / 7) * .0174533f; const V3 d = {std::cos(a), std::sin(a), 0}; o[n] = d; p[n++] = V3{c.x + (c.x < 0 ? c.r : -c.r), c.y + (c.y < 0 ? c.r : -c.r), 0} + d * c.r; }
    corner[0] = limbs::made([&](Builder& b) { sheet(b, p, o, n, SKIN, limbs::RED); });
    for (int k = 0; k < n; k++) p[k].x = -p[k].x, o[k].x = -o[k].x;                 // R is L the other way round
    corner[1] = limbs::made([&](Builder& b) { sheet(b, p, o, n, SKIN, limbs::RED); });
    n = 0;                                                                          // ZL and ZR: small, and round on all sides
    for (int c = 0; c < 4; c++) for (int k = 0; k <= 7; k++) { const float a = (c * 90 - 90 + 90.f * k / 7) * .0174533f; const V3 d = {std::cos(a), std::sin(a), 0}; o[n] = d; p[n++] = V3{c < 2 ? 19.f : -19.f, c == 1 || c == 2 ? 4.f : -4.f, 0} + d * 14; }
    nub = limbs::made([&](Builder& b) { sheet(b, p, o, n, SKIN, limbs::RED); });
    for (int m = 0; m < 2; m++) {
        for (int k = 0; k < RIM_; k++) { const float a = k * 6.283185f / RIM_, c = std::cos(a), q = std::sin(a), R = m ? 21 : 33; p[k] = {c * R, q * R, 0}; o[k] = {c, q, 0}; }
        (m ? cap : plate) = limbs::made([&](Builder& b) {
            sheet(b, p, o, RIM_, m ? SKIN : 0xFF6E5A34, m ? limbs::RED : SKIN);
            if (!m) return;
            static constexpr struct { float r, up; u32 c; } bowl[4] = {{16, 0, SKIN}, {14.2f, 1.1f, 0xFFA8B4AE}, {9, .5f, 0xFFBCC8C2}, {.1f, 0, 0xFFC8D2CC}};      // hollow, for the thumb
            const int at = b.v;
            for (const auto& w : bowl) for (int k = 0; k < 24; k++) { const float a = k * .261799f, c = std::cos(a), q = std::sin(a); b.m.v[b.v++] = {{c * w.r, q * w.r, FACE - .3f}, norm({-c * w.up, -q * w.up, -1}), .5f, .5f, w.c}; }
            for (int j = 0; j < 3; j++) for (int k = 0; k < 24; k++) { const int a = at + j * 24 + k, c = at + j * 24 + (k + 1) % 24; for (int e : {a, c, a + 24, c, c + 24, a + 24}) b.m.i[b.i++] = (u16)e; }
        });
    }
    for (int k = 0; k < keys::BUTTONS; k++) if (k != keys::UP) letter[k] = limbs::made([&](Builder& b) {
        const u32 c = k == keys::A || k == keys::X ? 0xFFF4FAF8 : limbs::INK;
        if (k < keys::UP) spell(b, "ABXYLR"[k], c); else spell(b, 'Z', c, -9), spell(b, k == keys::ZL ? 'L' : 'R', c, 9);
    });
}
void begin() {
    scene::flat(gfx::shaken());
    if (scene::Mesh m = scene::fresh(4, 6); m.v) {                                // in front of all that has been drawn: this only clears the depth
        const float w = 200, z = 330;
        const V3 p[4] = {{-w, w, z}, {w, w, z}, {-w, -w, z}, {w, -w, z}};
        for (int k = 0; k < 4; k++) m.v[k] = {p[k], {0, 0, -1}, .5f, .5f, ~0u};
        static constexpr u16 I[6] = {0, 1, 2, 1, 3, 2};
        std::copy(I, I + 6, m.i);
        C3D_Mtx one; Mtx_Identity(&one);
        scene::Look l; l.wipe = true;
        scene::draw(m, one, l);
        scene::band(true);
    }
}
void end() { scene::end(); gfx::over(); }
void draw(int button, const C3D_Mtx& at, float alpha, int arms, float beat, float slide) {
    scene::Look l;
    l.shine = .10f; l.rim = .14f; l.tint[3] = alpha;
    if (button == STICK) {
        scene::draw(plate, at, l);
        C3D_Mtx a = at;
        Mtx_Translate(&a, slide, 0, -13, true);
        scene::draw(cap, a, l);
        return;
    }
    if (button != keys::UP) {
        scene::draw(button < 4 ? float_[button] : button < keys::UP ? corner[button - keys::L] : nub, at, l);
        C3D_Mtx a = at;
        Mtx_Scale(&a, button < keys::UP ? 1.3f : .95f, button < keys::UP ? 1.3f : .95f, 1);
        scene::draw(letter[button], a, l);
        return;
    }
    scene::draw(pad, at, l);
    for (int k = 0; k < 4; k++) {                                                 // up, left, down, right
        const bool meant = arms >> k & 1;
        C3D_Mtx a = at;
        Mtx_Translate(&a, 0, 0, FACE - .3f, true);
        Mtx_RotateZ(&a, k * 1.570796f, true);
        const float grow = meant ? 1.16f + .06f * std::sin(beat) : 1;
        Mtx_Translate(&a, 0, 21 * (1 - grow), 0, true);
        Mtx_Scale(&a, grow, grow, 1);
        scene::Look q;
        const u32 ink = meant ? limbs::RED : limbs::INK;
        for (int j = 0; j < 3; j++) q.tint[j] = (ink >> (8 * j) & 255) / 255.f;
        q.lit = q.rim = 0; q.tint[3] = alpha;
        scene::draw(arrow, a, q);
    }
}
}
