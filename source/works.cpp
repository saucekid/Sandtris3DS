#include "works.h"
#include "signs.h"
#include "shape.h"
#include <cstring>

// The room was painted by tools/preview.py (pump_room) through a lens we can copy: 320 pixels long, looking level at
// line 100 of the picture, 7.7 room units from the back wall. Here one unit is a pixel on that wall. So whatever is
// placed in this space stands on the painted floor and hangs on the painted wall.
using namespace scene;
namespace {
constexpr float LENS = 320, EYE = 100, WALL = 320, FLOOR = -120.5f, SIDE = 153.8f, SEAM = 220.5f;     // SEAM: where floor meets wall, on screen
constexpr float BLOCK = 299, FEET = 293, PIPE = 302, VALVE = 132;     // depths; VALVE is a height on screen, beside a Mii's hip
constexpr u32 ENAMEL = 0xFFECF2EA, RED = 0xFF3442F0, DEEP = 0xFF2A24B0, INK = 0xFF342606, STEEL = 0xFFB4A890;
constexpr float LX = .34f, LY = -.26f;                               // how far a shadow moves for each unit of depth
V3 at(float px, float py, float z) { return {(px - 160) * z / LENS, (EYE - py) * z / LENS, z}; }     // what is seen at this pixel
template <class F> Mesh made(F f) {
    std::vector<Vert> v(5000);
    std::vector<u16> i(20000);
    Builder b;
    b.m = {v.data(), i.data(), 0, 0};
    f(b);
    v.resize(b.v); i.resize(b.i);
    return keep(v, i);
}
Mesh floorPatch(float x0, float x1, float z0, float z1) {             // the shadow of something standing between these, run back to the wall
    return made([=](Builder& b) {
        const V3 p[5] = {{x0, 0, z0}, {x1, 0, z0}, {x1 + LX * (WALL - z0), 0, WALL}, {x0 + LX * (WALL - z1), 0, WALL}, {x0, 0, z1}};
        for (const V3& q : p) b.m.v[b.v++] = {q, {0, 1, 0}, .5f, .5f, ~0u};
        for (int e : {0, 1, 2, 0, 2, 3, 0, 3, 4}) b.m.i[b.i++] = (u16)e;
    });
}
void collar(Builder& b, V3 c, float r) {
    const V3 p[8] = {c + V3{0, 6, 0}, c + V3{0, 6, 0}, c + V3{0, 4.6f, 0}, c + V3{0, 1, 0}, c + V3{0, -1, 0}, c + V3{0, -4.6f, 0}, c + V3{0, -6, 0}, c + V3{0, -6, 0}};
    const float q[8] = {r - 3, r - .8f, r, r - .3f, r - .3f, r, r - .8f, r - 3};
    b.tube(p, q, 8, 16, RED);
    for (int k = 0; k < 3; k++) { const float a = -.8f + k * .8f; b.ball(c + V3{std::sin(a) * r, 0, -std::cos(a) * r}, {std::sin(a), 0, -std::cos(a)}, 1.5f, .8f, ENAMEL); }
}
}

