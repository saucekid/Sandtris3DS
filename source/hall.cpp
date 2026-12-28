#include "hall.h"
#include "pump.h"
#include "selftest.h"
#include <algorithm>
#include <cstdlib>
#include <initializer_list>

using namespace scene;
namespace {
constexpr u32 IVORY = 0xFFEEFAF6, RED = 0xFF3440D8, STEEL = 0xFFECF0E2;
constexpr float UNIT = 0.90f / 74;                               // world units to a texel of the sign
float rnd() { return std::rand() / (float)RAND_MAX * 2 - 1; }
void quad(std::vector<Vert>& v, std::vector<u16>& i, V3 a, V3 b, V3 c, V3 d, V3 n, u32 col, float u = 1, float w = 1) {
    const u16 k = (u16)v.size();
    v.push_back({a, n, 0, 0, col}); v.push_back({b, n, u, 0, col}); v.push_back({c, n, u, w, col}); v.push_back({d, n, 0, w, col});
    for (int q : {0, 1, 2, 0, 2, 3}) i.push_back(k + q);
}
void put(Mesh& m, int& v, int& i, V3 a, V3 b, V3 c, V3 d, V3 n, float u0, float v0, float u1, float v1, u32 col) {
    m.v[v] = {a, n, u0, v0, col}; m.v[v + 1] = {b, n, u1, v0, col}; m.v[v + 2] = {c, n, u1, v1, col}; m.v[v + 3] = {d, n, u0, v1, col};
    for (int q : {0, 1, 2, 0, 2, 3}) m.i[i++] = (u16)(v + q);
    v += 4;
}
// Which patch of tiles.t3x belongs to each side: first texel; floor, basin left, right, far end, poolside left, right.
constexpr int PATCH[6][2] = {{0, 0}, {25, 0}, {25, 5}, {25, 10}, {25, 15}, {25, 19}};
// The hall's cross-section: a basin 12 wide and 2 deep, poolside to 7.5, walls to 5.2 and a vault over it.
constexpr float BASIN = 6, SIDE = 7.5f, EDGE = 2, SPRING = 5.2f, RISE = 2.2f, NEAR = -3, FAR = 17, BAY = 2.6f;
// A colour with its shading painted in, paler with distance.
u32 paint(u32 rgb, float shade, float z) {
    const float h = std::clamp((z - 3) / 14, 0.f, 1.f) * .30f;
    u32 out = 0xFF000000;
    static const float haze[3] = {206, 244, 236};
    for (int k = 0; k < 3; k++) { const float c = (float)(rgb >> (16 - 8 * k) & 255) * (shade < 1 ? std::pow(shade, 1.35f - .45f * k) : shade); out |= (u32)std::clamp(c + (haze[k] - c) * h, 0.f, 255.f) << (8 * k); }
    return out;
}
V3 vault(float a, float in, float z) { return {(SIDE - in) * std::cos(a), SPRING + (RISE - in) * std::sin(a), z}; }
}

