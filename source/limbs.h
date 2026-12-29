#pragma once
// What everything with a limb is made of: tubes bent through a few points, collars, cups, and the props on their ends.
// The fights (fight.cpp) and the repairs menu (exhibits.cpp) both draw with it. Nothing in here knows about a boss.
#include "scene.h"
#include "shape.h"
#include "selftest.h"
#include <algorithm>

namespace limbs {
using namespace scene;

void prepare();                                   // builds the props, once: call it where a slow frame is not seen
void begin(bool second);                          // before the limbs of a screen; second: the other eye, which draws the first one's again
struct Cast { float x = 7, y = -8, z = 396, k = 1; };       // where shadows fall: how far aside, how deep the wall is, and how much bigger they are there
extern Cast cast;

constexpr u32 ENAMEL = 0xFFECF2EA, GROOVE = 0xFFB4C0B4, RED = 0xFF3442F0, DEEP = 0xFF2A24B0, INK = 0xFF342606, CHROME = 0xFFB0AA98, DARK = 0xFF50463C, PAPER = 0xFFD2F0FA, PINK = 0xFFB06CF0, ROPE = 0xFF8E3C14;
float rnd(int k);
u32 blend(u32 a, u32 b, float t);
u32 clear(u32 c, float a);                        // the same ink, that opaque
float mixf(float a, float b, float u);
float smooth(float a, float b, float v);
float pulse(float v, float at, float wide);
inline float bump(float u, float at, float wide) { const float d = (u - at) / wide, k = 1 - d * d * .22f; return k > 0 ? k * k * k * k : 0; }      // a cheap bell
inline float part(float u) { return u - (int)u; }       // of a number above 0
float ribs(float u, int n);                        // the grooves of a hose

V3 px(float x, float y, float z = 0);             // a place on the top screen
V3 seen(float x, float y, float z);     // so far in front, and still seen at that place
V3 room(float x, float y, float z);              // a place on the lower screen, that deep in the room

V3 along(const V3* p, int n, float u);
void facing(V3 dir, V3& f, V3& side);             // across a limb: the way towards us, and the way along the screen
void show(const Mesh& m, float shine, float alpha, bool shadow);
Mesh* room_for(int nv, int ni);                   // null when the first eye has already built it
extern int turn;
void shown(float shine, float alpha, bool shadow, const C3D_Tex* tex = nullptr);      // draws the limb that was built last
template <class R, class C> void limb(const V3* p, int n, int rings, int sides, R thick, C ink, float shine, float alpha = 1, bool shadow = true) {
    constexpr int MOST = 180;
    if (rings > MOST) rings = MOST;
    if (Mesh* m = room_for(rings * sides, (rings - 1) * (sides - 1) * 6)) {
        static V3 at[MOST];
        static float r[MOST];
        float co[16], si[16];
        for (int k = 0; k < sides; k++) { const float a = (-.54f + 1.08f * k / (sides - 1)) * (float)M_PI; co[k] = std::cos(a); si[k] = std::sin(a); }
        for (int j = 0; j < rings; j++) { const float u = j / (rings - 1.f); at[j] = along(p, n, u); r[j] = thick(u); }
        Vert* v = m->v;
        for (int j = 0; j < rings; j++) {
            const int a = std::max(0, j - 1), b = std::min(rings - 1, j + 1);
            const V3 d = at[b] - at[a];
            const float l = std::max(.01f, len(d));
            const V3 dir = d * (1 / l);
            V3 f, side;
            facing(dir, f, side);
            const float slope = std::clamp((r[b] - r[a]) / l, -1.2f, 1.2f), k1 = 1 / std::sqrt(1 + slope * slope);
            const V3 lean = dir * (slope * k1);
            const u32 c = ink(j / (rings - 1.f));
            for (int k = 0; k < sides; k++) { const V3 o = f * co[k] + side * si[k]; *v++ = {at[j] + o * r[j], o * k1 - lean, .5f, .5f, c}; }
        }
        u16* i = m->i;
        for (int j = 0; j < rings - 1; j++) for (int k = 0; k < sides - 1; k++) { const int a = j * sides + k; i[0] = a; i[1] = a + 1; i[2] = a + sides; i[3] = a + 1; i[4] = a + 1 + sides; i[5] = a + sides; i += 6; }
    }
    shown(shine, alpha, shadow && alpha == 1);
}
// Suction cups: two staggered rows along the belly of a limb, each standing off its own spot of the skin. All one shape, so one draw.
template <class R> void cups(const V3* p, int n, int count, float from, float to, R thick, float big = .30f) {
    constexpr int S = 9, RINGS = 5;
    if (Mesh* m = room_for(count * S * RINGS, count * S * (RINGS - 1) * 6)) {
        static const float wide[RINGS] = {.72f, 1, .86f, .50f, .02f}, tall[RINGS] = {-.35f, .42f, .52f, .16f, .02f};      // the neck, the lip outside and in, the hollow
        static const u32 ink[RINGS] = {0xFF6068E8, 0xFFB4BAFF, 0xFFB4BAFF, 0xFF4640C8, 0xFF1E1A78};
        Vert* v = m->v;
        u16* i = m->i;
        float belly = 0;
        for (int q = 0; q < count; q++) {
            const float u = from + (to - from) * q / (count - 1.f), r = thick(u), a = q & 1 ? 1.18f : .52f, size = r * big;
            const V3 dir = norm(along(p, n, std::min(1.f, u + .02f)) - along(p, n, std::max(0.f, u - .02f)));
            V3 f, side;
            facing(dir, f, side);
            if (!belly) belly = dot(side, {-.4f, -1, 0}) > 0 ? 1 : -1;    // the belly is below where it starts, and stays on that side of the limb
            side = side * belly;
            const V3 up = f * std::cos(a) + side * std::sin(a), across = cross(dir, up), mid = along(p, n, u) + up * r;
            const int first = q * S * RINGS;
            for (int j = 0; j < RINGS; j++) for (int k = 0; k < S; k++) {
                const float w = k * (2 * (float)M_PI / S);
                const V3 o = dir * std::cos(w) + across * std::sin(w);
                *v++ = {mid + o * (size * wide[j]) + up * (size * tall[j]), norm(j < 2 ? o + up * .5f : j == 2 ? up : up - o * .6f), .5f, .5f, ink[j]};
            }
            for (int j = 0; j < RINGS - 1; j++) for (int k = 0; k < S; k++) { const int b = first + j * S + k, c = first + j * S + (k + 1) % S; i[0] = b; i[1] = c; i[2] = b + S; i[3] = c; i[4] = c + S; i[5] = b + S; i += 6; }
        }
    }
    shown(.35f, 1, false);
}
template <class F> Mesh made(F f) {
    std::vector<Vert> v(4000);
    std::vector<u16> i(16000);
    Builder b;
    b.m = {v.data(), i.data(), 0, 0};
    f(b);
    v.resize(b.v); i.resize(b.i);
    return keep(v, i);
}

void put(const Mesh& m, V3 at, float turn, float tip = 0, float s = 1, float shine = .1f, bool letters = false, float spin = 0);
void wideBy(const Mesh& m, V3 at, float sx, float shine);
void wheelAt(const Mesh& m, V3 at, float a);

void ringOn(const V3* p, int n, float u, float r);            // a collar where a limb is at u
// A collar that gives way: as wide as the limb is under it, over its whole height, so nothing that goes by pokes through.
template <class R> void ringRound(const V3* p, int n, float u, R thick, float reach) {
    float r = 0;
    for (int k = -2; k <= 2; k++) r = std::max(r, thick(std::clamp(u + k * reach * .5f, 0.f, 1.f)));
    ringOn(p, n, u, r + .3f);
}
void cuffOn(const Mesh& m, const V3* p, int n, float u);
void capOn(const V3* p, int n, float size = 1);      // it points where the tube points
void floats(const V3* p, int n, int floats, float r);         // a lane rope: floats threaded on a cable

// The roller on its folding pole.
constexpr V3 GRIP = {0, 44, 11};                  // where the pole takes hold of it
C3D_Mtx held(V3 at, float lean, float size, float ax, float ay);      // its axle goes straight back, so the cap stays round; ax, ay: how far to the side that is seen to lead
V3 through(const C3D_Mtx& m, V3 p);
void inked(const Mesh& m, const C3D_Mtx& w, u32 ink, float shine, bool shadow, float lit = 1);
void pole(V3 from, V3 to, float side, float fold, float size);
void brushed(const Mesh& roll, V3 at, V3 from, float lean, float turned, u32 ink, float side, float fold, float size, bool shadow, float ax = 0, float ay = 0, float across = 0);      // across: 1 when its axle lies along the screen instead

void bell(const V3* p, int n, float size, float frost, float heat);
// The heating pipe: lagging over copper, a bell on its end. frost, heat: 0 .. 1.
template <class S> void heating(const V3* p, int n, float size, float frost, float heat, S swell) {
    auto ink = [&](float u) {
        const u32 metal = blend(0xFF4274C4, 0xFF2A3CF0, heat * .7f);
        if (u < .60f) return part(u * 7 + .1f) < .10f ? RED : part(u * 7 + .1f) < .16f ? DARK : 0xFFD6CFBE;      // lagging, and the tape round it
        return blend(metal, 0xFFFFF8E8, frost * smooth(1.02f - .5f * frost, 1.05f - .3f * frost, u + .02f * std::sin(u * 90)));
    };
    limb(p, n, 54, 8, [&](float u) { return size * ((u < .60f ? 8.4f - (part(u * 7 + .1f) < .16f ? .8f : 0) : 5.2f) + swell(u)); }, ink, .55f);
    bell(p, n, size, frost, heat);
}
// A hand of the pace clock: a slim bar with a spear head.
void hand(const V3* p, int n, float size, u32 ink, u32 dye = 0, u32 shaft = 0, float far = 0);      // dyed so far up from its tip: the head in one colour, the rest in another
extern Mesh icicle, gear[3], spring;
constexpr int TEETH[3] = {18, 12, 8};
constexpr float COG = 2.6f;                       // half as far from tooth to tooth as they are wide, more or less: a wheel of n teeth is n * COG in radius
extern Mesh nap, napIn, hub, wire, knob, pan, pool, flap, wallBig, wallSmall, wallFloor, body, collar, brush, plate, drip, stamp[2], valve, slab, button, pushed, armband, goggles, brick, crate, leaf, clasp, lostSign, lostA, lostB, flop, locker, cover, cap, snorkel, bottle, towel, spout;
extern gfx::Picture glint;                        // light through a moving surface
const Mesh& model(int k);              // a lost thing, by its number
}
