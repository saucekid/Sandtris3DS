#include "regalia.h"
#include "selftest.h"
#include "shape.h"
#include "wardrobe.h"
#include <cstdlib>

using namespace scene;
using namespace wardrobe;
namespace {
constexpr float PI = (float)M_PI, FLOOR = -83;
constexpr int SWEEP = 30, EVERY = 190, TWINKLE = 26;                       // frames: the light's way over the gold, from one time to the next, and a star
constexpr u32 LAYER[4] = {0xFF3A4BFF, 0xFF1FC6FF, 0xFFFF6D3D, 0xFF5AD63C};
float rnd() { return std::rand() % 1000 / 1000.f; }
u32 see(u32 c, float a) { return (c & 0xFFFFFF) | (u32)(std::clamp(a, 0.f, 1.f) * 255) << 24; }
V3 turned_(V3 p, float a) { const float c = std::cos(a), s = std::sin(a); return {p.x * c + p.z * s, p.y, p.z * c - p.x * s}; }
void bit(Builder& q, V3 p, float r, u32 c) {                                // the cheapest thing that looks round
    const int o = q.v;
    for (V3 n : {V3{1, 0, 0}, V3{-1, 0, 0}, V3{0, 1.2f, 0}, V3{0, -1.2f, 0}, V3{0, 0, 1}}) q.m.v[q.v++] = {p + n * r, norm(n), .5f, .5f, c};
    for (int a : {0, 1}) for (int d : {2, 3}) for (int e : {a, d, 4}) q.m.i[q.i++] = (u16)(o + e);
}
// A band of light on its way over a round, flat thing; u: from -1.6 to 1.6.
void band(Builder& q, V3 c, V3 n, float rx, float ry, float u, float wide) {
    const V3 side = norm(cross(V3{0, 1, 0}, n)), up = cross(n, side);
    constexpr int N = 7;
    const int o = q.v;
    for (int k = 0; k < N; k++) {
        const float h = -.92f + 1.84f * k / (N - 1), far = std::sqrt(1 - h * h), m = u + h * .45f;
        for (int s = -1; s <= 1; s += 2) q.m.v[q.v++] = {c + side * (std::clamp(m + s * wide, -far, far) * rx) + up * (h * ry), n, .5f, .5f, 0xD8FFFFFF};
    }
    for (int k = 0; k < N - 1; k++) for (int e : {0, 1, 2, 1, 3, 2}) q.m.i[q.i++] = (u16)(o + k * 2 + e);
}
}

bool Regalia::any(const On& w) { return w.suit == LANTERN || w.suit == SANDMAN || w.along == MEDAL || w.cap || w.lens; }
u32 Regalia::sand(float level) { const float f = level - std::floor(level); return LAYER[(int)(f * 4) & 3]; }
V3 Regalia::place(const On& w, const Star& s) const { return s.on == 0 ? w.medal + s.off : s.on == 1 ? w.glass[s.off.x > 0] + V3{s.off.x, s.off.y, 0} + w.out[s.off.x > 0] * 4 : w.crown[s.on - 2]; }

