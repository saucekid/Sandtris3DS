#include "views.h"
#include <algorithm>
#include <cmath>
using namespace scene;
// A place is laid out from the middle of the tank: x to the right and y up in pixels of the glass, which stands at z = 400;
// further back things are smaller, as they are. The window shows 120 x 216 of it. y = 0 is where the ground meets the sky.
namespace {
constexpr float LENS = 400, WIDE = 120, TALL = 216, SHEETW = 128, SHEETH = 512, SKY = 1950, PI_ = (float)M_PI;
gfx::Picture pic, tower, bricks, ripples;
struct Tint { float r, g, b; };
constexpr u32 rgb(int r, int g, int b, int a = 255) { return (u32)a << 24 | (u32)b << 16 | (u32)g << 8 | (u32)r; }
u32 mul(u32 c, float k) { u32 o = c & 0xFF000000; for (int q = 0; q < 24; q += 8) o |= (u32)std::min(255.f, (c >> q & 255) * k) << q; return o; }
u32 blend(u32 a, u32 b, float t) { t = std::clamp(t, 0.f, 1.f); u32 o = 0xFF000000; for (int q = 0; q < 24; q += 8) o |= (u32)((a >> q & 255) * (1 - t) + (b >> q & 255) * t) << q; return o; }
float to(float a, float b, float u) { return a + (b - a) * std::clamp(u, 0.f, 1.f); }
float loop(float v, float n) { v = std::fmod(v, n); return v < 0 ? v + n : v; }
float rnd(int k, int s = 0) { u32 h = (u32)(k * 73856093 ^ (s + 7) * 19349663) * 2654435761u; return (h >> 8 & 0xFFFF) / 65536.f; }
constexpr V3 SUN = {-.52f, .72f, -.46f};
// The light on a flat piece. It is worked out once and stays in its colour.
float light(V3 n) { return .60f + .52f * std::max(0.f, dot(n, SUN)); }

// ---- things that keep their shape
struct Model {
    std::vector<Vert> v; std::vector<u16> i;
    void tri(V3 a, V3 b, V3 c, u32 col, V3 from, float glow = 0) {      // facing away from `from`
        V3 n = norm(cross(b - a, c - a));
        if (dot(n, (a + b + c) * (1 / 3.f) - from) < 0) n = n * -1;
        col = mul(col, glow > 0 ? glow : light(n));
        for (V3 p : {a, b, c}) { i.push_back((u16)v.size()); v.push_back({p, n, 125.5f / SHEETW, 1 - 509.5f / SHEETH, col}); }
    }
    void quad(V3 a, V3 b, V3 c, V3 d, u32 col, V3 from, float glow = 0) { tri(a, b, c, col, from, glow); tri(b, d, c, col, from, glow); }
    void skin(V3 a, V3 b, V3 c, V3 d, u32 col, V3 from) {                 // the same with its corners shared, for what is only seen from far
        V3 n = norm(cross(b - a, c - a) + cross(d - b, c - b));
        if (dot(n, (a + d) * .5f - from) < 0) n = n * -1;
        for (int e : {0, 1, 2, 1, 3, 2}) i.push_back((u16)(v.size() + e));
        for (V3 p : {a, b, c, d}) v.push_back({p, n, 125.5f / SHEETW, 1 - 509.5f / SHEETH, mul(col, light(n))});
    }
    void box(V3 c, V3 h, u32 col, float glow = 0) {
        auto p = [&](int k) { return c + V3{k & 1 ? h.x : -h.x, k & 2 ? h.y : -h.y, k & 4 ? h.z : -h.z}; };
        static constexpr u8 f[6][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {0, 2, 4, 6}, {1, 3, 5, 7}, {2, 3, 6, 7}, {0, 1, 4, 5}};
        for (auto& q : f) quad(p(q[0]), p(q[1]), p(q[2]), p(q[3]), col, c, glow);
    }
};
Model fish, rider;

// ---- what is made anew for every frame
struct Painter {
    Mesh m; int nv = 0, ni = 0;
    bool open(int v, int i) { m = fresh(v, i); nv = ni = 0; return m.nv; }
    // Flat layers and sprites are placed in pixels of the tank from its top left, whatever their distance.
    void part(float x, float y, float w, float h, float z, float u, float v, float du, float dv, u32 top, u32 low) {
        if (y >= TALL || y + h <= 0 || x >= WIDE + 8 || x + w <= -8) return;
        const float k = z / LENS, x0 = (x - 60) * k, x1 = (x + w - 60) * k, y0 = (108 - y) * k, y1 = (108 - y - h) * k;
        quad({x0, y0, z}, {x1, y0, z}, {x0, y1, z}, {x1, y1, z}, u, v, du, dv, top, low);
    }
    void quad(V3 a, V3 b, V3 c, V3 d, float u, float v, float du, float dv, u32 top, u32 low) {
        if (nv + 4 > m.nv || ni + 6 > m.ni) return;
        const V3 n = {0, 0, -1};
        const float u0 = u / SHEETW, u1 = (u + du) / SHEETW, v0 = 1 - v / SHEETH, v1 = 1 - (v + dv) / SHEETH;
        m.v[nv] = {a, n, u0, v0, top}; m.v[nv + 1] = {b, n, u1, v0, top}; m.v[nv + 2] = {c, n, u0, v1, low}; m.v[nv + 3] = {d, n, u1, v1, low};
        for (int e : {0, 1, 2, 1, 3, 2}) m.i[ni++] = (u16)(nv + e);
        nv += 4;
    }
    // Any flat piece, with a colour at each corner and its own place on a picture that repeats (in turns of that picture, down).
    void face(V3 a, V3 b, V3 c, V3 d, float u0, float v0, float u1, float v1, u32 ca, u32 cb, u32 cc, u32 cd) {
        if (nv + 4 > m.nv || ni + 6 > m.ni) return;
        const V3 n = {0, 0, -1};
        m.v[nv] = {a, n, u0, 1 - v0, ca}; m.v[nv + 1] = {b, n, u1, 1 - v0, cb}; m.v[nv + 2] = {c, n, u0, 1 - v1, cc}; m.v[nv + 3] = {d, n, u1, 1 - v1, cd};
        for (int e : {0, 1, 2, 1, 3, 2}) m.i[ni++] = (u16)(nv + e);
        nv += 4;
    }
    void plain(V3 a, V3 b, V3 c, V3 d, u32 top, u32 low) { quad(a, b, c, d, 125.5f, 509.5f, 0, 0, top, low); }
    void layer(float y, int from, int rows, float z = SKY, float off = 0, u32 c = ~0u, bool on = false) {
        y = std::round(y); off = std::round(off);
        part(-6, y, SHEETW + 4, rows, z, off - 6, from, SHEETW + 4, rows, c, c);
        if (on && y + rows < TALL) part(-6, y + rows, SHEETW + 4, TALL - y - rows, z, off - 6, from + rows - .6f, SHEETW + 4, .2f, c, c);
    }
    void mote(V3 p, float s, u32 c) { s *= p.z / LENS * .5f; plain({p.x - s, p.y + s, p.z}, {p.x + s, p.y + s, p.z}, {p.x - s, p.y - s, p.z}, {p.x + s, p.y - s, p.z}, c, c); }      // so big on the glass
    void put(const Model& o, V3 at, float turn, float size, u32 c = 0, float haze = 0, float roll = 0) {      // a copy; c: seen through so much of that colour
        if (nv + (int)o.v.size() > m.nv || ni + (int)o.i.size() > m.ni) return;
        const float s = std::sin(turn) * size, k = std::cos(turn) * size, rs = std::sin(roll), rc = std::cos(roll);
        for (size_t q = 0; q < o.i.size(); q++) m.i[ni++] = (u16)(nv + o.i[q]);
        for (const Vert& a : o.v) { Vert b = a; const float x = a.p.x * rc - a.p.y * rs, y = a.p.x * rs + a.p.y * rc; b.p = {at.x + x * k + a.p.z * s, at.y + y * size, at.z - x * s + a.p.z * k}; if (haze > 0) b.c = blend(a.c, c, haze); m.v[nv++] = b; }
    }
};
struct Stage {
    views::Item* out; int n = 0; C3D_Mtx lean; const C3D_Tex* tex; Tint tone;
    // Each tank looks straight into its own place, wherever on the screen it hangs.
    void add(const Mesh& m, V3 at = {}, Tint c = {1, 1, 1}) {
        if (!m.ni || n == views::MOST) return;
        views::Item& o = out[n++];
        o.m = m; o.tex = tex;
        o.tint[0] = c.r * tone.r; o.tint[1] = c.g * tone.g; o.tint[2] = c.b * tone.b; o.tint[3] = 1;
        C3D_Mtx t; Mtx_Identity(&t); t.r[0].w = at.x; t.r[1].w = at.y; t.r[2].w = at.z;
        Mtx_Multiply(&o.at, &lean, &t);
    }
    void add(Painter& p, const C3D_Tex* with) { const C3D_Tex* was = tex; tex = with; add(p); tex = was; }      // null: no picture, only colours
    void add(Painter& p, Tint c = {1, 1, 1}) { trim(p.m, p.nv, p.ni); p.m.nv = p.nv; p.m.ni = p.ni; add(p.m, {}, c); }
};

// ---- the kelp forest
void kelp(Stage& s, float d, float t) {
    const float k = to(1, .55f, d / 11);
    constexpr u32 FAR_ = rgb(34, 92, 90);
    Painter p;
    if (!p.open(1500, 2600)) return;
    p.layer(0, 0, 216);
    static constexpr struct { float x, z; } stalk[8] = {{70, 1060}, {-96, 920}, {4, 830}, {88, 720}, {-52, 640}, {24, 560}, {-49, 455}, {47, 470}};
    for (int n = 0; n < 8; n++) {
        const float z = stalk[n].z, f = z / LENS, seg = 24 * f, haze = std::clamp((z - 430) / 780, 0.f, .8f), rise = d * 78;      // it goes up past you
        const int first = (int)std::floor((-125 * f - rise) / seg);
        auto at = [&](float y) { return V3{stalk[n].x + f * (6 * std::sin(t * .015f + y * .011f / f + n * 1.7f) + 2.4f * std::sin(t * .034f + y * .027f / f + n)), y + rise, z + 5 * f * std::sin(t * .012f + y * .01f + n)}; };
        const u32 stem = blend(rgb(24, 74, 58), FAR_, haze), lit = blend(rgb(64, 132, 88), FAR_, haze), dark = blend(rgb(28, 86, 66), FAR_, haze);
        for (int j = first; j < first + 12; j++) {
            const V3 a = at(j * seg), b = at((j + 1) * seg), w{1.5f * f, 0, 0};
            p.plain(b - w, b + w, a - w, a + w, stem, stem);
            for (int side = -1; side <= 1; side += 2) {                          // a blade each way, on its little float; each a little further round the stem
                const float turn = j * 1.9f + n + (side > 0 ? 0 : 2.6f), flap = .22f * std::sin(t * .026f + j * .9f + n + side), len_ = (24 + 9 * rnd(j, n)) * f;
                const V3 out{std::cos(turn * .5f) * side, -.30f + flap, .8f * std::sin(turn)}, root = mix(a, b, .3f + .4f * rnd(j + side, n)), tip = root + out * len_, mid = root + out * (len_ * .45f), up{0, 4.6f * f, 0};
                p.plain(mid + up, tip, root, mid - up * .8f, side > 0 ? lit : dark, dark);
            }
        }
    }
    const float a = t * .0052f;                                              // a shoal that swings round in the clearing
    for (int q = 0; q < 9; q++) {
        const float b = a - q % 3 * .11f - q * .02f, r = 74 + 9 * (q % 4);
        p.put(fish, {r * std::sin(b), -12 + 34 * std::sin(t * .0041f) + 13 * std::cos(q * 1.9f) + 1.4f * std::sin(t * .05f + q), 660 + 105 * std::cos(b)}, b, .8f, FAR_, .22f + .22f * std::cos(b), .05f * std::sin(t * .14f + q));
    }
    for (int q = 0; q < 6; q++) { const float y = loop(t * (.35f + .06f * q) + q * 53, 260) - 130; p.mote({(q - 2.5f) * 24 + 3 * std::sin(y * .07f + q), y, 430.f + 40 * q}, 1 + q % 2, rgb(196, 226, 208)); }
    s.add(p, {k, k, to(1, .7f, d / 11)});
}

// ---- the tower with the big slide
// A tube one can see through winds down round a mast, and the tank goes down past it. Its colours are its own: mauve, on tiles of a
// dark blue-green.
constexpr float TURN = 2 * PI_, PITCH = 196, ROUND = 82, MID = 655, BORE = 22;
constexpr u32 NIGHT = rgb(30, 44, 58), MAUVE = rgb(168, 130, 156), GLOW = rgb(228, 214, 226);
u32 clear(u32 c, float a) { return (c & 0xFFFFFF) | (u32)(255 * std::clamp(a, 0.f, 1.f)) << 24; }
void slide(Stage& s, float d, float t) {
    const float rise = d * 96, k = to(1, .74f, d / 11);
    Painter w, p;
    if (!w.open(16, 24) || !p.open(2100, 6200)) return;
    {                                                                      // the wall is far off and goes by slowly
        const float z = 1010, f = z / LENS, y1 = 112 * f, x = 66 * f, v = (rise - y1) / 232 + 40, h = 112 * f / 232;
        w.face({-x, y1, z}, {x, y1, z}, {-x, 0, z}, {x, 0, z}, .5f - x / 232, v, .5f + x / 232, v + h, rgb(66, 90, 98), rgb(66, 90, 98), rgb(46, 66, 80), rgb(46, 66, 80));
        w.face({-x, 0, z}, {x, 0, z}, {-x, -y1, z}, {x, -y1, z}, .5f - x / 232, v + h, .5f + x / 232, v + 2 * h, rgb(46, 66, 80), rgb(46, 66, 80), rgb(24, 36, 54), rgb(24, 36, 54));
        s.add(w, &tower.tex);
    }
    auto fog = [&](u32 c, float z) { return (blend(c, NIGHT, std::clamp((z - 590) / 250, 0.f, .60f)) & 0xFFFFFF) | (c & 0xFF000000); };
    {                                                                      // the mast: what is seen of a round pipe, with a collar at each turn
        constexpr float R = 7;
        static constexpr float lit[5] = {.50f, .86f, 1.f, .70f, .40f};
        for (int q = 0; q < 4; q++) {
            const float a = PI_ * (q / 4.f), b = PI_ * ((q + 1) / 4.f);
            auto at = [&](float ang, float y, float r) { return V3{-r * std::cos(ang), y, MID - r * std::sin(ang)}; };
            auto pipe = [&](float y1, float y0, float r, u32 c) { const u32 ca = mul(c, lit[q]), cb = mul(c, lit[q + 1]); p.face(at(a, y1, r), at(b, y1, r), at(a, y0, r), at(b, y0, r), 0, 0, 0, 0, ca, cb, ca, cb); };
            pipe(190, -190, R, rgb(74, 98, 108));
            for (float y = loop(rise + 30, PITCH) - 2 * PITCH; y < 200; y += PITCH) pipe(y + 7, y - 7, R + 3.5f, rgb(118, 92, 116));
        }
    }
    // The tube: rings of points along its way. What is far is drawn first, so that every layer shines through the one before it.
    constexpr int STEPS = 20, ARC = 9;
    const float seg = TURN / STEPS, reach = 116 * (MID + ROUND) / LENS + BORE;
    const int first = (int)std::floor((rise - reach) / PITCH * STEPS), rings = std::min(60, (int)(2 * reach / PITCH * STEPS) + 2);
    // A turn is always the same twenty steps, so what a ring looks like is worked out once: where its points are, and their colours seen from outside and from inside.
    static struct { V3 out, n[ARC], m[ARC]; u32 near_[ARC], far_[ARC], wet[ARC], b[2][ARC], line; } step[STEPS];
    static bool made = false;
    if (!made) {
        made = true;
        const V3 sun = norm({-.35f, .85f, -.4f});
        for (int j = 0; j < STEPS; j++) {
            auto& o = step[j];
            o.out = {std::cos(j * seg), 0, std::sin(j * seg)};
            o.line = fog(GLOW, MID + ROUND * o.out.z);
            for (int q = 0; q < ARC; q++) {
                const float a = TURN * q / ARC + .35f, e = a + TURN * .5f / ARC;
                o.n[q] = o.out * std::cos(a) + V3{0, std::sin(a), 0}; o.m[q] = o.out * std::cos(e) + V3{0, std::sin(e), 0};
                const float up = dot(o.n[q], sun), lift = .46f * std::max(0.f, up), z = MID + ROUND * o.out.z + o.n[q].z * BORE;
                u32 c = mul(MAUVE, .62f + lift);
                if (up > .78f) c = blend(c, GLOW, (up - .78f) * 2.6f);    // lighter along the top
                o.near_[q] = fog(clear(c, .50f + .35f * std::max(0.f, up)), z);
                o.far_[q] = fog(clear(mul(MAUVE, .44f + lift), .86f), z);
                o.wet[q] = fog(clear(blend(mul(MAUVE, .44f + lift), GLOW, .7f), .86f), z);
                for (int h = 0; h < 2; h++) o.b[h][q] = fog(mul(GLOW, h ? (.84f + .42f * std::max(0.f, up)) * .84f : .47f), z);
            }
        }
    }
    auto ring = [&](int j) -> auto& { return step[((first + j) % STEPS + STEPS) % STEPS]; };
    const int base = p.nv;
    bool nearer[60][ARC];
    for (int j = 0; j <= rings && p.nv + ARC <= p.m.nv; j++) {
        const auto& o = ring(j);
        const float a = (first + j) * seg;
        const V3 c{ROUND * o.out.x, rise - a / TURN * PITCH, MID + ROUND * o.out.z};
        const float run = std::clamp(std::sin(a * 4.1f - t * .13f) + .35f * std::sin(a * 9.f - t * .19f) - .35f, 0.f, 1.f);
        for (int q = 0; q < ARC; q++) {
            const V3 at = c + o.n[q] * BORE;
            const u32 k0 = dot(o.n[q], at) < 0 ? o.near_[q] : o.n[q].y < -.2f && run > 0 ? (blend(o.far_[q], o.wet[q], run) & 0xFFFFFF) | (o.far_[q] & 0xFF000000) : o.far_[q];      // water runs down inside
            p.m.v[p.nv++] = {at, o.n[q], 125.5f / SHEETW, 1 - 509.5f / SHEETH, k0};
        }
        if (j < rings) for (int q = 0; q < ARC; q++) nearer[j][q] = dot(o.m[q], c + o.m[q] * BORE) < 0;      // is that piece of it turned towards us?
    }
    const int have = (p.nv - base) / ARC - 1;
    auto belt = [&](bool front, bool here) {                               // a flange where two pieces of the tube meet; along the top runs a line of light
        for (int j = 0; j < have; j++) {
            const auto &o = ring(j), &o2 = ring(j + 1);
            if ((o.out.z < 0) != front) continue;
            const float y = rise - (first + j) * PITCH / STEPS;
            const V3 c{ROUND * o.out.x, y, MID + ROUND * o.out.z}, h = V3{-o.out.z, -PITCH / TURN / ROUND, o.out.x} * 2.45f;
            if ((first + j) % 4 == 0) for (int q = 0; q < ARC; q++) {
                const int n = (q + 1) % ARC;
                if (nearer[j][q] != here) continue;
                constexpr float R = BORE + 2.2f; const V3 u = c + o.n[q] * R, v = c + o.n[n] * R; const u32 k0 = o.b[here][q], k1 = o.b[here][n];
                p.face(u - h, v - h, u + h, v + h, 0, 0, 0, 0, k0, k1, mul(k0, .8f), mul(k1, .8f));
            }
            if (here) {
                constexpr float R = BORE + .6f, s0 = .852f, c0 = .523f, s1 = .771f, c1 = .637f;      // two lines close together, high on the side we see
                const V3 e = V3{ROUND * o2.out.x, y - PITCH / STEPS, MID + ROUND * o2.out.z};
                p.face(c + V3{0, s0 * R, -c0 * R}, e + V3{0, s0 * R, -c0 * R}, c + V3{0, s1 * R, -c1 * R}, e + V3{0, s1 * R, -c1 * R}, 0, 0, 0, 0, o.line, o2.line, o.line, o2.line);
            }
        }
    };
    auto shell = [&](bool front, bool here) {
        for (int j = 0; j < have; j++) if ((ring(j).out.z < 0) == front) for (int q = 0; q < ARC; q++) if (nearer[j][q] == here && p.ni + 6 <= p.m.ni) {
            const int a = base + j * ARC, b = a + ARC, n = (q + 1) % ARC;
            for (int e : {a + q, a + n, b + q, a + n, b + n, b + q}) p.m.i[p.ni++] = (u16)e;
        }
    };
    // now and then somebody comes down it in a rubber ring: a shape behind the wall of the tube
    const float go = loop(t, 560) / 330, y = 300 - 600 * go, a = (rise - y) / PITCH * TURN;
    auto ride = [&](bool front) {
        if (go >= 1 || (std::sin(a) < 0) != front) return;
        const float cs = std::cos(a), sn = std::sin(a);
        const V3 c{(ROUND + 5) * cs, y - 8, MID + (ROUND + 5) * sn};
        p.put(rider, c, -a - PI_ / 2, .86f, NIGHT, .20f + std::clamp((c.z - 600) / 400, 0.f, .35f), .14f * std::sin(t * .21f));
        for (int q = 0; q < 12; q++) {                                     // spray behind it
            const float back = a - .2f - q * .05f, up = 3 + 8 * std::fabs(std::sin(q * 2.1f + t * .35f)) * (1 - q / 12.f), r = ROUND + (rnd(q) - .4f) * 22;
            p.mote({r * std::cos(back), rise - back / TURN * PITCH - 13 + up, MID + r * std::sin(back)}, 2.2f - q * .1f, rgb(226, 232, 236));
        }
    };
    for (int f = 0; f < 2; f++) { shell(f, false); belt(f, false); ride(f); shell(f, true); belt(f, true); }
    s.add(p, nullptr);
    for (int q = 0; q < s.n; q++) for (int e = 0; e < 3; e++) s.out[q].tint[e] *= k;
}

// ---- the cistern under the pool
// Arches on arches round a deep well, in the pool's own glaze. Light from water that is somewhere below moves over them.
void cistern(Stage& s, float d, float t) {
    constexpr float FLOOR = 196, SPRING = 92, HALF = 61, PIER = 26, THICK = 30;
    constexpr int ROW = 3, BENDS = 8;
    static constexpr float back[ROW] = {500, 690, 930};
    const float rise = d * 84, k = to(1, .74f, d / 11);
    Painter w, p, l;
    if (!w.open(16, 24) || !p.open(1500, 2300) || !l.open(500, 760)) return;
    const u32 DEEP = rgb(12, 48, 62), HAZE = rgb(70, 146, 150);
    {                                                                      // far behind it is light: the arches stand against it
        const float z = 1500, f = z / LENS;
        w.plain({-64 * f, 112 * f, z}, {64 * f, 112 * f, z}, {-64 * f, 0, z}, {64 * f, 0, z}, mul(HAZE, .50f), mul(HAZE, .92f));
        w.plain({-64 * f, 0, z}, {64 * f, 0, z}, {-64 * f, -112 * f, z}, {64 * f, -112 * f, z}, mul(HAZE, .92f), mul(HAZE, .42f));
        s.add(w, nullptr);
        const float x = 40 * f, y = 112 * f; const u32 c0 = clear(rgb(190, 246, 232), .06f), c1 = clear(rgb(190, 246, 232), .20f);
        l.face({-x, y, z}, {x, y, z}, {-x, -y, z}, {x, -y, z}, t * .0009f, -rise * .003f - t * .0013f, 1.7f + t * .0009f, 4.6f - rise * .003f - t * .0013f, c0, c0, c1, c1);
    }
    float cx[BENDS + 1], cy[BENDS + 1]; for (int q = 0; q <= BENDS; q++) cx[q] = -std::cos(PI_ * q / BENDS), cy[q] = std::sin(PI_ * q / BENDS);
    constexpr float U = 1 / 50.f;
    const float ox = t * .0011f, oy = t * .0017f;
    // one piece of wall, its bricks, and the moving light on it
    auto wall = [&](V3 a, V3 b, V3 c, V3 e, float ua, float ub, float va, float vb, u32 col, float up, float low, float gleam) {      // a b over c e; va, vb: heights at the left and right top
        const float h0 = a.y - c.y, h1 = b.y - e.y, v0 = -(va * U), v1 = -(vb * U);
        const float far_ = 112 / LENS;
        if ((c.y > far_ * c.z && e.y > far_ * e.z) || (a.y < -far_ * a.z && b.y < -far_ * b.z)) return;      // above the glass, or below it
        const V3 n{0, 0, -1}; const u32 cu = mul(col, up), cl = mul(col, low);
        const auto lay = [&](Painter& o, float su, float sv, float du, float dv, u32 c0, u32 c1) {
            if (o.nv + 4 > o.m.nv || o.ni + 6 > o.m.ni) return;
            o.m.v[o.nv] = {a, n, ua * su + du, 1 - (v0 * sv + dv), c0}; o.m.v[o.nv + 1] = {b, n, ub * su + du, 1 - (v1 * sv + dv), c0};
            o.m.v[o.nv + 2] = {c, n, ua * su + du, 1 - ((v0 + h0 * U) * sv + dv), c1}; o.m.v[o.nv + 3] = {e, n, ub * su + du, 1 - ((v1 + h1 * U) * sv + dv), c1};
            for (int q : {0, 1, 2, 1, 3, 2}) o.m.i[o.ni++] = (u16)(o.nv + q);
            o.nv += 4;
        };
        lay(p, U, 1, 0, 0, cu, cl);
        if (gleam > .02f) lay(l, U * .8f, .8f, ox, oy, clear(rgb(150, 236, 220), gleam * .7f), clear(rgb(150, 236, 220), gleam));
    };
    for (int r = ROW - 1; r >= 0; r--) {
        const float z = back[r], f = z / LENS, haze = r * .24f, gl = r == 2 ? 0.f : .34f - .09f * r;
        const u32 face = blend(rgb(40, 122, 134), DEEP, .10f + haze), side = blend(rgb(28, 92, 106), DEEP, .16f + haze), under = blend(rgb(52, 142, 146), DEEP, .14f + haze), white = blend(rgb(196, 208, 200), HAZE, .22f + haze);
        const int from = (int)std::floor((-114 * f - rise) / FLOOR), till = (int)std::floor((114 * (z + THICK) / LENS - rise) / FLOOR);
        for (int n = from; n <= till; n++) {
            const float y = n * FLOOR + rise, sp = y + SPRING, top = y + FLOOR;
            for (int m = -1; m <= 1; m += 2) {                             // the piers, left and right; and the arcade that goes back to the next row
                const float in = m * HALF, o = m * (HALF + PIER + 14), x0 = std::min(in, o), x1 = std::max(in, o);
                wall({x0, top, z}, {x1, top, z}, {x0, y, z}, {x1, y, z}, x0, x1, FLOOR, FLOOR, face, .88f, 1.04f, gl);
                wall({in, sp, z}, {in, sp, z + THICK}, {in, y, z}, {in, y, z + THICK}, 0, THICK, SPRING, SPRING, side, .9f, 1, gl * .7f);
                for (float h : {SPRING - 9.f, 0.f}) {                      // a white course under the arch, another at the foot
                    const float e = 3, zz = z - e, xi = in - m * e;
                    p.face({std::min(xi, o), y + h + 9, zz}, {std::max(xi, o), y + h + 9, zz}, {std::min(xi, o), y + h, zz}, {std::max(xi, o), y + h, zz}, x0 * U, 0, x1 * U, .12f, white, white, mul(white, .78f), mul(white, .78f));
                    p.face({xi, y + h + 9, zz}, {xi, y + h + 9, z + THICK}, {xi, y + h, zz}, {xi, y + h, z + THICK}, 0, 0, .7f, .12f, mul(white, .7f), mul(white, .7f), mul(white, .52f), mul(white, .52f));
                }
                if (r + 1 < ROW) {
                    const float za = z + THICK, zb = back[r + 1], mid = (za + zb) / 2, half = (zb - za) / 2;
                    for (int q = 0; q < BENDS; q += 2) {
                        const float z0 = mid + half * cx[q], z1 = mid + half * cx[q + 2], h0 = SPRING + HALF * cy[q], h1 = SPRING + HALF * cy[q + 2];
                        wall({in, top, z0}, {in, top, z1}, {in, y + h0, z0}, {in, y + h1, z1}, z0, z1, FLOOR, FLOOR, side, .8f, .96f, 0);
                    }
                }
            }
            for (int q = 0; q < BENDS; q++) {                              // the arch: the wall over it, a white edge, and its underside
                const float x0 = HALF * cx[q], x1 = HALF * cx[q + 1], h0 = SPRING + HALF * cy[q], h1 = SPRING + HALF * cy[q + 1];
                wall({x0, top, z}, {x1, top, z}, {x0, y + h0, z}, {x1, y + h1, z}, x0, x1, FLOOR, FLOOR, face, .86f, 1, gl * .8f);
                const float g = 1 + 7 / HALF; const u32 ring = q % 2 ? white : mul(white, .86f);
                p.face({x0 * g, sp + (h0 - SPRING) * g, z - 1.5f}, {x1 * g, sp + (h1 - SPRING) * g, z - 1.5f}, {x0, y + h0, z - 1.5f}, {x1, y + h1, z - 1.5f}, .05f, .02f, .2f, .08f, ring, ring, mul(ring, .9f), mul(ring, .9f));
                wall({x0, y + h0, z}, {x1, y + h1, z}, {x0, y + h0, z + THICK}, {x1, y + h1, z + THICK}, x0, x1, 0, 0, under, 1.06f, .72f, 0);
            }
        }
    }
    s.add(p, &bricks.tex);
    s.add(l, &ripples.tex);
    Painter q;
    if (q.open(420, 640)) {
        // a lamp hangs in every arch of the middle row
        const float z = back[1] + THICK * .5f;
        for (int n = (int)std::floor((-200 - rise) / FLOOR); n <= (int)std::floor((200 - rise) / FLOOR); n++) {
            const float y = n * FLOOR + rise + SPRING + HALF, x = 2.5f * std::sin(t * .017f + n), low = y - 30;
            q.plain({-.8f, y, z}, {.8f, y, z}, {x - .8f, low + 8, z}, {x + .8f, low + 8, z}, rgb(20, 42, 50), rgb(20, 42, 50));
            q.plain({x - 4, low + 9, z - 1}, {x + 4, low + 9, z - 1}, {x - 9, low + 3, z - 1}, {x + 9, low + 3, z - 1}, rgb(186, 66, 58), rgb(140, 46, 46));
            q.plain({x - 5, low + 3, z - 1}, {x + 5, low + 3, z - 1}, {x - 3.5f, low - 3, z - 1}, {x + 3.5f, low - 3, z - 1}, rgb(255, 226, 160), rgb(250, 204, 128));
            const float g = .26f + .02f * std::sin(t * .05f + n * 2);
            for (int e = 0; e < 10; e++) {                                 // its light: a fan that fades outward
                const float a0 = TURN * e / 10, a1 = TURN * (e + 1) / 10, R = 40; const u32 in_ = clear(rgb(250, 200, 130), g), out_ = clear(rgb(250, 200, 130), 0);
                q.face({x, low, z - 2}, {x, low, z - 2}, {x + R * std::cos(a0), low + R * std::sin(a0), z - 2}, {x + R * std::cos(a1), low + R * std::sin(a1), z - 2}, 0, 0, 0, 0, in_, in_, out_, out_);
            }
        }
        // an overflow pipe in the wall lets a thin fall down the well
        const float zz = back[1] - 24, wx = 40, head = loop(rise + 150, FLOOR * 2) - 170;
        for (int e = 0; e < 13; e++) {
            const float y0 = head - e * e * 2.6f - e * 4, y1 = head - (e + 1) * (e + 1) * 2.6f - (e + 1) * 4, x0 = wx - 14 * (1 - std::exp(-e * .5f)), x1 = wx - 14 * (1 - std::exp(-(e + 1) * .5f)), w0 = 3.4f + .16f * e;
            const float b0 = .5f + .3f * std::sin(e * 1.7f - t * .33f), b1 = .5f + .3f * std::sin((e + 1) * 1.7f - t * .33f);
            for (int h = -1; h <= 1; h++) q.face({x0 + h * w0 * .7f - w0 * .4f, y0, zz}, {x0 + h * w0 * .7f + w0 * .4f, y0, zz}, {x1 + h * w0 * .7f - w0 * .4f, y1, zz}, {x1 + h * w0 * .7f + w0 * .4f, y1, zz}, 0, 0, 0, 0, clear(rgb(196, 238, 232), b0 * (h ? .7f : 1)), clear(rgb(196, 238, 232), b0 * (h ? .7f : 1)), clear(rgb(196, 238, 232), b1 * (h ? .7f : 1)), clear(rgb(196, 238, 232), b1 * (h ? .7f : 1)));
        }
        q.plain({wx - 2, head + 6, zz - 5}, {HALF + 2, head + 6, zz - 5}, {wx - 2, head - 6, zz - 5}, {HALF + 2, head - 6, zz - 5}, rgb(206, 216, 208), rgb(110, 138, 140));
        q.plain({wx - 5, head + 8, zz - 6}, {wx + 1, head + 8, zz - 6}, {wx - 5, head - 8, zz - 6}, {wx + 1, head - 8, zz - 6}, rgb(192, 70, 60), rgb(120, 40, 42));
        s.add(q, nullptr);
    }
    for (int e = 0; e < s.n; e++) for (int c = 0; c < 3; c++) s.out[e].tint[c] *= k;
}

void makeRider() {
    constexpr int N = 12, M = 5;                                           // the ring lies flat; whoever sits in it looks along +x
    auto at = [](int a, int b) { const float u = a * TURN / N, v = b * TURN / M, r = 11.5f + 4.6f * std::cos(v); return V3{r * std::cos(u), 4.6f * std::sin(v), r * std::sin(u)}; };
    for (int a = 0; a < N; a++) { const float u = (a + .5f) * TURN / N; for (int b = 0; b < M; b++) rider.skin(at(a, b), at(a + 1, b), at(a, b + 1), at(a + 1, b + 1), a / 2 % 2 ? rgb(228, 230, 220) : rgb(206, 78, 64), {11.5f * std::cos(u), 0, 11.5f * std::sin(u)}); }
    auto ball = [](V3 c, float x, float y, float z, u32 top, u32 low, int cut) {
        const int A = 6, B = std::max(cut, 0) ? 5 : 3;
        auto q = [&](int a, int b) { const float u = a * TURN / A, v = b * PI_ / B; return c + V3{x * std::sin(v) * std::cos(u), y * std::cos(v), z * std::sin(v) * std::sin(u)}; };
        for (int b = 0; b < B; b++) for (int a = 0; a < A; a++) rider.skin(q(a, b), q(a + 1, b), q(a, b + 1), q(a + 1, b + 1), b < cut ? top : low, c);
    };
    const u32 SKIN = rgb(206, 150, 118), CAP = rgb(226, 178, 64), SUIT = rgb(48, 70, 112);
    ball({-3, 6, 0}, 5.5f, 9, 6, SUIT, SUIT, 0); ball({-3.5f, 19, 0}, 6, 6.5f, 6, CAP, SKIN, 3);
    for (int z = -1; z <= 1; z += 2) { ball({2, 9, z * 9.f}, 7, 2, 2, SKIN, SKIN, 0); ball({10, 5.5f, z * 3.6f}, 8, 2.4f, 2.4f, SKIN, SKIN, 0); }      // arms on the ring, legs over it
}

void makeFish() {
    const u32 back = rgb(120, 156, 168), side = rgb(206, 140, 112);
    for (int k = 0; k < 6; k++) {
        const float a = k * PI_ / 3, c = a + PI_ / 3; const V3 p{1, 4.4f * std::cos(a), 1.9f * std::sin(a)}, q{1, 4.4f * std::cos(c), 1.9f * std::sin(c)};
        fish.tri({9, 0, 0}, p, q, k < 1 || k > 4 ? back : side, {0, 0, 0}); fish.tri({-8, 0, 0}, p, q, k < 1 || k > 4 ? back : side, {0, 0, 0});
    }
    fish.tri({-6.5f, 0, 0}, {-13, 4.6f, 0}, {-13, -4.6f, 0}, back, {0, 0, 9}); fish.tri({1, 4, 0}, {-4, 6.6f, 0}, {-3.5f, 2.6f, 0}, back, {0, 0, 9});
    for (int z = -1; z <= 1; z += 2) fish.box({5.6f, .9f, z * 1.35f}, {.8f, .8f, .4f}, rgb(24, 34, 44), 1);
}
}
bool views::init() {
    if (pic.sub) return true;
    if (!gfx::load(pic, "romfs:/kelp.t3x")) return false;
    C3D_TexSetFilter(&pic.tex, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetWrap(&pic.tex, GPU_REPEAT, GPU_CLAMP_TO_EDGE);
    for (auto [q, name] : {std::pair{&tower, "romfs:/tower.t3x"}, {&bricks, "romfs:/bricks.t3x"}, {&ripples, "romfs:/ripples.t3x"}}) {
        if (!gfx::load(*q, name)) return false;
        C3D_TexSetFilter(&q->tex, GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetWrap(&q->tex, GPU_REPEAT, GPU_REPEAT);
    }
    makeFish(); makeRider();
    return true;
}
const views::Skin* views::skin(int k) {
    static const Skin of[2] = {{&tower.tex, 96, rgb(58, 74, 90), rgb(78, 98, 110), rgb(40, 52, 68), rgb(150, 116, 140), rgb(92, 72, 94), rgb(112, 90, 112)},
                               {&bricks.tex, 58, rgb(34, 100, 114), rgb(50, 130, 140), rgb(20, 66, 80), rgb(184, 200, 192), rgb(104, 136, 138), rgb(120, 150, 150)}};
    return k == 2 || k == 3 ? &of[k - 2] : nullptr;
}
int views::build(int k, float tx, float ty, float deep, u32 t, const float tone[3], Item* out) {
    static void (*const paint[N])(Stage&, float, float) = {nullptr, kelp, slide, cistern};
    if (k < 1 || k >= N) return 0;
    Stage s;
    s.out = out; s.tex = &pic.tex; s.tone = {tone[0], tone[1], tone[2]};
    Mtx_Identity(&s.lean);
    s.lean.r[0].z = (tx - 140) / LENS; s.lean.r[1].z = (12 - ty) / LENS;
    paint[k](s, std::max(0.f, deep - 1), (float)(t % 1000000));
    return s.n;
}
