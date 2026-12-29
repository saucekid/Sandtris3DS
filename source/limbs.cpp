#include "limbs.h"
#include "pail.h"
#include "signs.h"
#include <cmath>

namespace limbs {
Cast cast;
float rnd(int k) { u32 h = k * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return (h & 0xFFFF) / 65536.f; }
u32 blend(u32 a, u32 b, float t) { u32 o = 0; for (int k = 0; k < 32; k += 8) o |= (u32)((a >> k & 255) * (1 - t) + (b >> k & 255) * t) << k; return o; }
float mixf(float a, float b, float u) { return a + (b - a) * u; }
float smooth(float a, float b, float v) { const float u = std::clamp((v - a) / (b - a), 0.f, 1.f); return u * u * (3 - 2 * u); }
float pulse(float v, float at, float wide) { const float d = std::fabs(v - at) / wide; return d < 1 ? .5f + .5f * std::cos(d * (float)M_PI) : 0; }
u32 clear(u32 c, float a) { return (c & 0xFFFFFF) | (u32)(std::clamp(a, 0.f, 1.f) * 255) << 24; }

V3 along(const V3* p, int n, float u) {
    const float s = std::clamp(u, 0.f, .9999f) * (n - 1);
    const int k = (int)s;
    const float t = s - k;
    const V3 a = p[std::max(0, k - 1)], b = p[k], c = p[std::min(n - 1, k + 1)], d = p[std::min(n - 1, k + 2)];
    return (b * 2 + (c - a) * t + (a * 2 - b * 5 + c * 4 - d) * (t * t) + (b * 3 - a - c * 3 + d) * (t * t * t)) * .5f;
}
// Only the half that faces us is built, once a frame: the second eye draws the first one's.
constexpr V3 US = {0, 0, -1};
struct Limb { Mesh m; };
Limb built[48];
int nbuilt = 0;
int turn = 0;
bool again = false;                              // this is the second eye
void begin(bool second) { again = second; turn = 0; if (!second) nbuilt = 0; }
void facing(V3 dir, V3& f, V3& side) {           // across a limb: the way towards us, and the way along the screen
    f = US - dir * dot(US, dir);
    f = len(f) > .05f ? norm(f) : V3{0, 1, 0};
    side = cross(dir, f);
}
void show(const Mesh& m, float shine, float alpha, bool shadow) {
    if (!m.ni) return;
    for (int pass = !shadow; pass < 2; pass++) {
        C3D_Mtx w;
        Mtx_Identity(&w);
        Look l;
        l.shine = shine;
        l.rim = .25f;
        l.tint[3] = alpha;
        if (!pass) { Mtx_Translate(&w, cast.x, cast.y, cast.z, true); Mtx_Scale(&w, cast.k, cast.k, .001f); l.shade(); }
        scene::draw(m, w, l);
    }
}
Mesh* room_for(int nv, int ni) {                 // null when the first eye has already built it
    if (turn >= 48) return nullptr;
    if (again) return nullptr;
    Mesh& m = built[nbuilt++].m;
    m = fresh(nv, ni);
    if (!m.v) test::log("no room for a limb");
    return m.v ? &m : nullptr;
}
void shown(float shine, float alpha, bool shadow, const C3D_Tex* tex) {
    if (tex && turn < nbuilt) { C3D_Mtx one; Mtx_Identity(&one); Look l; l.tex = tex; l.rim = 0; scene::draw(built[turn].m, one, l); }
    else if (turn < nbuilt) show(built[turn].m, shine, alpha, shadow);
    turn++;
}
void put(const Mesh& m, V3 at, float turn, float tip, float s, float shine, bool letters, float spin) {
    C3D_Mtx w;
    Mtx_Identity(&w);
    Mtx_Translate(&w, at.x, at.y, at.z, true);
    Mtx_RotateZ(&w, turn, true);
    Mtx_RotateX(&w, tip, true);
    if (spin) Mtx_RotateY(&w, spin, true);
    Mtx_Scale(&w, s, s, s);
    Look l;
    l.shine = shine;
    if (letters) { l.tex = gfx::letters(); l.flat = true; l.lit = l.rim = l.shine = 0; }
    scene::draw(m, w, l);
}
void wideBy(const Mesh& m, V3 at, float sx, float shine) {
    C3D_Mtx w;
    Mtx_Identity(&w);
    Mtx_Translate(&w, at.x, at.y, at.z, true);
    Mtx_Scale(&w, sx, 1, 1);
    Look l;
    l.shine = shine;
    scene::draw(m, w, l);
}
void wheelAt(const Mesh& m, V3 at, float a) {     // as works.cpp turns it
    C3D_Mtx w;
    Mtx_Identity(&w);
    Mtx_Translate(&w, at.x, at.y, at.z, true);
    Mtx_RotateY(&w, .16f, true); Mtx_RotateX(&w, .12f, true); Mtx_RotateZ(&w, a, true);
    Look l;
    l.shine = .5f; l.rim = .3f;
    scene::draw(m, w, l);
}
V3 px(float x, float y, float z) { V3 v = Pail::pixel(x, y); v.z += z; return v; }
V3 seen(float x, float y, float z) { V3 v = Pail::pixel(x, y); const float k = (v.z + z) / v.z; return {v.x * k, v.y * k, v.z + z}; }      // so far in front, and still seen at that place
V3 room(float x, float y, float z) { return {(x - 160) * z / 320, (100 - y) * z / 320, z}; }

Mesh nap, napIn, hub, wire, knob, pan, pool, flap, wallBig, wallSmall, wallFloor, body, collar, brush, plate, drip, stamp[2], valve, slab, button, pushed, armband, goggles, brick, crate, leaf, clasp, lostSign, lostA, lostB, flop, locker, cover, cap, snorkel, bottle, towel, spout;
Mesh icicle, gear[3], spring, horn;
bool ready = false;
gfx::Picture glint;                                                    // light through a moving surface
void prepare() {
    if (ready) return;
    ready = true;
    gfx::load(glint, "romfs:/ripple.t3x");
    horn = made([](Builder& b) {                                          // the bell: white, so it can be tinted. Dark inside
        const V3 p[7] = {{0, 12, 0}, {0, 11, 0}, {0, 6, 0}, {0, 1, 0}, {0, -4, 0}, {0, -6, 0}, {0, -6.6f, 0}};
        const float r[7] = {5, 6.4f, 5.6f, 7, 11, 14.4f, 13.6f};
        b.tube(p, r, 7, 20, 0xFFFFFFFF);
        const V3 q[3] = {{0, -6.6f, 0}, {0, -5, 0}, {0, -4.9f, 0}}; const float e[3] = {13.4f, 11, .1f};
        b.tube(q, e, 3, 20, 0xFF5A4634);
        const V3 g[4] = {{0, 12.4f, 0}, {0, 11.6f, 0}, {0, 9.4f, 0}, {0, 8.6f, 0}}; const float h[4] = {5.6f, 7.4f, 7.4f, 5.6f};
        b.tube(g, h, 4, 6, 0xFFE0DCD0);                                   // the nut that holds it
    });
    icicle = made([](Builder& b) {
        const V3 p[7] = {{0, 1, 0}, {0, 0, 0}, {0, -5, 0}, {0, -8, 0}, {0, -14, 0}, {0, -20, 0}, {0, -24, 0}}; const float r[7] = {4.4f, 4, 3.1f, 3.2f, 2, 1.3f, .1f};
        b.tube(p, r, 7, 7, 0xFFFFF6DC);
    });
    for (int k = 0; k < 3; k++) gear[k] = made([k](Builder& b) {
        const int n = TEETH[k];
        const float R = n * COG;
        const u32 metal = k == 0 ? 0xFF46A8D2 : k == 1 ? 0xFFB6B0A0 : 0xFF3E92C6;
        b.ring({0, 0, 0}, R - 5.6f, 3.2f, k ? 24 : 36, metal);
        for (int j = 0; j < n; j++) {
            const float a = 2 * (float)M_PI * j / n; const V3 d = {std::cos(a), std::sin(a), 0};
            const V3 p[4] = {d * (R - 4.6f), d * (R - 2), d * (R + 1.8f), d * (R + 2.4f)}; const float r[4] = {3.2f, 3, 1.9f, .2f};
            b.tube(p, r, 4, 5, metal);
        }
        const int arms = k == 0 ? 5 : k == 1 ? 4 : 3;
        for (int j = 0; j < arms; j++) { const float a = 2 * (float)M_PI * j / arms + .2f; const V3 d = {std::cos(a), std::sin(a), 0}; const V3 p[3] = {{0, 0, 0}, d * (R * .5f), d * (R - 5)}; const float r[3] = {3.4f, 2.2f, 2.8f}; b.tube(p, r, 3, 7, metal); }
        b.ball({0, 0, -1}, {0, 0, -1}, k ? 5.6f : 7.4f, .8f, RED); b.box({0, 0, k ? -6.f : -7.6f}, {k ? 2.4f : 3.4f, .6f, .3f}, .2f, DARK);
    });
    spring = made([](Builder& b) {                                        // the mainspring: a flat coil
        V3 p[46]; float r[46];
        for (int j = 0; j < 46; j++) { const float a = j * .52f, R = 3 + j * .33f; p[j] = {R * std::cos(a), R * std::sin(a), 0}; r[j] = 1.1f; }
        b.tube(p, r, 46, 5, 0xFFC8C2B4);
    });
    collar = made([](Builder& b) {                                        // round a limb, upright; a unit is its radius
        const V3 p[6] = {{0, .5f, 0}, {0, .42f, 0}, {0, .1f, 0}, {0, -.1f, 0}, {0, -.42f, 0}, {0, -.5f, 0}};
        const float r[6] = {1, 1.24f, 1.16f, 1.16f, 1.24f, 1};
        b.tube(p, r, 6, 18, RED);
        for (int k = 0; k < 3; k++) { const float a = -.8f + k * .8f; b.ball({std::sin(a) * 1.18f, 0, -std::cos(a) * 1.18f}, {std::sin(a), 0, -std::cos(a)}, .13f, .8f, ENAMEL); }
    });
    spout = made([](Builder& b) {                                         // the end of a thin tube: a screwed-on cap and what it drips from
        const V3 p[7] = {{0, 4.6f, 0}, {0, 4.4f, 0}, {0, 3, 0}, {0, -1.6f, 0}, {0, -2.8f, 0}, {0, -3, 0}, {0, -3.1f, 0}};
        const float c[7] = {3, 4.2f, 4.7f, 4.7f, 4, 2.4f, .3f};
        b.tube(p, c, 7, 12, RED);
        const V3 q[4] = {{0, -2.6f, 0}, {0, -5.8f, 0}, {0, -6.6f, 0}, {0, -6.7f, 0}};
        const float e[4] = {2.5f, 2, 1.5f, .2f};
        b.tube(q, e, 4, 10, ENAMEL);
        const V3 g[2] = {{0, 1.2f, 0}, {0, .2f, 0}};
        const float w[2] = {4.95f, 4.95f};
        b.tube(g, w, 2, 12, ENAMEL);
    });
    auto cuff = [](float r) {                                             // the very ones in works.cpp
        return made([r](Builder& b) {
            const V3 p[8] = {{0, 6, 0}, {0, 6, 0}, {0, 4.6f, 0}, {0, 1, 0}, {0, -1, 0}, {0, -4.6f, 0}, {0, -6, 0}, {0, -6, 0}};
            const float q[8] = {r - 3, r - .8f, r, r - .3f, r - .3f, r, r - .8f, r - 3};
            b.tube(p, q, 8, 16, RED);
            for (int k = 0; k < 3; k++) { const float a = -.8f + k * .8f; b.ball({std::sin(a) * r, 0, -std::cos(a) * r}, {std::sin(a), 0, -std::cos(a)}, 1.5f, .8f, ENAMEL); }
        });
    };
    constexpr float WS = 302 / 320.f;
    wallBig = cuff(12.6f * WS); wallSmall = cuff(7.6f * WS); wallFloor = cuff(15.4f * WS);
    body = made([](Builder& b) { b.ball({0, 0, 0}, {0, 0, -1}, 10.8f, 1, RED); const V3 stem[2] = {{0, 0, -9}, {0, 0, -19}}; const float q[2] = {2.2f, 2.2f}; b.tube(stem, q, 2, 8, 0xFFB4A890); });
    brush = made([](Builder& b) {                                         // a flat vacuum head on rollers, its brush underneath
        b.box({0, -3, 0}, {24, 5, 9}, 3.5f, RED);
        b.box({0, -7.5f, -.5f}, {22.5f, 2.4f, 8.6f}, 1.2f, DEEP);
        for (int k = 0; k < 15; k++) { const V3 h[2] = {{-21.f + k * 3 + rnd(k) * .8f, -9, -5}, {-21.f + k * 3 + (rnd(k + 40) - .5f) * 4, -14 - rnd(k + 9) * 2, -6}}; const float r[2] = {1.1f, .7f}; b.tube(h, r, 2, 5, k % 2 ? DARK : 0xFF6E6258); }
        for (int s = -1; s <= 1; s += 2) { const V3 h[4] = {{s * 23.f, -8, 0}, {s * 23.1f, -8, 0}, {s * 27.f, -8, 0}, {s * 27.1f, -8, 0}}; const float r[4] = {.5f, 5, 5, .5f}; b.tube(h, r, 4, 12, ENAMEL); }
    });
    plate = made([](Builder& b) {                                         // a shower plate looking down
        const V3 p[6] = {{0, 7, 0}, {0, 5, 0}, {0, 1.5f, 0}, {0, -1.5f, 0}, {0, -2.4f, 0}, {0, -2.5f, 0}};
        const float r[6] = {3.4f, 4, 10.5f, 11, 9.6f, .1f};
        b.tube(p, r, 6, 20, CHROME);
        for (int k = 0; k < 13; k++) { const float a = k * 2.4f, q = k ? 2.4f * std::sqrt(k + .4f) : 0; b.ball({std::cos(a) * q, -2.7f, std::sin(a) * q}, {0, -1, 0}, .95f, .8f, INK); }
    });
    drip = made([](Builder& b) { b.ball({0, 0, 0}, {0, 1, 0}, 1, 1.5f, 0xFFFFF4DC); });

    stamp[0] = lettered("PUSH", FONT_NUMBER, 30, gfx::WHITE);
    stamp[1] = lettered("BACKWASH", FONT_SMALL, 46, INK);
    button = made([](Builder& b) {                                        // the big button on the wall
        const V3 p[5] = {{0, 0, 0}, {0, 0, -2}, {0, 0, -4}, {0, 0, -5}, {0, 0, -5.1f}}; const float r[5] = {30, 30, 28, 25, .1f};
        b.tube(p, r, 5, 24, CHROME);
        const V3 q[5] = {{0, 0, -5}, {0, 0, -9}, {0, 0, -11.5f}, {0, 0, -12.5f}, {0, 0, -12.6f}}; const float s[5] = {23, 23, 21, 16, .1f};
        b.tube(q, s, 5, 24, RED);
    });
    flap = made([](Builder& b) {                                          // over it, hinged at the top, with a padlock on
        b.box({0, -33, -16}, {33, 33, 1.6f}, 1.4f, RED);
        b.box({0, -33, -17.4f}, {28.5f, 28.5f, 1.2f}, 1, ENAMEL);
        for (int s = -1; s <= 1; s += 2) b.box({s * 32.f, -33, -8}, {1.4f, 33, 8.5f}, 1.2f, RED);
        b.box({0, -65, -8}, {33, 1.4f, 8.5f}, 1.2f, RED);
        const V3 pin[4] = {{-30, 0, 0}, {-29.9f, 0, 0}, {29.9f, 0, 0}, {30, 0, 0}}; const float r[4] = {.2f, 3, 3, .2f}; b.tube(pin, r, 4, 8, CHROME);
        b.ring({0, -26, -20.5f}, 7, 2, 18, CHROME);
        b.box({0, -36, -21}, {11.5f, 9, 4}, 2.4f, 0xFF1FC6FF);
        b.disc({0, -34.5f, -25.2f}, 2.6f, INK); b.box({0, -38.5f, -25}, {1.1f, 3.2f, .5f}, .3f, INK);
    });
    auto roll_ = [](float far) { return made([far](Builder& b) {                                     // a roller lies along z, its near end at 0. It is white: the paint is a tint
        const V3 p[9] = {{0, 0, 0}, {0, 0, .3f}, {0, 0, 1.4f}, {0, 0, 5}, {0, 0, 9}, {0, 0, 13}, {0, 0, 17}, {0, 0, 21}, {0, 0, 22.4f}};
        const float r[9] = {8.4f, 10.4f, 11.8f, 12, 12, 12, 12, 11.8f, 10};
        b.tube(p, r, 9, 24, 0xFFFFFFFF);
        for (int j = 0; j < 9; j++) for (int k = 0; k < 24; k++) {        // the pile lies in wet strands along it, so you see it turn
            Vert& q = b.m.v[j * 24 + k];
            const float d = rnd(k * 7 + 3) * .7f + rnd(j * 31 + k) * .3f, w = (1 + (d - .5f) * .085f) * (1 - (1 - far) * q.p.z / 22);
            q.p.x *= w; q.p.y *= w;
            const u32 l = 196 + (u32)(59 * d);
            q.c = 0xFF000000 | l << 16 | l << 8 | l;
        }
    }); };
    nap = roll_(1); napIn = roll_(.84f);                                  // in the pump room the camera makes it smaller further back; the tank is drawn, so there it has to be built in
    hub = made([](Builder& b) {                                           // the cap in its near end; it turns along
        const V3 p[4] = {{0, 0, 1}, {0, 0, -.7f}, {0, 0, -1.4f}, {0, 0, -1.5f}}; const float r[4] = {8.7f, 8.7f, 7.8f, .1f};
        b.tube(p, r, 4, 20, ENAMEL);
        for (int k = 0; k < 3; k++) { const float a = k * 2.0944f; b.ball({std::cos(a) * 5, std::sin(a) * 5, -1.2f}, {0, 0, -1}, 1.7f, .5f, RED); }
    });
    wire = made([](Builder& b) {                                          // one bent rod: out of the axle, up past the nap, back over it, into the grip
        const V3 p[10] = {{0, 0, 1}, {0, 0, -4}, {-1.4f, 1.6f, -5.4f}, {-6, 8, -5.6f}, {-9, 13.6f, -5.2f}, {-9, 16.6f, -3}, {-6, 18.4f, 3}, {-1.4f, 19.6f, 9}, {0, 22, 11}, {0, 28, 11}};
        const float r[10] = {1.8f, 1.8f, 1.8f, 1.8f, 1.8f, 1.8f, 1.8f, 1.8f, 1.8f, 1.8f};
        b.tube(p, r, 10, 8, CHROME);
        const V3 n[2] = {{0, 0, -1.4f}, {0, 0, -3.4f}}; const float q[2] = {3, 2.6f}; b.tube(n, q, 2, 8, DARK);
        const V3 g[8] = {{0, 25.6f, 11}, {0, 25.8f, 11}, {0, 27, 11}, {0, 31, 11}, {0, 36, 11}, {0, 40, 11}, {0, 41, 11}, {0, 41.2f, 11}}; const float h[8] = {.4f, 3.4f, 4, 3.3f, 3.6f, 4, 3.6f, .4f};
        b.tube(g, h, 8, 12, RED);
        const V3 e[2] = {{0, 28.6f, 11}, {0, 30, 11}}; const float f[2] = {4.1f, 3.9f}; b.tube(e, f, 2, 12, ENAMEL);
    });
    knob = made([](Builder& b) {                                          // a joint of the pole: a ball with a screw in it
        b.ball({0, 0, 0}, {0, 0, -1}, 8, 1, RED);
        const V3 p[4] = {{0, 0, -6.8f}, {0, 0, -8.6f}, {0, 0, -9.2f}, {0, 0, -9.3f}}; const float r[4] = {3.6f, 3.6f, 3, .1f}; b.tube(p, r, 4, 12, ENAMEL);
        b.box({0, 0, -9.4f}, {2.4f, .55f, .3f}, .2f, DARK);
    });
    pan = made([](Builder& b) {                                           // the tray, flat on the floor (its underside at 0): enamel on red, ribs to wipe it off on at the shallow end
        b.box({0, 4.6f, 0}, {47, 4.6f, 20.4f}, 1.4f, RED);
        b.box({0, 8.9f, 0}, {45, .5f, 18.4f}, .4f, 0xFF9C9478);
        for (int k = -1; k <= 1; k += 2) { b.box({0, 9.4f, k * 19.8f}, {48, 1.7f, 1.6f}, 1.2f, ENAMEL); b.box({k * 46.6f, 9.4f, 0}, {1.6f, 1.7f, 20.8f}, 1.2f, ENAMEL); }
        for (int k = 0; k < 6; k++) b.box({16.f + k * 4.8f, 9.7f, 0}, {.9f, .7f, 16.6f}, .6f, 0xFFC4BEA6);
    });
    pool = made([](Builder& b) { b.box({1, 0, 0}, {1, .5f, 17.6f}, .3f, 0xFFFFFFFF); });
    armband = made([](Builder& b) { b.ring({0, 0, 0}, 9, 4.4f, 22, PINK); b.box({0, 13, 0}, {1.6f, 1.6f, 1.6f}, .8f, ENAMEL); });
    goggles = made([](Builder& b) { for (int s = -1; s <= 1; s += 2) { b.ring({s * 7.5f, 0, 0}, 5.6f, 1.6f, 16, ENAMEL); b.disc({s * 7.5f, 0, -.2f}, 5.4f, 0xFF6A3018); } b.box({0, 0, 0}, {2, 1, 1}, .6f, ENAMEL); });
    brick = made([](Builder& b) { b.box({0, 0, 0}, {15, 8, 7}, 2, 0xFF6A5E58); b.box({0, 0, -6.8f}, {9, 3.4f, 1}, .6f, 0xFF4A403C); });
    crate = made([](Builder& b) {
        b.box({0, 0, -22}, {46, 21, 1.6f}, 1.2f, ENAMEL); b.box({0, 0, 22}, {46, 21, 1.6f}, 1.2f, GROOVE);
        for (int s = -1; s <= 1; s += 2) b.box({s * 45.f, 0, 0}, {1.6f, 21, 22}, 1.2f, ENAMEL);
        b.box({0, 20, -23}, {48, 3, 2.6f}, 1.4f, ROPE); for (int s = -1; s <= 1; s += 2) b.box({s * 46.f, 20, 0}, {2.4f, 3, 24}, 1.4f, ROPE);
    });
    pushed = lettered("PUSH", FONT_NUMBER, 34, gfx::WHITE);
    lostSign = made([](Builder& b) { b.box({0, 0, 0}, {22, 9.5f, .7f}, .6f, ENAMEL); });
    lostA = lettered("LOST", FONT_SMALL, 38, INK); lostB = lettered("PROPERTY", FONT_SMALL, 38, INK);
    flop = made([](Builder& b) { b.box({0, 0, 0}, {15, 6, 2}, 1.9f, 0xFFD25C8C); for (int s = -1; s <= 1; s += 2) { const V3 p[3] = {{8, 0, -2}, {2, s * 3.f, -5}, {-4, s * 5.4f, -2}}; const float r[3] = {1, 1.2f, 1}; b.tube(p, r, 3, 6, ENAMEL); } });
    locker = made([](Builder& b) { b.ring({-7, 0, 0}, 6, 1.6f, 18, PINK); const V3 p[4] = {{1, 0, 0}, {1.1f, 0, 0}, {14, 0, 0}, {14.1f, 0, 0}}; const float r[4] = {.2f, 1.4f, 1.4f, .2f}; b.tube(p, r, 4, 7, CHROME); b.box({12, -2.4f, 0}, {1.6f, 2, .8f}, .4f, CHROME); b.disc({2, 0, -1}, 3.4f, CHROME); });
    cap = made([](Builder& b) {
        const V3 p[6] = {{0, -8, 0}, {0, -7.9f, 0}, {0, -3, 0}, {0, 3, 0}, {0, 6.4f, 0}, {0, 8, 0}};
        const float r[6] = {11, 12.6f, 12.2f, 9.4f, 5.4f, .4f};
        b.tube(p, r, 6, 16, 0xFFEC96BE); b.box({0, 0, -11}, {1.6f, 7, 1.4f}, .8f, ENAMEL);
    });
    snorkel = made([](Builder& b) {
        const V3 p[6] = {{-15, 5, 0}, {-10, 5, 0}, {6, 5, 0}, {11, 3, 0}, {13, -1, 0}, {11, -6, 0}};
        const float r[6] = {2.2f, 2.2f, 2.2f, 2.3f, 2.3f, 2.2f};
        b.tube(p, r, 6, 8, ENAMEL); b.box({9, -7, 0}, {3.4f, 1.8f, 2}, .8f, 0xFF4E423C); const V3 e[2] = {{-16, 5, 0}, {-11, 5, 0}}; const float q[2] = {2.7f, 2.7f}; b.tube(e, q, 2, 8, PINK);
    });
    bottle = made([](Builder& b) {
        const V3 p[7] = {{-14, 0, 0}, {-13.6f, 0, 0}, {6, 0, 0}, {10, 0, 0}, {11, 0, 0}, {14.8f, 0, 0}, {15, 0, 0}};
        const float r[7] = {.4f, 5.4f, 5.6f, 3.2f, 3, 3, .3f};
        b.tube(p, r, 7, 12, 0xFFE0D2C8); const V3 l[2] = {{-7, 0, 0}, {3, 0, 0}}; const float q[2] = {5.9f, 5.9f}; b.tube(l, q, 2, 12, 0xFFD25C8C); b.box({13, 0, 0}, {2, 3.2f, 3.2f}, 1, 0xFF4E423C);
    });
    towel = made([](Builder& b) {
        const V3 p[4] = {{-15, 0, 0}, {-14.8f, 0, 0}, {14.8f, 0, 0}, {15, 0, 0}};
        const float r[4] = {.4f, 6.8f, 6.8f, .4f};
        b.tube(p, r, 4, 12, 0xFF9C8AC0); for (int k = 0; k < 2; k++) { const V3 l[2] = {{-9 + k * 4.f, 0, 0}, {-7 + k * 4.f, 0, 0}}; const float q[2] = {7.1f, 7.1f}; b.tube(l, q, 2, 12, ENAMEL); }
    });
    cover = made([](Builder& b) { b.box({0, 0, 24}, {48, 2.2f, 25}, 1.6f, ENAMEL); b.box({0, 0, -1}, {14, 1.6f, 2.4f}, 1.2f, ROPE); });      // hinged along its back
    leaf = made([](Builder& b) { b.box({0, 0, 24}, {14.9f, 2.2f, 25}, 1.6f, ENAMEL); b.box({0, 2.3f, 24}, {9.5f, .6f, 18}, .5f, 0xFFDCE2D8); b.box({0, 0, -1}, {6, 1.6f, 2.4f}, 1.2f, ROPE); });      // a third of the lid, hinged along its back
    clasp = made([](Builder& b) { b.box({0, 0, 0}, {5.2f, 3.6f, 1.4f}, 1, 0xFFFFFFFF); });
    slab = made([](Builder& b) {
        b.box({0, 0, 3}, {18, 108, 1}, .5f, 0xFF5A4A1A);
        for (int k = 0; k < 9; k++) b.box({0, -96.f + k * 24, 1.8f}, {17.5f, .5f, .4f}, .2f, 0xFF7A6630);
        b.box({-16.5f, 0, -1}, {2.4f, 109, 4}, 1.2f, ENAMEL);
    });
    valve = made([](Builder& b) { b.ring({0, 0, 0}, 12.4f, 2.4f, 24, RED); for (int k = 0; k < 3; k++) { const float a = k * (float)M_PI / 3, x = std::cos(a) * 12.4f, y = std::sin(a) * 12.4f; const V3 p[3] = {{-x, -y, 0}, {0, 0, 1}, {x, y, 0}}; const float r[3] = {1.5f, 1.7f, 1.5f}; b.tube(p, r, 3, 6, RED); } b.ball({0, 0, -1}, {0, 0, -1}, 3.6f, .8f, ENAMEL); });
}
void ringOn(const V3* p, int n, float u, float r) {                       // a collar where a limb is at u
    const V3 d = norm(along(p, n, u + .01f) - along(p, n, u - .01f));
    put(collar, along(p, n, u), std::atan2(-d.x, d.y), 0, r, .3f);
}
void cuffOn(const Mesh& m, const V3* p, int n, float u) { const V3 d = norm(along(p, n, u + .01f) - along(p, n, u - .01f)); put(m, along(p, n, u), std::atan2(-d.x, d.y), 0, 1, .55f); }
void capOn(const V3* p, int n, float size) { const V3 d = norm(along(p, n, .985f) - along(p, n, .93f)); put(spout, along(p, n, .985f), std::atan2(d.x, -d.y), 0, size, .3f); }      // it points where the tube points
// The thickness of a ribbed hose, with something going up it.
float ribs(float u, int n) { const float s = part(u * n); return s < .12f || s > .88f ? -1.5f : 0; }

// A lane rope: floats threaded on a cable.
void floats(const V3* p, int n, int floats, float r) {
    static const float shape[5] = {.26f, .84f, 1, .84f, .26f};
    const int rings = floats * 5;
    limb(p, n, rings, 7, [&](float u) { return r * shape[std::clamp((int)(u * (rings - 1) + .5f), 0, rings - 1) % 5]; },
        [&](float u) { const int j = std::clamp((int)(u * (rings - 1) + .5f), 0, rings - 1); return j % 5 == 0 || j % 5 == 4 ? DARK : (j / 5) % 5 < 2 ? ROPE : ENAMEL; }, .35f);
}
const Mesh& model(int k) { return k == 0 ? brick : k == 1 ? flop : k == 2 ? goggles : k == 3 ? locker : k == 5 ? cap : k == 6 ? snorkel : k == 7 ? bottle : k == 8 ? towel : armband; }

C3D_Mtx held(V3 at, float lean, float size, float ax, float ay) {      // its axle goes straight back, so the cap stays round; ax, ay: how far to the side that is seen to lead, as in the tank behind it
    C3D_Mtx w, a;
    Mtx_Identity(&w);
    Mtx_Translate(&w, at.x, at.y, at.z, true);
    Mtx_Identity(&a);
    a.r[0].z = ax; a.r[1].z = ay;
    Mtx_Multiply(&w, &w, &a);
    Mtx_RotateZ(&w, lean, true);
    Mtx_Scale(&w, size, size, size);
    return w;
}
V3 through(const C3D_Mtx& m, V3 p) { auto f = [&](int k) { return m.r[k].x * p.x + m.r[k].y * p.y + m.r[k].z * p.z + m.r[k].w; }; return {f(0), f(1), f(2)}; }
void inked(const Mesh& m, const C3D_Mtx& w, u32 ink, float shine, bool shadow, float lit) {
    if (shadow) {
        C3D_Mtx f, g;
        Mtx_Identity(&f);
        Mtx_Translate(&f, cast.x, cast.y, cast.z, true); Mtx_Scale(&f, cast.k, cast.k, .001f);
        Mtx_Multiply(&g, &f, &w);
        Look l;
        l.shade();
        scene::draw(m, g, l);
    }
    Look l;
    for (int k = 0; k < 3; k++) l.tint[k] = (ink >> (8 * k) & 255) / 255.f;
    l.shine = shine; l.rim = .22f * lit; l.lit = lit;
    scene::draw(m, w, l);
}
// The pole: two tubes that slide into each other, bent at the elbow. Folded, they keep their length, and the elbow has to go somewhere.
void pole(V3 from, V3 to, float side, float fold, float size) {
    const V3 d = to - from;
    const float D = std::max(1.f, len(d)), L = std::max(D * .505f, mixf(std::max(D * .575f, 44.f * size), 92 * size, fold)), out = std::sqrt(std::max(0.f, L * L - D * D / 4)) * side;
    const V3 n = norm(V3{-d.y, d.x, 0}), elbow = (from + to) * .5f + n * -out;
    auto thick = [&](float u) { return size * (u < .59f ? 5.6f : 4.3f); };
    auto ink = [](float) { return ENAMEL; };
    const V3 a[2] = {from, elbow}, b[2] = {elbow, to};
    limb(a, 2, 26, 8, thick, ink, .5f);
    limb(b, 2, 26, 8, thick, ink, .5f);
    ringOn(a, 2, .57f, 5.4f * size); ringOn(b, 2, .57f, 5.4f * size);      // where one tube slides into the other
    put(knob, elbow + V3{0, 0, -1}, side * .6f, 0, size * 1.08f, .5f);
    put(knob, to + V3{0, 0, -1}, side * 1.4f, 0, size * .82f, .5f);
}
void brushed(const Mesh& roll, V3 at, V3 from, float lean, float turned, u32 ink, float side, float fold, float size, bool shadow, float ax, float ay, float across) {
    C3D_Mtx w = held(at, lean, size, ax * (1 - across), ay * (1 - across));
    if (across > .001f) { Mtx_RotateY(&w, across * (float)M_PI / 2, true); Mtx_Translate(&w, 0, 0, -11 * across, true); }
    pole(from, through(w, GRIP), side, fold, size);
    C3D_Mtx r = w;
    Mtx_RotateZ(&r, turned, true);
    inked(roll, r, ink, .25f, shadow);
    inked(hub, r, 0xFFFFFFFF, .5f, false);
    inked(wire, w, 0xFFFFFFFF, .7f, shadow);
}
void bell(const V3* p, int n, float size, float frost, float heat) {
    const V3 d = norm(along(p, n, .985f) - along(p, n, .92f)), at = along(p, n, .985f);
    C3D_Mtx w;
    Mtx_Identity(&w);
    Mtx_Translate(&w, at.x, at.y, at.z, true);
    Mtx_RotateZ(&w, std::atan2(d.x, -d.y), true);
    Mtx_RotateX(&w, -.25f, true);
    Mtx_Scale(&w, size, size, size);
    inked(horn, w, blend(blend(0xFF4274C4, 0xFF2A3CF0, heat * .7f), 0xFFFFF8E8, frost * .85f), .6f, false);
}
void hand(const V3* p, int n, float size, u32 ink, u32 dye, u32 shaft, float far) {
    limb(p, n, 44, 7, [&](float u) { return size * (u < .74f ? 3.4f - 1.2f * u : u < .79f ? mixf(2.5f, 7.6f, (u - .74f) * 20) : std::max(.25f, 7.6f * (1 - (u - .79f) / .21f))); }, [&](float u) { return u > .56f && u < .66f ? ink == ENAMEL ? RED : ENAMEL : blend(ink, u > .74f ? dye : shaft, std::clamp((u - 1 + far * 1.1f) * 10, 0.f, 1.f)); }, .5f);
}
}