bool Works::init() {
    if (!gfx::load(room, "romfs:/pump.t3x") || !gfx::load(ripple, "romfs:/ripple.t3x") || !C3D_TexInit(&blank, 8, 8, GPU_L8)) return false;
    std::memset(blank.data, 0xFF, blank.size);
    C3D_TexFlush(&blank);
    C3D_TexSetWrap(&ripple.tex, GPU_REPEAT, GPU_REPEAT);
    // the painting, put back onto the wall, the floor and the two sides it was made from
    shell = made([this](Builder& b) {
        const Tex3DS_SubTexture& t = *room.sub;
        auto patch = [&](auto where, int n) {
            const int base = b.v;
            for (int k = 0; k <= n; k++) for (int e = 0; e < 2; e++) {
                const V3 p = where((float)e, k / (float)n);
                const float x = std::clamp(160 + p.x * LENS / p.z, .5f, 319.5f) / 320, y = std::clamp(EYE - p.y * LENS / p.z, .5f, 239.5f) / 240;
                b.m.v[b.v++] = {p, {0, 0, -1}, t.left + (t.right - t.left) * x, t.top + (t.bottom - t.top) * y, ~0u};
            }
            for (int k = 0; k < n; k++) for (int e : {0, 1, 2, 1, 3, 2}) b.m.i[b.i++] = (u16)(base + k * 2 + e);
        };
        // the last row of each lies outside the picture and repeats its edge, for when the view drifts
        patch([](float e, float k) { return V3{(e * 2 - 1) * SIDE, k == 0 ? FLOOR : k < .7f ? EYE - .5f : EYE + 16, WALL}; }, 2);
        patch([](float e, float k) { return V3{(e * 2 - 1) * SIDE, FLOOR, k == 1 ? 258 : WALL - k * 10 / 9 * 44.4f}; }, 10);
        for (float s : {-1.f, 1.f}) patch([s](float e, float k) { const float z = k == 1 ? 290 : WALL - k * 4 / 3 * 12.2f; return V3{s * SIDE, e ? (EYE - .5f) * z / LENS : FLOOR, z}; }, 4);
    });
    pipes = made([](Builder& b) {
        constexpr float S = PIPE / LENS;
        V3 p[16];
        float r[16];
        V3 end = at(27, 0, PIPE);
        end.y = FLOOR;
        const V3 big[3] = {at(27, -16, PIPE), at(27, 110, PIPE), end};
        for (float& q : r) q = 9.5f * S;
        b.tube(big, r, 3, 16, ENAMEL);
        // the small one comes down beside it and joins it above the valve
        int n = 0;
        p[n++] = at(48, -16, PIPE); p[n++] = at(48, 40, PIPE); p[n++] = at(48, 76, PIPE);
        for (int k = 1; k <= 7; k++) { const float a = k / 7.f * (float)M_PI / 2; p[n++] = at(48 - 12 * (1 - std::cos(a)), 76 + 12 * std::sin(a), PIPE); }
        p[n++] = at(29, 88, PIPE);
        for (float& q : r) q = 4.6f * S;
        b.tube(p, r, n, 12, ENAMEL);
        collar(b, at(27, 88, PIPE), 12.6f * S);
        collar(b, at(27, 178, PIPE), 12.6f * S);
        collar(b, at(48, 36, PIPE), 7.6f * S);
        collar(b, end + V3{0, 5.6f, 0}, 15.4f * S);                   // bolted to the floor
        const V3 v = at(27, VALVE, PIPE);
        b.ball(v, {0, 0, -1}, 10.8f, 1, RED);                          // the valve's body
        const V3 stem[2] = {v + V3{0, 0, -9}, v + V3{0, 0, -19}};
        const float s[2] = {2.2f, 2.2f};
        b.tube(stem, s, 2, 8, STEEL);
    });
    valveM = made([](Builder& b) {
        b.ring({0, 0, 0}, 12.4f, 2.4f, 24, RED);
        for (int k = 0; k < 3; k++) { const float a = k * (float)M_PI / 3, x = std::cos(a) * 12.4f, y = std::sin(a) * 12.4f; const V3 p[3] = {{-x, -y, 0}, {0, 0, 1}, {x, y, 0}}; const float r[3] = {1.5f, 1.7f, 1.5f}; b.tube(p, r, 3, 6, RED); }
        b.ball({0, 0, -1}, {0, 0, -1}, 3.6f, .8f, ENAMEL);
    });
    for (int who = 0; who < 2; who++) block[who] = made([who](Builder& b) {      // its top is at 0
        const u32 stripe = who ? 0xFFE06A2C : 0xFF141ED2;
        const float down = FLOOR - at(0, 165.5f, FEET).y;             // to the floor
        b.box({0, (down - 6) / 2, 0}, {25, (-down - 6) / 2, 16}, 2.4f, ENAMEL);
        b.box({0, -31, 0}, {25.9f, 5.4f, 16.9f}, .6f, stripe);
        b.box({0, -4.4f, 0}, {28, 4.4f, 18.5f}, 2.4f, RED, .12f);
        for (int k = 0; k < 3; k++) b.box({0, .1f + (k - 1) * .84f, (k - 1) * 7.f}, {22, .7f, 1}, .5f, DEEP);
    });
    for (int who = 0; who < 2; who++) plate[who] = made([who](Builder& b) {
        b.box({0, 0, 0}, {23.6f, 8.6f, 1.2f}, 1.1f, ENAMEL);
        b.box({0, 0, -.7f}, {22.2f, 7.2f, 1}, .5f, who ? 0xFFE06A2C : 0xFF141ED2);
        for (int s = -1; s <= 1; s += 2) b.ball({s * 20.f, 0, -1.7f}, {0, 0, 1}, 1.1f, .5f, STEEL);
    });
    word = lettered("READY", FONT_NUMBER, 35, gfx::WHITE);
    face = made([](Builder& b) {
        const V3 p[4] = {{0, 0, 10}, {0, 0, 9}, {0, 0, 1}, {0, 0, 0}};
        const float r[4] = {20, 27, 27, 25};
        b.tube(p, r, 4, 24, STEEL);
        b.ring({0, 0, -.5f}, 25.6f, 2.7f, 32, ENAMEL);
        b.disc({0, 0, -.6f}, 24, 0xFFF4FCFC);
        static const u32 four[4] = {0xFF5AD63C, 0xFFFF6D3D, 0xFF1FC6FF, 0xFF3442F0};
        for (int k = 0; k < 12; k++) {
            const float a = k * (float)M_PI / 6, s = std::sin(a), c = std::cos(a), w = k % 3 ? 1.f : 2.3f, r0 = k % 3 ? 17.5f : 14.5f, r1 = 20.5f;
            const u16 q = (u16)b.v;
            for (auto [x, y] : {std::pair{-w, r0}, std::pair{w, r0}, std::pair{w, r1}, std::pair{-w, r1}}) b.m.v[b.v++] = {{x * c + y * s, -x * s + y * c, -1.2f}, {0, 0, -1}, .5f, .5f, k % 3 ? INK : four[k / 3]};
            for (int e : {0, 1, 2, 0, 2, 3}) b.m.i[b.i++] = q + e;
        }
    });
    hand = made([](Builder& b) {
        const V3 p[4] = {{0, -5, 0}, {0, -4, 0}, {0, 16, 0}, {0, 19, 0}};
        const float r[4] = {.5f, 1.7f, 1.3f, .3f};
        b.tube(p, r, 4, 6, INK);
        b.ball({0, 0, 0}, {0, 0, -1}, 3.8f, .7f, INK);
    });
    underBlock = floorPatch(-25, 25, BLOCK - 16, BLOCK + 16);
    underPipe = floorPatch(-14, 14, PIPE - 4, PIPE + 8);
    spot = made([](Builder& b) { b.disc({0, 0, 0}, 1, ~0u); });
    place(1, 82);
    return shell.v && pipes.v && valveM.v && block[0].v && block[1].v && face.v && hand.v;
}

