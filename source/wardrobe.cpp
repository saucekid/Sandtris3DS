// What the kiosk hangs on a Mii: hats that are things from the pool put on a head, and swimsuits that notice how they are moved.
#include "wardrobe.h"
#include "wraps.h"
#include "mii.h"
#include "selftest.h"
#include "shape.h"
#include "tank.h"
#include <cmath>

using namespace scene;
namespace {
constexpr float PI = (float)M_PI;
constexpr u32 RED = 0xFF3A4BFF, YELLOW = 0xFF1FC6FF, BLUE = 0xFFFF6D3D, GREEN = 0xFF5AD63C, WHITE = 0xFFF2FCFC, NAVY = 0xFF4A2E0C, SKY = 0xFFF6CE82, ORANGE = 0xFF2A82FF, STEEL = 0xFFCEC8B4, BRASS = 0xFF4AA6DC, PINK = 0xFFA88AFF;
u32 blend(u32 a, u32 b, float k) { u32 o = 0xFF000000; for (int s = 0; s < 24; s += 8) o |= (u32)((a >> s & 255) * (1 - k) + (b >> s & 255) * k) << s; return o; }
float noise(int x, int y) { u32 n = (u32)x * 374761393u + (u32)y * 668265263u; n = (n ^ n >> 13) * 1274126177u; return (n ^ n >> 16) % 1000 / 1000.f; }

// Rings of an oval thing from the bottom up: its size at each height as a part of ex and ez. Two rings in one place make a hard edge.
template <class C> void lathe(Builder& b, V3 c, float ex, float ez, const float (*p)[2], int n, int sides, C color) {
    const int base = b.v;
    for (int j = 0; j < n; j++) {
        int lo = std::max(0, j - 1), hi = std::min(n - 1, j + 1);
        if (j && p[j][0] == p[j - 1][0] && p[j][1] == p[j - 1][1]) lo = j;
        if (j < n - 1 && p[j][0] == p[j + 1][0] && p[j][1] == p[j + 1][1]) hi = j;
        const float dr = (p[hi][0] - p[lo][0]) * ex, dy = p[hi][1] - p[lo][1];
        for (int k = 0; k < sides; k++) {
            const float a = 2 * PI * k / sides, s = std::sin(a), q = std::cos(a);
            b.m.v[b.v++] = {c + V3{p[j][0] * ex * s, p[j][1], p[j][0] * ez * q}, norm({dy * s, -dr, dy * q}), .5f, .5f, color(j, a)};
        }
    }
    for (int j = 0; j < n - 1; j++) for (int k = 0; k < sides; k++) { const int a = base + j * sides + k, d = base + j * sides + (k + 1) % sides; for (int e : {a, d, a + sides, d, d + sides, a + sides}) b.m.i[b.i++] = (u16)e; }
}
void quad(Builder& b, V3 p0, V3 p1, V3 p2, V3 p3, u32 c, V3 n) {
    const int o = b.v;
    for (V3 p : {p0, p1, p2, p3}) b.m.v[b.v++] = {p, n, .5f, .5f, c};
    for (int e : {0, 1, 2, 1, 3, 2}) b.m.i[b.i++] = (u16)(o + e);
}
}

