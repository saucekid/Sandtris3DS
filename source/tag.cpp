#include "tag.h"
#include "audio.h"
#include "gfx.h"
#include "shape.h"
#include "signs.h"
#include "updater.h"
#include "selftest.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
using namespace scene;
namespace {
constexpr float HOOKX = 246, HOOKY = -6, LINK = 8.6f, DROP = 31, HALFX = 27, HALFY = 23, Z = 300, PI_ = 3.14159265f, REACH = (8 * LINK + DROP) * 1.12f;
constexpr u32 STEEL = 0xFFC8C4B4, INK = 0xFF4A2E08, CORAL = 0xFF3442F0, PLATE[2] = {0xFFECF2EA, 0xFF1FC6FF}, RIM[2] = {0xFF3442F0, 0xFFECF2EA};
constexpr float BX = 98, BY = 77, GROW = BX / HALFX, TOPX = 160, TOPY = 36;                       // the log, and where its hole comes to
V3 at(float x, float y, float z) { return {(x - 160) * z / 320, (100 - y) * z / 320, z}; }
template <class F> Mesh made(F f) {
    std::vector<Vert> v(1500); std::vector<u16> i(6000);
    Builder b; b.m = {v.data(), i.data(), 0, 0};
    f(b);
    v.resize(b.v); i.resize(b.i);
    return keep(v, i);
}
}
bool Tag::init() {
    for (int k = 0; k < 2; k++) {
        plate[k] = made([k](Builder& b) {                                 // its own middle at 0, the hole above it
            b.box({0, 0, 0}, {HALFX, HALFY, 1.5f}, 1.4f, RIM[k]);
            b.box({0, 0, -.7f}, {HALFX - 2.4f, HALFY - 2.4f, 1.3f}, .9f, PLATE[k]);
            b.box({0, HALFY + 2.5f, 0}, {7, 5, 1.4f}, 1.3f, RIM[k]);
            b.ring({0, HALFY + 3.6f, -.9f}, 2.7f, 1, 14, STEEL);
        });
        if (!plate[k].v) return false;
    }
    back = made([](Builder& b) {
        b.box({0, 0, 0}, {BX, BY, 3}, 2.6f, RIM[0]);
        b.box({0, 0, -1.4f}, {BX - 5, BY - 5, 2.4f}, 1.4f, PLATE[0]);
        b.box({0, BY - 17, -2}, {BX - 5, 12, 2.4f}, .8f, 0xFF965E1E);
        b.box({0, BY + 7, 0}, {22, 13, 2.8f}, 2.4f, RIM[0]);
        b.ring({0, BY + 10, -1.8f}, 8, 2.6f, 18, STEEL);
    });
    rule = made([](Builder& b) { b.box({0, 15, -3.6f}, {BX - 14, 1.3f, .9f}, .3f, 0xFFC0CAB6); });
    hot = made([](Builder& b) { b.box({0, -2, -3.5f}, {BX - 9, 15.5f, .7f}, .4f, PLATE[1]); });
    tick = made([](Builder& b) {                                          // a rubber stamp's: a ring and a tick
        b.ring({0, 0, 0}, 14, 1.8f, 22, 0xFF3C9A32);
        const V3 p[5] = {{-7.4f, .6f, 0}, {-7, .4f, 0}, {-2.2f, -5, 0}, {7, 6, 0}, {7.4f, 6.4f, 0}}; const float r[5] = {.2f, 2, 2.2f, 2, .2f};
        b.tube(p, r, 5, 7, 0xFF3C9A32);
    });
    frame = made([](Builder& b) {                                         // of the tank: its back, and four bars that stand out
        b.box({0, 0, -3.4f}, {Spell::W + 3, Spell::H + 3, .8f}, .3f, INK);
        for (int s : {-1, 1}) { b.box({s * (Spell::W + 2.5f), 0, -5}, {2.5f, Spell::H + 5, 2}, .8f, 0xFFD8DCD0); b.box({0, s * (Spell::H + 2.5f), -5}, {Spell::W + 5, 2.5f, 2}, .8f, 0xFFD8DCD0); }
    });
    glass = made([](Builder& b) {
        constexpr float X = Spell::W, Y = Spell::H, U = Spell::W / 128.f, V = 1 - Spell::H / 64.f;
        const Vert q[4] = {{{-X, Y, 0}, {0, 0, -1}, 0, 1, ~0u}, {{X, Y, 0}, {0, 0, -1}, U, 1, ~0u}, {{-X, -Y, 0}, {0, 0, -1}, 0, V, ~0u}, {{X, -Y, 0}, {0, 0, -1}, U, V, ~0u}};
        static constexpr u16 I[6] = {0, 1, 2, 1, 3, 2};
        std::copy(q, q + 4, b.m.v); std::copy(I, I + 6, b.m.i); b.v = 4; b.i = 6;
    });
    if (!frame.v || !glass.v || !spell.init()) return false;
    page_[0].a = -1;
    arrow = made([](Builder& b) {                                         // a three-sided bar, seen from its end, points to the right
        const V3 p[4] = {{0, 0, 1.2f}, {0, 0, 1}, {0, 0, -1}, {0, 0, -1.2f}}; const float r[4] = {.1f, 6.4f, 6.4f, .1f};
        b.tube(p, r, 4, 3, CORAL);
        for (int k = 0; k < b.v; k++) b.m.v[k].n = {0, 0, -1};
    });
    if (!back.v || !tick.v || !hot.v || !rule.v || !arrow.v) return false;
    word[0] = lettered("VERSION", FONT_TEXT, 38, INK); number[0] = lettered(VERSION, FONT_HEAD, 42, INK);
    word[1] = lettered("UPDATE", FONT_TEXT, 38, INK);
    for (int k = 0; k < N; k++) d[k] = {HOOKX, HOOKY + (k < N - 1 ? k * LINK : 8 * LINK + DROP), HOOKX, HOOKY + (k < N - 1 ? k * LINK : 8 * LINK + DROP)};
    return true;
}
bool Tag::finger(bool down, bool held, float x, float y) {
    const Dot& c = d[N - 1];
    if (up || big > .02f) { grabbed = false; return false; }
    if (down && std::fabs(x - c.x) < HALFX + 8 && std::fabs(y - c.y) < HALFY + 14) { grabbed = true; held_ = 0; moved = 0; mx = x; my = y; gx = x - c.x; gy = y - c.y; vyaw += (x - c.x) * .006f; snd::play(SFX_KNOCK, .5f, 1.9f, .5f); }
    if (!held) { if (grabbed && held_ < 16 && moved < 7) tap = true; grabbed = false; }
    if (grabbed) held_++, moved = std::max(moved, std::fabs(x - mx) + std::fabs(y - my));
    if (grabbed) {                                                        // it follows the stylus as far as the chain lets it, and keeps the speed when it is let go
        float tx = x - gx - HOOKX, ty = y - gy - HOOKY;
        const float l = std::hypot(tx, ty);
        if (l > REACH) { tx *= REACH / l; ty *= REACH / l; }
        Dot& q = d[N - 1];
        q.x += (HOOKX + tx - q.x) * .45f; q.y += (HOOKY + ty - q.y) * .45f;
    }
    return grabbed;
}
void Tag::open(bool on) {
    if (on == up) return;
    up = on;
    at_ = 1;
    snd::play(on ? SFX_STEP : SFX_BACK, 1, on ? .8f : 1);
    vyaw += on ? .05f : -.05f;
}
int Tag::side(float x, float y) const { return !up || big < .9f || std::fabs(x - TOPX) > BX + 6 || y < 24 || y > TOPY + 2 * BY + 18 ? 0 : x < TOPX ? -1 : 1; }
void Tag::flip(int by) {
    const int to = std::clamp(at_ + by, at_ ? 1 : 0, at_ ? PAGES - 1 : 0);
    if (to == at_) { page_[at_].v += by > 0 ? -.012f : .012f; vyaw += by * .012f; snd::play(SFX_KNOCK, .3f, 1.4f); return; }      // no more on this side: it only gives a little
    at_ = to;
    vyaw += by * .030f;
    snd::play(SFX_STEP, 1, by > 0 ? 1.2f : 1.05f);
}
void Tag::get() {
    updater::get();
    if (updater::job() == updater::IDLE) return;
    spell.begin(updater::newest());
    leaving = false; done = vdone = 0; rest = 0; said = -1;
    if (at_) { at_ = 0; vyaw -= .030f; snd::play(SFX_STEP, 1, .9f); }
}
void Tag::quit() {
    const updater::Job j = updater::job();
    if (at_ || leaving || j == updater::PLACING || j == updater::GOT) return;
    leaving = true;
    if (j == updater::GOING || j == updater::CHECKING) snd::play(SFX_VALVE, .7f, 1.2f);
    updater::drop();
}
void Tag::stampDown(float& a, float& v) {
    if (a >= 1) return;
    v += .012f; a += v;
    if (a >= 1) { a = 1; snd::play(SFX_BOX, .7f, 1.5f); vyaw += .035f; }
}
// What the plate of the download says: written again when that changes, once for each megabyte at most.
void Tag::tell() {
    constexpr float L = -BX + 15;
    const updater::Job j = updater::job();
    const u64 all = updater::file().size;
    const bool down = spell.full();                                       // as the sand shows it, which may be a moment behind
    const int mb = (int)(all * spell.part() / 1000 / 1'000'000), key = leaving ? -20 : j == updater::BROKE ? -2 : !down ? mb : j == updater::PLACING ? 1000 + updater::placed() : j == updater::GOT ? -10 : -100 - updater::placed();
    if (key == said) return;
    said = key;
    Page& p = page_[0];
    for (int k = 0; k < p.n; k++) scene::drop(p.line[k].m);
    p.n = 0;
    char q[40];
    put(p, leaving ? "DOWNLOAD STOPPED" : key == -2 ? "UPDATE FAILED" : key == -10 ? "UPDATED" : key <= -100 ? "CHECKING" : key >= 1000 ? "INSTALLING" : "DOWNLOADING", FONT_TEXT, L, BY - 17, 2 * BX - 30, gfx::WHITE, 0);
    if (leaving) std::snprintf(q, sizeof q, "NOTHING WAS INSTALLED");
    else if (key == -2) std::snprintf(q, sizeof q, "%s", updater::why());
    else if (key == -10) std::snprintf(q, sizeof q, "%s", updater::restarts() ? "RESTART TO FINISH" : "OPEN IT AGAIN");
    else if (key >= 1000) std::snprintf(q, sizeof q, "%d%%  DO NOT SWITCH OFF", key - 1000);
    else if (key <= -100) std::snprintf(q, sizeof q, "%d%%", -100 - key);
    else std::snprintf(q, sizeof q, "%d OF %d MB", mb, (int)((all + 999'999) / 1'000'000));
    put(p, q, FONT_TEXT, L, -56, 2 * BX - 30 - (key == -10 ? 52 : 0), INK, 0);
}
void Tag::put(Page& p, const char* w, int font, float x, float y, float most, u32 c, float side) {      // side: 0 from the left, 1 up to the right
    if (p.n == LINES || !*w) return;
    const float k = std::min(1.f, most / std::max(1.f, gfx::width(font, w))), l = gfx::width(font, w) * k;
    p.line[p.n++] = {lettered(w, font, most, c), x + l * (.5f - side), y};
}
// The first plate: this console's version, the newest one, and what there is to say about it. The others only have to be written once.
void Tag::write() {
    constexpr float L = -BX + 15, R = BX - 15;
    if (wrote < 0) for (int k = 0; k < CHANGED; k++) {
        Page& p = page_[2 + k];
        const Change& c = CHANGES[k];
        put(p, "CHANGE LOG", FONT_TEXT, L, BY - 17, 100, gfx::WHITE, 0); put(p, c.version, FONT_TEXT, R, BY - 17, 60, gfx::WHITE, 1);
        float k_ = 1;                                                     // all lines as big as the longest can be
        for (int j = 0; j < 5 && c.line[j]; j++) k_ = std::min(k_, (2 * BX - 30) / gfx::width(FONT_TEXT, c.line[j]));
        for (int j = 0; j < 5 && c.line[j]; j++) put(p, c.line[j], FONT_TEXT, L, 34 - 19 * j, k_ * gfx::width(FONT_TEXT, c.line[j]), INK, 0);
    }
    const updater::State s = updater::state();
    const int key = s * 2 + updater::canGet();
    if (key == wrote) return;
    wrote = key;
    shown = s;
    Page& p = page_[1];
    for (int k = 0; k < p.n; k++) scene::drop(p.line[k].m);
    p.n = 0;
    stamp = vstamp = 0;
    const release::Release& r = updater::found();
    char q[40];
    if (s == updater::NEWER) put(p, "UPDATE AVAILABLE", FONT_TEXT, L, BY - 17, 2 * BX - 30, gfx::WHITE, 0);
    else { put(p, "SANDTRIS", FONT_TEXT, L, BY - 17, 80, gfx::WHITE, 0); put(p, "UPDATES", FONT_TEXT, R, BY - 17, 80, gfx::WHITE, 1); }
    put(p, VERSION, FONT_HEAD, L, 33, 80, INK, 0); put(p, "INSTALLED", FONT_TEXT, R, 33, 70, INK, 1);
    put(p, "CHANGE LOG", FONT_TEXT, R - 15, -62, 100, CORAL, 1);
    if (s == updater::NEWER) {
        put(p, updater::newest(), FONT_HEAD, L, -2, 80, INK, 0);
        std::snprintf(q, sizeof q, "%d MB", (int)((updater::file().size + 999'999) / 1'000'000)); put(p, q, FONT_TEXT, R, -2, 90, INK, 1);
        const int n = std::min(r.notes, 2);
        for (int k = 0; k < n; k++) put(p, r.note[k], FONT_TEXT, L, -29 - 16 * k, 2 * BX - 30, INK, 0);
        if (!n) put(p, "SEE THE DOWNLOAD PAGE", FONT_TEXT, L, -36, 2 * BX - 30, INK, 0);
    } else put(p, s == updater::SAME ? "UP TO DATE" : s == updater::LOOKING ? "CHECKING..." : s == updater::FAILED ? updater::silent() : "NO UPDATE SERVER", FONT_HEAD, L, -20, 2 * BX - (s == updater::SAME ? 74 : 30), INK, 0);
    if (const int e = updater::error(); s == updater::FAILED && e) { std::snprintf(q, sizeof q, "ERROR %d", e); put(p, q, FONT_TEXT, L, -45, 100, INK, 0); }
}
void Tag::step(float lean) {
    t++;
    big = std::clamp(big + (up ? .034f : -.042f), 0.f, 1.f);
    if (big > 0) write();
    for (int k = 0; k < PAGES; k++) {                                     // over the top and out of sight; on the way back it swings past where it hangs
        Page& p = page_[k];
        const float to = k < at_ ? -1 : 0;
        p.v = (p.v + (to - p.a) * .018f) * .87f; p.a += p.v;
    }
    if (up && big > .98f && shown == updater::SAME) stampDown(stamp, vstamp);
    if (page_[0].a > -.95f || !at_) {
        const updater::Job j = updater::job();
        if (!leaving || done < 1) tell();
        const bool leak = done < 1 && (leaving || j == updater::BROKE);
        spell.step(j == updater::IDLE ? 0 : updater::part(), leak);
        if (spell.busy() && t % 7 == 0) snd::play(SFX_POUR, .16f, leak ? .9f : 1.3f);
        if (j == updater::GOT && spell.full()) stampDown(done, vdone), rest++;
        if (j != was) {                                                   // the music is read from the version that is being replaced
            if (j == updater::PLACING) snd::song(SONG_NONE); else if (was == updater::PLACING && j == updater::BROKE) snd::song(SONG_MENU);
            was = j;
        }
        if (leaving && !at_ && (spell.empty() || done >= 1)) { at_ = 1; vyaw += .030f; snd::play(SFX_STEP, 1, 1.2f); }      // a full one goes up as it is
    }
    const float side = lean * .10f + .006f * std::sin(t * .021f) + .004f * std::sin(t * .057f + 1), before = d[N - 1].x - d[N - 1].px;
    for (int k = 1; k < N; k++) {
        Dot& q = d[k];
        const float vx = std::clamp((q.x - q.px) * .991f, -9.f, 9.f), vy = std::clamp((q.y - q.py) * .991f, -9.f, 9.f);
        q.px = q.x; q.py = q.y;
        q.x += vx + side; q.y += vy + .20f;
    }
    static constexpr float HEAVY[2] = {.45f, .12f};                       // the ring gives way less than the chain, the plate hardly
    for (int n = 0; n < 14; n++) for (int k = 1; k < N; k++) {
        Dot &a = d[k - 1], &b = d[k];
        const float want = k == N - 1 ? DROP : LINK, x = b.x - a.x, y = b.y - a.y, l = std::max(.01f, std::sqrt(x * x + y * y));
        if (k < N - 1 && l < want) continue;                              // a chain can go slack
        const float wa = k == 1 ? 0 : k == N - 1 ? HEAVY[0] : 1, wb = k == N - 1 ? HEAVY[1] : k == N - 2 ? HEAVY[0] : 1, f = (l - want) / l / (wa + wb);
        a.x += x * f * wa; a.y += y * f * wa; b.x -= x * f * wb; b.y -= y * f * wb;
    }
    const float now_ = d[N - 1].x - d[N - 1].px, jerk = now_ - before;
    vyaw += -yaw * .006f + jerk * .018f + .00025f * std::sin(t * .013f); vyaw *= .978f; yaw = std::clamp(yaw + vyaw, -1.25f, 1.25f);
    if (big > 0) vyaw -= yaw * .02f * big;                                 // held closer, it hangs steadier
    if (std::fabs(jerk) > 2.6f && !grabbed && t % 5 == 0) snd::play(SFX_KNOCK, std::min(.5f, std::fabs(jerk) * .09f), 2.1f, .5f);
    if (!news && updater::state() == updater::NEWER) { news = true; if (!number[1].v) number[1] = lettered(updater::newest(), FONT_HEAD, 42, INK); }
    if (news && slip < 1) {
        vslip += .0022f; slip += vslip;
        if (slip >= 1) {
            slip = vslip > .012f ? .9999f : 1; d[N - 1].y += vslip * 60; d[N - 1].x += vslip * 26; vyaw += vslip * 1.6f; vrock += vslip * 2;
            snd::play(SFX_KNOCK, std::min(1.f, vslip * 16), 1.7f, .5f);
            vslip *= -.34f;
        }
    }
    vrock += -rock * .022f - jerk * .010f; vrock *= .955f; rock = std::clamp(rock + vrock, -.5f, .5f);
}
void Tag::draw() const {
    scene::flat(gfx::shaken());
    const float u = big * big * (3 - 2 * big);
    if (big > 0) {                                                        // in front of all that has been drawn: this only clears the depth
        const float w = 200, z = Z + 30;
        if (Mesh m = fresh(4, 6); m.v) {
            const V3 p[4] = {{-w, w, z}, {w, w, z}, {-w, -w, z}, {w, -w, z}};
            for (int k = 0; k < 4; k++) m.v[k] = {p[k], {0, 0, -1}, .5f, .5f, ~0u};
            static constexpr u16 I[6] = {0, 1, 2, 1, 3, 2};
            std::copy(I, I + 6, m.i);
            C3D_Mtx one; Mtx_Identity(&one);
            Look l; l.wipe = true;
            scene::draw(m, one, l);
            scene::band(true);
        }
    }
    Dot e[N];                                                             // on its way to you the chain straightens
    for (int k = 0; k < N; k++) { e[k] = d[k]; const float f = std::min(1.f, k / (N - 2.f)); e[k].x += (TOPX - d[k].x) * u; e[k].y += (-10 + (TOPY + 10) * f - d[k].y) * u; }
    const Dot &h = e[N - 2], &c = d[N - 1];
    const float roll = std::atan2(c.x - d[N - 2].x, c.y - d[N - 2].y) * (1 - .85f * u), turn = u * PI_ + yaw * (1 - .72f * u);
    const bool over = turn > PI_ / 2;                                     // edge on, nobody sees one plate become the other
    const float size = 1 + (GROW - 1) * u;
    for (int lay = 0; lay < 2; lay++) {                                   // its shadow on the wall first
        const float z = lay ? Z - 40 * u : 319, ox = lay ? 0 : 8 + 8 * u, oy = lay ? 0 : 9 + 6 * u;
        Look l;
        l.shine = .30f; l.rim = .12f;
        if (!lay) l.shade();
        constexpr int R = 64, S = 6;                                      // a chain of balls is a tube that gets thick and thin
        if (Mesh m = fresh(R * S, (R - 1) * S * 6); m.v) {
            V3 p[R]; float r[R];
            for (int k = 0; k < R; k++) {
                const float q = k * (N - 2) / (R - 1.f); const int a = std::min((int)q, N - 3); const float f = q - a;
                p[k] = at(e[a].x + (e[a + 1].x - e[a].x) * f + ox, e[a].y + (e[a + 1].y - e[a].y) * f + oy, z);
                r[k] = (k % 3 == 0 ? .5f : 1.55f) * (1 + .5f * u);
            }
            Builder b; b.m = m;
            b.tube(p, r, R, S, STEEL);
            C3D_Mtx one; Mtx_Identity(&one);
            scene::draw(b.m, one, l);
        }
        for (int k = 0; k < (news && !over ? 2 : 1); k++) {
            float x = h.x, y = h.y;                                       // where its hole is
            if (k) { const float q = std::min(slip, 1.f) * (N - 2); const int a = std::min((int)q, N - 3); x = e[a].x + (e[a + 1].x - e[a].x) * (q - a); y = e[a].y + (e[a + 1].y - e[a].y) * (q - a); }
            const V3 q = at(x + ox, y + oy, z);
            C3D_Mtx m;
            Mtx_Identity(&m);
            Mtx_Translate(&m, q.x, q.y, q.z, true);
            if (!lay) Mtx_Scale(&m, 1, 1, 0);
            Mtx_RotateZ(&m, roll, true);
            Mtx_RotateY(&m, turn - (over ? PI_ : 0), true);
            Mtx_RotateX(&m, -.10f * (1 - u), true);
            if (k) { Mtx_Translate(&m, 0, 0, -6.5f, true); Mtx_RotateZ(&m, rock + .05f, true); }      // it turns in its own plane, so the two never cut into each other
            const float s = size * z / 320 * (over ? 1 / GROW : 1);
            Mtx_Scale(&m, s, s, s);
            Look w;
            w.tex = gfx::letters(); w.flat = true; w.lit = w.rim = 0;
            if (over) {
                for (int g = PAGES - 1; g >= 0; g--) {
                    const Page& p = page_[g];
                    if (p.a < -.93f || (g > at_ + 1 && page_[at_ + 1].a > -.01f && g > at_ + 2)) continue;      // over the top, or under two others
                    C3D_Mtx o = m;
                    Mtx_Translate(&o, 0, 0, (g - 1) * 9.5f, true);
                    Mtx_RotateZ(&o, p.a * PI_ + (g > at_ ? (g & 1 ? .022f : -.018f) : 0), true);      // the ones below stick out a little
                    Mtx_Translate(&o, 0, -BY - 10, 0, true);
                    scene::draw(back, o, l);
                    if (!lay) continue;
                    if (g > at_ && page_[at_].a > -.02f && (!at_ || page_[at_ - 1].a < -.9f)) continue;       // nothing to read on what is covered
                    if (g == 1) scene::draw(rule, o, l);
                    if (g == 1 && shown == updater::NEWER) scene::draw(hot, o, l);
                    for (int j = 0; j < p.n; j++) { C3D_Mtx n = o; Mtx_Translate(&n, p.line[j].x, p.line[j].y, -5.4f, true); scene::draw(p.line[j].m, n, w); }
                    if (!g) {
                        C3D_Mtx n = o; Mtx_Translate(&n, 0, 3, 0, true);
                        scene::draw(frame, n, l);
                        Look s; s.tex = &spell.canvas().tex; s.lit = s.rim = s.shine = 0;
                        Mtx_Translate(&n, 0, 0, -4.8f, true);
                        scene::draw(glass, n, s);
                    }
                    for (int j = 0; j < 2; j++) if (g && (j ? g < PAGES - 1 : g > 1)) {                             // which way there is more
                        C3D_Mtx n = o; Mtx_Translate(&n, (j ? 1 : -1) * (BX - 19 ), -62, -5, true); if (!j) Mtx_RotateZ(&n, PI_, true);
                        scene::draw(arrow, n, l);
                    }
                    if (const float stamp = g > 1 ? 0 : g ? this->stamp : done; stamp > 0) {                                
                        C3D_Mtx n = o; const float f = 1 + 1.6f * (1 - stamp);      // it comes from above, and stays a little askew
                        Mtx_Translate(&n, BX - 34, g ? -20 : -57, (g ? -5 : -8) - 60 * (1 - stamp), true); Mtx_RotateZ(&n, .22f, true); Mtx_Scale(&n, f, f, .35f);
                        scene::draw(tick, n, l);
                    }
                }
                continue;
            }
            Mtx_Translate(&m, 0, -HALFY - 3.6f, 0, true);
            scene::draw(plate[k], m, l);
            if (!lay) continue;
            C3D_Mtx n = m;
            Mtx_Translate(&n, 0, 10, -3.6f, true);
            scene::draw(word[k], n, w);
            Mtx_Translate(&n, 0, -17, 0, true);
            scene::draw(number[k], n, w);
        }
    }
    scene::end();
}