const C3D_Mtx& Works::shadow() {                  // onto the wall, along the light
    static C3D_Mtx m;
    static bool have = false;
    if (!have) {
        have = true;
        Mtx_Zeros(&m);
        m.r[0] = FVec4_New(1, 0, -LX, LX * WALL);
        m.r[1] = FVec4_New(0, 1, -LY, LY * WALL);
        m.r[2] = FVec4_New(0, 0, 0, WALL - .4f);
        m.r[3] = FVec4_New(0, 0, 0, 1);
    }
    return m;
}
void Works::shading(bool on) { on ? C3D_SetScissor(GPU_SCISSOR_NORMAL, 240 - (int)SEAM, 0, 240, 320) : C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0); }   // a wall's shadow stops at the floor

void Works::view(float t) const {
    C3D_Mtx v, one;
    Mtx_Identity(&v);
    // standing still, but not like a tripod: the wall stays put, whatever is in front of it moves against it, floor and all
    camera(v, 2 * std::atan(120 / LENS), 320 / 240.f, 150, 340, 9 * std::sin(t * .37f) + 3 * std::sin(t * .83f), WALL, (120 - EYE) / 120);
    band(true);
    Mtx_Identity(&one);
    const float a[4] = {1, 1, 0, 0}, px = 1 / 128.f;
    const float w[4] = {4, 2, std::floor(t * 6) * px, std::floor(5 * std::sin(t * .4f)) * px};
    tiles(shell, one, &blank, &room.tex, &ripple.tex, a, w, 1, 1, .05f);
}

V3 Works::stand(int k) const { return at(blocks[k], 165.5f, FEET) + V3{k ? 0 : -9.5f * slid, 0, 0}; }
V3 Works::rim(float a, float out, float near_) {      // leaning as it is drawn in `all`
    const float r = 12.4f + out, x = r * std::cos(a), y0 = r * std::sin(a), y = y0 * std::cos(.12f) + near_ * std::sin(.12f), z = y0 * std::sin(.12f) - near_ * std::cos(.12f);
    return at(27, VALVE, PIPE) + V3{0, 0, -19} + V3{x * std::cos(.16f) + z * std::sin(.16f), y, z * std::cos(.16f) - x * std::sin(.16f)};
}
void Works::place(int n, float px0, float px1) { nblocks = n; blocks[0] = px0; blocks[1] = px1; }