void Regalia::step(const Dangle::Body& b, const On& w) {
    if (was == b.t) return;
    const bool anew = was < 0 || b.t < was || b.t - was > 30 || len(b.neck - last) > 40;
    was = b.t;
    const V3 went = anew ? V3{} : b.neck - last; last = b.neck;
    const V3 rest = b.neck + V3{41, 27 + 1.5f * std::sin(b.t * .031f), 12 + 2 * std::sin(b.t * .023f)};
    if (anew) { tip = rest; bulb = rest + V3{0, -8, 1}; tipV = bulbV = {}; for (Mote& e : mote) e = {rnd() * 6.28f, rnd() * 6.28f, rnd()}; for (Grain& g : grain) g.t = 0; }
    flow += .0022f + std::min(.012f, w.stir * .010f);
    if (flow > 64) flow -= 64;
    if (w.suit == LANTERN) {                                                 // it nods behind its wearer
        tipV = (tipV + (rest - tip) * .034f) * .935f; tip = tip + tipV;
        const V3 low = tip + V3{0, -8, 1};
        bulbV = (bulbV + (low - bulb) * .055f - tipV * .02f) * .93f; bulb = bulb + bulbV;
        const V3 d = bulb - tip; bulb = tip + d * (8 / std::max(1.f, len(d)));
        for (Mote& e : mote) { e.t += .0042f; e.a += .021f + .05f * e.t * e.t; if (e.t >= 1) e = {rnd() * 6.28f, rnd() * 6.28f, 0}; }      // they come nearer and nearer, and are gone
    }
    if (w.suit == SANDMAN) {
        const int each = w.stir > .5f ? 1 : 4;
        if (b.t % each == 0) {
            const int k = std::rand() % 3; Grain& g = grain[nextGrain++ % 30];
            const V3 p = k < 2 ? b.palm[k] - b.fore[k] * 6 + V3{rnd() * 4 - 2, -4, rnd() * 4 - 1} : b.hips + V3{rnd() * 26 - 13, -4, 13 + rnd() * 2};
            g = {p, went * .5f + V3{rnd() * .3f - .15f, -.05f, rnd() * .2f}, 1, sand(rnd())};
        }
        for (Grain& g : grain) if (g.t) {
            g.v.y -= .075f; g.p = g.p + g.v; g.t++;
            if (g.p.y < FLOOR && g.v.y < 0) { if (g.t < 200) g.v = {g.v.x * .5f + rnd() * .5f - .25f, .35f + .3f * rnd(), g.v.z * .5f}, g.t = 200; else g.t = 0; }
        }
    }
    // now and then a star where the light just left the gold, sooner if it is shaken
    auto twinkle = [&](int on, V3 off, float r) { star[nextStar++ % 6] = {off, 1, on, r}; };
    for (Star& s : star) if (s.t && ++s.t > TWINKLE) s.t = 0;
    const int beat = b.t % EVERY;
    if (w.lens) for (int k = 0; k < 2; k++) if (beat == SWEEP - 6 + k * 9) twinkle(1, {k ? 6.5f : -5.f, 5, 0}, 9 - k * 2.f);
    if (w.cap && b.t % 47 == 20) twinkle(2 + b.t / 47 % 3, {}, 7.5f);
    if (w.along == MEDAL) {
        swept += len(went) + w.stir * .12f;
        if (--wait < 0 || (swept > 9 && wait < 60)) { wait = 84 + std::rand() % 40; swept = 0; const float a = rnd() * 6.28f; twinkle(0, {5.5f * std::sin(a), 5.5f * std::cos(a), 3}, 7.5f); }
    }
}