namespace wardrobe {
void hat(int k, const Head& h, Made& out) {
    std::vector<Vert> v(5000), w(1500); std::vector<u16> i(20000), l(6000);
    Builder b, o; b.m = {v.data(), i.data(), 0, 0}; o.m = {w.data(), l.data(), 0, 0};
    const V3 R = h.R;
    const float Y = h.y;
    auto level = [&](float f) { return Y + R.y * f; };
    auto wide = [&](float f) { return std::sqrt(1 - f * f) * 1.05f; };
    // Where a hat that was cut for this height sits on this head. Heads are not eggs: a console's are squarer, and there is hair on them. So it goes up,
    // and grows a little, until the head fits through its rim and the hair under it keeps half its bulk. Nobody's head gets flattened by a hat.
    float ring[24][2] = {};                                                                     // skin and half the hair, looked up by height
    auto seat = [&](float f, float& y, float& x, float& z) {
        const float w = wide(f);
        float best = 1e9f, up = 0, grow = 1;
        for (int s = 0; s < 5; s++) for (int q = 0; q <= 16; q += 2) {
            const float big = 1 + .04f * s, at = level(f) + q - Y, cost = q + 70 * (big - 1);
            if (cost >= best) continue;
            float over = 0;                                                                     // how far the head sticks out of it at worst, and the hair on the whole
            for (int n = 0; n < 16; n++) {
                const float a = n * PI / 8; const V3 rim = {R.x * w * big * std::sin(a), at, R.z * w * big * std::cos(a)};
                const float l = len(rim), skin = h.skin(rim * (1 / l)), hair = std::min(h.reach(rim * (1 / l)), skin + 12);
                over = std::max(over, skin + .8f - l); ring[n][0] = (skin + hair) * .5f - l;
            }
            float mean = 0; for (int n = 0; n < 16; n++) mean += std::max(0.f, ring[n][0]) / 16;
            if (over <= 0 && mean < 1.0f) best = cost, up = q, grow = big;
        }
        if (best > 1e8f) up = 10, grow = 1.12f;
        y = level(f) + up; x = R.x * w * grow; z = R.z * w * grow;
        const float fy = (y - Y) / R.y, fw = w * grow;
        out.edge = std::atan2(fw, fy); out.room = std::sqrt(fy * fy + fw * fw) * .965f;
    };
    if (k == JELLYFISH) out.edge = 1.26f, out.room = 1.07f;
    if (k == DIVER) out.edge = 3.2f, out.room = 1.16f;
    auto band = [&](float front, float back, float thick, u32 c, V3* keep = nullptr) {              // tight round the hair
        V3 p[26]; float r[26], far[25], even[25];                                               // it starts at the back and laps over itself: no ends to be seen
        for (int q = 0; q <= 24; q++) { const float a = 2 * PI * q / 24 + PI, th = back + (front - back) * (.5f + .5f * std::cos(a)); p[q] = norm({R.x * std::sin(th) * std::sin(a), R.y * std::cos(th), R.z * std::sin(th) * std::cos(a)}); far[q] = h.reach(p[q]) + thick * .6f; r[q] = thick; }
        for (int n = 0; n < 3; n++) { for (int q = 0; q < 25; q++) even[q] = std::max(far[q], (far[(q + 23) % 24] + far[(q + 1) % 24]) * .5f); std::copy(even, even + 25, far); }
        for (int q = 0; q < 25; q++) p[q] = V3{0, Y, 0} + p[q] * far[q];
        p[25] = p[1]; r[25] = r[1];
        b.tube(p, r, 26, 6, c);
        if (keep) std::copy(p, p + 25, keep);
    };
    float crest = 0;                                                                            // of the hair, beside the middle: that is where the points of a head meet
    if (k >= HATS || k >= NOODLES) for (int q = 0; q < 8; q++) { const V3 d = norm({.16f * std::sin(q * .785f + .2f), 1, .16f * std::cos(q * .785f + .2f)}); crest = std::max(crest, Y + h.reach(d)); }
    out.crest = crest;
    auto pailOf = [&](Builder& to, float y, float x, float z, float tall, u32 c) {              // upside down, with its white stripe
        const float p[][2] = {{.98f, 0}, {1.05f, -1}, {1.10f, .6f}, {1.07f, 3}, {1.01f, 3.2f}, {.94f, tall * .40f}, {.94f, tall * .40f}, {.90f, tall * .56f}, {.90f, tall * .56f}, {.80f, tall * .96f}, {.76f, tall}, {.76f, tall}, {.58f, tall}, {.56f, tall - 1.5f}, {0, tall - 1.5f}};
        lathe(to, {0, y, 0}, x, z, p, 15, 24, [c](int j, float) { return j == 6 || j == 7 ? WHITE : c; });
    };
    switch (k) {
    case RAIN: {                                                                                // small, grey, and just for this one head
        static const float puff[][4] = {{0, 0, 0, 11}, {-12, -2, 1, 8.5f}, {12, -1.5f, -1, 9}, {-5, 6, -2, 8.5f}, {6, 6.5f, 1, 9}, {2, -1, 9, 7.5f}, {-3, -1, -9, 7.5f}, {-19, -4, 0, 5}, {19.5f, -4, 0, 5.5f}};
        for (auto& p : puff) o.ball({p[0] * .95f, p[1] * .8f, p[2] * .9f}, {0, 1, 0}, p[3] * .86f, .86f, p[1] > 3 ? 0xFFC8B8A4 : 0xFFAE9A84);
        out.pivot = {0, crest + 17, 0}; out.way = Made::TURN; out.shine = .05f;
        break; }
    case SNAIL: {
        const V3 p[7] = {{-13, .2f, 0}, {-9, 1.2f, 0}, {-2, 2.2f, 0}, {5, 2.4f, 0}, {9, 4.2f, 0}, {11.5f, 7, 0}, {12.6f, 8.4f, 0}}; const float r[7] = {.3f, 1.8f, 3.0f, 3.0f, 2.7f, 2.5f, .8f};
        o.tube(p, r, 7, 8, 0xFF8CC8E8);
        for (int s = -1; s <= 1; s += 2) {
            const V3 e[3] = {{11.4f, 8, s * 1.0f}, {12.8f, 11.5f, s * 2.0f}, {13.6f, 13.6f, s * 2.6f}}; const float w_[3] = {.6f, .5f, .5f};
            o.tube(e, w_, 3, 5, 0xFF8CC8E8); o.ball(e[2], {0, 1, 0}, 1.2f, 1, NAVY);
        }
        o.ball({-2, 9.5f, 0}, {0, 0, 1}, 8.4f, .52f, RED);
        for (int s = -1; s <= 1; s += 2) {                                                      // the coil, on both sides
            V3 c[16]; float w_[16];
            for (int q = 0; q < 16; q++) { const float a = -.6f + q * .62f, far = 7.4f - q * .44f; c[q] = {-2 + far * std::cos(a), 9.5f + far * std::sin(a), s * (2.0f + .17f * q)}; w_[q] = 1.35f - q * .04f; }
            o.tube(c, w_, 16, 6, 0xFFB8E0F8);
        }
        out.pivot = {0, Y, 0}; out.way = Made::CRAWL; out.shine = .4f;
        break; }
    case HOURGLASS: {
        const float y = 0;
        static const float foot[][2] = {{0, 0}, {15, 0}, {15, 0}, {15.5f, 1.5f}, {15, 3.6f}, {15, 3.6f}, {0, 3.6f}};
        for (float at : {0.f, 41.f}) lathe(b, {0, y + at, 0}, 1, 1, foot, 7, 20, [](int, float) { return RED; });
        for (int q = 0; q < 3; q++) { const float a = q * 2.094f + .52f; const V3 p[2] = {{12.4f * std::sin(a), y + 3, 12.4f * std::cos(a)}, {12.4f * std::sin(a), y + 42, 12.4f * std::cos(a)}}; const float r[2] = {1.3f, 1.3f}; b.tube(p, r, 2, 6, WHITE); }
        static const float low[][2] = {{9.4f, 4}, {9.6f, 8}, {7.6f, 12}, {3, 16.6f}, {0, 18.6f}}, high[][2] = {{0, 23}, {1.4f, 23.6f}, {5.6f, 29}, {8.4f, 33}, {8.4f, 33}, {4, 32}, {0, 31}};
        lathe(b, {0, y, 0}, 1, 1, low, 5, 16, [](int, float) { return YELLOW; }); lathe(b, {0, y, 0}, 1, 1, high, 7, 16, [](int, float) { return YELLOW; });
        const V3 s[2] = {{0, y + 16, 0}, {0, y + 24, 0}}; const float sr[2] = {.6f, .6f}; b.tube(s, sr, 2, 5, YELLOW);
        static const float glass[][2] = {{10.6f, 3.6f}, {11, 8}, {9, 13}, {3.4f, 19.6f}, {1.7f, 22.3f}, {3.4f, 25}, {9, 31.6f}, {11, 36.6f}, {10.6f, 41}};
        lathe(o, {0, y, 0}, 1, 1, glass, 9, 20, [](int, float) { return 0x48FFF4E0u; });
        for (Builder* q : {&b, &o}) for (int n = 0; n < q->v; n++) { V3& e = q->m.v[n].p; e = {e.x * .86f, crest - 2.5f + e.y * .70f, e.z * .86f}; }      // no taller than the screen has room for
        out.way = Made::STILL; out.shine = .6f;
        break; }
    case WRAP: {                                                                                // a towel round wet hair: folded over at the front, twisted, and tucked in on top
        const float g = R.y / 32; float y, x, z; seat(.34f, y, x, z);
        const float p[][2] = {{1.0f, -2}, {1.10f, 0}, {1.13f, 5 * g}, {1.10f, 11 * g}, {1.03f, 17 * g}, {.90f, 23 * g}, {.70f, 28 * g}, {.44f, 32 * g}, {0, 34 * g}};
        lathe(b, {0, y, 0}, x, z, p, 9, 28, [](int, float) { return WHITE; });
        for (int s = -1; s <= 1; s += 2) {                                                      // two folds that cross over the forehead
            V3 c[9]; float w_[9];
            for (int q = 0; q < 9; q++) { const float u = q / 8.f, a = s * (-.42f + 2.3f * u), at = 1.08f - .13f * std::sin(u * 1.5f); c[q] = {x * at * std::sin(a), y + (4 + 15 * std::sin(u * 1.5f)) * g, z * at * std::cos(a)}; w_[q] = 5.2f - 3.4f * u; }
            b.tube(c, w_, 9, 8, s > 0 ? WHITE : 0xFFE6EEEC);
        }
        V3 c[15]; float w_[15];                                                                 // the twisted end goes round once on top
        for (int q = 0; q < 15; q++) { const float u = q / 14.f, a = .2f + u * 6.6f, far = 13.5f * (1 - u * .72f); c[q] = {far * std::sin(a), y + (31 + 9 * u) * g, far * std::cos(a)}; w_[q] = q ? 5.6f - 2.2f * u : 2; }
        b.tube(c, w_, 15, 8, 0xFFE6EEEC);
        for (int q = 0; q < 2; q++) { V3 e[29]; float er[29]; for (int j = 0; j <= 28; j++) { const float a = 2 * PI * j / 28; e[j] = {x * 1.115f * std::sin(a), y + (1.5f + q * 3.6f) * g, z * 1.115f * std::cos(a)}; er[j] = 1.1f; } b.tube(e, er, 29, 5, q ? RED : BLUE); }
        out.shine = .02f;
        break; }
    case TIN: {                                                                                 // whoever drains one colour gets the rest of the tin
        const float tall = 36; float y, x, z; seat(.38f, y, x, z);
        const float p[][2] = {{.98f, 1}, {1.02f, -1}, {1.08f, 0}, {1.08f, 3}, {1.02f, 4}, {1.02f, 8}, {1.02f, 8}, {1.02f, 27}, {1.02f, 27}, {1.02f, tall - 3}, {1.07f, tall - 2}, {1.07f, tall}, {1.0f, tall}, {.98f, tall - 2.5f}, {0, tall - 2.5f}};
        lathe(b, {0, y, 0}, x, z, p, 15, 28, [](int j, float) { return j == 6 || j == 7 ? YELLOW : STEEL; });
        static const float run[9] = {.10f, .16f, .58f, .30f, .44f, .22f, .50f, .26f, .06f};
        for (int n = 0; n < 9; n++) {                                                           // it follows whatever is under it
            const float a = n * 2 * PI / 9 + .35f, th0 = out.edge - .06f; V3 q_[7]; float w_[7];
            for (int q = 0; q < 7; q++) { const float th = th0 + (run[n] + .10f) * q / 6; const V3 d = norm({R.x * std::sin(th) * std::sin(a), R.y * std::cos(th), R.z * std::sin(th) * std::cos(a)}); q_[q] = V3{0, Y, 0} + d * (h.reach(d) + .9f); w_[q] = q < 5 ? 2.9f - .15f * q : q == 5 ? 3.2f : 1.4f; }
            b.tube(q_, w_, 7, 7, YELLOW);
        }
        V3 e[29]; float er[29]; for (int j = 0; j <= 28; j++) { const float a = 2 * PI * j / 28; e[j] = {x * 1.04f * std::sin(a), y - 1, z * 1.04f * std::cos(a)}; er[j] = 2.4f; } b.tube(e, er, 29, 6, YELLOW);
        const float c = std::cos(.10f), s = std::sin(.10f);
        for (int q = 0; q < b.v; q++) if (v[q].p.y > y + 4.5f) { Vert& e_ = v[q]; const float up = e_.p.y - y - 4; e_.p.x -= up * s; e_.p.y = y + 4 + up * c; }
        out.shine = .5f;
        break; }
    case STACK: {
        float y, x, z; seat(.30f, y, x, z);
        pailOf(b, y, x, z, 24, RED);
        pailOf(o, -4, x * .80f, z * .80f, 16, BLUE);
        pailOf(o, 8, x * .62f, z * .62f, 13, YELLOW);
        out.pivot = {0, y + 24, 0}; out.way = Made::WOBBLE; out.shine = .3f;
        break; }
    case LEGS: {                                                                                // somebody dived in from the other side: the sand closes round the waist, the legs are made anew every frame (mii.cpp)
        static const float p[][2] = {{20, -9}, {18.5f, -5}, {15, -1.2f}, {11, 1.6f}, {8.6f, 3.0f}, {7, 3.2f}, {0, 2}};
        lathe(b, {0, crest, 0}, 1, 1, p, 7, 20, [](int j, float a) { const float n = noise(j * 7 + 3, (int)(a * 9)); return n < .3f ? blend(YELLOW, 0xFF2A6CB0, .28f) : n > .8f ? blend(YELLOW, WHITE, .35f) : YELLOW; });
        out.shine = .05f;
        break; }
    case CUP: {                                                                                 // white foam. Crews send such cups down on the outside of their submarines, and they come back tiny
        static const float wall[][2] = {{0, 0}, {10.4f, 0}, {10.4f, 0}, {11, 1.2f}, {12.1f, 9}, {12.1f, 9}, {13.0f, 16}, {13.0f, 16}, {13.4f, 18.6f}, {13.4f, 18.6f}, {14.4f, 26}, {16.0f, 26.4f}, {16.2f, 27.6f}, {15.6f, 28.8f}};
        lathe(o, {0, 0, 0}, 1, 1, wall, 14, 24, [](int j, float) { return j == 5 || j == 6 ? BLUE : j == 7 || j == 8 ? RED : WHITE; });
        static const float lid[][2] = {{15.6f, 28.4f}, {15.4f, 30.2f}, {14.2f, 30.6f}, {13.2f, 30.6f}, {12.4f, 33.4f}, {12.4f, 33.4f}, {0, 33.8f}};
        lathe(o, {0, 0, 0}, 1, 1, lid, 7, 24, [](int, float) { return blend(WHITE, SKY, .30f); });
        const V3 straw[5] = {{3, 30, 0}, {4.6f, 40, 0}, {6.2f, 43.4f, 0}, {9, 45, 0}, {15, 47.4f, 0}}; const float sr[5] = {1.7f, 1.7f, 1.7f, 1.7f, 1.7f};
        o.tube(straw, sr, 5, 7, YELLOW);
        for (int n = 0; n < o.v; n++) w[n].p = {w[n].p.x * .90f, w[n].p.y * .66f, w[n].p.z * .90f};      // no taller than the screen has room for
        out.pivot = {0, crest - 2.2f, 0}; out.way = Made::SHRINK; out.shine = .12f;
        break; }
    case BUCKET: {
        float y, x, z; seat(.30f, y, x, z);
        static const float p[][2] = {{.98f, 0}, {1.05f, -1}, {1.10f, .6f}, {1.07f, 3}, {1.01f, 3.2f}, {.94f, 15}, {.94f, 15}, {.90f, 21}, {.90f, 21}, {.80f, 36}, {.76f, 37.5f}, {.76f, 37.5f}, {.58f, 37.5f}, {.56f, 36}, {0, 36}};
        lathe(b, {0, y, 0}, x, z, p, 15, 24, [](int j, float a) { return j == 6 || j == 7 ? std::fmod(a * 12 / PI + .01f, 2) < 1 ? WHITE : WHITE : RED; });
        for (int s = -1; s <= 1; s += 2) b.ball({s * x * 1.04f, y + 6, 0}, {(float)s, 0, 0}, 3.2f, .7f, WHITE);
        V3 q[13]; float r[13];
        for (int j = 0; j <= 12; j++) { const float a = PI * j / 12; q[j] = {std::cos(a) * x * 1.09f, -std::sin(a) * z * 1.50f, 0}; r[j] = j > 4 && j < 8 ? 2.3f : 1.2f; }
        o.tube(q, r, 13, 6, WHITE);
        out.pivot = {0, y + 6, 0}; out.way = Made::SWING;
        break; }
    case VISOR: {
        V3 p[25];
        band(1.06f, 1.42f, 3.0f, WHITE, p);
        for (int under = 0; under < 2; under++) {
            const int base = b.v;
            for (int q = 0; q <= 16; q++) {
                const float a = (q / 16.f - .5f) * 2.7f, at = (a / (2 * PI) + .5f) * 24;
                const int n = (int)at; const V3 in = mix(p[n % 24], p[(n + 1) % 24], at - n), d = {std::sin(a), 0, std::cos(a)};
                const float reach = 21 * std::pow(std::max(0.f, std::cos(a * 1.12f)), .55f);
                for (int e = 0; e < 3; e++) { const float u = e / 2.f; b.m.v[b.v++] = {in + d * (reach * u) + V3{0, -1 - 5.5f * u * u - under * .9f, 0}, norm(V3{d.x * .25f, under ? -1.f : 1.f, d.z * .25f}), .5f, .5f, under ? 0xFF20309C : e == 2 ? blend(RED, WHITE, .25f) : RED}; }
            }
            for (int q = 0; q < 16; q++) for (int e = 0; e < 2; e++) { const int a = base + q * 3 + e; for (int g : {a, a + 1, a + 3, a + 1, a + 4, a + 3}) b.m.i[b.i++] = (u16)g; }
        }
        break; }
    case BOAT: {                                                                                // folded from a page of the pool's paper
        float y, x, z; seat(.43f, y, x, z); x *= 1.04f; z *= 1.04f;
        constexpr int N = 40;
        auto clear = [&](V3 p, float room) {                                                                // a head is round and a fold is flat: the paper bulges where the head would come through
            const V3 d = p - V3{0, Y, 0}; const float l = len(d); const V3 e = d * (1 / l);
            const float hair = out.room / std::sqrt(e.x * e.x / (R.x * R.x) + e.y * e.y / (R.y * R.y) + e.z * e.z / (R.z * R.z));
            return V3{0, Y, 0} + e * std::max(l, std::max(hair, h.skin(e) + .7f) + room);
        };
        for (int part = 0; part < 2; part++) {                                                  // the crown, and the brim turned up round it
            const int base = b.v, rows = part ? 3 : 9;
            for (int q = 0; q <= N; q++) {
                const float a = 2 * PI * q / N, s = std::sin(a), c = std::cos(a), side = std::fabs(s), long_ = 1 + .16f * side * side * side;
                const V3 foot = {x * s * long_, y, z * c}, top = part ? V3{x * s * (long_ + .15f) , y + 9 + 9 * side * side, z * c * 1.10f} : V3{x * s * .92f, y + 4 + 38 * (1 - side), 0};
                const V3 n = norm({s * .5f, part ? -.1f : .45f, c >= 0 ? 1.f : -1.f});
                const float u = .5f + s * .48f * (c >= 0 ? 1 : -1);
                for (int r = 0; r < rows; r++) {
                    const float t = r / (rows - 1.f), v0 = part ? 0 : .30f, v1 = part ? .22f : 1 - .6f * side; const V3 p = foot + (top - foot) * t;
                    b.m.v[b.v++] = {clear(p, part ? 3.6f - 1.2f * t : 2.0f), n, u, v0 + (v1 - v0) * t, !part && r == rows - 1 ? 0xFFE4ECEC : WHITE};
                }
            }
            for (int q = 0; q < N; q++) for (int r = 0; r + 1 < rows; r++) for (int e : {0, 1, rows, 1, rows + 1, rows}) b.m.i[b.i++] = (u16)(base + q * rows + r + e);
        }
        out.print = true;
        break; }
    case PARASOL: {
        V3 ring_[25]; band(1.02f, 1.36f, 2.2f, WHITE, ring_);
        float top = 0;                                                                          // straight up is where the points of a head meet: ask beside it
        for (int q = 0; q < 8; q++) { const V3 d = norm({.16f * std::sin(q * .785f + .2f), 1, .16f * std::cos(q * .785f + .2f)}); top = std::max(top, Y + h.reach(d)); }
        for (int s = -1; s <= 1; s += 2) { V3 p[7] = {ring_[s > 0 ? 18 : 6]}; float r[7] = {1.5f}; for (int q = 1; q < 5; q++) { const float g = 1.19f - q * .22f; const V3 d = norm({s * std::sin(g) * R.x, std::cos(g) * R.y, 0}); p[q] = V3{0, Y, 0} + d * (h.reach(d) + 1.2f); r[q] = 1.4f; } p[5] = {s * 7.f, top + 2.5f, 0}; p[6] = {0, top + 6, 0}; r[5] = 1.4f; r[6] = 1.2f; b.tube(p, r, 7, 6, WHITE); }
        const V3 p[2] = {{0, top - 1, 0}, {0, top + 23, 0}}; const float r[2] = {1.5f, 1.5f}; b.tube(p, r, 2, 6, STEEL);
        static const u32 panel[8] = {RED, WHITE, YELLOW, WHITE, BLUE, WHITE, GREEN, WHITE};
        for (int s = 0; s < 8; s++) for (int in = 0; in < 2; in++) {                            // the cloth, and its inner side in its own shade
            const int base = o.v;
            for (int c = 0; c < 4; c++) for (int j = 0; j < 5; j++) {
                const float a = (s + c / 3.f) * PI / 4, u = j / 4.f, belly = std::sin(c / 3.f * PI), rad = 45 * u * (1 - .05f * belly * u);
                o.m.v[o.v++] = {{rad * std::sin(a), 17 * (1 - u * u) - 1.8f * (1 - belly) * u * u * u - in * .7f, rad * std::cos(a)}, norm(V3{std::sin(a) * u * .9f, 1, std::cos(a) * u * .9f} * (in ? -1.f : 1.f)), .5f, .5f, in ? blend(panel[s], 0xFF503010, .30f) : j == 4 ? blend(panel[s], 0xFF503010, .16f) : panel[s]};
            }
            for (int c = 0; c < 3; c++) for (int j = 0; j < 4; j++) { const int a = base + c * 5 + j; for (int e : {a, a + 1, a + 5, a + 1, a + 6, a + 5}) o.m.i[o.i++] = (u16)e; }
        }
        o.ball({0, 19, 0}, {0, 1, 0}, 2.6f, 1.2f, RED);
        out.pivot = {0, top + 6, 0}; out.way = Made::TURN;
        break; }
    case CONE: {
        float y, x, z; seat(.60f, y, x, z); x = std::max(R.x * .96f, x * 1.14f); y += 2.5f; out.edge -= .10f;      // it leans, and its low side stays clear of the hair
        b.box({0, y + 1, 0}, {x * 1.10f, 2.4f, x * 1.10f}, 2.2f, 0xFF1E5EE8);
        static const float p[][2] = {{.88f, 2}, {.80f, 5}, {.66f, 17}, {.66f, 17}, {.52f, 28}, {.52f, 28}, {.42f, 36}, {.42f, 36}, {.32f, 44}, {.32f, 44}, {.19f, 54}, {.16f, 55.5f}, {.10f, 55.5f}, {.08f, 50}};
        lathe(b, {0, y, 0}, x, x, p, 14, 20, [](int j, float) { return j == 3 || j == 4 || j == 7 || j == 8 ? WHITE : j > 12 ? 0xFF1A3C8A : ORANGE; });
        const float c = std::cos(.10f), s = std::sin(.10f);                                     // it never sits quite straight
        for (int q = 0; q < b.v; q++) { Vert& e = v[q]; const V3 a = e.p - V3{0, y, 0}, n = e.n; e.p = {a.x * c - a.y * s, y + a.x * s + a.y * c, a.z}; e.n = {n.x * c - n.y * s, n.x * s + n.y * c, n.z}; }
        break; }
    case JELLYFISH: {
        constexpr int N = 32, M = 9;
        for (int in = 1; in < 5; in++) {                                                        // the four rings inside show through
            const float a = in * PI / 2 + PI / 4; V3 p[10]; float r[10];
            for (int q = 0; q < 10; q++) { const float g = a + PI + (q / 9.f - .5f) * 4.6f, th = .50f; const V3 e = norm({std::sin(th) * std::sin(a) + .24f * std::sin(g), std::cos(th), std::sin(th) * std::cos(a) + .24f * std::cos(g)}), on = {e.x * R.x, e.y * R.y, e.z * R.z}; p[q] = V3{0, Y, 0} + on * std::max(1.165f, (h.skin(norm(on)) + 2.6f) / len(on)); r[q] = 1.9f; }
            b.tube(p, r, 10, 6, 0xFF9A5CFF);
        }
        for (int j = 0; j <= M; j++) for (int q = 0; q < N; q++) {
            const float a = 2 * PI * q / N, u = (float)j / M, th = std::max(.02f, u * (1.26f + .07f * std::cos(a * 8))), big = 1.24f + .06f * (j == M - 1) - .02f * (j == M);
            const V3 d = {std::sin(th) * std::sin(a), std::cos(th), std::sin(th) * std::cos(a)};
            const u32 c = j >= M - 1 ? 0xE8E8D8FF : blend(0xFFC49AFF, 0xFFE8B8FF, u);
            o.m.v[o.v++] = {V3{0, Y, 0} + V3{R.x * d.x, R.y * d.y, R.z * d.z} * big, norm({d.x / R.x, d.y / R.y, d.z / R.z}), .5f, .5f, j >= M - 1 ? c : (c & 0xFFFFFF) | 0xA0000000};
        }
        for (int j = 0; j < M; j++) for (int q = 0; q < N; q++) { const int a = j * N + q, d = j * N + (q + 1) % N; for (int e : {a, a + N, d, d, a + N, d + N}) o.m.i[o.i++] = (u16)e; }
        out.way = Made::STILL;
        break; }
    case NOODLES:                                                                               // the foam ones; they are made anew every frame, like all that moves on the next three
        band(1.0f, 1.34f, 2.8f, WHITE);
        out.shine = .05f;
        break;
    case FISHBOWL: {
        const float mid = crest + 17; constexpr float B = 20;
        band(1.0f, 1.34f, 2.4f, BLUE);
        static const float foot[][2] = {{13, -21}, {14.6f, -20}, {14, -17.5f}, {12.4f, -16.4f}};
        lathe(b, {0, mid, 0}, 1, 1, foot, 4, 20, [](int, float) { return BLUE; });
        static const float bed[][2] = {{0, -18.6f}, {8, -18}, {13.6f, -13.6f}, {13.4f, -13.2f}, {8, -11.8f}, {0, -10.8f}};
        lathe(b, {0, mid, 0}, 1, 1, bed, 6, 18, [](int j, float a) { return j == 3 && std::fmod(a * 9, 2) < .8f ? RED : YELLOW; });
        float glass[9][2]; for (int j = 0; j < 9; j++) { const float g = 2.72f - 2.02f * j / 8; glass[j][0] = B * std::sin(g); glass[j][1] = B * std::cos(g); }
        lathe(o, {0, mid, 0}, 1, 1, glass, 9, 22, [](int j, float a) { return a > 3.9f && a < 4.6f && j > 2 && j < 7 ? 0xA0FFFFFFu : 0x2CFFF4E0u; });
        V3 e[23]; float er[23]; for (int j = 0; j <= 22; j++) { const float a = 2 * PI * j / 22; e[j] = {glass[8][0] * std::sin(a), mid + glass[8][1], glass[8][0] * std::cos(a)}; er[j] = 1.1f; } o.tube(e, er, 23, 6, 0xC8FFFCF0);
        out.shine = .55f;
        break; }
    case SPRINKLER: {
        band(1.0f, 1.34f, 2.6f, GREEN);
        const V3 p[4] = {{0, crest - 5, 0}, {0, crest - 1, 0}, {0, crest + 1, 0}, {0, crest + 11, 0}}; const float r[4] = {8, 7, 2.6f, 2.2f}; b.tube(p, r, 4, 12, GREEN);
        out.shine = .4f;
        break; }
    case BOARD: {
        band(1.0f, 1.34f, 2.6f, BLUE);
        for (float at : {-20.f, -6.f}) {                                                        // two trestles; both stand on the head
            const V3 d = norm({at * .9f, 26, 0}); const float foot = Y + h.reach(d) * d.y - 2;
            for (int s = -1; s <= 1; s += 2) { const V3 p[2] = {{at, std::min(foot, crest), s * 7.f}, {at, crest + 10, s * 4.5f}}; const float r[2] = {1.3f, 1.3f}; b.tube(p, r, 2, 6, STEEL); }
            const V3 p[2] = {{at, crest + 9.6f, -6}, {at, crest + 9.6f, 6}}; const float r[2] = {1.5f, 1.5f}; b.tube(p, r, 2, 6, at < -10 ? RED : STEEL);
        }
        out.shine = .3f;
        break; }
    case CASTLE: {
        float y, x, z; seat(.52f, y, x, z);
        static const float p[][2] = {{1.0f, -3}, {1.14f, -2}, {1.12f, 3}, {1.03f, 9}, {.96f, 13}, {.90f, 14.5f}, {.90f, 14.5f}, {0, 15.5f}};
        lathe(b, {0, y, 0}, x, z, p, 8, 24, [](int, float) { return YELLOW; });
        auto tower = [&](V3 at, float r, float tall, u32 c, int teeth) {
            const float q[][2] = {{1.12f, -2}, {1.02f, 2}, {.92f, tall - 4}, {.92f, tall - 4}, {1.08f, tall - 3}, {1.08f, tall}, {1.08f, tall}, {0, tall}};
            lathe(b, at, r, r, q, 8, 12, [&](int j, float) { return j == 7 ? blend(c, 0xFF402810, .25f) : c; });
            for (int t = 0; t < teeth; t++) { const float a = 2 * PI * (t + .5f) / teeth; b.box(at + V3{std::sin(a) * r * .88f, tall + 1.5f, std::cos(a) * r * .88f}, {r * .22f, 2.6f, r * .22f}, .8f, c); }
        };
        tower({-x * .58f, y + 11, z * .10f}, 8.5f, 17, RED, 5);
        tower({x * .58f, y + 11, z * .10f}, 8.5f, 13, GREEN, 5);
        tower({0, y + 12, -2}, 11.5f, 25, BLUE, 6);
        for (V3 at : {V3{0, y + 25, 9.2f}, V3{-x * .58f, y + 21, z * .10f + 8.4f}, V3{x * .58f, y + 18, z * .10f + 8.4f}}) b.ball(at, {0, 1, 0}, 2.0f, 1.7f, 0xFF50280C);
        b.ball({0, y + 3, z * 1.03f}, {0, 0, 1}, 5.0f, .42f, 0xFF285A8A);
        const V3 s[2] = {{0, y + 34, -2}, {0, y + 58, -2}}; const float r[2] = {.9f, .8f}; b.tube(s, r, 2, 5, WHITE);
        for (int q = 0; q < 5; q++) {                                                           // the flag
            const float a = q / 5.f, d = (q + 1) / 5.f; auto wave = [](float u) { return 1.6f * std::sin(u * 5) * u; };
            for (int g : {1, -1}) quad(o, {a * 17, 6 - 5.5f * a, wave(a) + g * .3f}, {a * 17, -6 + 5.5f * a, wave(a) + g * .3f}, {d * 17, 6 - 5.5f * d, wave(d) + g * .3f}, {d * 17, -6 + 5.5f * d, wave(d) + g * .3f}, RED, {0, .3f, (float)g});
        }
        out.pivot = {0, y + 51, -2}; out.way = Made::TURN; out.grain = true;
        break; }
    case DIVER: {
        const V3 D = {R.x * 1.29f, R.y * 1.22f, R.z * 1.28f}, c = {0, Y, 0};
        const float foot = Y - R.y * .90f, open = .90f, front = R.z + 7;
        constexpr int N = 28, M = 12;
        for (int j = 0; j <= M + 1; j++) for (int q = 0; q < N; q++) {                          // j 0: the short neck of the window
            const float g = j < 2 ? open : open + (PI - open) * (j - 1) / M, a = 2 * PI * q / N;
            const V3 d = {std::sin(g) * std::sin(a), std::sin(g) * std::cos(a), std::cos(g)};
            V3 p = c + V3{D.x * d.x, D.y * d.y, j ? D.z * d.z : front}, n = norm({d.x / D.x, d.y / D.y, j ? d.z / D.z : 0});
            if (j < 2) n = norm({d.x, d.y, .1f});
            if (p.y < foot) { p.y = foot; }
            b.m.v[b.v++] = {p, n, .5f, .5f, BRASS};
        }
        for (int j = 0; j <= M; j++) for (int q = 0; q < N; q++) { const int a = j * N + q, d = j * N + (q + 1) % N; for (int e : {a, a + N, d, d, a + N, d + N}) b.m.i[b.i++] = (u16)e; }
        const float wx = D.x * std::sin(open), wy = D.y * std::sin(open);
        V3 p[29]; float r[29];
        for (int q = 0; q <= 28; q++) { const float a = 2 * PI * q / 28; p[q] = {wx * std::sin(a), std::max(foot + 1, Y + wy * std::cos(a)), front}; r[q] = 3.0f; }
        b.tube(p, r, 29, 8, blend(BRASS, WHITE, .22f));
        for (int q = 0; q < 8; q++) { const float a = PI * (q + .5f) / 4; b.ball({(wx + .6f) * std::sin(a), std::max(foot + 1, Y + (wy + .6f) * std::cos(a)), front + 2.4f}, {0, 0, 1}, 2.1f, .8f, 0xFF2C6CA8); }
        for (int q = 0; q <= 28; q++) { const float a = 2 * PI * q / 28; p[q] = {D.x * .86f * std::sin(a), foot, D.z * .86f * std::cos(a)}; r[q] = 4.2f; }
        b.tube(p, r, 29, 8, 0xFF2C6CA8);
        for (int s = -1; s <= 1; s += 2) {                                                      // a small window over each ear
            for (int q = 0; q <= 16; q++) { const float a = 2 * PI * q / 16; p[q] = {s * (D.x * .985f), Y + 3 + 10 * std::cos(a), -2 + 10 * std::sin(a)}; r[q] = 2.2f; }
            b.tube(p, r, 17, 6, blend(BRASS, WHITE, .22f));
            b.ball({s * D.x * .955f, Y + 3, -2}, {(float)s, 0, 0}, 9.4f, .30f, 0xFF6A4A20);
        }
        b.ball({0, Y + D.y + 1, 0}, {0, 1, 0}, 6, .8f, 0xFF2C6CA8);
        const V3 t[2] = {{-8, Y + D.y + 6.5f, 0}, {8, Y + D.y + 6.5f, 0}}; const float tr[2] = {2.3f, 2.3f}; b.tube(t, tr, 2, 7, RED);
        b.ball(t[0], {1, 0, 0}, 2.6f, .8f, RED); b.ball(t[1], {1, 0, 0}, 2.6f, .8f, RED);
        for (int q = 0; q < 2; q++) {                                                           // light on the glass
            const float a = -.52f + q * .17f, k0 = q ? .025f : .06f, y0 = wy * .74f, x0 = wx * a;
            quad(o, {x0, Y + y0, front + .5f}, {x0 - wx * .42f, Y + y0 - wy * .72f, front + .5f}, {x0 + wx * k0 * 2.4f, Y + y0, front + .5f}, {x0 - wx * .42f + wx * k0 * 2.4f, Y + y0 - wy * .72f, front + .5f}, 0x58FFFFFF, {0, 0, 1});
        }
        out.way = Made::STILL; out.shine = .55f;
        break; }
    }
    if (b.v > (int)v.size() || b.i > (int)i.size() || o.v > (int)w.size() || o.i > (int)l.size()) test::log("CHECK hat %d: %d %d %d %d", k, b.v, b.i, o.v, o.i);
    v.resize(b.v); i.resize(b.i); w.resize(o.v); l.resize(o.i);
    out.fixed = keep(v, i);
    if (o.v) out.loose = keep(w, l);
}

u32 page(int x, int y) {                              // 64 x 64, y from the top: lines of print, a photo, the headline in red
    const float n = noise(x, y) * .05f;
    if (y < 8) return blend(WHITE, 0xFF705030, n);
    if (y >= 10 && y < 15 && x > 6 && x < 58 && noise(x / 3, 5) > .2f) return 0xFF4048D8;
    if (y > 20 && y < 36 && x > 34 && x < 58) return blend(0xFFA08868, WHITE, noise(x / 3, y / 3) * .6f);
    if (y > 18 && y < 62 && y % 6 < 3 && x > 4 && x < 60 && x % 28 > 3 && noise(x / 4, y / 6) > .18f) return 0xFFC0B8AC;      // broad and pale: finer lines flicker on a small screen
    return blend(WHITE, 0xFF705030, n);
}
u32 sandy(int x, int y) { return blend(0xFFFFFFFF, 0xFF202830, noise(x, y) > .82f ? .22f : noise(x, y) * .12f); }

const Cut CUT[SUITS] = {{.34f, .52f}, {0, .26f}, {.30f, .30f}, {0, .26f}, {.32f, .42f}, {.9f, 1}, {0, .26f}, {.86f, 0}, {0, 0}, {0, 0}, {.92f, 1}, {.92f, 1}};

u32 towelling(int k, float u, float v, u32 fav, u32 skin, int X, int Yp) {
    if (v > CHEST) return skin;
    const float h = v / CHEST, a = (u - .5f) * 2 * PI, over = .62f - .10f * h;      // one end lies over the other
    u32 c = k >= 0 && k < (int)std::size(shop::WRAPS) ? shop::WRAPINK[shop::WRAPS[k][std::clamp((int)((1 - h) * shop::WRAPH), 0, shop::WRAPH - 1) * shop::WRAPW + X % shop::WRAPW]] : (h > .10f && h < .15f) || (h > .19f && h < .24f) ? WHITE : fav;
    c = blend(c, noise(X, Yp) > .5f ? WHITE : 0xFF281400, .05f + .05f * noise(X + 3, Yp));      // loops of cotton
    if (a > over - .16f && a < over) c = blend(c, 0xFF281400, .34f); else if (a >= over && a < over + .12f) c = blend(c, WHITE, .28f);
    return v < .03f ? blend(c, 0xFF281400, .16f) : c;
}

// The cloth, 64 x 64: u goes round the body with the front in the middle, v up from below the hips (0) to the neck (1).
u32 weave(int k, float u, float v, u32 fav, u32 skin, int X, int Yp) {
    const float a = (u - .5f) * 2 * PI, side = std::fabs(std::sin(a)), n = noise(X, Yp);
    const bool front = std::fabs(a) < PI / 2;
    const float in = std::fabs(a) > PI / 2 ? PI - std::fabs(a) : std::fabs(a);      // from the middle of the chest, or of the back
    auto tank = [&](u32 c, u32 hem) {                                               // two straps, low in front
        const float strap = in > .34f && in < .80f ? 1.1f : in <= .34f ? (front ? .74f : .80f) + in * in * .9f : .80f - (in - .80f) * .05f;
        return v > strap ? skin : v > strap - .035f && strap < 1 ? hem : c;
    };
    const u32 cream = 0xFFE2F4F8;
    switch (k) {
    case BATHER: {
        u32 c = (int)(v * 11.99f) % 2 ? fav : cream;
        if (front && in < .15f && v > .46f) { c = cream; if (in > .11f) c = blend(cream, 0xFF604020, .25f); if (in < .06f && std::fabs(std::fmod(v * 9, 1.f) - .5f) < .22f) c = 0xFF503214; }
        return v > (front ? .88f + in * .16f : .95f) ? skin : c; }
    case LANE: {
        u32 c = NAVY;
        if (side > .93f) c = fav;
        if (front && (in < .17f || (in < .50f && (std::fabs(v - .16f) < .035f || std::fabs(v - .66f) < .035f)))) c = SKY;      // the line on the pool's floor
        static const char six[] = "01110100001000011110100011000101110";
        if (!front) { const int x = (int)std::floor((a > 0 ? a - PI : a + PI) * 5.4f + 2.5f), y = (int)((.70f - v) * 22); if (x >= 0 && x < 5 && y >= 0 && y < 7 && six[y * 5 + x] == '1') c = WHITE; }
        return tank(c, SKY); }
    case KOI: {
        static const float spot[][4] = {{-.7f, .74f, .85f, 1}, {.9f, .52f, .70f, 1}, {-.5f, .30f, .66f, 1}, {2.3f, .70f, .9f, 1}, {-2.4f, .42f, .8f, 1}, {1.7f, .18f, .5f, 1}, {.15f, .60f, .26f, 2}, {-1.5f, .56f, .3f, 2}, {1.2f, .34f, .28f, 2}, {2.9f, .3f, .3f, 2}};
        u32 c = blend(0xFFF4F8FC, 0xFFD0C0B0, std::fmod(v * 14 + (int)(u * 20) % 2 * .5f, 1.f) < .16f ? .5f : 0);
        for (auto& s : spot) { float d = std::fabs(a - s[0]); d = std::min(d, 2 * PI - d); const float e = (v - s[1]) * 5.2f, wob = 1 + .22f * std::sin(std::atan2(e, d) * 3 + s[0] * 5); if (d * d + e * e < s[2] * s[2] * wob * wob * .62f) c = s[3] > 1 ? 0xFF3C2C28 : n > .9f ? 0xFF3C78FF : 0xFF2C62FA; }
        return v > (front ? .86f + in * .18f : .95f) ? skin : c; }
    case SANDGLASS: {                                                               // up to .8 it is filled, and is looked up by height
        if (v > .80f) { const float w = (v - .80f) / .20f; return in > .34f && in < .80f && w < 1 ? NAVY : w > .14f ? skin : NAVY; }
        const float h = v / .80f + .012f * std::sin(a * 3) + (n - .5f) * .03f;
        const u32 c = h < .28f ? BLUE : h < .52f ? YELLOW : h < .74f ? RED : h < .93f ? GREEN : 0xFFF0E8D0;
        return h >= .93f ? c : blend(c, n > .5f ? WHITE : NAVY, n > .86f ? .20f : n < .18f ? .16f : 0); }
    case NIGHT: return v > (front ? .84f + in * .22f : .95f) ? skin : blend(0xFF381C10, 0xFF60341C, v * .8f);
    case FROGMAN: {
        u32 c = 0xFF3A322C;
        if (side > .86f) c = YELLOW; else if (side > .80f) c = 0xFF1E1814;
        if (front && in < .055f) c = (int)(v * 40) % 2 ? STEEL : 0xFF807870;
        if (front && v > .60f && v < .70f && a > .28f && a < .72f) c = YELLOW;
        if (v > .95f) c = 0xFF1E1814;
        return c; }
    case LESSON: {
        const float x = std::fmod(u * 12 + (int)(v * 9) % 2 * .5f, 1.f) - .5f, y = std::fmod(v * 9, 1.f) - .5f;
        return tank(x * x + y * y < .085f ? WHITE : 0xFFB8A03C, WHITE); }
    case FOAM: {                                                                    // what shows between the clumps: soft, a little blue where it is deep, with small bubbles in it
        if (v > .95f) return skin;
        const float soft = .5f + .25f * std::sin(a * 3 + v * 9) + .25f * std::sin(a * 2 - v * 14 + 2);
        const u32 c = blend(0xFFE6C8AA, 0xFFF6E6D8, soft);
        return n > .93f ? WHITE : n < .06f ? blend(c, 0xFFE8C8A8, .5f) : c; }
    case SANDMAN: {                                                                 // all four sands in layers, and they run: the picture is moved past the body, so its two ends meet when it is mirrored
        const float h = v + .034f * std::sin(a * 2 + 1) + .018f * std::sin(a * 5) + (n - .5f) * .035f;
        const u32 c = h < .125f ? RED : h < .375f ? YELLOW : h < .625f ? BLUE : h < .875f ? GREEN : RED;
        return blend(c, n > .5f ? WHITE : NAVY, n > .84f ? .26f : n < .18f ? .20f : .04f); }
    case LANTERN: {                                                                 // a fish from where no light gets to: its own is in the second picture
        u32 c = blend(0xFF2A1408, 0xFF5A3018, std::max(0.f, v - .2f) * .7f);
        const float x = std::fmod(u * 20 + (int)(v * 16) % 2 * .5f, 1.f) - .5f, y = std::fmod(v * 16, 1.f);
        if (x * x * 4 + (y - 1) * (y - 1) > .82f && x * x * 4 + (y - 1) * (y - 1) < 1.2f) c = blend(c, 0xFF9C6C3C, .5f);      // scales
        if (front && in < .42f + .10f * std::sin(v * 5)) c = blend(0xFF8C5A34, 0xFF2A1408, std::fmod(v * 12, 1.f) < .26f ? .85f : .15f);      // its belly in folds
        return v > .97f ? skin : c; }
    default: {                                                                      // BATHROBE
        const u32 cloth = blend(blend(fav, WHITE, .80f), 0xFF806040, n * .13f);
        if (front) { const float w = a * .5f + (v - .42f) * 0, open = std::max(0.f, (v - .50f) * 1.25f); if (v > .5f && in < open) return skin; if (in < open + .17f && v > .40f) return blend(fav, 0xFF000000, n * .06f); if (v <= .40f && std::fabs(w - .06f) < .035f) return blend(fav, 0xFF000000, n * .06f); }
        return v > .97f ? fav : cloth; }
    }
}
u32 light(int suit, float u, float v, int X, int Yp) {                              // NIGHT SWIM: what lights up when the water moves
    const float a = (u - .5f) * 2 * PI, in = std::fabs(a);
    if (suit == LANTERN) {                                                          // lamps in rows along its sides, some of them larger
        float g = 0; u32 c = 0;
        for (int row = 0; row < 3; row++) for (int k = 0; k < 7; k++) for (int s : {-1, 1}) {
            const float at = s * (.62f + row * .62f + .10f * std::sin(k * 1.3f + row)), h = .12f + k * .12f + row * .04f, d = std::hypot((a - at) * 9.5f, (v - h) * 34), r = (k + row) % 3 ? 2.0f : 3.1f;
            if (const float w = std::clamp(1.35f - d / r, 0.f, 1.f); w > g) g = w, c = row == 1 ? 0xFFC8A0FF : (k + row) % 3 ? 0xFFF8E070 : 0xFFD8FFB0;
        }
        if (in < .34f) for (int k = 0; k < 6; k++) if (const float w = std::clamp(1.3f - std::fabs(v - .14f - k / 12.f * 1.5f + in * .10f) * 64 / 1.3f, 0.f, 1.f) * .9f; w > g) g = w, c = 0xFFF0E878;      // a rib of light in each fold
        return v > .92f ? 0 : (c & 0xFFFFFF) | (u32)(g * 255) << 24;
    }
    if (v > .80f) return 0;
    const float w = std::fabs(v - (.20f + .05f * std::sin(a * 2))), w2 = std::fabs(v - (.44f + .06f * std::sin(a * 2 + 1.4f)));
    float g = std::max(std::max(0.f, 1 - w * 34), std::max(0.f, 1 - w2 * 40) * .8f);
    if (noise(X / 2, Yp / 2) > .955f) g = std::max(g, .95f); else if (noise(X, Yp) > .965f) g = std::max(g, .6f);
    return (blend(0xFFF8E850, 0xFFA8FFB0, v) & 0xFFFFFF) | (u32)(g * 255) << 24;
}
}