void Works::all(float valve, float clockAt, float shake, const C3D_Mtx* onto) const {
    auto put = [&](const Mesh& mesh, C3D_Mtx m, float shine, float rim) {
        if (onto) { C3D_Mtx t; Mtx_Multiply(&t, onto, &m); m = t; }
        Look l;
        l.shine = shine; l.rim = rim;
        if (onto) l.shade();
        scene::draw(mesh, m, l);
    };
    auto dark = [&](const Mesh& mesh, V3 where, float sx, float sz, float turn) {
        C3D_Mtx m;
        Mtx_Identity(&m);
        Mtx_Translate(&m, where.x, where.y, where.z, true);
        if (turn) Mtx_RotateX(&m, turn, true);
        Mtx_Scale(&m, sx, turn ? sz : 1, turn ? 1 : sz);
        Look l;
        l.shade();
        scene::draw(mesh, m, l);
    };
    C3D_Mtx m;
    if (onto) {                                   // on the floor
        for (int k = 0; k < nblocks; k++) dark(underBlock, {stand(k).x, FLOOR + .3f, 0}, 1, 1, 0);
        if (plumbing || fallen < .98f) dark(underPipe, {at(27, 0, PIPE).x, FLOOR + .3f, 0}, 1, 1, 0);
        shading(true);
    }
    for (int k = 0; k < nblocks; k++) {
        const V3 top = stand(k);
        Mtx_Identity(&m);
        Mtx_Translate(&m, top.x, top.y - .5f, BLOCK, true);
        put(block[k], m, .10f, .2f);
        if (const float s = show[k].x; s > .02f) {                      // spins out of the band, and back into it
            C3D_Mtx p = m;
            Mtx_Translate(&p, 0, -26, -19.5f, true);
            Mtx_RotateX(&p, (1 - s) * 3 * (float)M_PI, true);
            Mtx_Scale(&p, .8f + .2f * s, s, 1);
            put(plate[k], p, .3f, .2f);
            if (!onto) {
                Mtx_Translate(&p, 0, 0, -2, true);
                Look l;
                l.tex = gfx::letters(); l.flat = true; l.lit = l.rim = 0;
                scene::draw(word, p, l);
            }
        }
        if (!onto) dark(spot, {top.x + 2, top.y + .9f, FEET - 1}, 14, 8, (float)M_PI / 2);
    }
    if (plumbing || (onto && fallen < .98f)) {
        Mtx_Identity(&m);
        if (!plumbing) { C3D_Mtx s; Mtx_Multiply(&s, onto, &m); Look l; l.shade(); l.tint[3] *= 1 - std::clamp(fallen, 0.f, 1.f); scene::draw(pipes, s, l); }
        Mtx_Translate(&m, shake * .4f, 0, 0, true);
        if (plumbing) put(pipes, m, .55f, .3f);
        const V3 v = at(27, VALVE, PIPE);
        Mtx_Translate(&m, v.x, v.y, v.z - 19, true);
        Mtx_RotateY(&m, .16f, true);
        Mtx_RotateX(&m, .12f, true);
        Mtx_RotateZ(&m, valve, true);
        if (plumbing) put(valveM, m, .5f, .3f);
    }
    if (clock) {
        constexpr float S = 1.02f;
        const V3 c = V3{0, lifted, 0} + at(274, 50, WALL - 10.4f * S);
        Mtx_Identity(&m);
        Mtx_Translate(&m, c.x, c.y, c.z, true);
        Mtx_Scale(&m, S, S, S);
        put(face, m, .25f, .2f);
        Mtx_Translate(&m, 0, 0, -3.4f, true);
        Mtx_RotateZ(&m, -clockAt * 2 * (float)M_PI, true);
        put(hand, m, .2f, .1f);
    }
    if (onto) shading(false);
}
void Works::step() { for (int k = 0; k < 2; k++) { auto& s = show[k]; s.v = (s.v + (said[k] - s.x) * .030f) * .82f; s.x = std::max(0.f, s.x + s.v); } }
void Works::draw(float valve, float clockAt, float shake) const { all(valve, clockAt, shake, &shadow()); all(valve, clockAt, shake, nullptr); }
void Works::plinth(V3 top, float k, int who) const {
    C3D_Mtx m;
    Mtx_Identity(&m);
    Mtx_Translate(&m, top.x, top.y, top.z, true);
    Mtx_Scale(&m, k, k, k);
    Look l;
    l.shine = .1f;
    scene::draw(block[who], m, l);
    Mtx_Translate(&m, 2, 1.2f, -7, true);
    Mtx_RotateX(&m, (float)M_PI / 2, true);
    Mtx_Scale(&m, 14, 7, 1);
    Look s;
    s.shade();
    scene::draw(spot, m, s);
    Mtx_Identity(&m);                             // and where it meets the floor
    Mtx_Translate(&m, top.x + 7 * k, .015f, top.z + 6 * k, true);
    Mtx_RotateX(&m, (float)M_PI / 2, true);
    Mtx_Scale(&m, 37 * k, 27 * k, 1);
    scene::draw(spot, m, s);
}
