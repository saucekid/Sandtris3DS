#include "bucket.h"
#include "audio.h"
#include "limbs.h"
#include "pump.h"
#include "tank.h"
using namespace scene;
using namespace limbs;
namespace {
constexpr float Z = 268, RIM = -65, R = 44, DEEP_ = .84f, CX = (Bucket::X - 160) * Z / 320;      // the room's floor is just below the edge of the screen
constexpr u32 BLEACH = 0xFFB4F8DC, FROTH = 0xFFF6FFFC, SHADED = 0xFFC2C8B4;
constexpr int ROUND = 26, REST = 22;              // how round it is; how long the lid is on its way
Mesh tub, inside, top_, blob, bail;
struct P { float r, y; u32 c; };
// Turned round the upright axis, finer than turned() in shape.h, and each ring with its own ink
void lathe(std::vector<Vert>& v, std::vector<u16>& i, std::initializer_list<P> part, float face) {
    const int base = (int)v.size(), n = (int)part.size(); const P* p = part.begin();
    for (int j = 0; j < n; j++) {
        const P &a = p[std::max(0, j - 1)], &b = p[std::min(n - 1, j + 1)];
        const float dr = b.r - a.r, dy = b.y - a.y;
        for (int k = 0; k < ROUND; k++) { const float t = 2 * (float)M_PI * k / ROUND, c = std::cos(t), s = std::sin(t); v.push_back({{p[j].r * c, p[j].y, p[j].r * s}, norm({dy * c * face, -dr * face, dy * s * face}), .5f, .5f, p[j].c}); }
    }
    for (int j = 0; j < n - 1; j++) for (int k = 0; k < ROUND; k++) { const int a = base + j * ROUND + k, b = base + j * ROUND + (k + 1) % ROUND; for (int q : {a, b, a + ROUND, b, b + ROUND, a + ROUND}) i.push_back((u16)q); }
}
C3D_Mtx at(V3 p, float turn, V3 s, float yaw = 0, float tip = 0) {
    C3D_Mtx w;
    Mtx_Identity(&w);
    Mtx_Translate(&w, p.x, p.y, p.z, true);
    if (yaw) Mtx_RotateY(&w, yaw, true);
    Mtx_RotateZ(&w, turn, true);
    if (tip) Mtx_RotateX(&w, tip, true);
    Mtx_Scale(&w, s.x, s.y, s.z);
    return w;
}
}