void Regalia::build(const Dangle::Body& b, const On& w) {
    solid = light = {};
    if (!any(w)) return;
    const bool lure = w.suit == LANTERN, sandy = w.suit == SANDMAN;
    if (lure || sandy) {
        Builder q; q.m = fresh(lure ? 80 : 250, lure ? 400 : 1000);
        if (q.m.v) {
            if (lure) {                                                      // out of its back, over the shoulder and forward
                const V3 root = b.neck + V3{7, -8, -12}, over = mix(root, tip, .45f) + V3{5, 31, -8};
                V3 p[9]; float r[9];
                for (int k = 0; k < 9; k++) { const float t = k / 8.f; p[k] = mix(mix(root, over, t), mix(over, tip, t), t); r[k] = 2.3f - 1.5f * t; }
                q.tube(p, r, 9, 5, 0xFF7A4420);
                const V3 s[3] = {tip, mix(tip, bulb, .5f), bulb + V3{0, 3, 0}}; const float t[3] = {.8f, .7f, 2.4f}; q.tube(s, t, 3, 5, 0xFF7A4420);
            } else {
                for (const Grain& g : grain) if (g.t) bit(q, g.p, g.t < 200 ? 1.4f : std::max(.3f, 1.4f - (g.t - 200) * .09f), g.c);
                for (int k = 0; k < 2; k++) if (const float on = 1 - std::clamp((w.foot[k].y - FLOOR) / 8, 0.f, 1.f); on > .05f) {      // a small heap where it stands
                    const V3 f = {w.foot[k].x, FLOOR - .5f, w.foot[k].z + 2}; const V3 p[4] = {f, f + V3{0, 1.4f, 0}, f + V3{0, 3.6f, 0}, f + V3{0, 5.4f, 0}}; const float r[4] = {11.5f * on, 9.6f * on, 6.6f * on, 1};
                    const int o = q.v; q.tube(p, r, 4, 9, LAYER[0]);
                    for (int e = o; e < q.v; e++) q.m.v[e].c = sand(flow + k * .5f + (e - o) / 9 * .25f);
                }
            }
            trim(q.m, q.v, q.i); solid = q.m;
        }
    }
    int stars = 0; for (const Star& s : star) stars += s.t > 0;
    const int beat = b.t % EVERY; const bool sweeps = beat < SWEEP + 9 && (w.lens || w.along == MEDAL);
    if (!lure && !stars && !sweeps) return;
    Builder q; q.m = fresh((lure ? 48 * 3 + 40 : 0) + stars * 9 + (sweeps ? 42 : 0), (lure ? 240 * 3 + 96 : 0) + stars * 24 + (sweeps ? 108 : 0));
    if (!q.m.v) return;
    const V3 right = turned_({1, 0, 0}, b.yaw), toward = turned_({0, 0, 1}, b.yaw);
    if (lure) {
        const float beat_ = .5f + .5f * std::sin(b.t * .045f), hot = .82f + .18f * beat_;
        for (const Mote& e : mote) {                                         // before the glow, so that they are lit by it
            const float r = 5 + 19 * (1 - e.t) * (1 - e.t * .4f), a = std::min(1.f, std::min(e.t * 6, (1 - e.t) * 9));
            bit(q, bulb + V3{r * std::cos(e.a), r * .7f * std::sin(e.a * .7f + e.h), r * .6f * std::sin(e.a)}, .5f + .7f * a, see(0xFFFFF0A0, a));
        }
        q.ball(bulb, {0, 1, 0}, 4.6f + .3f * beat_, 1.05f, 0xFFECFFFF);
        q.ball(bulb, toward, 7.6f + 1.2f * beat_, .9f, see(0xFF48DCFF, .62f * hot));
        q.ball(bulb, toward, 12.f + 2.6f * beat_, .9f, see(0xFF28C4FF, .30f * hot));
    }
    for (const Star& s : star) if (s.t) {                                    // four points, bright in the middle; it opens fast, turns a little and closes
        const float u = s.t / (float)TWINKLE, big = std::sin(PI * std::sqrt(u)), a = .3f * (u - .5f); const V3 c = place(w, s) + toward * 2.5f;
        const V3 x = right * std::cos(a) + V3{0, std::sin(a), 0}, y = V3{0, std::cos(a), 0} - right * std::sin(a);
        const int o = q.v;
        q.m.v[q.v++] = {c + toward * .5f, toward, .5f, .5f, 0xFFFFFFFF};
        for (int k = 0; k < 8; k++) { const float g = k * PI / 4, r = s.r * big * (k & 1 ? .17f : k % 4 ? .72f : 1); q.m.v[q.v++] = {c + y * (r * std::cos(g)) + x * (r * std::sin(g)), toward, .5f, .5f, k & 1 ? 0xFFE0FFFF : 0xB0B8F4FF}; }
        for (int k = 0; k < 8; k++) for (int e : {0, 1 + k, 1 + (k + 1) % 8}) q.m.i[q.i++] = (u16)(o + e);
    }
    if (sweeps) {
        auto at = [](int t) { const float u = std::clamp(t / (float)SWEEP, 0.f, 1.f); return -1.7f + 3.4f * u * u * (3 - 2 * u); };
        if (w.lens) for (int k = 0; k < 2; k++) if (beat > k * 9 && beat < k * 9 + SWEEP) band(q, w.glass[k] + w.out[k] * 4.4f, w.out[k], 6.6f, 5.0f, at(beat - k * 9), .24f);
        if (w.along == MEDAL && beat < SWEEP) band(q, w.medal + w.face * 2.7f, w.face, 7, 7, at(beat), .22f);
    }
    trim(q.m, q.v, q.i); light = q.m;
}
