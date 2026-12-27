#include "dangle.h"
#include "selftest.h"
#include "shape.h"
#include <cstdlib>

using namespace scene;
using namespace wardrobe;
namespace {
constexpr float PI = (float)M_PI, FLOOR = -83, SIDEWAYS = .8f;      // a body is not as deep as it is wide
constexpr u32 RED = 0xFF3A4BFF, YELLOW = 0xFF1FC6FF, BLUE = 0xFFFF6D3D, GREEN = 0xFF5AD63C, WHITE = 0xFFF2FCFC, SKY = 0xFFF6CE82, ORANGE = 0xFF2A82FF, STEEL = 0xFFCEC8B4, BRASS = 0xFF4AA6DC, RUBBER = 0xFF383430;
float rnd() { return std::rand() % 1000 / 1000.f; }
u32 see(u32 c, float a) { return (c & 0xFFFFFF) | (u32)(std::clamp(a, 0.f, 1.f) * 255) << 24; }
// A ball in gores of these colours, on an axis.
void gores(Builder& b, V3 c, V3 up, float turn, float r, float tall, const u32* col, int n) {
    const V3 side = norm(std::fabs(up.x) > .9f ? cross(up, {0, 0, 1}) : V3{1, 0, 0} - up * up.x), back = cross(up, side);
    for (int g = 0; g < n; g++) {
        const int base = b.v;
        for (int e = 0; e < 3; e++) for (int j = 0; j < 7; j++) {
            const float a = turn + (g + e * .5f) * 2 * PI / n, th = PI * j / 6; const V3 d = side * (std::sin(th) * std::cos(a)) + back * (std::sin(th) * std::sin(a)) + up * std::cos(th);
            b.m.v[b.v++] = {c + side * (r * dot(d, side)) + back * (r * dot(d, back)) + up * (r * tall * dot(d, up)), d, .5f, .5f, j == 0 || j == 6 ? WHITE : col[g]};
        }
        for (int e = 0; e < 2; e++) for (int j = 0; j < 6; j++) { const int k = base + e * 7 + j; for (int q : {k, k + 1, k + 7, k + 1, k + 8, k + 7}) b.m.i[b.i++] = (u16)q; }
    }
}
V3 turned_(V3 p, float a) { const float c = std::cos(a), s = std::sin(a); return {p.x * c + p.z * s, p.y, p.z * c - p.x * s}; }
constexpr float BOWL = 20, WATER = 4;
}

