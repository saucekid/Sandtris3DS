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
// The comb jelly's way round its wearer: high behind the head, low in front of the chest, never before the face.
V3 combWay(V3 neck, float a, float s) { return neck + V3{(49 + 3 * std::sin(s * .37f)) * std::sin(a), -7 - 25 * std::cos(a) + 4 * std::sin(s * .9f), 40 * std::cos(a)}; }
u32 blend(u32 a, u32 b, float t) { u32 o = 0; for (int k = 0; k < 32; k += 8) { const float p = (float)(a >> k & 255), q = (float)(b >> k & 255); o |= (u32)(p + (q - p) * t) << k; } return o; }
constexpr u32 COMBS[4] = {RED, YELLOW, GREEN, BLUE}, DRAINED[5] = {WHITE, RED, YELLOW, BLUE, GREEN};
constexpr float GIRTH = 13.5f, TALLER = 1.34f;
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
    if (along == SCARF) for (Dot& d : rope) go(d);
    if (along == FLAGS) for (Dot& d : line) go(d);
    if (along == KEY || along == MEDAL) for (Dot& d : hung) go(d);
    if (along == SNAKE) crawl += a;
    if (along == COMB) { lap += a; swimAt = turned_(swimAt, a); swimV = turned_(swimV, a); mouth = turned_(mouth, a); for (auto& r : tail) for (Dot& d : r) go(d); }
    if (along == BUBBLES) for (auto& f : foam) f.p = turned_(f.p, a), f.v = turned_(f.v, a);
}
void Dangle::ropeAt(const Body& b, int k, V3& p) const {      // the floats that lie round the neck, from its left over the back to its right
    const float a = PI * (.24f + 1.52f * k / (ROUND - 1)), r = 12.6f + b.girth;
    p = b.neck + V3{-r * std::sin(a), -4.4f - 1.5f * std::cos(a), r * SIDEWAYS * std::cos(a) + .5f};
}
void Dangle::offHead(V3& p, const Body& b, float room) const {
    const V3 c = b.neck + V3{-std::sin(b.roll) * b.skullY, std::cos(b.roll) * b.skullY, 0}, R = {b.skull.x + room, b.skull.y + room, b.skull.z + room}, q = {(p.x - c.x) / R.x, (p.y - c.y) / R.y, (p.z - c.z) / R.z};
    if (len(q) < 1) { const V3 e = norm(q + V3{0, q.y < .2f ? -.30f : .25f, .35f}); p = c + V3{e.x * R.x, e.y * R.y, e.z * R.z}; }      // to the front, and below the chin or over the top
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
    for (int k = 0; k < FLOATS; k++) {
        const int side = (FLOATS - ROUND) / 2; V3 p;
        if (k < side) { ropeAt(b, 0, p); p.y -= 6.3f * (side - k); p.z += 5; } else if (k >= side + ROUND) { ropeAt(b, ROUND - 1, p); p.y -= 6.3f * (k - side - ROUND + 1); p.z += 5; } else ropeAt(b, k - side, p);
        rope[k] = {p, p};
    }
    for (int k = 0; k < LINE; k++) { const float u = k / (LINE - 1.f); const V3 p = mix(b.palm[0], b.palm[1], u) + V3{0, -34 * std::sin(PI * u), 14 * std::sin(PI * u)}; line[k] = {p, p}; }
    for (int k = 0; k < 3; k++) { const V3 p = b.palm[1] + V3{0, -5.f * k, 0}; hung[k] = {p, p}; }
    if (along == MEDAL) { const V3 p = b.neck + V3{0, -22, 16}; hung[0] = {p, p}; }
    for (auto& g : grain) g.t = 0;
    if (along == SNAKE) crawl = .62f, rear = 0, stretch = 1, stretchV = fright = 0, cycle = 0;
    if (along == COMB) { lap = -.9f; flash = 0; swimAt = combWay(b.neck, lap, 0); swimV = {}; mouth = {0, 1, 0}; for (int e = 0; e < 2; e++) for (int k = 0; k < FISHING; k++) { const V3 p = swimAt + V3{e ? 4.f : -4.f, -3.f * k, 0}; tail[e][k] = {p, p}; } }
    lastHand = b.palm[0];
    last = b.neck; speed = jolt = {}; yaw = b.yaw; lastTurn = b.turn;
}
// It lies round the feet, the tail further out than the neck, and what follows goes where the front went. Its neck stands up out of that.
V3 Dangle::snakeAt(float k) const {
    constexpr float PITCH = 5.4f, NECK = 5;
    const float along_ = std::max(k, 0.f), s = (k < NECK ? along_ + (NECK - along_) * rear : k) * PITCH * stretch;
    const float a = crawl - s / 31, r = 27 + s * .035f + 2.4f * std::sin(a * 5) * std::min(1.f, s / 14), sn = std::sin(a), cs = std::cos(a);
    V3 p = {r * sn, FLOOR + 3.4f, r * .82f * cs};
    if (k < NECK) {                                                            // up, a little back, and over to look outward
        const float u = (NECK - k) / 8, sway = 3.6f * std::sin(was * .034f) * u * u, out = 17 * u * u * u - 5 * std::sin(u * PI);
        p = p + V3{sn * out + cs * sway, 34 * std::sin(u * 1.78f), cs * out - sn * sway} * rear;
        if (k < 0) p = p + V3{cs, 0, -sn} * (-k * PITCH * (1 - rear));
    }
    return p;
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
    if (along == SCARF) {
        constexpr int side = (FLOATS - ROUND) / 2;
        for (int k = 0; k < FLOATS; k++) if (k < side || k >= side + ROUND) fly(rope[k], .13f, .955f);
        for (int n = 0; n < 7; n++) {
            for (int k = 0; k < ROUND; k++) ropeAt(b, k, rope[side + k].p);
            for (int k = side - 1; k >= 0; k--) tie(rope[k + 1], rope[k], 6.3f, k == side - 1 ? 0 : .4f), tie(rope[FLOATS - 2 - k], rope[FLOATS - 1 - k], 6.3f, k == side - 1 ? 0 : .4f);
            for (int k = 0; k < FLOATS; k++) if (k < side || k >= side + ROUND) { out(rope[k].p, b, 3.4f); rope[k].p.z = std::max(rope[k].p.z, b.hips.z + 2); rope[k].p.y = std::max(rope[k].p.y, FLOOR + 3); }
        }
    }
    if (along == FLAGS) {
        for (int k = 1; k < LINE - 1; k++) fly(line[k], .11f, .95f), line[k].p.z += .010f * std::sin(s * 1.6f + k * .8f);
        for (int n = 0; n < 9; n++) {
            line[0].p = b.palm[0]; line[LINE - 1].p = b.palm[1];
            for (int k = 1; k < LINE; k++) tie(line[k - 1], line[k], 6.4f, k == 1 ? 0 : k == LINE - 1 ? 1 : .5f);
            for (int k = 1; k < LINE - 1; k++) { V3& p = line[k].p; out(p, b, 1.6f); offHead(p, b, 3); p.y = std::max(p.y, FLOOR + 12); }
        }
    }
    if (along == MEDAL) {                                                       // it hangs from both ends of its ribbon, knocks against the chest and swings
        fly(hung[0], .17f, .962f);
        V3 l, r; ropeAt(b, 0, l); ropeAt(b, ROUND - 1, r);
        for (int n = 0; n < 6; n++) {
            for (V3 e : {l, r}) { const V3 d = hung[0].p - e; const float far = len(d); if (far > 19.5f) hung[0].p = e + d * (19.5f / far); }
            out(hung[0].p, b, 2.4f); hung[0].p.z = std::max(hung[0].p.z, b.hips.z + 6);
        }
    }
    if (along == SNAKE) {                                                       // it looks about for a while, then goes once round. A start pulls its coils apart
        const int c = cycle++ % 1020;
        const float go = c < 560 ? 0 : std::sin(PI * (c - 560) / 460.f);
        crawl += go * go * (2 * PI / 230);
        const float shock = std::max(0.f, len(jolt) - .9f);
        fright = std::min(1.f, fright * .97f + shock * .35f);
        rear += (std::max(b.low ? 0.f : go > .02f ? .16f : 1.f, b.low ? 0.f : fright) - rear) * .06f;
        stretchV += (1 - stretch) * .10f + shock * .045f; stretchV *= .90f; stretch = std::clamp(stretch + stretchV, .82f, 1.30f);
    }
    if (along == KEY) {
        for (int k = 1; k < 3; k++) fly(hung[k], .16f, .965f);
        for (int n = 0; n < 6; n++) {
            hung[0].p = b.palm[1] - b.fore[1] * 6.4f + V3{0, -4.8f, 0};
            tie(hung[0], hung[1], 3.6f, 0); tie(hung[1], hung[2], 6.5f, .35f);
            for (int k = 1; k < 3; k++) { out(hung[k].p, b, 2.6f); offHead(hung[k].p, b, 3); hung[k].p.y = std::max(hung[k].p.y, FLOOR + 6); }
        }
    }
    if (along == COMB) {                                                        // it goes round on a slant, mouth first, now faster, now slower. A drain makes it dart
        lap += .0085f + .0055f * std::sin(s * .43f) + .020f * flash * flash;
        const V3 to = combWay(b.neck, lap, s) - swimAt;
        swimV = (swimV + to * .012f) * .90f; swimAt = swimAt + swimV;
        mouth = norm(mouth + (norm(swimV * 1.6f + V3{.10f * std::sin(s * 1.3f), .75f, 0}) - mouth) * .05f);
        roll_ += .006f + .03f * flash; flash = std::max(0.f, flash - 1 / 90.f);
        V3 side, back; jelly(side, back);
        for (int e = 0; e < 2; e++) {
            const V3 at = swimAt + side * (e ? 9.f : -9.f) - mouth * 8; tail[e][0] = {at, at};
            for (int k = 1; k < FISHING; k++) fly(tail[e][k], .012f, .90f), tail[e][k].p.x += .02f * std::sin(s * 2.1f + k * .8f + e * 2);
            for (int n = 0; n < 3; n++) for (int k = 1; k < FISHING; k++) tie(tail[e][k - 1], tail[e][k], 4.6f, k == 1 ? 0 : .4f);
        }
    }
    if (along == HANDFUL) {                                                     // it runs through the fingers, and a swing of the arm throws it
        static constexpr u32 COL[4] = {RED, YELLOW, BLUE, GREEN};
        const V3 h = b.palm[0], went = h - lastHand; lastHand = h;
        const float fast = len(went);
        const int many = fast > 1.6f ? 2 : b.t % 2;
        for (int k = 0; k < many; k++) grain[poured++ % GRAINS] = {h + b.fore[0] * 2.5f + V3{rnd() * 5 - 2.5f, -3.5f, rnd() * 4 - 1}, went * .75f + V3{rnd() * .24f - .12f, -.05f, .05f + rnd() * .16f}, 1, COL[std::rand() % 4]};
        for (auto& g : grain) if (g.t) {
            g.v.y -= .075f; g.p = g.p + g.v; g.t++;
            if (g.p.y < FLOOR && g.v.y < -.5f) { if (g.t < 200) g.v = {g.v.x * .5f + rnd() * .5f - .25f, .35f + .3f * rnd(), g.v.z * .5f}, g.t = 200; else g.t = 0; }      // one small hop where it lands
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

void Dangle::jelly(V3& side, V3& back) const {
    const V3 u = norm(cross(mouth, {0, 0, 1})), w = cross(mouth, u);
    side = u * std::cos(roll_) + w * std::sin(roll_); back = cross(mouth, side);
}
// Eight combs from its mouth to its tail, and light running down them: the four sands in turn, or all of it the one that was just drained.
Mesh Dangle::glow(const Body& b) const {
    if (along != COMB || was < 0) return {};
    constexpr int ROWS_ = 8, PLATES = 8;
    Builder q; q.m = fresh(ROWS_ * PLATES * 4 + 48, ROWS_ * PLATES * 6 + 240);
    if (!q.m.v) return {};
    V3 side, back; jelly(side, back);
    const float on = std::min(1.f, flash * 2.5f), t = (float)was;
    const V3 toward = turned_({0, 0, 1}, b.yaw);
    q.ball(swimAt, toward, 20.f + 5 * b.deep + 9 * flash, .3f, see(blend(0xFFFFD8A0, DRAINED[hue], on), .10f + .10f * b.deep + .28f * flash));
    for (int k = 0; k < q.v; k++) { const V3 e = q.m.v[k].p - swimAt, r = e - toward * dot(e, toward); const float u = std::max(0.f, 1 - len(r) / (20.f + 5 * b.deep + 9 * flash)); q.m.v[k].c = see(q.m.v[k].c, (q.m.v[k].c >> 24) / 255.f * 1.9f * u); }      // softer towards its rim
    for (int m = 0; m < ROWS_; m++) {
        const float a = 2 * PI * m / ROWS_; const V3 o = side * std::cos(a) + back * std::sin(a), x = cross(mouth, o);
        for (int j = 0; j < PLATES; j++) {
            const float th = PI * (.15f + .66f * j / (PLATES - 1)), run = j * .8f - t * (.10f + .10f * on) + (m & 1) * .5f, p = .5f + .5f * std::sin(run);
            const V3 n = norm(mouth * (std::cos(th) / TALLER) + o * std::sin(th));
            const V3 c = swimAt + mouth * (GIRTH * TALLER * std::cos(th)) + o * (GIRTH * std::sin(th)) + n * .7f, w = x * (.9f + 1.5f * std::sin(th)), h = norm(cross(x, n)) * 1.45f;
            const float f = j * .30f - t * .017f + m * .12f; const int k = (int)std::floor(f) & 3;
            const u32 own = blend(COMBS[k], COMBS[(k + 1) & 3], std::clamp((f - std::floor(f) - .7f) / .3f, 0.f, 1.f));
            const u32 col = see(blend(blend(own, DRAINED[hue], on), 0xFFFFFFFF, .60f * p * p * p * p), .75f + .25f * p);
            const int v0 = q.v;
            for (const V3& e : {c - w - h, c + w - h, c + w + h, c - w + h}) q.m.v[q.v++] = {e, n, .5f, .5f, col};
            for (int e : {0, 1, 2, 0, 2, 3}) q.m.i[q.i++] = (u16)(v0 + e);
        }
    }
    trim(q.m, q.v, q.i); return q.m;
}
Mesh Dangle::round(const Body& b, u32 fav) const {
    if (along < 0 || was < 0) return {};
    Builder q; q.m = along == CAPE ? fresh(420, 1800) : along == SCARF ? fresh(460, 2200) : along == BUBBLES ? fresh(FOAM * 96, FOAM * 480) : along == SNAKE ? fresh((COILS + 5) * (TURNS * 4 + 6) + 200, (COILS + 5) * (TURNS * 24 + 36) + 1000) : fresh(420, 1900);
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
    if (along == COMB) {
        for (int e = 0; e < 2; e++) { V3 p[FISHING]; float r[FISHING]; for (int k = 0; k < FISHING; k++) p[k] = tail[e][k].p, r[k] = 1.3f - .09f * k; q.tube(p, r, FISHING, 4, 0xFFE6D2FF); }
        { const V3 g[4] = {swimAt + mouth * 15, swimAt + mouth * 7, swimAt - mouth * 3, swimAt - mouth * 10}; const float r[4] = {1.f, 3.6f, 2.4f, .5f}; q.tube(g, r, 4, 6, 0xFFD8B4FF); }      // what it ate goes down there
        const int from = q.v; q.ball(swimAt, mouth, GIRTH, TALLER, 0xFFDC6E46);
        const V3 toward = turned_({0, 0, 1}, b.yaw);
        for (int k = from; k < q.v; k++) { const float edge = 1 - std::fabs(dot(q.m.v[k].n, toward)); q.m.v[k].c = see(blend(0xFFD2643C, 0xFFFFF0C8, edge * edge * (q.m.v[k].n.y > 0 ? 1 : .6f)), .50f + .45f * edge * edge); }
    }
    if (along == SCARF) {
        for (int k = 0; k < FLOATS; k++) {                                       // each float along the rope, with grooves you can see at its ends
            const V3 d = norm(rope[std::min(k + 1, FLOATS - 1)].p - rope[std::max(k - 1, 0)].p), c = rope[k].p; const V3 p[4] = {c - d * 2.9f, c - d * 1.9f, c + d * 1.9f, c + d * 2.9f}; const float r[4] = {1.5f, 3.4f, 3.4f, 1.5f};
            q.tube(p, r, 4, 6, k / 2 % 2 ? WHITE : RED);
        }
        for (int e = 0; e < 2; e++) { const Dot &a = rope[e ? FLOATS - 1 : 0], &z = rope[e ? FLOATS - 2 : 1]; const V3 d = norm(a.p - z.p), p[3] = {a.p + d * 2.4f, a.p + d * 6.5f, a.p + d * 6.8f}; const float r[3] = {.8f, 1.2f, .2f}; q.tube(p, r, 3, 5, STEEL); }
    }
    if (along == FLAGS) {
        V3 p[LINE]; float r[LINE]; for (int k = 0; k < LINE; k++) p[k] = line[k].p, r[k] = .6f;
        q.tube(p, r, LINE, 4, WHITE);
        static constexpr u32 COL[6] = {RED, WHITE, BLUE, YELLOW, WHITE, GREEN};
        for (int k = 0; k < 6; k++) {
            const V3 a = line[k * 2].p, e = line[k * 2 + 1].p, m = line[k * 2 + 1].p, lag = (line[k * 2 + 1].p - line[k * 2 + 1].q) * -1.6f, a2 = mix(a, e, .12f), e2 = mix(e, line[k * 2 + 2].p, .72f), tip = m + norm(V3{lag.x, -3, lag.z + .5f * std::sin(was * .05f + k)}) * 12.5f;
            const V3 n = norm(cross(e2 - a2, tip - a2)) * -1.f; const int o = q.v;
            for (V3 g : {a2, m, e2, tip}) q.m.v[q.v++] = {g, n.z < 0 ? n * -1.f : n, .5f, .5f, COL[k]};
            for (int g : {0, 3, 1, 1, 3, 2}) q.m.i[q.i++] = (u16)(o + g);
        }
    }
    if (along == KEY) {
        const V3 f = b.fore[1], c = b.palm[1] - f * 6.4f, side = norm(std::fabs(f.x) > .9f ? cross(f, {0, 0, 1}) : cross(f, {1, 0, 0})), up = cross(f, side);
        V3 p[13]; float r[13]; for (int k = 0; k < 13; k++) { const float a = 2 * PI * k / 12; p[k] = c + side * (5.6f * std::sin(a)) + up * (5.6f * std::cos(a)); r[k] = 1.7f; }
        q.tube(p, r, 13, 5, RED);
        const V3 g = hung[2].p, d = norm(g - hung[1].p), w = norm(V3{1, 0, 0} - d * d.x), n = cross(w, d) * -1.f;
        { const V3 l[2] = {hung[0].p + V3{0, .8f, 0}, g - d * 4}; const float t[2] = {.7f, .7f}; q.tube(l, t, 2, 4, STEEL); }
        { const V3 k = g - w * 2.6f; const V3 l[4] = {k - d * 3.2f, k - d * 3, k + d * 7.5f, k + d * 7.7f}; const float t[4] = {.2f, 1.3f, 1.3f, .2f}; q.tube(l, t, 4, 5, STEEL); q.ball(k - d * 2.4f, n, 2.9f, .4f, STEEL); const V3 h[2] = {k + d * 6, k + d * 6 - w * 3.4f}; const float t2[2] = {1, .9f}; q.tube(h, t2, 2, 4, STEEL); }
        const V3 m = g + w * 3.4f + d * 1.5f;                                    // the tag with its number, 6
        auto plate = [&](float x0, float y0, float x1, float y1, float z, u32 col) { for (int s : {1, -1}) { const int o = q.v; for (V3 e : {m + w * x0 + d * y0, m + w * x1 + d * y0, m + w * x0 + d * y1, m + w * x1 + d * y1}) q.m.v[q.v++] = {e + n * (z * s), n * (float)s, .5f, .5f, col}; for (int e : {0, 1, 2, 1, 3, 2}) q.m.i[q.i++] = (u16)(o + e); } };
        plate(-3.4f, -4.4f, 3.4f, 4.6f, .8f, YELLOW);
        for (auto& e : (const float[6][4]){{-1.5f, -2.6f, 1.5f, -1.8f}, {-1.5f, -2.6f, -.7f, 2.8f}, {-1.5f, 2, 1.5f, 2.8f}, {-1.5f, -.4f, 1.5f, .4f}, {.7f, -.4f, 1.5f, 2.8f}, {-.1f, 0, .1f, .1f}}) plate(e[0], e[1], e[2], e[3], 1.1f, 0xFF342606);
    }
    if (along == SNAKE) {
        // one long wire, wound up: so many turns, a little thinner at the tail. Behind it a dark core, or one could look through
        auto frame = [&](float k, V3& c, V3& u, V3& w, V3& d) {
            c = snakeAt(k); d = norm(snakeAt(k - .3f) - snakeAt(k + .3f));
            const V3 o = norm(V3{c.x, 0, c.z}); u = norm(o - d * dot(o, d)); w = cross(d, u);
        };
        constexpr int FROM = -3; const int all = COILS - FROM;
        static V3 p[(COILS + 5) * TURNS]; static float r[(COILS + 5) * TURNS];
        V3 C[COILS + 5], U[COILS + 5], D[COILS + 5]; for (int k = 0; k <= all; k++) { V3 w; frame((float)(FROM + k), C[k], U[k], w, D[k]); }      // worked out once a coil: all the sines are what takes long
        static float co[TURNS], si[TURNS]; if (!co[0]) for (int k = 0; k < TURNS; k++) co[k] = std::cos(2 * PI * k / TURNS), si[k] = std::sin(2 * PI * k / TURNS);
        int n = 0;
        for (int k = 0; k <= all * TURNS; k++) {
            const int j = std::min(k / TURNS, all - 1); const float at = FROM + k / (float)TURNS, f = k / (float)TURNS - j, big = 3.3f * std::min(1.f, .62f + (COILS - at) * .10f); const V3 bow = (D[j] - D[j + 1]) * (f * (1 - f) * .7f), c = mix(C[j], C[j + 1], f) + bow, u = norm(mix(U[j], U[j + 1], f)), w = cross(mix(D[j], D[j + 1], f), u);
            p[n] = c + u * (big * co[k % TURNS]) + w * (big * si[k % TURNS]); r[n++] = 1.05f;
        }
        const int v0 = q.v; q.tube(p, r, n, 4, STEEL);
        for (int k = v0; k < q.v; k++) { const V3 m = q.m.v[k].n; if (m.y > .35f) q.m.v[k].c = 0xFFF6F2E6; else if (m.y < -.3f) q.m.v[k].c = 0xFF9A8E70; }
        n = 0; for (int k = 0; k <= all; k++) p[n] = C[k], r[n++] = 2.2f * std::min(1.f, .62f + (COILS - FROM - k) * .10f);
        q.tube(p, r, n, 5, 0xFF6A5A3C);
        V3 c, u, w, d; frame(FROM, c, u, w, d);                                  // its head: a cone with a thread cut into it, and it turns while it goes
        { const V3 s[4] = {c - d * 2.f, c - d * 1.6f, c + d * 2.2f, c + d * 3.2f}; const float t[4] = {.2f, 5.0f, 5.4f, 3.6f}; q.tube(s, t, 4, 9, RED); }
        n = 0; for (int k = 0; k <= 20; k++) { const float g = k / 20.f, a = 2 * PI * 2.6f * g + crawl * 9, big = 4.6f * (1 - g * .88f); p[n] = c + d * (4.0f + 13.5f * g) + u * (big * std::cos(a)) + w * (big * std::sin(a)); r[n++] = 1.7f - .9f * g; }
        q.tube(p, r, n, 5, YELLOW);
        { const V3 s[2] = {c + d * 3, c + d * 15.5f}; const float t[2] = {3.2f, .4f}; q.tube(s, t, 2, 6, 0xFF1C78B4); }
        const float rattle = fright > .05f ? .5f * fright * std::sin(was * 1.3f) : 0;      // and at its other end the grip it is held by
        frame((float)COILS, c, u, w, d); const V3 back = norm(d * -1.f + V3{0, .55f, 0} + u * rattle);
        { const V3 s[5] = {c, c + back * 1.2f, c + back * 2, c + back * 9, c + back * 9.6f}; const float t[5] = {1.4f, 1.5f, 2.6f, 2.9f, .3f}; q.tube(s, t, 5, 7, RED); }
    }
    if (along == MEDAL) {
        const V3 m = hung[0].p, top = m + V3{0, 6.2f, -.6f};
        V3 l, r; ropeAt(b, 0, l); ropeAt(b, ROUND - 1, r);
        for (int k = 0; k < 3; k++) {                                            // the ribbon: three stripes of it round the neck and down
            V3 p[ROUND + 2]; float w[ROUND + 2]; const float off = (k - 1) * 1.7f;
            for (int e = 0; e < ROUND; e++) { ropeAt(b, e, p[e + 1]); const V3 away = norm(V3{p[e + 1].x - b.neck.x, 0, p[e + 1].z - b.neck.z}); p[e + 1] = p[e + 1] - away * 1.6f + (e == 0 || e == ROUND - 1 ? V3{e ? off : -off, 0, 0} : V3{0, -off, 0}); }
            p[0] = p[ROUND + 1] = top; p[0].x -= off * .5f; p[ROUND + 1].x += off * .5f;
            for (float& e : w) e = 1.05f;
            q.tube(p, w, ROUND + 2, 5, k == 1 ? WHITE : BLUE);
        }
        const V3 n = medalFace();
        q.ball(m, n, 8.2f, .24f, 0xFF1080C4); q.ball(m + n * .7f, n, 7.0f, .24f, 0xFF3CD4FF);
        { const int o = q.v; for (int k = 0; k < 12; k++) { const float a = 2 * PI * k / 12; const V3 s = norm(cross(V3{0, 1, 0}, n)), e = m + s * (8.1f * std::sin(a)) + cross(n, s) * (8.1f * std::cos(a)) + n * .4f; for (V3 d : {V3{1.5f, 0, 0}, V3{-1.5f, 0, 0}, V3{0, 1.5f, 0}, V3{0, -1.5f, 0}, V3{0, 0, 1.3f}}) q.m.v[q.v++] = {e + d, norm(d), .5f, .5f, k & 1 ? 0xFF1896D8 : 0xFF64E4FF}; }      // a milled edge
          for (int k = 0; k < 12; k++) for (int a : {0, 1}) for (int d : {2, 3}) for (int e : {a, d, 4}) q.m.i[q.i++] = (u16)(o + k * 5 + e); }
        const V3 a = norm(cross(V3{0, 1, 0}, n)), u = cross(n, a), c = m + n * 2.1f;      // on it: a bucket, and it is empty
        const V3 rim[2] = {c - a * 2.5f + u * 1.7f, c + a * 2.5f + u * 1.7f}, wall[2][2] = {{rim[0], c - a * 1.7f - u * 2.4f}, {rim[1], c + a * 1.7f - u * 2.4f}}, base[2] = {wall[0][1], wall[1][1]}; const float w[2] = {.62f, .62f};
        q.tube(rim, w, 2, 4, 0xFF0C5C98); q.tube(wall[0], w, 2, 4, 0xFF0C5C98); q.tube(wall[1], w, 2, 4, 0xFF0C5C98); q.tube(base, w, 2, 4, 0xFF0C5C98);
    }
    if (along == HANDFUL) {
        for (const auto& g : grain) if (g.t) {
            const int o = q.v; const float r = g.t < 200 ? 1.5f : std::max(.3f, 1.5f - (g.t - 200) * .09f);
            for (V3 n : {V3{1, 0, 0}, V3{-1, 0, 0}, V3{0, 1.2f, 0}, V3{0, -1.2f, 0}, V3{0, 0, 1}}) q.m.v[q.v++] = {g.p + n * r, norm(n), .5f, .5f, g.c};
            for (int a : {0, 1}) for (int c : {2, 3}) for (int e : {a, c, 4}) q.m.i[q.i++] = (u16)(o + e);
        }
        const V3 h = b.palm[0] + V3{0, 3.6f, 1.5f};                              // what it still holds
        for (int k = 0; k < 3; k++) q.ball(h + V3{(k - 1) * 3.f, k == 1 ? 1.4f : 0, k * .5f}, {0, 1, 0}, 3.1f, .8f, k == 0 ? RED : k == 1 ? YELLOW : BLUE);
    }
    if (q.v > q.m.nv || q.i > q.m.ni) test::log("CHECK what comes along %d: %d %d", along, q.v, q.i);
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
