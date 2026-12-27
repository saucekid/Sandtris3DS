#include "gear.h"
#include "shape.h"
#include "tank.h"

using namespace scene;
namespace {
constexpr u32 WHITE = 0xFFFFFFFF, STEEL = 0xFFD8DAD2, PALE = 0xFFF4F6F0, CORK = 0xFF5C8CBE, GLASS = 0xFFF2F0DC;
constexpr float HOOP = 15, DEEP = 25;
void put(const Mesh& m, const C3D_Mtx& at, float shine, int color = 0) {
    Look l;
    l.shine = shine;
    if (color) for (int k = 0; k < 3; k++) l.tint[k] = (kInk[color] >> 8 * k & 255) / 255.f;
    scene::draw(m, at, l);
}
C3D_Mtx place(V3 p) { C3D_Mtx m; Mtx_Identity(&m); Mtx_Translate(&m, p.x, p.y, p.z, true); return m; }
// A Builder does not check its room, so there is plenty, and going over it counts as not built.
template <class F> Mesh build(F f) {
    constexpr int NV = 6000, NI = 30000;
    std::vector<Vert> v(NV);
    std::vector<u16> i(NI);
    Builder b;
    b.m = {v.data(), i.data(), 0, 0};
    f(b);
    if (b.v > NV || b.i > NI) return {};
    v.resize(b.v); i.resize(b.i);
    return keep(v, i);
}
}

bool Gear::init() {
    std::vector<Vert> v;
    std::vector<u16> i;
    // the plug: a tapered stopper with a lip, its colour on the side and the face
    static const float body[7][2] = {{.1f, 4}, {8.4f, 4}, {10.6f, 3.2f}, {10.8f, 1.4f}, {8.6f, .4f}, {7, -6}, {.1f, -6.4f}};
    turned(v, i, body, 7, WHITE, 1);
    rubber = keep(v, i);
    brass = build([](Builder& b) {                                   // ring, and beads up to well over the top of the screen
        V3 p[13]; float r[13];
        for (int k = 0; k < 13; k++) { const float a = 2 * (float)M_PI * k / 12; p[k] = {3.4f * std::sin(a), 6.4f - 3.4f * std::cos(a), 0}; r[k] = .9f; }
        b.tube(p, r, 13, 6, STEEL);
        for (int k = 0; k < 44; k++) b.ball({0, 11.2f + k * 5.6f, 0}, {0, 1, 0}, 1.75f, 1, STEEL);
        const V3 wire[2] = {{0, 9, 0}, {0, 11 + 44 * 5.6f, 0}}; const float w[2] = {.5f, .5f};
        b.tube(wire, w, 2, 5, 0xFFA8AAA2);
    });
    // the net: hoop and pole, and the bag behind them out of cord
    hoop = build([](Builder& b) {
        b.ring({0, 0, 0}, HOOP, 1.3f, 26, STEEL);
        const V3 pole[4] = {{0, HOOP - 1, 0}, {0, HOOP + 8, 0}, {0, HOOP + 9, 0}, {0, 290, 0}}; const float r[4] = {1.9f, 1.9f, 1.5f, 1.5f};
        b.tube(pole, r, 4, 8, PALE);
        for (int k = 0; k < 6; k++) { const V3 band[2] = {{0, 40.f + k * 38, 0}, {0, 52.f + k * 38, 0}}; const float w[2] = {1.75f, 1.75f}; b.tube(band, w, 2, 8, 0xFF3442F0); }
    });
    auto wide = [](float s) { return HOOP * std::pow(std::max(0.f, 1 - s * s), .55f); };
    bag = build([&](Builder& b) {
        for (int k = 0; k < 12; k++) {
            const float a = 2 * (float)M_PI * (k + .5f) / 12;
            V3 p[7]; float r[7];
            for (int j = 0; j < 7; j++) { const float s = j / 6.f; p[j] = {wide(s) * std::sin(a), wide(s) * std::cos(a) - 5 * s * s, DEEP * s}; r[j] = .42f; }
            b.tube(p, r, 7, 4, PALE);
        }
        for (int j = 1; j < 6; j++) {
            const float s = j / 6.f;
            V3 p[17]; float r[17];
            for (int k = 0; k < 17; k++) { const float a = 2 * (float)M_PI * k / 16; p[k] = {wide(s) * std::sin(a), wide(s) * std::cos(a) - 5 * s * s, DEEP * s}; r[k] = .42f; }
            b.tube(p, r, 17, 4, PALE);
        }
    });
    // the bottle: round, dyed up to its shoulder
    v.clear(); i.clear();
    static const float belly[9][2] = {{7.6f, 5.4f}, {9.6f, 3.4f}, {10.8f, 0}, {10.4f, -3.4f}, {8.6f, -6.6f}, {6, -8.6f}, {4.4f, -9.2f}, {2, -9}, {.1f, -8.9f}};
    turned(v, i, belly, 9, WHITE, 1);
    dye = keep(v, i);
    v.clear(); i.clear();
    static const float neck[8][2] = {{2.6f, 15}, {4.3f, 15.2f}, {4.6f, 14.2f}, {3.4f, 13}, {3.2f, 9.6f}, {4.4f, 8}, {6.4f, 6.6f}, {7.8f, 5.3f}};
    turned(v, i, neck, 8, GLASS, 1);
    glass = keep(v, i);
    v.clear(); i.clear();
    static const float plugIt[4][2] = {{.1f, 5}, {3.2f, 5}, {2.7f, -1}, {.1f, -1}};
    turned(v, i, plugIt, 4, CORK, 1);
    stopper = keep(v, i);
    bead = build([](Builder& b) { b.ball({0, 0, 0}, {0, 1, 0}, 1, 1.3f, WHITE); });
    return rubber.v && brass.v && hoop.v && bag.v && dye.v && glass.v && stopper.v && bead.v;
}