void Dangle::wear(int a) { along = a; was = -1; for (auto& f : foam) f = {}; }
void Dangle::don(int h, float c) { hat = h; crest = c; ballX = 20; ballV = ballVy = 0; ballY = 16; for (auto& d : spray) d = {}; }
void Dangle::out(V3& p, const Body& b, float room) const {
    const V3 ax = b.neck - b.hips;
    const float t = dot(p - b.hips, ax) / dot(ax, ax);
    if (t < -.35f || t > 1.05f) return;
    const V3 m = b.hips + ax * t, d = p - m;
    const float r = (t > .75f ? 15 - 20 * (t - .75f) : 17 - 2 * std::max(0.f, t)) + b.girth + room, l = std::sqrt(d.x * d.x + d.z * d.z / (SIDEWAYS * SIDEWAYS));
    if (l < r) { const float k = l > .1f ? r / l : 1; p.x = m.x + d.x * k; p.z = m.z + (l > .1f ? d.z * k : -r * SIDEWAYS); }
}
void Dangle::tie(Dot& a, Dot& b, float far, float share) {      // share: of the way that a gives
    const V3 d = b.p - a.p; const float l = len(d);
    if (l < .01f) return;
    const V3 e = d * ((l - far) / l);
    a.p = a.p + e * share; b.p = b.p - e * (1 - share);
}
void Dangle::turnBy(float a) {                   // it stands still in the room while its wearer turns
    auto go = [a](Dot& d) { d.p = turned_(d.p, a); d.q = turned_(d.q, a); };
    if (along == CAPE) for (auto& r : cloth) for (Dot& d : r) go(d);
    if (along == PLUG) for (Dot& d : bead) go(d);
    if (along == BALLOON) for (Dot& d : link) go(d);
    if (along == BUBBLES) for (auto& f : foam) f.p = turned_(f.p, a), f.v = turned_(f.v, a);
}
// Where it would hang if nothing moved: how it starts.
void Dangle::hang(const Body& b) {
    for (int j = 0; j < NY; j++) for (int k = 0; k < NX; k++) {
        const float v = j / (NY - 1.f), a = (k / (NX - 1.f) - .5f) * (3.5f - .6f * v), r = 12.5f + 11.5f * std::sqrt(v) + b.girth;
        const V3 p = b.neck + V3{r * std::sin(a), -3.5f - 53 * v, -r * SIDEWAYS * std::cos(a)};
        cloth[j][k] = {p, p};
    }
    for (int k = 0; k < BEADS; k++) { const float u = k / (BEADS - 1.f), x = (u - .5f) * 2; const V3 p = b.neck + V3{x * 10, -3 - 22 * (1 - x * x), 8 + 8 * (1 - x * x)}; bead[k] = {p, p}; }
    for (int k = 0; k < LINKS; k++) { const V3 p = b.palm[0] + V3{k * -3.5f, k * 8.f, 0}; link[k] = {p, p}; }
    last = b.neck; speed = jolt = {}; yaw = b.yaw; lastTurn = b.turn;
}
void Dangle::step(const Body& b) {
    if (along < 0 && hat < 0) return;
    if (was < 0 || b.t < was || b.t - was > 30 || len(b.neck - last) > 40) { hang(b); was = b.t; }
    if (was == b.t) return;
    was = b.t;
    float d = b.yaw - yaw; while (d > PI) d -= 2 * PI; while (d < -PI) d += 2 * PI;
    if (std::fabs(d) > .0005f) turnBy(std::clamp(d * .5f, -.12f, .12f));
    yaw = b.yaw;
    const V3 now = b.neck - last; jolt = now - speed; speed = now; last = b.neck;
    const float twist = b.turn - lastTurn; lastTurn = b.turn;
    stir = stir * .93f + (len(now) + std::fabs(twist) * 12 + std::fabs(d) * 14) * .07f;
    const float s = b.t / 60.f;
    auto fly = [](Dot& e, float g, float keep) { const V3 v = (e.p - e.q) * keep; e.q = e.p; e.p = e.p + v + V3{0, -g, 0}; };
    if (along == CAPE) {
        for (int j = 0; j < NY; j++) for (int k = 0; k < NX; k++) {
            if (j) { fly(cloth[j][k], .13f, .965f); cloth[j][k].p.z += .012f * std::sin(s * 1.7f + k * .7f + j * .4f) - .008f * j / NY; cloth[j][k].p.x += .006f * std::sin(s * 1.1f + j * .5f); }
            else { const float a = (k / (NX - 1.f) - .5f) * 3.5f, r = 12.5f + b.girth * .6f; const V3 p = b.neck + V3{r * std::sin(a), -3.5f, -r * SIDEWAYS * std::cos(a)}; cloth[0][k] = {p, p}; }
        }
        for (int n = 0; n < 4; n++) {
            for (int j = 0; j < NY; j++) for (int k = 0; k < NX; k++) {
                if (j) tie(cloth[j - 1][k], cloth[j][k], 6.7f, j == 1 ? 0 : .5f);
                if (j && k) tie(cloth[j][k - 1], cloth[j][k], 6.4f + 3.4f * j / NY, .5f);
                if (j > 1) { const float l = len(cloth[j][k].p - cloth[j - 2][k].p); if (l < 11.4f) tie(cloth[j - 2][k], cloth[j][k], 11.4f, j == 2 ? 0 : .5f); }      // a towel is thick: it does not fold small
                if (j && k > 1) { const float l = len(cloth[j][k].p - cloth[j][k - 2].p); if (l < 9.5f) tie(cloth[j][k - 2], cloth[j][k], 9.5f, .5f); }
            }
            for (int j = 1; j < NY; j++) for (int k = 0; k < NX; k++) { V3& p = cloth[j][k].p; out(p, b, 2.6f); p.y = std::max(p.y, FLOOR); }
        }
    }
    if (along == PLUG) {
        for (int k = 1; k < BEADS - 1; k++) fly(bead[k], k == BEADS / 2 ? .16f : .12f, k == BEADS / 2 ? .985f : .95f);
        bead[0].p = b.neck + V3{-10, -3, 7}; bead[BEADS - 1].p = b.neck + V3{10, -3, 7};
        for (int n = 0; n < 8; n++) {
            for (int k = 1; k < BEADS; k++) tie(bead[k - 1], bead[k], 5.2f, k == 1 ? 0 : k == BEADS - 1 ? 1 : k == BEADS / 2 ? .8f : k == BEADS / 2 + 1 ? .2f : .5f);
            for (int k = 1; k < BEADS - 1; k++) out(bead[k].p, b, k == BEADS / 2 ? 2.4f : 1.2f);
        }
        plugTurn += ((bead[BEADS / 2].p.x - b.neck.x) * .05f - plugTurn) * .2f;
    }
    if (along == BALLOON) {
        for (int k = 1; k < LINKS; k++) fly(link[k], k == LINKS - 1 ? -.085f : .04f, k == LINKS - 1 ? .955f : .93f);
        link[LINKS - 1].p.x += .010f * std::sin(s * .9f) - (link[LINKS - 1].p.x > -46 ? .035f : 0); link[LINKS - 1].p.z += .008f * std::sin(s * .7f + 1);
        for (int n = 0; n < 8; n++) {
            link[0].p = b.palm[0];
            for (int k = 1; k < LINKS; k++) tie(link[k - 1], link[k], k == LINKS - 1 ? 15.f : 8.4f, k == 1 ? 0 : k == LINKS - 1 ? .9f : .5f);
            // it bumps into the head, and rolls off it
            const V3 c = b.neck + V3{-std::sin(b.roll) * b.skullY, std::cos(b.roll) * b.skullY, 0}, R = {b.skull.x + 13.5f, b.skull.y + 15, b.skull.z + 13.5f};
            V3& p = link[LINKS - 1].p; const V3 q = {(p.x - c.x) / R.x, (p.y - c.y) / R.y, (p.z - c.z) / R.z};
            if (const float l = len(q); l < 1) { const V3 e = norm(q + V3{q.y < .3f ? -.25f * (1 - l) - (q.y < 0 ? .5f : 0) : 0, 0, 0} + V3{-.22f * std::fabs(q.z), 0, -.10f * q.z});      // never caught under the chin
                p = c + V3{e.x * R.x, e.y * R.y, e.z * R.z}; }
        }
    }
    if (along == BUBBLES) for (int k = 0; k < FOAM; k++) {
        Bubble& f = foam[k];
        if (!f.life) {                                                          // one gets loose now and then, and a lot of them when there is a stir
            if (rnd() < .006f + std::min(.06f, stir * .045f)) {
                const float a = rnd() * 2 * PI, h = rnd(); const V3 m = mix(b.hips, b.neck, h);
                f = {m + V3{19 * std::sin(a), 0, 16 * std::cos(a)}, {.18f * std::sin(a) + speed.x * .5f, .05f + speed.y * .4f, .14f * std::cos(a)}, 0, 3.0f + 5.2f * rnd() * rnd(), 0, 150 + std::rand() % 190};
            }
            continue;
        }
        f.t++;
        f.v = f.v * .965f + V3{.010f * std::sin(f.t * .06f + k * 2), .0150f - f.big * .0008f, .008f * std::cos(f.t * .05f + k)};
        f.p = f.p + f.v;
        const float grown = std::min(1.f, f.t / 26.f);
        f.r = f.big * (1 - (1 - grown) * (1 - grown));
        if (f.t >= f.life + 9) f.life = 0;
    }

    const V3 push = jolt * -1.f;                                                // what stands on the head is thrown the other way
    if (hat == NOODLES) for (int k = 0; k < 10; k++) {
        const float a = k * 2 * PI / 10, stiff = .030f + .012f * (k * 7 % 5) / 4;
        stalk[k][0].v += push.x * 1.5f + twist * 16 * std::cos(a) + d * 14 * std::cos(a); stalk[k][1].v += push.z * 1.5f - twist * 16 * std::sin(a) + (b.nod - 0) * .06f;
        stalk[k][0].v += .02f * std::sin(s * 1.4f + k * 1.9f); stalk[k][1].v += push.y * .35f * std::cos(a); stalk[k][0].v += push.y * .35f * std::sin(a);
        stalk[k][0].go(-b.roll * 14, stiff, .93f); stalk[k][1].go(0, stiff, .93f);
        for (int e = 0; e < 2; e++) stalk[k][e].x = std::clamp(stalk[k][e].x, -17.f, 17.f);
    }
    if (hat == FISHBOWL) {                                                      // the water stays level, or tries to
        tilt[0].v += push.x * .035f; tilt[1].v += push.z * .035f + b.nod * .002f;
        tilt[0].v += .0006f * std::sin(s * 1.3f);
        tilt[0].go(-b.roll, .034f, .962f); tilt[1].go(b.nod, .034f, .962f);
        for (Spring& e : tilt) e.x = std::clamp(e.x, -.42f, .42f);
        const float fright = std::fabs(tilt[0].v) + std::fabs(tilt[1].v);
        fishV += (.022f + std::min(.16f, fright * 3.2f) - fishV) * .05f; fish += fishV;
        fishUp += (1.6f * std::sin(s * .8f) - fishUp) * .05f;
    }
    if (hat == SPRINKLER) {
        armV += (.055f + std::min(.24f, stir * .22f) - armV) * .05f; arm += armV;
        const float hard = std::clamp(armV / .20f, .25f, 1.f);
        if (b.t % 2 == 0) {
            const int k = b.t / 2 % 3; const float a = arm + k * 2.094f; Drop& e = spray[nextDrop++ % SPRAY];
            e = {{15 * std::sin(a), crest + 14, 15 * std::cos(a)}, V3{std::sin(a), 0, std::cos(a)} * (.45f + 1.0f * hard) + V3{std::cos(a), 0, -std::sin(a)} * (armV * 4) + V3{0, .55f + .75f * hard, 0} + push * .4f, 1};
        }
        for (Drop& e : spray) if (e.t) { e.t++; e.v.y -= .062f; e.p = e.p + e.v; if (e.t > 46) e.t = 0; }
    }
    if (hat == BOARD) {                                                         // a ball on a board that gives: it never quite stops, and a jump sends it up
        tip.go(0, .16f, .90f);
        ballVy -= .070f - push.y * .85f; ballV += push.x * .55f - twist * 2.4f - b.roll * .02f - (ballX - 20) * .0016f; ballV *= .992f;
        ballX += ballV; ballY += ballVy; ballA -= ballV * .15f + .006f;
        if (ballX > 27) { ballX = 27; ballV = -std::fabs(ballV) * .6f; } if (ballX < 8) { ballX = 8; ballV = std::fabs(ballV) * .6f; }
        const float on = tip.x * (ballX + 6) * (ballX + 6) / 1000;
        if (ballY < on) {
            if (ballVy < 0) { tip.v += ballVy * .95f; ballVy = std::clamp(-ballVy * .90f, 1.02f, 2.5f); squash = std::max(squash, .30f); }
            ballY = on;
        }
        if (ballY > 26) { ballY = 26; ballVy = std::min(ballVy, 0.f); }
        squash *= .80f;
    }
}

