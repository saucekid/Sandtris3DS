#include "bag.h"
#include "audio.h"
#include "tank.h"
#include <cmath>
using namespace limbs;
namespace {
constexpr float X = 247, Y = 44, DEEP_ = 262, S = DEEP_ / 320;      // its neck on the lower screen, and how deep in the room
constexpr float HOLE[3][2] = {{.60f, -.35f}, {.72f, .55f}, {.46f, .22f}};      // where a seam bursts: how far down, and how far round
constexpr u32 CLOTH = 0xFFE6E0C6, SEAM = 0xFF96703A;
const Mesh& patch() {
    static const Mesh m = made([](Builder& b) {
        b.box({0, 0, 0}, {6.4f, 6.4f, 1.1f}, .8f, 0xFFFFFFFF);
        for (int s = 0; s < 4; s++) for (int k = -1; k <= 1; k++) { const float u = k * 4.2f; const V3 c = s == 0 ? V3{u, 6.2f, -.9f} : s == 1 ? V3{u, -6.2f, -.9f} : s == 2 ? V3{6.2f, u, -.9f} : V3{-6.2f, u, -.9f}; b.box(c, s < 2 ? V3{.6f, 1.9f, .6f} : V3{1.9f, .6f, .6f}, .4f, INK); }
    });
    return m;
}
}
void Bag::send(int c, float v) { for (auto& l : lump) if (l.v == 0) { l = {v > 0 ? 0.f : 1.f, v, (u8)std::clamp(c, 1, 4)}; if (v < 0) av += .004f; return; } }
void Bag::hit(int k, int c) { if (k < 0 || k > 2) return; tear[k] = {0, (u8)std::clamp(c, 1, 4), 0, 0}; av += k & 1 ? .026f : -.026f; sagV -= 6; tight = 0; }
bool Bag::poke(float x, float y) {
    const V3 m = middle(.6f);
    const float mx = 160 + m.x / S, my = 100 - m.y / S, slack = 14 + 30 * fill;
    if (lift > 20 || std::fabs(x - mx) > slack || std::fabs(y - my) > 46) return false;
    av += (x < mx ? .032f : -.032f); bv += (x < mx ? .05f : -.05f); sagV -= 2.4f; twistV += (x < mx ? .02f : -.02f);
    snd::play(SFX_KNOCK, .6f, .75f - .2f * fill, .4f);
    return true;
}
void Bag::update(int held, float air, float wring, bool shake, bool out, Pump& pump) {
    n++;
    auto spring = [](float& x, float& v, float to, float k, float c) { v = (v + (to - x) * k) * c; x += v; };
    const float want = std::clamp(held / (float)FULL, 0.f, 1.f);
    spring(fill, fillV, want, .035f, .84f);
    puffed += (air - puffed) * .06f;
    spring(swollen, swollenV, tight, tight > 0 ? .10f : .05f, .80f);
    if (wring != 0) spring(twist, twistV, wring, .05f, .74f); else spring(twist, twistV, 0, .010f, .955f);      // let go, it spins back, and past it
    spring(sag, sagV, 5 * fill, .11f, .86f);
    if (shake) av += .006f * std::sin(n * 1.9f), sagV += .5f * std::sin(n * 2.3f);
    av = (av - a * .010f) * .986f; a = std::clamp(a + av, -.5f, .5f);
    bv = (bv + (a - b) * .06f) * .93f; b += bv;                           // its foot comes a little after the rest
    const float go = ((out ? 262.f : 0.f) - lift) * .05f;
    liftV += std::clamp(go - liftV, -.12f, .12f); lift += liftV;           // it is let down on its straps: it gathers speed, and slows before it hangs
    for (auto& l : lump) if (l.v != 0) {
        l.u += l.v;
        if (l.u > 1) { sagV += 2.2f; av += .010f * (l.c & 1 ? 1 : -1); fillV += .006f; l.v = 0; snd::play(SFX_KNOCK, .22f, .6f, .4f); }      // it drops in: the bag gives
        else if (l.u < 0) l.v = 0;
    }
    const int now = std::clamp(held * LAYERS / FULL + (held > 0), 0, LAYERS);
    if (now > layers) {                                                   // a new layer has the colour most of it was
        int c = 1;
        for (int k = 2; k < 5; k++) if (tasted[k] > tasted[c]) c = k;
        if (tasted[c]) layer[layers] = (u8)c;
        for (int& k : tasted) k = 0;
        layers++;
    } else if (now < layers) layers--;
    shown_ += (layers - shown_) * .14f;
    for (int k = 0; k < 3; k++) if (Tear& e = tear[k]; e.age >= 0) {
        e.age++;
        const int left = 150 - e.age;
        const float gush = 1 - smooth(4, 26, e.age);                      // first all at once, then as it runs out of a sack
        if (left > 0 && lift < 60 && (left > 40 || e.age % 3 == 0)) for (int i = left > 60 ? 4 + (int)(7 * gush) : left > 40 ? 2 : 1; i > 0; i--) {
            const V3 p = skin(HOLE[k][0], HOLE[k][1]);
            const float z = p.z / 320;
            pump.spill(160 + p.x / z + (rnd(n * 3 + i) - .5f) * 3, 100 - p.y / z + 2 + rnd(n + i) * 4, (HOLE[k][1] < 0 ? -1 : 1) * (4 + 14 * rnd(n * 5 + i)) * (1 + 3.5f * gush) + av * 300, e.c);
        }
        if (e.age == 128) snd::play(SFX_LATCH, .5f, 1.3f, .4f);
        spring(e.size, e.v, e.age > 124, .12f, .78f);
    }
}
V3 Bag::middle(float v) const {
    const float l = tall() * v * S;
    return room(X, Y - lift, DEEP_) + V3{l * (a + (b - a) * v), -l * (1 - .3f * a * a), 0};
}
V3 Bag::neck() const { return middle(0) + V3{2 * S * a, -2.5f * S, 0}; }
Bag::Ring Bag::ring(float v) const {
    const float full = 8 + 31 * std::pow(std::max(0.f, std::sin((float)M_PI * std::min(1.f, std::pow(v, 1.22f)))), .72f), limp = 7 + 9.5f * smooth(0, .8f, v);      // empty it hangs like a sock with a wide toe
    const float in = std::clamp(smooth(1 - level() - .26f, 1 - level() + .08f, v) + puffed * .45f, 0.f, 1.f), wound = std::min(1.f, std::fabs(twist) / 1.5f), mid = std::sin((float)M_PI * std::min(1.f, v * 1.05f));
    const float v2 = v * v, v4 = v2 * v2, v8 = v4 * v4;
    return {(limp + (full - limp) * in) * (1 - .50f * wound * mid * (1 - .35f * in)) * std::sqrt(std::max(0.f, 1 - v8 * v4)) * S * (1 + .30f * swollen * mid), (.05f + .17f * (1 - in) + .16f * wound) * std::sin((float)M_PI * std::min(1.f, .12f + v * .85f)), 5 * v};
}
float Bag::fold(const Ring& q, float angle, float& slope) {
    const float a = angle * 7 + q.on;
    slope = q.deep * 7 * std::cos(a);
    return q.r * (1 + q.deep * std::sin(a));
}
V3 Bag::skin(float v, float angle) const {
    float d;
    const float r = fold(ring(v), angle, d), at = angle + turned(v) - twist * 3.1f;
    return middle(v) + V3{std::sin(at) * r, 0, -std::cos(at) * r * .92f};
}
void Bag::draw() {
    if (gone()) return;
    if (Mesh* m = room_for(RINGS * SIDES, (RINGS - 1) * (SIDES - 1) * 6)) {
        static float r[RINGS][SIDES], d[RINGS][SIDES];
        float co[SIDES], si[SIDES], at[SIDES];
        for (int k = 0; k < SIDES; k++) { at[k] = (-.56f + 1.12f * k / (SIDES - 1)) * (float)M_PI; co[k] = std::cos(at[k]); si[k] = std::sin(at[k]); }
        const float base = twist * 3.1f, top = level();
        auto v_ = [](int j) { const float q = j / (RINGS - 1.f); return q < .85f ? q * 1.02f : .867f + .133f * std::sin((q - .85f) / .15f * (float)M_PI / 2); };      // closer together where it is round
        for (int j = 0; j < RINGS; j++) { const float v = v_(j), t = turned(v) - base; const Ring q = ring(v); for (int k = 0; k < SIDES; k++) r[j][k] = fold(q, at[k] - t, d[j][k]); }
        Vert* o = m->v;
        for (int j = 0; j < RINGS; j++) {
            const float v = v_(j), t = turned(v) - base;
            const V3 c = middle(v);
            const int up = std::max(0, j - 1), dn = std::min(RINGS - 1, j + 1);
            const float gap = std::max(.5f, len(middle(v_(dn)) - middle(v_(up))));
            for (int k = 0; k < SIDES; k++) {
                const float mine = at[k] - t, q = r[j][k], steep = std::clamp((r[dn][k] - r[up][k]) / gap, -3.f, 3.f);
                u32 ink = CLOTH;
                const float deep = (v + .012f * std::sin(mine * 3) - (1 - top)) / std::max(.02f, top);      // 0 at the top of the sand in it, 1 at its foot
                if (deep > 0 && shown_ > .04f) {
                    const float f = (1 - deep) * shown_, i_ = std::floor(f), edge = smooth(0, .35f, f - i_);
                    const u32 mix_ = blend(kInk[layer[std::clamp((int)i_ - 1, 0, LAYERS - 1)]], kInk[layer[std::clamp((int)i_, 0, LAYERS - 1)]], i_ > 0 ? edge : 1);
                    ink = blend(ink, mix_, .66f * std::min(1.f, deep * 14) * std::min(1.f, shown_));
                }
                const float seam = std::fabs(std::remainder(mine, 1.5708f));
                if (seam < .22f) ink = blend(ink, SEAM, .85f * (1 - seam / .22f));
                if (v > .10f && v < .22f) ink = blend(ink, RED, .95f);
                ink = blend(ink, 0xFF281400, .10f * rnd(j * 31 + k) + .22f * std::clamp(-std::sin(mine * 7 + 5 * v), 0.f, 1.f) * (.5f + .5f * std::min(1.f, std::fabs(twist))));      // folds are darker inside
                for (int h = 0; h < 3; h++) if (tear[h].age >= 0 && tear[h].size < .9f) { const float x = (v - HOLE[h][0]) * 5.5f, y = std::remainder(mine - HOLE[h][1], 6.2832f) * 2; if (const float n_ = x * x + y * y; n_ < 1) ink = blend(ink, INK, (1 - n_) * .38f * smooth(0, 6, tear[h].age)); }
                const V3 n = norm({si[k] - d[j][k] * co[k], steep, -co[k] - d[j][k] * si[k]});
                *o++ = {c + V3{si[k] * q, 0, -co[k] * q * .92f}, n, .5f, .5f, 0xFF000000 | ink};
            }
        }
        u16* i = m->i;
        for (int j = 0; j < RINGS - 1; j++) for (int k = 0; k < SIDES - 1; k++) { const int e = j * SIDES + k; i[0] = e; i[1] = e + 1; i[2] = e + SIDES; i[3] = e + 1; i[4] = e + 1 + SIDES; i[5] = e + SIDES; i += 6; }
    }
    shown(.10f, 1, true);
    const V3 top_ = middle(0);
    for (int s = -1; s <= 1; s += 2) {                                    // the two straps it hangs by. However far it dips, their other ends are out of sight
        const V3 p[3] = {room(X + s * 23.5f, -60 - std::max(0.f, lift), DEEP_ + 9), room(X + s * 15.5f, -4 - lift, DEEP_ + 4), top_ + V3{s * 8.f * S, 2 * S, 0}};
        limb(p, 3, 6, 4, [](float) { return 1.3f; }, [](float) { return RED; }, .2f);
    }
    put(collar, top_, a, -.1f, 9.4f * S, .5f);
    for (int h = 0; h < 3; h++) if (tear[h].size > .02f) {
        const float v = HOLE[h][0], w = HOLE[h][1], t = w + turned(v) - twist * 3.1f;
        if (std::cos(t) < .1f) continue;
        C3D_Mtx m;
        const V3 p = skin(v, w);
        Mtx_Identity(&m);
        Mtx_Translate(&m, p.x, p.y, p.z - .6f, true);
        Mtx_RotateY(&m, -t, true); Mtx_RotateZ(&m, .2f * (h - 1), true);
        Mtx_Scale(&m, tear[h].size * S, tear[h].size * S, tear[h].size * S);
        inked(patch(), m, kInk[tear[h].c], .1f, false);
    }
}
float Bag::swell(float u) const { float r = 0; for (const auto& l : lump) if (l.v != 0) r += 5 * std::min(1.f, std::min(l.u, 1.02f - l.u) * 8) * bump(u, l.u, .11f); return r + 7.5f * big.size * bump(u, big.u, .17f); }
u32 Bag::ink(float u, u32 c) const { for (const auto& l : lump) if (l.v != 0) c = blend(c, kInk[l.c], std::clamp(.8f * std::min(1.f, std::min(l.u, 1.02f - l.u) * 8) * bump(u, l.u, .12f), 0.f, 1.f)); return blend(c, kInk[big.c], std::clamp(.85f * big.size * bump(u, big.u, .17f), 0.f, 1.f)); }