bool Hall::init() {
    if (!gfx::load(tiles, "romfs:/hall.t3x") || !gfx::load(joint, "romfs:/joint.t3x") || !gfx::load(ripple, "romfs:/ripple.t3x") || !gfx::load(sheet, "romfs:/letters.t3x") || !gfx::load(strata, "romfs:/dune.t3x") || !gfx::load(plaster, "romfs:/plaster.t3x")) return false;
    C3D_TexSetFilter(&tiles.tex, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetFilterMipmap(&joint.tex, GPU_LINEAR);
    C3D_TexSetFilter(&strata.tex, GPU_NEAREST, GPU_NEAREST);
    for (C3D_Tex* p : {&joint.tex, &ripple.tex, &strata.tex, &plaster.tex}) C3D_TexSetWrap(p, GPU_REPEAT, GPU_REPEAT);
    std::vector<Vert> v;
    std::vector<u16> i;
    auto wall = [&](int k, V3 a, V3 b, V3 c, V3 d, V3 n, float u, float w) { v.clear(); i.clear(); quad(v, i, a, b, c, d, n, ~0u, u, w); side[k] = keep(v, i); };
    constexpr float LONG = (FAR - NEAR) * 2;
    wall(0, {-BASIN, 0, NEAR}, {BASIN, 0, NEAR}, {BASIN, 0, FAR}, {-BASIN, 0, FAR}, {0, 1, 0}, 24, LONG);
    for (int k = 0; k < 2; k++) {
        const float x = k ? BASIN : -BASIN, o = k ? SIDE : -SIDE;
        wall(1 + k, {x, 0, NEAR}, {x, 0, FAR}, {x, EDGE, FAR}, {x, EDGE, NEAR}, {k ? -1.f : 1.f, 0, 0}, LONG, 4);
        wall(4 + k, {x, EDGE, NEAR}, {x, EDGE, FAR}, {o, EDGE, FAR}, {o, EDGE, NEAR}, {0, 1, 0}, LONG, 3);
    }
    wall(3, {-BASIN, 0, FAR}, {BASIN, 0, FAR}, {BASIN, EDGE, FAR}, {-BASIN, EDGE, FAR}, {0, 0, -1}, 24, 4);
    // above the basin: plaster walls, tall windows between ribs, the vault with its strip of glass
    v.clear(); i.clear();
    constexpr u32 PLASTER = 0xFBFBEE, SHADE = 0x8FC4C0, RIB = 0xFAFFF8, SKY = 0xBFE9FF, SUN = 0xFFF8DC, FRAME = 0x2C6A86;
    const V3 none = {0, 0, -1};
    auto four = [&](V3 a, V3 b, V3 c, V3 d, u32 near, u32 far) {     // a, b at the near end; c, d at the far one
        const u16 k = (u16)v.size();
        constexpr float o = .02f;                                    // the plain corner of the plaster
        v.push_back({a, none, o, o, near}); v.push_back({b, none, o, o, near}); v.push_back({c, none, o, o, far}); v.push_back({d, none, o, o, far});
        for (int q : {0, 1, 2, 0, 2, 3}) i.push_back((u16)(k + q));
    };
    // a stretch of plaster from one rib to the next, darker in the corners the ribs make
    auto sheetOf = [&](auto place, std::initializer_list<float> across, float z0, float z1, auto shade, float shift = 0) {
        const float zs[4] = {z0, z0 + .85f, z1 - .5f, z1}, near[4] = {.76f, 1, 1, .90f};
        const int n = (int)across.size();
        const u16 c = (u16)v.size();
        for (int k = 0; k < 4; k++) for (float t : across) {
            const V3 p = place(t, zs[k]);
            v.push_back({p, none, zs[k] * .4f, (shift + t * (n > 2 ? 3 : 1)) * .42f, paint(PLASTER, shade(t) * near[k], zs[k])});
        }
        for (int k = 0; k < 3; k++) for (int q = 0; q + 1 < n; q++) { const int a = c + k * n + q; for (int e : {a, a + 1, a + n + 1, a, a + n + 1, a + n}) i.push_back((u16)e); }
    };
    constexpr int ARC = 12;
    for (int bay = 0; bay < 8; bay++) {
        const float z0 = NEAR + bay * BAY, z1 = std::min(FAR, z0 + BAY);
        for (int k = 0; k < 2; k++) {
            const float s = k ? 1.f : -1.f, x = s * SIDE, dim = k ? 1.f : .86f;
            sheetOf([&](float t, float z) { return V3{x, EDGE + (SPRING - EDGE) * t, z}; }, {0, .16f, .80f, 1}, z0, z1, [&](float t) { return dim * (t < .1f ? .80f : t > .9f ? .93f : 1); });
            // an arched window, its frame a step into the room
            const float a = z0 + .62f, b = z1 - .34f, m = (a + b) / 2, r = (b - a) / 2, top = SPRING - .25f - r;
            if (b - a < 1) continue;
            for (int f = 0; f < 2; f++) {
                const float g = f ? 0 : .10f, X = x - s * (f ? .04f : .02f), y0 = EDGE + .5f - g;
                const u32 lo = f ? paint(SUN, dim, 3) : paint(FRAME, 1, m), hi = f ? paint(SKY, dim + .06f, 3) : lo;
                const u16 c = (u16)v.size();
                v.push_back({{X, top, m}, none, 0, 0, hi});
                v.push_back({{X, y0, b + g}, none, 0, 0, lo});
                for (int q = 0; q <= 8; q++) { const float t = q * (float)M_PI / 8; v.push_back({{X, top + (r + g) * std::sin(t), m + (r + g) * std::cos(t)}, none, 0, 0, hi}); }
                v.push_back({{X, y0, a - g}, none, 0, 0, lo});
                for (int q = 0; q < 11; q++) for (int e : {0, 1 + q, 1 + (q + 1) % 11}) i.push_back((u16)(c + e));
            }
            const float X = x - s * .06f;
            const u32 bar = paint(FRAME, 1.05f, m);
            four({X, EDGE + .5f, m - .035f}, {X, top + r, m - .035f}, {X, top + r, m + .035f}, {X, EDGE + .5f, m + .035f}, bar, bar);
            for (float y : {EDGE + 1.25f, top}) four({X, y - .03f, a}, {X, y + .03f, a}, {X, y + .03f, b}, {X, y - .03f, b}, bar, bar);
        }
        for (int q = 0; q < ARC; q++) {
            const float a = q * (float)M_PI / ARC, b = (q + 1) * (float)M_PI / ARC, mid = (a + b) / 2;
            const bool glass = q == ARC / 2 || q == ARC / 2 - 1;
            const float up = std::sin(mid), tone = glass ? 1.05f : .98f - .17f * up + .05f * std::cos(mid);
            if (glass) four(vault(a, 0, z0), vault(b, 0, z0), vault(b, 0, z1), vault(a, 0, z1), paint(SUN, tone, 9), paint(SKY, tone, 12));
            else sheetOf([&](float t, float z) { return vault(a + (b - a) * t, 0, z); }, {0, 1}, z0, z1, [&](float) { return tone; }, q);
            // the rib at the start of each bay: its face towards us and its underside
            const float w = .26f, d = .24f;
            four(vault(a, d, z0), vault(b, d, z0), vault(b, 0, z0), vault(a, 0, z0), paint(RIB, .98f, z0), paint(RIB, .92f, z0));
            four(vault(a, d, z0), vault(b, d, z0), vault(b, d, z0 + w), vault(a, d, z0 + w), paint(SHADE, 1.0f - .1f * up, z0), paint(SHADE, 1.12f, z0));
        }
        for (float s : {-1.f, 1.f}) {                                 // and it runs down the wall as a pillar
            const float x = s * SIDE, o = s * (SIDE - .24f), w = .26f;
            four({o, EDGE, z0}, {o, SPRING, z0}, {x, SPRING, z0}, {x, EDGE, z0}, paint(RIB, .98f, z0), paint(RIB, .92f, z0));
            four({o, EDGE, z0}, {o, SPRING, z0}, {o, SPRING, z0 + w}, {o, EDGE, z0 + w}, paint(SHADE, s < 0 ? 1.f : 1.2f, z0), paint(SHADE, 1.1f, z0));
        }
    }
    // the lip of the basin, with its red edge
    for (float s : {-1.f, 1.f}) {
        const float x = s * (BASIN - .10f), o = s * (BASIN + .22f);
        four({x, EDGE + .06f, NEAR}, {o, EDGE + .06f, NEAR}, {o, EDGE + .06f, FAR}, {x, EDGE + .06f, FAR}, paint(0xFFFFFF, 1, 0), paint(0xFFFFFF, 1, FAR));
        four({x, EDGE - .10f, NEAR}, {x, EDGE + .06f, NEAR}, {x, EDGE + .06f, FAR}, {x, EDGE - .10f, FAR}, paint(0xE5483C, s < 0 ? .85f : 1, 0), paint(0xE5483C, s < 0 ? .85f : 1, FAR));
    }
    // soft shadow where two surfaces meet
    constexpr u32 DARK = 0x463A0C, IN = DARK | 0x68000000, OUT = DARK | 0x06000000;
    for (float s : {-1.f, 1.f}) {
        const float x = s * (BASIN - .012f);
        four({x, .012f, NEAR}, {x, .012f, FAR}, {x - s * 1.1f, .012f, FAR}, {x - s * 1.1f, .012f, NEAR}, IN, OUT);
        four({x, 0, NEAR}, {x, 0, FAR}, {x, .75f, FAR}, {x, .75f, NEAR}, IN, OUT);
        four({x, EDGE - .1f, NEAR}, {x, EDGE - .1f, FAR}, {x, EDGE - .48f, FAR}, {x, EDGE - .48f, NEAR}, IN, OUT);
        const float w = s * SIDE;
        four({w, EDGE + .012f, NEAR}, {w, EDGE + .012f, FAR}, {w - s * .7f, EDGE + .012f, FAR}, {w - s * .7f, EDGE + .012f, NEAR}, IN, OUT);
    }
    four({-BASIN, .012f, FAR - .02f}, {BASIN, .012f, FAR - .02f}, {BASIN, .012f, FAR - 1.4f}, {-BASIN, .012f, FAR - 1.4f}, IN, OUT);
    four({-BASIN, 0, FAR - .02f}, {BASIN, 0, FAR - .02f}, {BASIN, .8f, FAR - .02f}, {-BASIN, .8f, FAR - .02f}, IN, OUT);
    // the far end: plaster up to the vault, and the great fan window
    auto fan = [&](V3 mid, float r, float z, u32 hub, u32 rim, float a0, float a1, int n) {
        const u16 c = (u16)v.size();
        v.push_back({mid, none, 0, 0, hub});
        for (int q = 0; q <= n; q++) { const float a = a0 + (a1 - a0) * q / n; v.push_back({{mid.x + r * std::cos(a), mid.y + r * std::sin(a), z}, none, 0, 0, rim}); }
        for (int q = 0; q < n; q++) for (int e : {0, 1 + q, 2 + q}) i.push_back((u16)(c + e));
    };
    const u32 end = paint(PLASTER, .84f, FAR);
    four({-SIDE, EDGE, FAR}, {SIDE, EDGE, FAR}, {SIDE, SPRING, FAR}, {-SIDE, SPRING, FAR}, end, end);
    for (int q = 0; q < ARC; q++) four({0, SPRING, FAR}, {0, SPRING, FAR}, vault((q + 1) * (float)M_PI / ARC, 0, FAR), vault(q * (float)M_PI / ARC, 0, FAR), end, end);
    const V3 hub = {0, 3.0f, FAR - .06f};
    constexpr float R = 3.4f;
    const u32 bar = paint(FRAME, 1, 12);
    fan({0, 3.0f, FAR - .03f}, R + .22f, FAR - .03f, bar, bar, 0, (float)M_PI, 16);
    fan(hub, R, FAR - .06f, paint(0xFFFBEA, 1.05f, 3), paint(0xA6DDFF, 1, 3), 0, (float)M_PI, 16);
    for (int q = 1; q < 7; q++) {
        const float a = q * (float)M_PI / 7, c = std::cos(a), s = std::sin(a), w = .05f;
        four({s * w + c * .9f, 3 - c * w + s * .9f, FAR - .09f}, {-s * w + c * .9f, 3 + c * w + s * .9f, FAR - .09f}, {-s * w + c * R, 3 + c * w + s * R, FAR - .09f}, {s * w + c * R, 3 - c * w + s * R, FAR - .09f}, bar, bar);
    }
    for (float r : {.9f, 2.2f}) for (int q = 0; q < 12; q++) {
        const float a = q * (float)M_PI / 12, b = (q + 1) * (float)M_PI / 12, w = .05f;
        four({(r - w) * std::cos(a), 3 + (r - w) * std::sin(a), FAR - .09f}, {(r + w) * std::cos(a), 3 + (r + w) * std::sin(a), FAR - .09f}, {(r + w) * std::cos(b), 3 + (r + w) * std::sin(b), FAR - .09f}, {(r - w) * std::cos(b), 3 + (r - w) * std::sin(b), FAR - .09f}, bar, bar);
    }
    four({-R - .3f, 2.86f, FAR - .1f}, {R + .3f, 2.86f, FAR - .1f}, {R + .3f, 3.02f, FAR - .1f}, {-R - .3f, 3.02f, FAR - .1f}, paint(0xFFFFFF, 1, 8), paint(0xFFFFFF, 1, 8));
    // the diving tower, three platforms high
    auto box = [&](V3 a, V3 b, u32 c) {                              // a: near lower left; b: far upper right. Front, sides, top, underside
        const float z = a.z;
        four({a.x, a.y, a.z}, {b.x, a.y, a.z}, {b.x, b.y, a.z}, {a.x, b.y, a.z}, paint(c, .96f, z), paint(c, 1.02f, z));
        for (float x : {a.x, b.x}) four({x, a.y, a.z}, {x, b.y, a.z}, {x, b.y, b.z}, {x, a.y, b.z}, paint(c, x == a.x ? .82f : .70f, z), paint(c, x == a.x ? .82f : .70f, z));
        four({a.x, b.y, a.z}, {b.x, b.y, a.z}, {b.x, b.y, b.z}, {a.x, b.y, b.z}, paint(c, 1.1f, z), paint(c, 1.1f, z));
        four({a.x, a.y, a.z}, {b.x, a.y, a.z}, {b.x, a.y, b.z}, {a.x, a.y, b.z}, paint(c, .6f, z), paint(c, .6f, z));
    };
    constexpr float TX = 2.7f, TZ = 14;
    constexpr u32 WHITE = 0xF4FAF4, RED_ = 0xE5483C;
    for (float x : {-.62f, .40f}) box({TX + x, 0, TZ + .5f}, {TX + x + .22f, 5.9f, TZ + .75f}, WHITE);
    for (int k = 0; k < 3; k++) {
        const float y = 2.15f + k * 1.3f, out = 1.9f - k * .25f, w = .72f - k * .06f;
        box({TX - w, y, TZ - out}, {TX + w, y + .17f, TZ + .8f}, WHITE);
        box({TX - w - .02f, y + .03f, TZ - out - .03f}, {TX + w + .02f, y + .14f, TZ - out + .02f}, RED_);
        for (float x : {-w, w - .05f}) {
            box({TX + x, y + .62f, TZ - out + .5f}, {TX + x + .05f, y + .68f, TZ + .8f}, RED_);
            for (float z : {-out + .5f, -.3f}) box({TX + x, y + .17f, TZ + z}, {TX + x + .05f, y + .66f, TZ + z + .05f}, RED_);
        }
    }
    for (float x : {-4.f, 0.f, 4.f}) quad(v, i, {x - .17f, .01f, NEAR}, {x + .17f, .01f, NEAR}, {x + .17f, .01f, 15.8f}, {x - .17f, .01f, 15.8f}, {0, 1, 0}, 0xFF785A1C, .02f, .02f);
    windows = keep(v, i);
    v.clear(); i.clear();
    for (int z = 0; z < DZ; z++) for (int x = 0; x < DX; x++) {
        v.push_back({{0, 0, 0}, {0, 1, 0}, 0, 0, ~0u});
        if (x && z) for (int e : {-DX - 1, -DX, 0, -DX - 1, 0, -1}) i.push_back((u16)(z * DX + x + e));
    }
    dune = keep(v, i);
    pile(0);
    // one lane rope: floats like fat beads, red and white in threes, hanging between its two hooks
    v.clear(); i.clear();
    for (int k = 0; k < 44; k++) {
        const float z = -1.4f + k * .42f, u = (z + 1.4f) / 18.2f, y = -.16f * std::sin(u * (float)M_PI);
        const u16 c = (u16)v.size();
        static const float pr[4] = {.055f, .13f, .13f, .055f}, pz[4] = {-.18f, -.09f, .09f, .18f};
        for (int j = 0; j < 4; j++) for (int q = 0; q < 6; q++) {
            const float a = q * 1.0472f;
            v.push_back({{pr[j] * std::cos(a), y + pr[j] * std::sin(a), z + pz[j]}, norm({std::cos(a), std::sin(a), pz[j] * 6}), 0, 0, k / 3 % 2 ? RED : IVORY});
        }
        for (int j = 0; j < 3; j++) for (int q = 0; q < 6; q++) {
            const int a = c + j * 6 + q, b = c + j * 6 + (q + 1) % 6;
            for (int e : {a, b, a + 6, b, b + 6, a + 6}) i.push_back((u16)e);
        }
    }
    rope = keep(v, i);

    static const float lift[8] = {.02f, .08f, -.05f, .04f, -.12f, 0, -.08f, .05f}, hang[8] = {-3, 2.5f, -1.5f, 3.5f, -10, 2, 4, -3};
    float total = 0;
    for (const Letter& l : kLetters) total += (l.w - 5) * UNIT;
    float x = -total / 2;
    for (int k = 0; k < 8; k++) {
        const Letter& l = kLetters[k];
        const float w = l.w * UNIT * (1 + k % 2 * .04f), h = l.h * UNIT * (1 + k % 2 * .04f);   // every other one hangs a little further back
        sign[k] = {x + (l.w - 5) * UNIT / 2 + (k == 7 ? .09f : k ? -.04f : .02f), 6, 6 - 3.80f - lift[k], w, h, 0, 0, 0, 0, hang[k] * (float)M_PI / 180};
        x += (l.w - 5) * UNIT;
    }
    knock(.008f);
    return fill.init();
}

// Every grain ever drained lies at the far end. It rises quickly at first and never quite fills the hall.
void Hall::pile(int drained) {
#ifdef SELFTEST
    if (test::value("film", 0) || test::value("pair", 0)) drained = 60000;             // the same in every shot of a film
#endif
    const float full = .26f + .74f * drained / (drained + 260000.f);
    static const float hump[5][4] = {{-1.6f, 15.2f, 3.3f, 1}, {2.9f, 14.6f, 2.5f, .74f}, {-4.9f, 15.8f, 2.2f, .62f}, {.6f, 12.4f, 2.2f, .42f}, {5.4f, 16.2f, 1.8f, .5f}};   // where, how wide, how high
    auto high = [&](float x, float z) {
        float h = 0;
        for (auto& m : hump) { const float d = std::hypot(x - m[0], (z - m[1]) * 1.1f), r = m[2] * (.45f + .75f * full); h = std::max(h, m[3] * 3.4f * full * (1 - d / r)); }      // sand stands in cones
        return h > 0 ? h + .06f * std::sin(x * 5 + z * 3) * std::min(1.f, h) : -.12f;
    };
    for (int z = 0; z < DZ; z++) for (int x = 0; x < DX; x++) {
        const float X = -BASIN + .02f + x * (2 * BASIN - .04f) / (DX - 1), Z = 8.6f + z * 8.35f / (DZ - 1), h = high(X, Z);
        const float e = .12f;
        dune.v[z * DX + x] = {{X, h, Z}, norm({high(X - e, Z) - high(X + e, Z), 2 * e, high(X, Z - e) - high(X, Z + e)}), X * .34f, h / 3.4f + .02f * std::sin(X * 2.1f), ~0u};
    }
    GSPGPU_FlushDataCache(dune.v, dune.nv * sizeof(Vert));
}

void Hall::knock(float f) { const float all = f * (rnd() < 0 ? -.6f : .6f); for (Sign& s : sign) { s.vswing += all + rnd() * f * .22f; s.vtwist += rnd() * f * 1.4f; } }

// The gyroscope is only on where the sign can be seen: it takes power.
void Hall::sense(bool on) {
    if (on == sensing) return;
    sensing = on;
    still = 0;
    if (on) HIDUSER_EnableGyroscope(); else HIDUSER_DisableGyroscope();
}
// Where down is. The accelerometer knows it but trembles, and takes a shove for a slope; the gyroscope is quick and clean but drifts. So the turn
// comes from the one and is put right by the other. A shove is what is left over, and that swings the sign as well.
void Hall::feel() {
    accelVector g;
    hidAccelRead(&g);
    angularRate r = {};
    if (sensing) hidGyroRead(&r);
    g.x += test::value("tip", 0); g.y += test::value("jolt", 0);
    g.x = -g.x;                                                           // its x points the other way from ours: tipped to the right, down is on the right
    float turn[3] = {-(float)r.x - test::value("roll", 0), (float)r.z + test::value("yaw", 0), (float)r.y + test::value("pitch", 0)};
    if (still < 20) {                                                     // what it reads at rest, which is never quite 0
        still++;
        for (int k = 0; k < 3; k++) rest[k] = turn[k];
        level[0] = g.x; level[1] = g.y;
    }
    for (int k = 0; k < 3; k++) {
        if (std::fabs(turn[k] - rest[k]) < 120) rest[k] += (turn[k] - rest[k]) * .01f;
        turn[k] -= rest[k];
        turn[k] = std::fabs(turn[k]) < 30 ? 0 : turn[k] - std::copysign(30.f, turn[k]);                   // about 2 degrees a second: a steady hand
    }
    constexpr float RAW = 2.02e-5f;                                       // of the gyroscope: radians in a frame
    const float x = std::fabs(g.x) < 20 ? 0 : g.x - std::copysign(20.f, (float)g.x), seen = std::asin(std::clamp(x / 512.f, -.90f, .90f));
    if (const float both = (seen - was) * turn[0] * RAW; std::fabs(seen - was) < .08f) agree = std::clamp(agree + both * 900, -1.f, 1.f);      // both turn the same way, or one of them counts backwards
    was = seen;
    const float before = lean, big = std::fabs(std::sqrt((float)g.x * g.x + (float)g.y * g.y + (float)g.z * g.z) - 512);
    lean = std::clamp(lean + turn[0] * RAW * agree, -1.1f, 1.1f);
    lean += (seen - lean) * (big > 140 ? .012f : .075f);                  // while it is shaken, what it says about down counts for little
    const float side = std::clamp(g.x - level[0], -500.f, 500.f), rise = std::clamp(g.y - level[1], -500.f, 500.f), dl = lean - before;
    level[0] += side * .10f; level[1] += rise * .10f;
    const float shove = big > 60 ? side : 0;
    for (int k = 0; k < 8; k++) {
        Sign& s = sign[k];
        const float own = .85f + .15f * (k * 5 % 3);
        s.vswing += (dl * .018f + std::clamp(shove * 7e-6f, -.0030f, .0030f)) * own;                      // the hooks go along at once, the letter stays behind
        s.vtip += (dl * .055f - std::clamp(shove * 1.6e-5f, -.0070f, .0070f)) * own;
        s.vtwist += std::clamp(-turn[1] * 4.4e-6f, -.0100f, .0100f) * own;
        s.vnod += std::clamp(turn[2] * 4.0e-6f, -.0090f, .0090f) * own;
        if (std::fabs(rise) > 60) s.vbob += std::clamp(rise * 1.2e-5f, -.0050f, .0050f) * own;
    }
}

void Hall::update() {
#ifdef SELFTEST
    if (scene::quarter >= 0 && scene::quarter < 3) return;                               // it moves once for every picture
#endif
    if (clock) t = (int)clock;
    t++;
    vraised = (vraised + ((menu ? 1.f : 0.f) - raised) * .0056f) * .858f;       // sets off gently and stops gently
    raised += vraised;
    up = raised * 3.2f;
    if (diving) dived = std::min(1.f, dived + .018f);
    feel();
    const float s = t / 60.f, wind = test::value("logo", 0) ? 0 : .00022f * std::sin(s * .8f) * (1.3f + std::sin(s * .31f)), down = lean / (1 + .7f * std::fabs(lean));      // the further, the less it still gives
    for (int k = 0; k < 8; k++) {
        Sign& g = sign[k];
        const float own = 1 + .13f * ((k * 3 + 1) % 4 - 1.5f), had = g.vswing;                            // each has its own weight, so the word ripples
        g.vswing += (down * .085f - g.swing) * .0050f + wind * (1 + .25f * std::sin(s * 1.7f + k));
        g.vtip += (down * .46f - g.tip) * .0105f * own - g.vswing * .05f;
        g.vtwist += -g.twist * .0065f + wind * 1.7f * std::sin(s * .53f + k * .8f);
        g.vnod += -g.nod * .0120f * own; g.vbob += -g.bob * .05f;
        g.vswing *= .990f; g.vtip *= .978f; g.vtwist *= .990f; g.vnod *= .980f; g.vbob *= .93f;
        // near the end of what the cables allow it is held back more and more, and never stopped dead
        auto held = [](float x, float& v, float from, float most) { const float over = std::fabs(x) - from; if (over > 0 && x * v > 0) v *= std::max(0.f, 1 - over / (most - from)); };
        held(g.swing, g.vswing, .040f, .078f); held(g.tip, g.vtip, .22f, .34f); held(g.twist, g.vtwist, .24f, .42f); held(g.nod, g.vnod, .15f, .30f); held(g.bob, g.vbob, .05f, .11f);
        g.swing += g.vswing; g.tip += g.vtip; g.twist += g.vtwist; g.nod += g.vnod; g.bob += g.vbob;
        // a wire runs through all of them, so the word swings as one and never comes apart
        if (k) { Sign& o = sign[k - 1]; const float gap = g.swing - o.swing, soft = std::fabs(gap) > .010f ? .22f : .07f; g.vswing -= gap * soft; o.vswing += gap * soft; const float lap = (g.tip - o.tip) * .035f; g.vtip -= lap; o.vtip += lap; }
        // the sand goes to where down is, as seen from its letter, and feels the jerk when the sign is pushed
        const Letter& l = kLetters[k];
        const float a = g.at(), u = UNIT * (1 + k % 2 * .04f), z = 4.2f + k % 2 * .17f;
        if (raised > .97f) continue;                                  // out of sight
        fill.step(k, std::sin(lean - a) * 1.25f + std::sin(g.hang) - (g.vswing - had) * 90);
        auto place = [&](int px, float py) { const float ax = px * u - g.w / 2, d = py * u; return V3{g.x + std::sin(g.swing) * g.len + std::cos(a) * ax + std::sin(a) * d, 6 + up + g.bob - std::cos(g.swing) * g.len + std::sin(a) * ax - std::cos(a) * d, z - .05f}; };
        for (int e = 0; e < l.nout; e++) if (n < MAX) if (const u8 c = fill.leak(k, e, t)) drops[n++] = {place(l.out[e].x, l.out[e].y + 9), g.vswing * g.len * .6f + rnd() * .0018f, -.004f, c, -1};
        if (n < MAX && t % 2 == 0) if (const u8 c = fill.wants(k)) {
            const V3 m = place(l.in[fill.mouth(k)].x, 0);
            drops[n++] = {{m.x + rnd() * .012f, 5.95f, m.z}, 0, -.05f - .02f * rnd(), c, (s8)(k * 2 + fill.mouth(k))};
        }
    }
    int m = 0;
    for (int k = 0; k < n; k++) {
        Drop d = drops[k];
        d.vy -= .0016f;
        d.p.x += d.vx; d.p.y += d.vy;
        if (d.into >= 0) {
            const int q = d.into >> 1, e = d.into & 1;
            const Sign& g = sign[q];
            const float ax = kLetters[q].in[e].x * UNIT * (1 + q % 2 * .04f) - g.w / 2;
            const float mx = g.x + std::sin(g.swing) * g.len + std::cos(g.at()) * ax, my = 6 + up + g.bob - std::cos(g.swing) * g.len + std::sin(g.at()) * ax;
            d.p.x += (mx - d.p.x) * .12f;                         // stays with the letter while it swings
            if (d.p.y <= my - .06f) { fill.pour(q, e, d.c); continue; }
        }
        if (d.p.y < .62f) {                                       // off the bottom of the screen at this distance
            if (nfallen < 32) fallen[nfallen++] = {(s16)(160 + d.p.x * focal / 4.2f), d.c};
            continue;
        }
        drops[m++] = d;
    }
    n = m;
}
int Hall::takeDrop(int& x, u8& c) {
    if (!nfallen) return 0;
    x = fallen[--nfallen].x; c = fallen[nfallen].c;
    return 1;
}

void Hall::build() {
    const float s = t / 60.f;
    // the sign: each letter's thickness is a stack of its own outline
    constexpr int DEEP = 5;
    backs = fresh(8 * DEEP * 4, 8 * DEEP * 6);
    faces = fresh(8 * 4, 8 * 6);
    cables = fresh(16 * 3 * 4 + 28 * 4, 16 * 3 * 6 + 28 * 6);
    flags = fresh(48 * 3, 48 * 3);
    sand = fresh(n * 4, n * 6);
    if (!backs.v || !faces.v || !cables.v || !flags.v || !sand.v) return;
    int bv = 0, bi = 0, fv = 0, fi = 0, cv = 0, ci = 0;
    auto wire = [&](V3 a, V3 b, float r) { const V3 o = norm(cross(b - a, {0, 0, 1})) * r; put(cables, cv, ci, a - o, a + o, b + o, b - o, {0, 0, -1}, 0, 0, 1, 1, STEEL); };
    const int only = test::value("letter", 0);      // one of them by itself, whole, for the trailer's models
    for (int k = 0; k < 8; k++) {
        const Sign& g = sign[k];
        const Letter& l = kLetters[k];
        const float cs = std::cos(g.swing), sn = std::sin(g.swing), ct = std::cos(g.at()), st = std::sin(g.at()), cn = std::cos(g.nod), nn = std::sin(g.nod), cy = std::cos(g.twist), sy = std::sin(g.twist);
        const float deep = k % 2 * .17f;
        const V3 hook = {g.x + sn * g.len + (only && only != k + 1 ? 99.f : 0), 6 + up + g.bob - cs * g.len, 4.2f + deep};
        const V3 R = {ct * cy, st * cy, sy}, D0 = {st, -ct, 0}, N0 = {ct * sy, st * sy, -cy}, D = D0 * cn - N0 * nn, N = N0 * cn + D0 * nn;    // right, down, towards us
        auto at = [&](float a, float d, float z) { return hook + R * a + D * d + N * z; };
        const float w = g.w / 2, h = g.h, u0 = l.x / 512.f, u1 = (l.x + l.w) / 512.f, v0 = 1 - l.y / 256.f, v1 = 1 - (l.y + l.h) / 256.f;
        for (int j = DEEP - 1; j >= 0; j--) {
            const float z = -.02f - j * .030f, tone = .52f + .5f * (1 - j / (float)DEEP);
            put(backs, bv, bi, at(-w, 0, z), at(w, 0, z), at(w, h, z), at(-w, h, z), {0, 0, -1}, u0, v0, u1, v1, C2D_Color32f(.06f * tone, .32f * tone, .44f * tone, 1));
        }
        put(faces, fv, fi, at(-w, 0, .02f), at(w, 0, .02f), at(w, h, .02f), at(-w, h, .02f), N, u0, v0, u1, v1, ~0u);
        for (const auto& c : l.hold) {                            // up from an eyelet on the letter's own edge
            const float a = c.x * UNIT - w, d = c.y * UNIT;
            if (only) { for (int j = 0; j < 3; j++) put(cables, cv, ci, {99, 0, 0}, {99, 0, 0}, {99, 0, 0}, {99, 0, 0}, {0, 0, -1}, 0, 0, 1, 1, STEEL); continue; }
            wire({g.x + a * 1.12f, 6 + up, 4.2f + deep}, at(a, d + .035f, -.02f), .013f);
            put(cables, cv, ci, at(a - .034f, d - .018f, .025f), at(a + .034f, d - .018f, .025f), at(a + .034f, d + .05f, .025f), at(a - .034f, d + .05f, .025f), {0, 0, -1}, 0, 0, 1, 1, 0xFF8C8264);
            put(cables, cv, ci, at(a - .016f, d, .028f), at(a + .016f, d, .028f), at(a + .016f, d + .032f, .028f), at(a - .016f, d + .032f, .028f), {0, 0, -1}, 0, 0, 1, 1, STEEL);
        }
    }
    // two lines of flags
    static const u32 cloth[6] = {0xFF3A4BFF, 0xFFF2FCFC, 0xFFFF6D3D, 0xFF1FC6FF, 0xFFF2FCFC, 0xFF5AD63C};
    int q = 0;
    for (int line = 0; line < (test::value("logo", 0) ? 0 : 2); line++) {
        const float z = line ? 11 : 6.2f, y = line ? 4.95f : 5.2f;
        V3 last;
        for (int k = 0; k <= 14; k++) {
            const float u = k / 14.f, sag = .42f * std::sin(u * (float)M_PI) + .05f * std::sin(s * 1.1f + u * 5 + line);
            const V3 p = {-SIDE + 2 * SIDE * u, y - sag, z + .06f * std::sin(s * .9f + u * 4)};
            if (k) wire(last, p, .014f);
            last = p;
        }
        for (int k = 0; k < 24; k++) {
            const float u = (k + .5f) / 24, sag = .42f * std::sin(u * (float)M_PI) + .05f * std::sin(s * 1.1f + u * 5 + line);
            const V3 p = {-SIDE + 2 * SIDE * u, y - sag, z + .06f * std::sin(s * .9f + u * 4)};
            const float g = std::sin(s * 2.3f - k * .6f + line) * (.7f + .3f * std::sin(s * .7f + k * .2f));
            const V3 nn = norm({.3f * g, .4f, -1});
            flags.v[q] = {p + V3{-.21f, 0, 0}, nn, 0, 0, cloth[k % 6]}; flags.i[q] = (u16)q; q++;
            flags.v[q] = {p + V3{.21f, 0, 0}, nn, 0, 0, cloth[k % 6]}; flags.i[q] = (u16)q; q++;
            flags.v[q] = {p + V3{.13f * g, -.44f + .05f * std::fabs(g), .22f * g}, nn, 0, 0, cloth[k % 6]}; flags.i[q] = (u16)q; q++;
        }
    }
    cables.nv = cv; cables.ni = ci;
    static const u32 dye[5] = {0, 0xFF3A4BFF, 0xFF1FC6FF, 0xFFFF6D3D, 0xFF5AD63C};
    int sv = 0, si = 0;
    for (int k = 0; k < n; k++) { const V3 p = only ? V3{99, 0, 0} : drops[k].p; constexpr float r = .014f; put(sand, sv, si, {p.x - r, p.y + r * 2, p.z}, {p.x + r, p.y + r * 2, p.z}, {p.x + r, p.y - r * 2, p.z}, {p.x - r, p.y - r * 2, p.z}, {0, 0, -1}, 0, 0, 1, 1, dye[drops[k].c]); }
}

void Hall::draw(int eye) {
    const bool alone = test::value("logo", 0);    // the letters on nothing, for a picture of them (tools/logo.py)
    const float s = alone ? 0 : t / 60.f, d = dived * dived * (3 - 2 * dived);
    C3D_Mtx view, one;
    // the camera drifts as if somebody were standing there
    const float r = raised;
    const V3 from = {(.26f - .16f * r) * std::sin(s * .21f), 2.55f - .95f * r + (.16f - .11f * r) * std::sin(s * .33f) - 1.3f * d * (1 - r), -.1f + (.25f - .2f * r) * std::sin(s * .17f) + 5.2f * d * (1 - r * .8f)};
    Mtx_LookAt(&view, FVec3_New(from.x, from.y, from.z), FVec3_New(from.x * .8f, 2.72f - 1.02f * r - .9f * d * (1 - r), 8 + 5 * d), FVec3_New(0, 1, 0), true);
    const float slide = gfx::eyes() > 1 ? gfx::slider() * .055f : 0;
    camera(view, 2 * std::atan(120 / focal), 400 / 240.f, .25f, 26, eye ? slide : -slide, 4.6f);
#ifdef SELFTEST
    if (lens) {
        Mtx_Identity(&one); Mtx_RotateZ(&one, lens[6], true);
        Mtx_LookAt(&view, FVec3_New(lens[0], lens[1], lens[2]), FVec3_New(lens[3], lens[4], lens[5]), FVec3_New(0, 1, 0), true);
        C3D_Mtx both; Mtx_Multiply(&both, &one, &view);
        camera(both, lens[7], 400 / 240.f, .25f, 40, 0, 4.6f);
        band(false);
        if (empty) return;
    } else
#endif
    band(false);
    if (test::value("bare", 0)) return;             // only whoever stands in it, to be cut out for the trailer
    Mtx_Identity(&one);
    // the ropes shine back faintly from the glaze: drawn upside down, then the floor over them
    static const float lane[4] = {-4.9f, -2, 2, 4.9f};
    auto ropes = [&](bool mirror) {
        for (int k = 0; k < 4; k++) {
#ifdef SELFTEST
            if (lens && (clear || k == 1 || k == 2)) continue;                    // a film needs the middle of the pool
#endif
            C3D_Mtx m;
            Mtx_Identity(&m);
            Mtx_Translate(&m, lane[k], mirror ? -.62f : .62f, k == 2 ? room * 5.7f : 0, true);        // makes room for the starting blocks
            if (mirror) Mtx_Scale(&m, 1, -1, 1);
            Mtx_RotateZ(&m, .22f * std::sin(s * .9f + k * 1.7f), true);
            Look l;
            l.rim = 0;
            scene::draw(rope, m, l);
        }
    };
    if (!alone) ropes(true);
    const float cloud = .5f + .5f * std::sin(s * .21f) * std::sin(s * .13f + 1), bright = .96f + .06f * cloud;
    for (int k = 0; k < (alone ? 0 : 6); k++) {
        const float a[4] = {1 / 128.f, -1 / 64.f, PATCH[k][0] / 128.f, 1 - PATCH[k][1] / 64.f};
        const float w[4] = {.16f, .16f, std::floor(s * 7) / 128 + .04f * std::sin(s * .6f), std::floor(s * 4) / 128};
        scene::tiles(side[k], one, &joint.tex, &tiles.tex, &ripple.tex, a, w, bright, k ? 1.f : .86f, (k == 0 ? .05f : k > 3 ? .03f : .08f) * (.6f + .5f * cloud));
    }
    Look flat;
    flat.lit = 0; flat.rim = 0;
    Look shell = flat;
    shell.tex = &plaster.tex;
    if (!alone) scene::draw(windows, one, shell);
    Look heap;
    heap.tex = &strata.tex; heap.rim = 0; heap.lit = .85f;
    if (!alone) scene::draw(dune, one, heap), ropes(false);
    Look cloth;
    cloth.rim = 0;
    if (!alone) scene::draw(flags, one, cloth);
#ifdef SELFTEST
    if (lens) return;                                                             // a film hangs up its own letters
#endif
    scene::draw(cables, one, flat);
    Look back = flat;
    back.tex = &sheet.tex; back.flat = true;
    scene::draw(backs, one, back);
    Look front = flat;
    front.tex = &sheet.tex;
    scene::draw(faces, one, front);
    front.tex = fill.picture();
    scene::draw(faces, one, front);
    scene::draw(sand, one, flat);
}