Mesh Dangle::round(const Body& b, u32 fav) const {
    if (along < 0 || was < 0) return {};
    Builder q; q.m = along == CAPE ? fresh(420, 1800) : along == BUBBLES ? fresh(FOAM * 96, FOAM * 480) : fresh(420, 1900);
    if (!q.m.v) return {};
    if (along == CAPE) {
        V3 n[NY][NX];
        for (int j = 0; j < NY; j++) for (int k = 0; k < NX; k++) n[j][k] = norm(cross(cloth[j][std::min(k + 1, NX - 1)].p - cloth[j][std::max(k - 1, 0)].p, cloth[std::min(j + 1, NY - 1)][k].p - cloth[std::max(j - 1, 0)][k].p));
        for (int j = 0; j < NY - 1; j++) for (int k = 0; k < NX - 1; k++) {     // a towel: stripes along it, a band across near the hem
            const u32 c = j == NY - 3 ? WHITE : j == NY - 2 ? fav : k % 2 ? WHITE : fav;
            const int o = q.v;
            for (int e = 0; e < 4; e++) { const int y = j + e / 2, x = k + e % 2; q.m.v[q.v++] = {cloth[y][x].p, n[y][x], .5f, .5f, c}; }
            for (int e : {0, 1, 2, 1, 3, 2}) q.m.i[q.i++] = (u16)(o + e);
        }
        const V3 a = cloth[0][0].p, e = cloth[0][NX - 1].p, knot = b.neck + V3{0, -8, 13 + b.girth};
        for (V3 s : {a, e}) { const V3 p[4] = {s, mix(s, knot, .5f) + V3{(s.x > b.neck.x ? 1.f : -1.f) * 1.5f, 0, 3}, knot, knot + V3{s.x > b.neck.x ? 3.4f : -3.4f, -8, 1}}; const float r[4] = {2.6f, 2.3f, 2.2f, 2.8f}; q.tube(p, r, 4, 6, WHITE, .6f); }
        q.ball(knot, {1, 0, 0}, 2.9f, 1, WHITE);
    }
    if (along == PLUG) {
        V3 p[2 * BEADS - 1]; float r[2 * BEADS - 1];
        for (int k = 0; k < 2 * BEADS - 1; k++) p[k] = k % 2 ? mix(bead[k / 2].p, bead[k / 2 + 1].p, .5f) : bead[k / 2].p, r[k] = k % 2 ? .45f : 1.35f;
        q.tube(p, r, 2 * BEADS - 1, 5, STEEL);
        const V3 m = bead[BEADS / 2].p, o = norm(V3{m.x - b.neck.x, 0, (m.z - b.hips.z) * 1.4f}), down = norm(m - (bead[BEADS / 2 - 1].p + bead[BEADS / 2 + 1].p) * .5f + V3{0, -.6f, 0});
        V3 e[11]; float er[11]; const V3 side = norm(cross(down, o));
        for (int k = 0; k < 11; k++) { const float a = 2 * PI * k / 10; e[k] = m + down * (1.4f + 2.2f * std::cos(a)) + side * (2.2f * std::sin(a)) + o * .6f; er[k] = .6f; }
        q.tube(e, er, 11, 4, BRASS);                                            // the eye it hangs by
        const V3 c = m + down * 10; const V3 t[6] = {c - o * 2.6f, c - o * 2.5f, c + o * 1.0f, c + o * 1.2f, c + o * 2.6f, c + o * 2.7f}; const float w[6] = {.1f, 6.0f, 7.2f, 8.2f, 8.0f, .1f};
        q.tube(t, w, 6, 14, RUBBER);
        const V3 t2[3] = {c + o * 2.6f, c + o * 3.3f, c + o * 3.4f}; const float w2[3] = {4.4f, 3.8f, .1f}; q.tube(t2, w2, 3, 12, STEEL);
    }
    if (along == BALLOON) {
        const V3 c = link[LINKS - 1].p, up = norm(c - link[LINKS - 2].p + V3{0, 6, 0});
        V3 p[LINKS + 1]; float r[LINKS + 1];
        for (int k = 0; k < LINKS - 1; k++) p[k] = link[k].p, r[k] = .55f;
        p[LINKS - 1] = c - up * 13.6f; r[LINKS - 1] = .55f;
        q.tube(p, r, LINKS, 4, WHITE);
        const V3 t[3] = {c - up * 15, c - up * 13.8f, c - up * 11}; const float w[3] = {2.2f, .9f, 2.6f}; q.tube(t, w, 3, 7, RED);
        static const u32 col[8] = {RED, WHITE, YELLOW, WHITE, BLUE, WHITE, GREEN, WHITE};
        gores(q, c, up, .4f + c.x * .02f, 11.5f, 1.10f, col, 8);
    }
    if (along == BUBBLES) for (const Bubble& f : foam) {
        if (!f.life) continue;
        const float gone = std::max(0, f.t - f.life) / 9.f, r = f.r * (1 + .55f * gone), a = 1 - gone, w = .06f * std::sin(f.t * .16f);
        const int from = q.v;
        q.ball(f.p, {0, 1, 0}, r, 1 + w, 0xFFF8E8C8);
        for (int k = from; k < q.v; k++) { const V3 n = q.m.v[k].n; const float edge = 1 - std::fabs(n.z); q.m.v[k].c = see(n.y > .3f && n.x < 0 ? 0xFFF8D0F0 : n.x > .4f ? 0xFFF0F0B0 : 0xFFFFF0D8, a * (.26f + .62f * edge * edge)); }
        if (a > .4f) { const int k = q.v; q.ball(f.p + V3{-r * .42f, r * .46f, r * .62f}, {0, 0, 1}, r * .20f, .6f, WHITE); for (int e = k; e < q.v; e++) q.m.v[e].c = see(WHITE, a); }
    }
    if (q.v > (along == CAPE ? 420 : along == BUBBLES ? FOAM * 96 : 420) || q.i > (along == CAPE ? 1800 : along == BUBBLES ? FOAM * 480 : 1900)) test::log("CHECK what comes along %d: %d %d", along, q.v, q.i);
    trim(q.m, q.v, q.i);
    return q.m;
}

