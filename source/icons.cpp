#include "icons.h"
#include "limbs.h"
#include "shape.h"
#include <cmath>
using namespace scene;
namespace {
constexpr u32 WHITE = 0xFFF0FCFA, NAVY = 0xFF4A2E0C, INK = 0xFF342606, GOLD = 0xFF1FC6FF, BLUE = 0xFFFF6D3D, GREEN = 0xFF5AD63C, SEA = 0xFFA6A43C, FOAM_ = 0xFFD8DCB4, CORAL = 0xFF3442F0, STEEL = 0xFFCEC8B4, LINE = 0xFFB8AC98;
constexpr float FAR_ = 304, PI_ = (float)M_PI;
Mesh body[icons::N], tick, bead[3];
template <class F> Mesh made(F f) {
    std::vector<Vert> v(2600); std::vector<u16> i(9000);
    Builder b; b.m = {v.data(), i.data(), 0, 0};
    f(b);
    v.resize(b.v); i.resize(b.i);
    return keep(v, i);
}
void rod(Builder& b, V3 a, V3 c, float r, u32 col) { const V3 d = norm(c - a) * .3f, p[4] = {a - d, a, c, c + d}; const float q[4] = {.1f, r, r, .1f}; b.tube(p, q, 4, 8, col); }
}
bool icons::init() {
    body[0] = made([](Builder& b) {                                       // a board, two sheets that do not quite lie on each other, a clip
        b.box({0, 0, 1.6f}, {12.5f, 15, 1.5f}, 1.4f, SEA);
        b.box({.8f, -1.8f, -.4f}, {10, 11.6f, .5f}, .4f, FOAM_); b.box({-.2f, -1.2f, -1.3f}, {10, 11.6f, .5f}, .4f, WHITE);
        for (int k = 0; k < 3; k++) { b.box({2.4f, 5 - k * 6.2f, -2}, {5.2f, .9f, .3f}, .25f, LINE); b.box({-6.6f, 5 - k * 6.2f, -2}, {1.9f, 1.9f, .3f}, .25f, LINE); }
        b.box({0, 13.4f, -1.6f}, {6, 2.4f, 1.8f}, 1.2f, GOLD); b.ring({0, 16.6f, -.6f}, 2.3f, .9f, 14, GOLD);
    });
    tick = made([](Builder& b) { rod(b, {-8.6f, .2f, -3.1f}, {-7, -1.6f, -3.1f}, .85f, CORAL); rod(b, {-7, -1.6f, -3.1f}, {-3.6f, 2.8f, -3.1f}, .85f, CORAL); });
    body[1] = made([](Builder& b) {                                       // a sewn badge: a thick rim of thread round navy cloth, and a drop of gold, on both sides
        for (float z : {-1.6f, 1.6f}) b.disc({0, 0, z}, 13, NAVY, {0, 0, z < 0 ? -1.f : 1.f});
        b.ring({0, 0, 0}, 13, 2.5f, 24, WHITE);
        b.ring({0, 0, -1.6f}, 9.6f, .55f, 20, BLUE); b.ring({0, 0, 1.6f}, 9.6f, .55f, 20, BLUE);
        const V3 p[7] = {{0, 7.6f, 0}, {0, 7, 0}, {0, 3.2f, 0}, {0, -.4f, 0}, {0, -3.4f, 0}, {0, -5.8f, 0}, {0, -6.6f, 0}}; const float r[7] = {.1f, .7f, 2.5f, 4.3f, 4.7f, 2.9f, .1f};
        b.tube(p, r, 7, 12, GOLD, .75f);
    });
    body[2] = made([](Builder& b) {                                       // a counter, two posts, a striped awning, and something for sale
        b.box({0, -9.6f, 0}, {13, 5.6f, 7}, 1.2f, SEA); b.box({0, -3.6f, -.6f}, {14.4f, 1.1f, 8.4f}, .9f, WHITE);
        for (int k = -1; k <= 1; k++) b.box({k * 7.6f, -9.8f, -7.1f}, {2.6f, 3.6f, .5f}, .4f, FOAM_);
        b.box({0, 3, 6}, {13, 7, .8f}, .7f, NAVY);
        for (int m = -1; m <= 1; m += 2) rod(b, {m * 12.f, -3, -4.5f}, {m * 12.f, 9, -4.5f}, 1, STEEL);
        for (int k = 0; k < 7; k++) {                                     // cloth over a frame: it comes forward and hangs down in a scallop
            const float x = (k - 3) * 4.4f; const u32 c = k % 2 ? WHITE : CORAL;
            const V3 p[6] = {{x, 14.4f, 6.4f}, {x, 14.4f, 5.6f}, {x, 12, -3}, {x, 8.6f, -8.6f}, {x, 5.4f, -9.2f}, {x, 4.8f, -9.2f}}; const float r[6] = {.1f, 2.3f, 2.4f, 2.4f, 2.2f, .1f};
            b.tube(p, r, 6, 8, c);
        }
        b.ball({-5, -.4f, -4}, {0, 1, 0}, 3.6f, .95f, BLUE); b.ball({5, -.6f, -4}, {0, 1, 0}, 3.2f, .95f, GOLD);
    });
    body[3] = made([](Builder& b) {                                       // three rods in a frame, as the beads of a lane rope
        for (int m = -1; m <= 1; m += 2) b.box({m * 14.6f, 0, 0}, {1.7f, 14, 2.4f}, 1.3f, WHITE);
        for (int k = 0; k < 3; k++) rod(b, {-14, 9.f - k * 9, 0}, {14, 9.f - k * 9, 0}, 1.05f, STEEL);
    });
    static constexpr u32 OF[3] = {GOLD, BLUE, GREEN};
    for (int k = 0; k < 3; k++) bead[k] = made([k](Builder& b) {
        const V3 p[6] = {{-3.6f, 0, 0}, {-3.4f, 0, 0}, {-2.1f, 0, 0}, {2.1f, 0, 0}, {3.4f, 0, 0}, {3.6f, 0, 0}}; const float r[6] = {.6f, 2.4f, 4.1f, 4.1f, 2.4f, .6f};
        b.tube(p, r, 6, 12, OF[k]);
    });
    return body[3].v && bead[2].v;
}
void icons::draw(const float (*at)[2], const float awake[N], int t, int ticks) {
    static constexpr float YAW[N] = {-.36f, .34f, -.42f, .30f}, SIZE[N] = {1.02f, 1.02f, 1.04f, .98f};
    scene::flat(gfx::shaken());
    for (int k = 0; k < N; k++) {
        const float a = awake[k], w = t * .035f + k;
        for (int lay = 0; lay < 2; lay++) {                               // its shadow on the back of the tank first
            const float z = lay ? FAR_ : 319, x = at[k][0] + (lay ? 0 : 3), y = at[k][1] + (lay ? -1.5f * a * std::sin(t * .09f) : 3);
            C3D_Mtx m;
            Mtx_Identity(&m);
            Mtx_Translate(&m, (x - 160) * z / 320, (100 - y) * z / 320, z, true);
            if (!lay) Mtx_Scale(&m, 1, 1, .01f);
            Mtx_RotateX(&m, -.24f, true);
            Mtx_RotateY(&m, YAW[k] * (1 - a) + a * .72f * std::sin(w), true);
            Mtx_Scale(&m, SIZE[k], SIZE[k], SIZE[k]);
            Look l;
            l.shine = .22f; l.rim = .16f;
            if (!lay) l.shade();
            scene::draw(body[k], m, l);
            if (k == 0 && lay) for (int q = 0; q < 3; q++) if (ticks >> q & 1) { C3D_Mtx n = m; Mtx_Translate(&n, 0, 5 - q * 6.2f, 0, true); scene::draw(tick, n, l); }
            if (k == 3) for (int q = 0; q < 3; q++) {
                static constexpr float REST[3] = {5, -5.5f, 1.5f};
                C3D_Mtx n = m;
                Mtx_Translate(&n, REST[q] * (1 - a) + a * 8 * std::sin(t * (.034f + .009f * q) + q * 2.1f), 9.f - q * 9, 0, true);
                scene::draw(bead[q], n, l);
            }
        }
    }
    scene::end();
}