void Bucket::prepare() {
    if (tub.nv) return;
    std::vector<Vert> v; std::vector<u16> i;
    // the outside: enamel, two pressed grooves below a rolled red rim, darker to the floor; the ears of the handle; the sign for bleach, as on any washing label
    lathe(v, i, {{34.4f, -46, SHADED}, {36.2f, -36, 0xFFDAE2D4}, {39, -20, ENAMEL}, {40.3f, -12.4f, ENAMEL}, {39.7f, -11.6f, GROOVE}, {40.6f, -10.6f, 0xFFFFFFFC}, {41.2f, -7.4f, ENAMEL}, {40.7f, -6.6f, GROOVE}, {41.5f, -5.6f, 0xFFFFFFFC}, {42, -2.6f, GROOVE}}, 1);
    lathe(v, i, {{42, -2.6f, DEEP}, {44.6f, -2.2f, RED}, {45.8f, -.4f, RED}, {45.2f, 1.6f, 0xFF5A66FF}, {43.4f, 2.2f, RED}, {41.6f, .6f, DEEP}}, 1);
    const size_t nv = v.size(), ni = i.size();
    v.resize(nv + 900); i.resize(ni + 5000);
    Builder b;
    b.m = {v.data(), i.data(), 0, 0}; b.v = (int)nv; b.i = (int)ni;
    const V3 tri[4] = {{0, -20.4f, -40.2f}, {-8.4f, -33, -38}, {8.4f, -33, -38}, {0, -20.4f, -40.2f}};
    for (int k = 0; k < 3; k++) { const V3 e[2] = {tri[k], tri[k + 1]}; const float q[2] = {1.35f, 1.35f}; b.tube(e, q, 2, 6, INK); b.ball(tri[k], {1, 0, 0}, 1.4f, 1, INK); }
    for (int s = -1; s <= 1; s += 2) b.box({s * 42.6f, -6, 0}, {2.2f, 4.2f, 4.6f}, 1.6f, RED), b.ball({s * 45.4f, -6, 0}, {1, 0, 0}, 1.9f, .7f, CHROME);
    v.resize(b.v); i.resize(b.i);
    tub = keep(v, i);
    v.clear(); i.clear();
    lathe(v, i, {{41.8f, .8f, 0xFF7C887C}, {41, -4, 0xFF9CA898}, {39.6f, -12, 0xFFB8C4B0}, {36, -36, 0xFFB8C4B0}}, -1);      // in the shade of its rim
    inside = keep(v, i);
    v.clear(); i.clear();
    lathe(v, i, {{41, -2, DEEP}, {45.8f, -2.4f, DEEP}, {47, -.6f, RED}, {46.4f, 1.6f, 0xFF5A66FF}, {43, 2.4f, RED}, {38.6f, 2.2f, DEEP}, {36.6f, 3.4f, 0xFF5A66FF}, {24, 5.6f, RED}, {10, 6.6f, RED}, {.2f, 6.8f, RED}}, 1);
    lathe(v, i, {{4.6f, 6, GROOVE}, {4, 8.4f, ENAMEL}, {7.4f, 10, ENAMEL}, {7.6f, 12.2f, 0xFFFFFFFF}, {4.4f, 13.6f, 0xFFFFFFFF}, {.2f, 14, 0xFFFFFFFF}}, 1);
    lathe(v, i, {{.2f, -1, 0xFFDCE4D4}, {38, -1, 0xFFDCE4D4}, {41, -2, GROOVE}}, -1);      // and from below
    top_ = keep(v, i);
    blob = made([](Builder& b) { V3 p[8]; float q[8]; for (int j = 0; j < 8; j++) { const float a = (float)M_PI * std::clamp(j / 7.f, .02f, .98f); p[j] = {0, -std::cos(a), 0}; q[j] = std::sin(a); } b.tube(p, q, 8, 12, 0xFFFFFFFF); });
    bail = made([](Builder& b) {                                          // a wire, half a circle, with a grip on it; it hangs from the ears and lies against the front
        V3 p[17]; float q[17];
        for (int j = 0; j < 17; j++) { const float a = (float)M_PI * j / 16; p[j] = {-46.4f * std::cos(a), -46.4f * std::sin(a), 0}; q[j] = .95f; }
        b.tube(p, q, 17, 6, CHROME);
        V3 g[7]; float h[7];
        for (int j = 0; j < 7; j++) { const float a = (float)M_PI * (.5f + (j - 3) * .036f); g[j] = {-46.4f * std::cos(a), -46.4f * std::sin(a), 0}; h[j] = j == 0 || j == 6 ? 1.6f : 2.5f; }
        b.tube(g, h, 7, 9, RED);
    });
}
void Bucket::splash(float x, u8 c, float hard) {
    for (int k = 0; k < 2; k++) bit[next = (next + 1) % BITS] = {x + rnd(n * 3 + k) * 4 - 2, 180, (rnd(n * 7 + k) - .5f) * 1.5f * hard, -(.6f + rnd(n * 5 + k) * 1.5f) * hard, 40, c};
}
void Bucket::update(Pump& p, float in, bool want, bool drinks, int hits, u8 dye, bool spoilt, float t) {
    n++;
    const float went = off;
    off = 235 * (1 - std::min(1.f, in));
    const float push = fresh ? 0 : off - went;                            // pushed along, it leans back and what is in it stays behind
    fresh = false;
    lean.v += std::clamp(push, -6.f, 6.f) * .0024f; slosh.v += std::clamp(push, -6.f, 6.f) * .02f; swing.v += push * .004f;
    // the lid: something pushes at it from below, then it comes off, goes over to the right and drops against the side
    if (want && gone <= 0) {
        if (!knocks) knocks = 1;
        if (knocks % 7 == 1 && knocks < 18) wobble.v += knocks > 8 ? .035f : .022f, spin = n * 2.1f, snd::play(SFX_BOX, .25f, 1.7f);
        if (++knocks > 20) gone = 1.f / REST, shut = false, snd::play(SFX_BOX, .7f, 1.3f), jolt.v += .035f;
    } else if (!want && gone <= 0) knocks = 0;
    if (gone > 0) {
        const float before = gone;
        gone = std::clamp(gone + (want ? 1.f : -1.f) / (want ? REST + 8 : REST), 0.f, 1.f);
        if (gone >= 1 && before < 1) rock.v -= .075f, snd::play(SFX_CLANK, .35f, .8f), jolt.v += .015f, slosh.v += .10f, swing.v += .03f;      // it lands, and rocks
        if (gone <= 0) { shut = true; knocks = 0; wobble.v += .07f; spin = n * 1.3f; snd::play(SFX_BOX, .9f, .9f); jolt.v -= .06f; swing.v += .05f; }      // and here it comes down, and rolls round on its rim until it lies
    }
    lid.x = smooth(0, 1, gone);
    rock.go(0, .09f, .90f); wobble.go(0, .06f, .90f); spin += .42f;
    lean.go(0, .08f, .88f); slosh.go(0, .035f, .955f); swing.go(0, .035f, .95f);
    if (swing.x < 0) swing.x = 0, swing.v *= -.35f;                       // it knocks against the front
    slosh.x = std::clamp(slosh.x, -1.f, 1.f);
    jolt.go(0, .16f, .80f);
    p.bin(in > .97f, (int)X - Pump::BINW / 2);
    p.wet = true;
    p.shutLids = lid.x > .40f ? 0 : 7;
    // what has come down into it since the last frame
    int other = 0, same = 0;
    for (int c = 1; c < 6; c++) (c == dye ? same : other) += p.dunked[c];
    if (same + other) {
        stir = std::min(1.f, stir + .02f * (same + other));
        const bool bad = spoilt && same;
        if (n % 2 == 0) splash(p.dunkX, bad ? dye : 0, 1);
        if (n % 7 == 0) snd::play(SFX_DRIP, .4f, .8f + rnd(n) * .4f);
        if (bad) { ink = dye; seen += same; foam.v = std::min(.10f, foam.v + .0006f * same); }
    }
    for (auto& c : p.dunked) c = 0;
    stir *= .97f;
    if (!spoilt) seen = since = 0;
    since += seen > 0;
    const float was = mix, to = std::min(1.f, seen / 400.f + smooth(20, 80, since));      // cloud by cloud, with what comes down
    mix += std::clamp(to - mix, -.006f, .035f);
    if (to > .5f && was < .5f && mix >= .5f) snd::play(SFX_DYE), snd::play(SFX_BURST, .5f, 1.4f), foam.v += .08f, jolt.v += .07f, slosh.v += .12f, swing.v += .08f;
    foam.go(spoilt ? .75f * mix : 0, .03f, .86f);
    foam.x = std::clamp(foam.x, 0.f, 1.15f);
    level += (RIM - 4.5f - 3.6f * hits - (drinks ? .8f + .5f * std::sin(t * 7) : 0) - level) * .03f;
    for (int k = 0; k < 3; k++) if (run[k] && mix > .3f) runs[k] = std::min(1.f, runs[k] + (std::sin(n * .11f + k * 2) > -.2f ? .012f : .001f));      // it runs, holds on, and runs on
    ripple = std::min(1.f, ripple + .03f); if (same + other && ripple > .5f) ripple = 0, hitX = (p.dunkX - X) * Z / 320;
    for (Bit& b : bit) if (b.life) { b.life--; b.x += b.vx; b.y += b.vy; b.vy += .11f; if (b.y > 183 && b.vy > 0) b.life = 0; }
}
void Bucket::draw(float t) const {
    if (off > 230) return;
    const V3 c = {CX + off * Z / 320, RIM, Z};
    const float sq = 1 + jolt.x * .25f;
    inked(inside, at(c, lean.x, {1 / sq, sq, DEEP_}), 0xFFFFFFFF, 0, false);
    if (gone <= 0) return;
    // the bleach: it swings, rings run out from the tubes and from what falls in, and a colour spreads through it in clouds
    if (Mesh* m = room_for(RINGS * SIDES + 1, SIDES * 3 + (RINGS - 1) * SIDES * 6)) {
        const u32 bad = blend(kInk[ink], 0xFFFFFFFF, .10f), deep = blend(BLEACH, 0xFF98D89C, .5f);
        const float wide = 38.6f + (level - RIM) * .15f;
        auto dot_ = [&](float x, float z, float r) {
            const float wave = std::sin(x * .16f + t * 2.6f) * std::sin(z * .21f - t * 1.9f), far = std::hypot(x - hitX, z), ring = (1 - ripple) * std::sin(far * .5f - ripple * 22) * (far < ripple * 60 + 6);
            const float h = wave * (.3f + .8f * stir + .5f * foam.x) + ring * .9f + slosh.x * x * .11f * (1 + .2f * std::sin(t * 9 + z * .1f));
            const float swirl = std::sin(x * .12f + 2.2f * std::sin(z * .09f + t * .7f)) * .5f + .5f;
            const float cloud = std::clamp(mix * 2.2f - 1.2f * swirl * (1 - mix * .7f) - .1f, 0.f, 1.f);
            const float glint_ = std::clamp(wave * 1.8f + ring - .6f, 0.f, 1.f), edge = r > .9f ? .5f : 0;      // it froths where it meets the enamel
            return Vert{{c.x + x + lean.x * 6, level + h, c.z + z}, norm({wave * .25f - slosh.x * .3f, 1, -.35f}), .5f, .5f, blend(blend(blend(BLEACH, deep, swirl * .6f), blend(bad, blend(bad, 0xFF000000, .22f), swirl), cloud), FROTH, std::min(1.f, glint_ * .75f + edge))};
        };
        m->v[0] = dot_(0, 0, 0);
        for (int r = 0; r < RINGS; r++) for (int k = 0; k < SIDES; k++) {
            const float q = std::sqrt((r + 1.f) / RINGS), an = 2 * (float)M_PI * k / SIDES;
            m->v[1 + r * SIDES + k] = dot_(std::cos(an) * q * wide, std::sin(an) * q * wide * DEEP_, q);
        }
        u16* e = m->i;
        for (int k = 0; k < SIDES; k++) for (int v : {0, 1 + k, 1 + (k + 1) % SIDES}) *e++ = (u16)v;
        for (int r = 0; r < RINGS - 1; r++) for (int k = 0; k < SIDES; k++) { const int g = 1 + r * SIDES + k, h = 1 + r * SIDES + (k + 1) % SIDES; for (int v : {g, h, g + SIDES, h, h + SIDES, g + SIDES}) *e++ = (u16)v; }
    }
    shown(.5f, 1, false);
}
void Bucket::front(float t) const {
    if (off > 230) return;
    const V3 c = {CX + off * Z / 320, RIM, Z};
    const float sq = 1 + jolt.x * .25f;
    const C3D_Mtx body_ = at(c, lean.x, {1 / sq, sq, DEEP_});
    inked(tub, body_, 0xFFFFFFFF, .4f, true);
    for (int k = 0; k < 3; k++) if (run[k] && runs[k] > .01f) {           // what boiled over, each time: a bead runs down and leaves its track
        const float an = -1.57f + (k == 0 ? -.52f : k == 1 ? .55f : -.93f), long_ = (17 + 7 * rnd(k)) * runs[k], s = std::sin(an), o = std::cos(an), wet = 1 - .3f * smooth(.9f, 1, runs[k]);
        V3 p[5];
        const float r[5] = {43.4f, 46, 42.4f, 41.2f, 40.6f}, y[5] = {2.4f, .4f, -3, -3 - long_ * .5f, -3 - long_};
        for (int j = 0; j < 5; j++) p[j] = through(body_, {o * (r[j] - std::max(0.f, -y[j] - 14) * .16f), y[j], s * (r[j] - std::max(0.f, -y[j] - 14) * .16f)});
        limb(p, 5, 13, 6, [&](float u) { return wet * (1.7f + 1.5f * bump(u, .94f, .09f) + 2.6f * std::max(0.f, .42f - u) / .42f); }, [&](float) { return kInk[run[k]]; }, .7f, 1, false);
    }
    if (foam.x > .02f) for (int k = 0; k < HEADS; k++) {                  // froth: each bubble swells, bursts, and the next one comes up in its place
        const float beat = t * (.55f + .5f * rnd(k + 20)) + rnd(k), life = part(beat), grown = smooth(0, .7f, life) * (1 - smooth(.94f, 1, life));
        const int which = k * 7 + (int)beat;
        const float an = k * 2.4f + .5f * rnd(which), q = .3f + .66f * rnd(which + 4), size = foam.x * (5.5f + 6.5f * rnd(which + 2)) * (.25f + .75f * grown), room_ = level > RIM - 6 && foam.x > .5f ? 39.f : std::max(8.f, 38 + (level - RIM) * .15f - size * 1.1f);
        const V3 b = c + V3{std::cos(an) * room_ * q + lean.x * 6, level - RIM + 1 + foam.x * 3 + size * .35f + slosh.x * std::cos(an) * room_ * q * .11f, std::sin(an) * room_ * DEEP_ * q};
        inked(blob, at(b, 0, {size, size * .82f, size}), blend(kInk[ink], FROTH, k % 3 == 0 ? .62f : .22f + .2f * rnd(which)), .6f, false);
    }
    inked(bail, at(through(body_, {0, -6, 0}), lean.x, {1, 1, 1}, 0, 1.45f - swing.x), 0xFFFFFFFF, .8f, false);
    const float f = gone, up = 34 * std::sin(f * (float)M_PI), over = smooth(.10f, .92f, f);
    const V3 rest = {68, -19, -10};
    const float tilt = wobble.x * std::cos(spin), roll = wobble.x * std::sin(spin);
    inked(top_, at(c + V3{rest.x * over, 3 + up + rest.y * over + 26 * std::fabs(wobble.x) * (1 - over), rest.z * over}, (-1.22f + rock.x) * over - .12f * std::sin(f * 3.14f) + tilt + lean.x * (1 - over), {1, 1, DEEP_ + (1 - DEEP_) * over}, .62f * over, roll), 0xFFFFFFFF, .5f, true);
}
void Bucket::drops() const {
    for (const Bit& b : bit) if (b.life) gfx::rect(std::floor(b.x), std::floor(b.y), 2, 2, b.c ? kInk[b.c] : FROTH);
}