void Gear::plug(int c, V3 at, float swing, float turn, float size) const {
    C3D_Mtx m = place(at);
    Mtx_RotateZ(&m, swing, true);
    put(brass, m, .5f);
    Mtx_Translate(&m, 0, 4, 0, true);
    Mtx_RotateX(&m, -.55f, true);                                                // shows a little of its top
    Mtx_RotateY(&m, turn, true);
    Mtx_Scale(&m, size, size, size);
    Mtx_Translate(&m, 0, -4, 0, true);
    put(rubber, m, .35f, c);
}
void Gear::net(int c, V3 at, float lean, float turn, float full) const {
    C3D_Mtx m = place(at);
    Mtx_RotateZ(&m, lean, true);
    Mtx_RotateY(&m, turn, true);
    put(hoop, m, .4f);
    put(bag, m, .1f);
    if (full > .02f) {
        const float s = 11.5f * std::cbrt(full);
        Mtx_Translate(&m, 0, -HOOP + 2 + s * .8f, DEEP * .42f, true);
        Mtx_Scale(&m, s, s * .85f, s * .95f);
        put(bead, m, 0, c);
    }
}
void Gear::bottle(int c, V3 at, float tip, float turn, float size, bool corked) const {
    C3D_Mtx m = place(at);
    Mtx_RotateZ(&m, tip, true);
    Mtx_RotateX(&m, -.2f, true);
    Mtx_RotateY(&m, turn, true);
    Mtx_Scale(&m, size, size, size);
    put(dye, m, .8f, c);
    put(glass, m, .8f);
    if (corked) { Mtx_Translate(&m, 0, 14, 0, true); put(stopper, m, .1f); }
}
void Gear::cork(V3 at, float turn) const { C3D_Mtx m = place(at); Mtx_RotateZ(&m, turn, true); put(stopper, m, .1f); }
void Gear::drop(int c, V3 at, float s) const { C3D_Mtx m = place(at); Mtx_Scale(&m, s, s, s); put(bead, m, .5f, c); }