Mesh Dangle::top(const Body& b) const {
    if (was < 0 || (hat != NOODLES && hat != FISHBOWL && hat != SPRINKLER && hat != BOARD)) return {};
    constexpr int V = 700, I = 3400;
    Builder q; q.m = fresh(V, I);
    if (!q.m.v) return {};
    const V3 R = b.skull;
    if (hat == NOODLES) {
        static const u32 col[4] = {RED, YELLOW, BLUE, GREEN};
        for (int k = 0; k < 10; k++) {
            const float a = (k + .5f) * 2 * PI / 10, front = std::max(0.f, std::cos(a)), th = k % 2 ? .24f : .44f, L = 34 + k * 5 % 9;
            const V3 root = {R.x * th * std::sin(a), crest - 4 - 9 * th, R.z * th * std::cos(a)}, dir = norm({std::sin(a) * .62f, 1, std::cos(a) * .55f - front * .18f});
            V3 p[8]; float r[8];
            for (int j = 0; j < 7; j++) {
                const float s = j / 6.f, s2 = s * s, droop = (.62f - .34f * front) * L * s2 * s;
                p[j] = root + dir * (L * s) + V3{stalk[k][0].x * s2 + std::sin(a) * droop * .45f, -droop - .018f * (std::fabs(stalk[k][0].x) + std::fabs(stalk[k][1].x)) * L * s2, stalk[k][1].x * s2 + std::cos(a) * droop * .3f};
                r[j] = 4.0f;
            }
            p[7] = p[6] + norm(p[6] - p[5]) * .4f; r[7] = 1.5f;
            const int from = q.v;
            q.tube(p, r, 8, 7, col[k % 4]);
            for (int e = q.v - 7; e < q.v; e++) q.m.v[e].c = 0xFF605850;        // the hole at its end
            (void)from;
        }
    }
    if (hat == FISHBOWL) {
        const float mid = crest + BOWL - 3;
        const float a = fish, far = 9.5f; const V3 at = {far * std::sin(a), mid - 4 + fishUp + 2 * tilt[0].x, far * std::cos(a)}, to = {std::cos(a), 0, -std::sin(a)}, in = V3{std::sin(a), 0, std::cos(a)} * -1.f;
        const float wag = std::sin(was * (.16f + fishV * 1.6f)) * (.5f + fishV * 4);
        const V3 p[7] = {at + to * 6.2f, at + to * 5, at + to * 2, at - to * 1.5f + in * (.4f * wag), at - to * 4.4f + in * (1.2f * wag), at - to * 5.6f + in * (1.8f * wag), at - to * 9.4f + in * (4 * wag)}; const float r[7] = {.3f, 2, 3.7f, 3.4f, 1.6f, 1.2f, .4f};
        q.tube(p, r, 6, 8, ORANGE);
        const V3 up = {0, 1, 0};
        for (int s = -1; s <= 1; s += 2) { const int o = q.v; for (V3 e : {p[5], p[6] + up * (4.2f * s), p[6] - to * -1.6f + up * (.6f * s)}) q.m.v[q.v++] = {e, in, .5f, .5f, 0xFF50A8FF}; for (int e : {0, 1, 2}) q.m.i[q.i++] = (u16)(o + e); }
        { const int o = q.v; for (V3 e : {at + to * 2.4f + up * 3.2f, at - to * 2.6f + up * 6 + in * (.8f * wag), at - to * 3.2f + up * 2}) q.m.v[q.v++] = {e, in, .5f, .5f, 0xFF50A8FF}; for (int e : {0, 1, 2}) q.m.i[q.i++] = (u16)(o + e); }
        for (int s = -1; s <= 1; s += 2) q.ball(at + to * 3.8f + in * (2.3f * s) + up * .9f, in, .9f, .8f, 0xFF30200C);
        constexpr int N = 18, M = 6; const int base = q.v;                      // the water, from the sand up to its own level
        for (int j = 0; j < M; j++) for (int k = 0; k < N; k++) {
            const float g = 2 * PI * k / N, sn = std::sin(g), cs = std::cos(g), level = std::min(12.f, WATER + (sn * tilt[0].x + cs * tilt[1].x) * BOWL + .5f * std::sin(g * 3 + was * .11f) * std::min(1.f, std::fabs(tilt[0].v) * 40)), y = -15 + (level + 15) * j / (M - 1.f), w = std::sqrt(std::max(4.f, BOWL * BOWL - y * y)) - .9f;
            q.m.v[q.v++] = {{w * sn, mid + y, w * cs}, norm({sn, y / BOWL, cs}), .5f, .5f, see(j == M - 1 ? 0xFFFFF0C8 : 0xFFE0A038, j == M - 1 ? .74f : .24f)};
        }
        for (int j = 0; j < M - 1; j++) for (int k = 0; k < N; k++) { const int e0 = base + j * N + k, e1 = base + j * N + (k + 1) % N; for (int e : {e0, e1, e0 + N, e1, e1 + N, e0 + N}) q.m.i[q.i++] = (u16)e; }
        const int c = q.v; q.m.v[q.v++] = {{0, mid + WATER, 0}, {0, 1, 0}, .5f, .5f, see(0xFFF8DC90, .50f)};
        for (int k = 0; k < N; k++) for (int e : {c, base + (M - 1) * N + k, base + (M - 1) * N + (k + 1) % N}) q.m.i[q.i++] = (u16)e;
    }
    if (hat == SPRINKLER) {
        const V3 hub = {0, crest + 12, 0};
        q.ball(hub, {0, 1, 0}, 3.6f, 1, RED);
        for (int k = 0; k < 3; k++) { const float a = arm + k * 2.094f; const V3 o = {std::sin(a), 0, std::cos(a)}, s = {std::cos(a), 0, -std::sin(a)}; const V3 p[4] = {hub + o * 2, hub + o * 10, hub + o * 14 + V3{0, .8f, 0} - s * .5f, hub + o * 15 + V3{0, 2.6f, 0} - s * 1.5f}; const float r[4] = {1.5f, 1.3f, 1.3f, .8f}; q.tube(p, r, 4, 6, BRASS); }
        for (const Drop& e : spray) if (e.t) {
            const V3 v = norm(e.v); const float w = 1.15f * std::min(1.f, e.t / 4.f) * std::min(1.f, (47 - e.t) / 9.f); const V3 p[3] = {e.p - v * 3.4f, e.p, e.p + v * .8f}; const float r[3] = {.1f, w, .2f * w};
            q.tube(p, r, 3, 5, SKY);
        }
    }
    if (hat == BOARD) {
        const float y = crest + 11; constexpr int N = 9; const float X0 = -25, X1 = 28;
        auto bend = [&](float x) { return x > -6 ? tip.x * (x + 6) * (x + 6) / 1000 : 0; };
        const int base = q.v;
        for (int j = 0; j < N; j++) {                                           // the board: a flat box that gives
            const float x = X0 + (X1 - X0) * j / (N - 1), h = y + bend(x), slope = x > -6 ? tip.x * (x + 6) / 500 : 0; const V3 n = norm({-slope, 1, 0});
            for (int e = 0; e < 8; e++) { static const float zy[8][4] = {{-7, .9f, 0, 1}, {7, .9f, 0, 1}, {7, .9f, 1, 0}, {7, -.9f, 1, 0}, {7, -.9f, 0, -1}, {-7, -.9f, 0, -1}, {-7, -.9f, -1, 0}, {-7, .9f, -1, 0}}; q.m.v[q.v++] = {{x, h + zy[e][1], zy[e][0]}, {n.x * zy[e][3], n.y * zy[e][3], zy[e][2]}, .5f, .5f, zy[e][3] > 0 ? j > N - 3 ? RED : 0xFFB0E6FA : 0xFF70A8D0}; }
        }
        for (int j = 0; j < N - 1; j++) for (int e = 0; e < 8; e += 2) { const int k = base + j * 8 + e; for (int o : {k, k + 1, k + 8, k + 1, k + 9, k + 8}) q.m.i[q.i++] = (u16)o; }
        for (int s = 0; s < 2; s++) { const int k = base + s * (N - 1) * 8; for (int o : {k, k + 1, k + 4, k, k + 4, k + 5}) q.m.i[q.i++] = (u16)o; }
        static const u32 col[6] = {RED, WHITE, BLUE, WHITE, YELLOW, WHITE};
        const float r = 6.6f; const V3 axis = norm({.25f, .2f, 1});
        gores(q, {ballX, y + 1 + ballY + r * (1 - squash), 0}, axis, ballA, r, 1, col, 6);
        const int nb = 6 * 21; for (int k = q.v - nb; k < q.v; k++) { V3& p = q.m.v[k].p; const float c = y + 1 + ballY; p.y = c + (p.y - c) * (1 - squash * .5f); p.x = ballX + (p.x - ballX) * (1 + squash * .35f); }
    }
    if (q.v > V || q.i > I) test::log("CHECK on the head %d: %d %d", hat, q.v, q.i);
    trim(q.m, q.v, q.i);
    return q.m;
}
