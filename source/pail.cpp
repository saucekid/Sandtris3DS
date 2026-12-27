#include "pail.h"
#include "shape.h"
#include "tank.h"

using namespace scene;
namespace {
constexpr float TOP = 8.2f, FOOT = 6, TALL = 12.5f, GRIP = 8.5f;       // radii, height, and how far the handle rises above the rim
constexpr float FAR = 400;                                             // of the screen itself
constexpr u32 STEEL = 0xFFD2CCBE, INSIDE = 0xFF6C665A, WIRE = 0xFFE8ECE6;
}

bool Pail::init() {
    std::vector<Vert> v;
    std::vector<u16> i;
    // rim at height 0, foot below
    static const float out[8][2] = {{TOP - .7f, .1f}, {TOP + .3f, .5f}, {TOP + .8f, -.3f}, {TOP + .1f, -1}, {TOP - .5f, -4}, {FOOT + .3f, -TALL + .6f}, {FOOT - .5f, -TALL}, {.1f, -TALL}};
    static const float in[3][2] = {{TOP - .7f, .1f}, {FOOT - .6f, -TALL + 1}, {.1f, -TALL + 1}};
    turned(v, i, out, 8, STEEL, 1);
    turned(v, i, in, 3, INSIDE, -1);
    for (int s = -1; s <= 1; s += 2) {                                 // the ears the handle turns in
        static Vert ear[200]; static u16 ix[600];
        Builder b;
        b.m = {ear, ix, 0, 0};
        b.ball({s * (TOP + .9f), -1.2f, 0}, {1, 0, 0}, 1.5f, .7f, WIRE);
        const u16 base = (u16)v.size();
        v.insert(v.end(), ear, ear + b.v);
        for (int k = 0; k < b.i; k++) i.push_back(base + ix[k]);
    }
    steel = keep(v, i);
    for (int c = 1; c < 5; c++) {
        v.clear(); i.clear();
        static const float ring[4][2] = {{TOP - .42f, -4}, {TOP - .55f, -4.6f}, {TOP - 1.15f, -8.4f}, {TOP - 1.5f, -9}};
        turned(v, i, ring, 4, kInk[c], 1);
        for (auto& q : v) { q.p.x *= 1.045f; q.p.z *= 1.045f; }
        band[c] = keep(v, i);
        v.clear(); i.clear();
        static const float heap[5][2] = {{TOP - 1, -.8f}, {TOP - 2.6f, .6f}, {4, 2.1f}, {2, 2.9f}, {.1f, 3.1f}};
        turned(v, i, heap, 5, kInk[c], 1, .3f);
        sand[c] = keep(v, i);
    }
    v.assign(1200, {}); i.assign(6000, 0);
    Builder b;
    b.m = {v.data(), i.data(), 0, 0};
    V3 p[14];
    float r[14];
    for (int k = 0; k < 13; k++) { const float a = (float)M_PI * k / 12; p[k] = {-(TOP + 1.2f) * std::cos(a), -1.2f + (GRIP + 1.2f) * std::pow(std::max(0.f, std::sin(a)), .8f), 0}; r[k] = .62f; }        // the sine of half a turn comes out just under 0, and that has no power
    b.tube(p, r, 13, 6, WIRE);
    const V3 g[2] = {{-2.4f, GRIP, 0}, {2.4f, GRIP, 0}};
    const float gr[2] = {1.25f, 1.25f};
    b.tube(g, gr, 2, 8, 0xFF3442F0);
    v.resize(b.v); i.resize(b.i);
    handle = keep(v, i);
    return steel.v && handle.v && sand[4].v;
}
void Pail::parts(int c, const C3D_Mtx& pail, const C3D_Mtx* grip, float fill, const C3D_Mtx* onto) const {
    auto put = [&](const Mesh& mesh, const C3D_Mtx& m, float shine) {
        C3D_Mtx t = m;
        if (onto) Mtx_Multiply(&t, onto, &m);
        Look l;
        l.shine = shine;
        if (onto) l.shade();
        scene::draw(mesh, t, l);
    };
    put(steel, pail, .5f);
    if (!onto) put(band[c], pail, .2f);
    if (fill > .04f) {                                                 // it sinks between the walls, which come closer below
        C3D_Mtx m = pail;
        const float low = 1 - fill, w = 1 - .27f * low;
        Mtx_Translate(&m, 0, -9.5f * low, 0, true);
        Mtx_Scale(&m, w, 1, w);
        put(sand[c], m, 0);
    }
    if (grip) put(handle, *grip, .4f);
}
void Pail::draw(int c, V3 at, float tip, float sway, float size, const C3D_Mtx* onto, float fill) const {
    C3D_Mtx hang, body;
    Mtx_Identity(&hang);
    Mtx_Translate(&hang, at.x, at.y, at.z, true);
    Mtx_RotateZ(&hang, sway, true);
    Mtx_Scale(&hang, size, size, size);
    Mtx_Translate(&hang, 0, -GRIP, 0, true);
    body = hang;
    Mtx_Translate(&body, 0, -1.2f, 0, true);                           // turns in its ears
    Mtx_RotateY(&body, .25f, true);
    Mtx_RotateX(&body, -.22f - tip * 2.3f, true);
    Mtx_Translate(&body, 0, 1.2f, 0, true);
    parts(c, body, &hang, fill, onto);
}
void Pail::tumble(int c, V3 at, float turn, float size, const C3D_Mtx* onto) const {
    C3D_Mtx m;
    Mtx_Identity(&m);
    Mtx_Translate(&m, at.x, at.y, at.z, true);
    Mtx_RotateZ(&m, turn, true);
    Mtx_RotateX(&m, -.4f, true);
    Mtx_Scale(&m, size, size, size);
    Mtx_Translate(&m, 0, TALL / 2, 0, true);
    C3D_Mtx grip = m;                                                  // the handle flaps behind
    Mtx_Translate(&grip, 0, -1.2f, 0, true);
    Mtx_RotateX(&grip, 1.0f + .5f * std::sin(turn * 2), true);
    Mtx_Translate(&grip, 0, 1.2f, 0, true);
    parts(c, m, &grip, 1, onto);
}
void Pail::screen(int eye) {
    C3D_Mtx v;
    Mtx_Identity(&v);
    const float slide = gfx::eyes() > 1 ? gfx::slider() * 7 : 0;
    camera(v, 2 * std::atan(120 / FAR), 400 / 240.f, 200, 500, eye ? slide : -slide, FAR);
    scene::band(true);
}
V3 Pail::pixel(float x, float y) { constexpr float z = 380; return {(x - 200) * z / FAR, (120 - y) * z / FAR, z}; }
