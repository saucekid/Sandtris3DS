#include "views.h"
#include <algorithm>
#include <cmath>
using namespace scene;
// A place is laid out from the middle of the tank: x to the right and y up in pixels of the glass, which stands at z = 400;
// further back things are smaller, as they are. The window shows 120 x 216 of it. y = 0 is where the ground meets the sky.
namespace {
constexpr float LENS = 400, WIDE = 120, TALL = 216, SHEETW = 128, SHEETH = 512, SKY = 1950, PI_ = (float)M_PI;
gfx::Picture pic, tower, bricks, ripples, washer, vinyl, mosaic;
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

// ---- the laundry
// Two machines side by side all the way down, with room between them. Each is a box with a real drum in it: the front is a picture with a
// hole, the door a ring that stands out from it, and the washing turns at different depths behind that. Now and then a door hangs open.
void laundry(Stage& s, float d, float t) {
    constexpr float Z = 530, F = Z / LENS, STEP = 61 * F, HIGH = 67 * F, HW = 28.5f * F, HH = 31.5f * F, DEEP = 80, S = 1 / 128.f, O = 127.4f / 128;
    constexpr int R = 12;
    const float rise = d * 96, k = to(1, .74f, d / 11);
    static float cs[R], sn[R];
    static bool made = false;
    if (!made) { made = true; for (int q = 0; q < R; q++) cs[q] = std::cos(TURN * q / R), sn[q] = std::sin(TURN * q / R); }
    Painter p;
    if (!p.open(1500, 3300)) return;
    // a piece of the sheet, turned round its middle; dz: its top leans so far back
    auto lay = [&](float x, float y, float z, float w, float h, float a, float u, float v, float du, float dv, u32 c, float dz = 0) {
        const float ca = std::cos(a), sa = std::sin(a); auto at = [&](float i, float j) { return V3{x + i * ca - j * sa, y + i * sa + j * ca, z + dz * (j > 0 ? 1 : -1)}; };
        p.face(at(-w, h), at(w, h), at(-w, -h), at(w, -h), u * S, v * S, (u + du) * S, (v + dv) * S, c, c, c, c);
    };
    auto flat = [&](V3 a, V3 b, V3 c, V3 e, u32 ca, u32 cb, u32 cc, u32 ce) { p.face(a, b, c, e, O, O, O, O, ca, cb, cc, ce); };
    // a band between two rings of points; hinge: how far the door it belongs to stands open
    auto band = [&](float x, float y, float r0, float z0, float r1, float z1, float up, float low, u32 dye, bool out, float open = 0) {
        if (p.nv + 2 * R > p.m.nv || p.ni + 6 * R > p.m.ni) return;
        const float co = std::cos(open), so = std::sin(open), hinge = -22 * F;
        for (int q = 0; q < R; q++) for (int e = 0; e < 2; e++) {
            const float r = (e ? r1 : r0) * F, w = r * cs[q] - hinge, lit = (sn[q] * .8f - cs[q] * .6f) * (out ? 1 : -1);      // light comes from up and to the left
            const V3 at = open > 0 ? V3{x + hinge + w * co + (e ? z1 : z0) * so, y + r * sn[q], Z - w * so + (e ? z1 : z0) * co} : V3{x + r * cs[q], y + r * sn[q], Z + (e ? z1 : z0)};
            p.m.v[p.nv + q * 2 + e] = {at, {0, 0, -1}, O, 1 - O, mul(dye, to(low, up, .5f + .5f * lit) * (e && !out ? .45f : 1))};
        }
        for (int q = 0; q < R; q++) { const int a = p.nv + q * 2, b = p.nv + (q + 1) % R * 2; for (int e : {a, b, a + 1, b, b + 1, a + 1}) p.m.i[p.ni++] = (u16)e; }
        p.nv += 2 * R;
    };
    static constexpr u32 DYE[7] = {rgb(176, 92, 104), rgb(96, 128, 158), rgb(196, 186, 158), rgb(112, 146, 128), rgb(150, 116, 158), rgb(204, 156, 92), rgb(188, 200, 204)};
    const u32 RIM = rgb(196, 204, 198), dark = rgb(12, 20, 28);
    { const float z = Z + DEEP, x = 66 * z / LENS, y = 112 * z / LENS; flat({-x, y, z}, {x, y, z}, {-x, -y, z}, {x, -y, z}, dark, dark, dark, dark); }
    const int first = (int)std::floor((-112 * F - rise) / HIGH), last = (int)std::floor((112 * F - rise) / HIGH);
    for (int pass = 0; pass < 3; pass++) for (int n = first; n <= last; n++) for (int m = 0; m < 2; m++) {
        const int id = n * 2 + m; const float x = (m - .5f) * STEP, y = n * HIGH + rise + HIGH / 2, cy = y - 5.2f * F;
        const bool in = std::fabs(cy) < (112 + 24) * F;                      // its door can be seen
        // it washes to and fro, then it spins: the washing goes out to the rim and the machine trembles
        const float u = loop(t / 900 + rnd(id, 3), 1), spin = std::clamp((u - .62f) * 9, 0.f, 1.f) * std::clamp((.94f - u) * 9, 0.f, 1.f);
        const bool idle = rnd(id, 5) < .30f, ajar = idle && rnd(id, 6) < .65f;      // some have nothing to do
        const float turn = idle ? rnd(id) * 6 : (1.5f * std::sin(t * .017f + id) + t * .008f * (id & 1 ? 1 : -1)) * (1 - spin) + spin * t * .16f, shake = idle ? 0 : spin * .7f * std::sin(t * 1.9f + id), X = x + shake;
        if (pass == 0) {                                                     // the box: the side towards the middle, and its top or its underside
            const float w = m ? X - HW : X + HW, h = y > 0 ? y - HH : y + HH; const u32 near_ = m ? rgb(92, 102, 102) : rgb(74, 86, 90), top = y > 0 ? rgb(46, 56, 62) : rgb(150, 162, 160);
            flat({w, y + HH, Z}, {w, y + HH, Z + DEEP}, {w, y - HH, Z}, {w, y - HH, Z + DEEP}, near_, dark, mul(near_, .8f), dark);
            flat({X - HW, h, Z + DEEP}, {X + HW, h, Z + DEEP}, {X - HW, h, Z}, {X + HW, h, Z}, dark, dark, top, top);
        }
        if (pass == 1) {
            if (in) {
                constexpr float BACK = 46;
                lay(X, cy, Z + BACK, 17.6f * F, 17.6f * F, turn, 0, 68, 40, 40, rgb(150, 158, 164));
                band(X, cy, 17.6f, BACK, 17.6f, 0, 1.05f, .40f, rgb(104, 124, 134), false);
                for (int q = 0; q < 3; q++) {                                // the ribs that lift the washing
                    const float a = turn + q * TURN / 3, c0 = std::cos(a - .13f), s0 = std::sin(a - .13f), c1 = std::cos(a + .13f), s1 = std::sin(a + .13f), r0 = 17.2f * F, r1 = 14 * F, ca = std::cos(a), sa = std::sin(a);
                    const u32 l0 = rgb(150, 168, 172), l1 = rgb(84, 100, 108);
                    flat({X + r0 * c0, cy + r0 * s0, Z + BACK}, {X + r1 * ca, cy + r1 * sa, Z + BACK}, {X + r0 * c0, cy + r0 * s0, Z + 6}, {X + r1 * ca, cy + r1 * sa, Z + 6}, l1, l0, l1, l0);
                    flat({X + r1 * ca, cy + r1 * sa, Z + BACK}, {X + r0 * c1, cy + r0 * s1, Z + BACK}, {X + r1 * ca, cy + r1 * sa, Z + 6}, {X + r0 * c1, cy + r0 * s1, Z + 6}, l0, l1, l0, l1);
                }
                for (int q = 0; q < 5 && !idle; q++) {
                    const float a = turn * (.8f + .05f * q) + q * 1.257f, out = to(7.5f, 11.f, spin) * F, lift = std::max(0.f, std::sin(a)), fall = (1 - spin) * 5 * F * lift * lift;      // at the top it lets go
                    static constexpr float at[3][4] = {{42, 68, 24, 17}, {68, 68, 22, 18}, {92, 68, 18, 15}}; const float* g = at[((q + id) % 3 + 3) % 3];
                    lay(X + out * std::cos(a), cy - 2 * F * (1 - spin) + out * std::sin(a) - fall, Z + 40 - q * 8.f, g[2] * .40f * F, g[3] * .40f * F, a + q, g[0], g[1], g[2], g[3], mul(DYE[(int)(rnd(id, 9) * 6.9f + q * (q < 3 ? 0 : 2)) % 7], .74f + .07f * q), 5 * std::sin(a * 1.3f + q));
                }
                if (!idle && spin < .9f) lay(X + 1.5f * std::sin(t * .05f + id), cy - to(10.5f, 24, spin) * F + .8f * std::sin(t * .07f + id * 2), Z + 3, 16.8f * F, 7.6f * F, .05f * std::sin(t * .034f + id), 42, 90, 40, 18, rgb(198, 210, 216));
            }
            lay(X, y, Z, HW, HH, 0, (id & 1 ? 64 : 0) + .02f, .02f, 59.96f, 65.96f, ~0u);
            if (id % 5 == 2) {                                               // its drawer for the powder was left open
                const float x0 = X - 25.5f * F, x1 = X - 10 * F, y1 = y + 27.5f * F, y0 = y + 21.5f * F, z = Z - 20; const u32 f = rgb(150, 160, 158), g = rgb(196, 204, 198), h = rgb(66, 78, 84);
                flat({x0, y1, Z}, {x1, y1, Z}, {x0, y1, z}, {x1, y1, z}, h, h, g, g); flat({x1, y1, z}, {x1, y1, Z}, {x1, y0, z}, {x1, y0, Z}, f, h, h, h); flat({x0, y0, z}, {x1, y0, z}, {x0, y0, Z}, {x1, y0, Z}, h, h, h, h);
                flat({x0, y1, z}, {x1, y1, z}, {x0, y0, z}, {x1, y0, z}, g, g, f, f);
            }
        }
        if (pass == 2 && in) {                                               // the door: a round rim that stands out, and its glass
            const float open = ajar ? 1.25f + .22f * rnd(id, 8) + .05f * std::sin(t * .012f + id) : 0;
            band(X, cy, 22.4f, 0, 20.6f, -9, 1.12f, .42f, RIM, true, open);
            band(X, cy, 20.6f, -9, 16.8f, -2, 1.08f, .55f, RIM, false, open);
            const u32 shine = clear(rgb(232, 246, 250), .22f);
            if (!ajar) for (int q = 0; q < 2; q++) { const float w = (q ? 1.1f : 3.f) * F, h = (q ? 7.5f : 9.5f) * F, a = -6 * F + q * 5.5f * F; flat({X + a - w + h * .7f, cy + h, Z - 6}, {X + a + w + h * .7f, cy + h, Z - 6}, {X + a - w - h * .7f, cy - h, Z - 6}, {X + a + w - h * .7f, cy - h, Z - 6}, shine, shine, shine, shine); }
        }
    }
    s.add(p, &washer.tex);
    for (int e = 0; e < s.n; e++) for (int c = 0; c < 3; c++) s.out[e].tint[c] *= k;
}

// ---- a paddling pool
// The tank goes down inside one, along its wall: ring on ring of vinyl with air in it, round the back and nearer at both sides.
void paddling(Stage& s, float d, float t) {
    constexpr float Z = 640, F = Z / LENS, HIGH = 42 * F, FAT = 60, HALF = 104 * F * .75f;
    constexpr int UP = 6, OVER = 6;
    const float rise = d * 96, k = to(1, .72f, d / 11);
    Painter p;
    if (!p.open(8 * (UP + 1) * (OVER + 1) + 100, 8 * UP * OVER * 6 + 150)) return;
    static constexpr u32 DYE[4] = {rgb(80, 120, 186), rgb(196, 106, 144), rgb(82, 172, 156), rgb(146, 122, 192)};
    static constexpr float LIT[UP + 1] = {.42f, .98f, 1.18f, 1.02f, .74f, .46f, .20f};      // from the weld above to the weld below: the sun is over it
    for (int n = (int)std::floor((-112 * F - rise) / HIGH), rows = 0; n * HIGH + rise < 112 * F && rows < 8; n++, rows++) {
        const int id = ((n % 12) + 12) % 12, art = id % 3; const u32 dye = DYE[id % 4];
        const float breath = 1 + .06f * std::sin(t * .021f + n * 2.1f), y0 = n * HIGH + rise, off = rnd(id, 4);
        const int base = p.nv;
        for (int j = 0; j <= UP; j++) for (int i = 0; i <= OVER; i++) {
            const float a = PI_ * j / UP, x = (i / (float)OVER * 2 - 1), round = x * x * 96, squeeze = 1 + .05f * std::sin(t * .013f + x * 3 + n);
            const V3 at{x * HALF, y0 + HIGH * (.5f + .5f * std::cos(a)), Z - round - FAT * breath * squeeze * std::sin(a)};
            u32 c = mul(dye, LIT[j] * (1 - .20f * x * x));
            p.m.v[p.nv++] = {at, {0, 0, -1}, off + x * .52f, 1 - (art * 42 + .5f + 41 * j / (float)UP) / 128, c};
        }
        for (int j = 0; j < UP; j++) for (int i = 0; i < OVER; i++) { const int e = base + j * (OVER + 1) + i; for (int q : {e, e + 1, e + OVER + 1, e + 1, e + OVER + 2, e + OVER + 1}) p.m.i[p.ni++] = (u16)q; }
        for (int q = 0; q < 3; q++) {                                        // it shines where the air pushes it out, and that wanders as it breathes
            const float x = (.62f * std::sin(n * 2.4f + q * .2f + t * .006f) + (q - .8f) * .34f), w = (q == 1 ? .15f : .045f), a = PI_ * (.30f + .012f * q), y = y0 + HIGH * (.5f + .5f * std::cos(a)), h = (q == 1 ? 1.1f : .9f) * F; const u32 c = clear(rgb(255, 252, 244), q == 1 ? .55f : .34f); constexpr float o = 127.5f / 128;
            if (std::fabs(x) + w > .95f) continue;
            auto at = [&](float u, float dy) { return V3{u * HALF, y + dy, Z - u * u * 96 - FAT * breath * std::sin(a) - 7}; };
            p.face(at(x - w, h), at(x + w, h), at(x - w, -h), at(x + w, -h), o, o, o, o, c, c, c, c);
        }
        if (id % 4 == 1) {                                                   // the valve it was blown up by, its plug pushed in
            const float x = id == 5 ? -34 * F * .8f : 30 * F * .8f, y = y0 + HIGH * .40f, z = Z - FAT * breath - 16; const u32 c0 = rgb(232, 236, 228), c1 = rgb(150, 160, 164);
            const float w = 127.5f / 128;
            p.face({x - 7, y + 7, z + 6}, {x + 7, y + 7, z + 6}, {x - 7, y - 7, z + 6}, {x + 7, y - 7, z + 6}, w, w, w, w, mul(dye, .8f), mul(dye, .8f), mul(dye, .5f), mul(dye, .5f));
            p.face({x - 5, y + 5, z}, {x + 5, y + 5, z}, {x - 5, y - 5, z}, {x + 5, y - 5, z}, w, w, w, w, c0, c0, c1, c1);
            p.face({x - 2, y + 2, z - 3}, {x + 2, y + 2, z - 3}, {x - 2, y - 2, z - 3}, {x + 2, y - 2, z - 3}, w, w, w, w, rgb(206, 84, 72), rgb(206, 84, 72), rgb(140, 50, 48), rgb(140, 50, 48));
        }
    }
    s.add(p, &vinyl.tex);
    for (int e = 0; e < s.n; e++) for (int c = 0; c < 3; c++) s.out[e].tint[c] *= k;
}

// ---- the poolrooms
// Floor under floor of an empty bath: small pale tiles, still water, sun from windows one never gets to, and a way on that gets
// dark. After pictures of such places (docs/locker.md); the plan is our own. Three plans, each also the other way round. One door, a
// good ten depths down, leads somewhere with yellow walls.
void poolrooms(Stage& s, float d, float t) {
    constexpr float HIGH = 330, SLAB = 46, OPEN = HIGH - SLAB, ZF = 466, ZB = 1040, ZE = 1480, HALF = 96, U = 1 / 72.f;
    const float rise = d * 104 + 150, k = to(1.16f, .84f, d / 11);
    Painter p, w, l;
    if (!p.open(1100, 1650) || !w.open(420, 630) || !l.open(60, 90)) return;
    constexpr u32 DARK = rgb(12, 44, 60), SHADE = rgb(76, 156, 164), CREAM = rgb(236, 255, 246), JADE = rgb(70, 206, 200), DEEP = rgb(20, 120, 140), SUNNY = rgb(255, 246, 206);
    constexpr u32 RED = rgb(226, 78, 62), NAVY = rgb(28, 74, 112), WHITE_ = rgb(236, 242, 236);      // the bath's own: its floats and its border
    auto c = [&](float v) { return v < 0 ? blend(SHADE, DARK, -v) : blend(SHADE, CREAM, v); };      // -1 dark, 0 in the shade, 1 in the light
    const float ox = t * .0010f, oy = t * .0014f;
    for (int n = (int)std::floor((-150 - OPEN - rise) / HIGH); n * HIGH + rise - SLAB < 150; n++) {
        const float y = n * HIGH + rise, top = y + OPEN;
        if (top < -150) continue;
        const int id = ((n % 21) + 21) % 21, plan = id % 3; const float m = id % 2 ? 1 : -1;      // m: the side the sun comes from
        const bool office = id == 17;
        // tiles between four corners: a b over e f. du, dv: how much of the wall that is, in pixels at the glass
        auto lay = [&](V3 a, V3 b, V3 e, V3 f, float u, float du, float v, float dv, float ka, float kb, float ke, float kf) { p.face(a, b, e, f, u * U, v * U, (u + du) * U, (v + dv) * U, c(ka), c(kb), c(ke), c(kf)); };
        auto back = [&](float x0, float x1, float y1, float y0) {            // a piece of the back wall: lighter away from the windows, darker under the ceiling
            if (x1 - x0 < 1 || y1 - y0 < 1) return;
            auto g = [&](float x, float h) { return .42f - .30f * (x * m / HALF) - .5f * std::max(0.f, (h - 150) / OPEN) - .16f * std::max(0.f, 1 - h / 50); };
            lay({x0, y + y1, ZB}, {x1, y + y1, ZB}, {x0, y + y0, ZB}, {x1, y + y0, ZB}, x0, x1 - x0, -y1, y1 - y0, g(x0, y1), g(x1, y1), g(x0, y0), g(x1, y0));
        };
        // the way on
        const float a0 = plan == 0 ? -34 : plan == 1 ? -70 : -26, a1 = plan == 0 ? 40 : plan == 1 ? 70 : 34, b0 = plan == 1 ? 118 : 0, b1 = plan == 0 ? 206 : plan == 1 ? 176 : 150;
        {
            const float x0 = std::min(a0 * -m, a1 * -m), x1 = std::max(a0 * -m, a1 * -m), low = b0, zz = plan == 1 ? ZB + 160 : ZE;
            const u32 in = office ? rgb(236, 196, 74) : c(.12f), far_ = office ? rgb(196, 152, 50) : DARK, mid = office ? rgb(216, 174, 62) : blend(SHADE, DARK, .55f);
            w.plain({x0, y + b1, zz}, {x1, y + b1, zz}, {x0, y + low, zz}, {x1, y + low, zz}, far_, far_);
            const float o = 0;
            p.face({x0, y + b1, ZB}, {x0, y + b1, zz}, {x0, y + low, ZB}, {x0, y + low, zz}, 0, -b1 * U, (zz - ZB) * U, -low * U, in, far_, in, far_);
            p.face({x1, y + b1, ZB}, {x1, y + b1, zz}, {x1, y + low, ZB}, {x1, y + low, zz}, 0, -b1 * U, (zz - ZB) * U, -low * U, mid, far_, mid, far_);
            p.face({x0, y + b1, zz}, {x1, y + b1, zz}, {x0, y + b1, ZB}, {x1, y + b1, ZB}, x0 * U, o, x1 * U, (zz - ZB) * U, far_, far_, mid, mid);
            const u32 wet = office ? rgb(160, 122, 48) : plan == 1 ? mid : JADE;
            p.face({x0, y + low, zz}, {x1, y + low, zz}, {x0, y + low, ZB}, {x1, y + low, ZB}, x0 * U, o, x1 * U, (zz - ZB) * U, far_, far_, wet, wet);
            if (office) {                                                    // strip lights, and one of them is going
                const float buzz = std::sin(t * .9f) * std::sin(t * .37f + 1) > .55f ? .55f : 1;
                for (int q = 0; q < 3; q++) { const float z0 = ZB + 60 + q * 130, x = (x0 + x1) / 2; const u32 g = mul(rgb(255, 250, 214), q == 1 ? buzz : 1); w.plain({x - 14, y + b1 - 1, z0 + 50}, {x + 14, y + b1 - 1, z0 + 50}, {x - 14, y + b1 - 1, z0}, {x + 14, y + b1 - 1, z0}, g, g); }
            }
            back(-HALF, x0, OPEN, 0); back(x1, HALF, OPEN, 0); back(x0, x1, OPEN, b1); back(x0, x1, b0, 0);
        }
        // side walls, in two lengths; the one across from the windows has the light on it
        for (int e = 0; e < 2; e++) for (int q = 1; q >= 0; q--) {
            const float x = (e ? 1 : -1) * HALF, z0 = to(ZF, ZB, q * .5f), z1 = to(ZF, ZB, q * .5f + .5f), f = (e ? 1 : -1) * m;      // f 1: the windows are in it
            const float near_ = f > 0 ? -.10f : .62f - .10f * q, far_ = f > 0 ? -.02f : .52f - .10f * q;
            lay({x, top, z0}, {x, top, z1}, {x, y, z0}, {x, y, z1}, z0, z1 - z0, -OPEN, OPEN, near_ - .34f, far_ - .40f, near_, far_);
        }
        // ceiling and water, each in rows so that light can run along them
        for (int q = 3; q >= 0; q--) {
            const float z0 = to(ZF, ZB, q / 4.f), z1 = to(ZF, ZB, (q + 1) / 4.f), v0 = -.02f - .06f * q, v1 = v0 - .06f;
            if (top < 112 * z1 / LENS) lay({-HALF, top, z1}, {HALF, top, z1}, {-HALF, top, z0}, {HALF, top, z0}, -HALF, 2 * HALF, z0, z1 - z0, v1 + .10f * -m, v1 + .10f * m, v0 + .10f * -m, v0 + .10f * m);
            if (y > 20) continue;                                            // we would look at it from below
            const u32 g1 = blend(DEEP, blend(JADE, CREAM, .22f), (q + 1) / 4.f), g0 = blend(DEEP, blend(JADE, CREAM, .22f), q / 4.f), up = rgb(150, 206, 178);
            p.face({-HALF, y, z1}, {HALF, y, z1}, {-HALF, y, z0}, {HALF, y, z0}, -HALF * U, -z1 * U, HALF * U, -z0 * U, m > 0 ? blend(g1, up, .28f) : g1, m > 0 ? g1 : blend(g1, up, .28f), m > 0 ? blend(g0, up, .2f) : g0, m > 0 ? g0 : blend(g0, up, .2f));
        }
        if (y < 20) {
            const u32 r1 = clear(rgb(226, 255, 236), .42f), r0 = clear(rgb(180, 240, 216), .22f);
            l.face({-HALF, y + .5f, ZB}, {HALF, y + .5f, ZB}, {-HALF, y + .5f, ZF}, {HALF, y + .5f, ZF}, ox, oy, 1.9f + ox, 3.4f + oy, r1, r1, r0, r0);
        }
        {   // and what the water throws back up on the wall
            const float x = -m * (HALF - .6f); const u32 a = clear(rgb(255, 250, 214), 0), b = clear(rgb(255, 250, 214), .22f);
            l.face({x, y + 110, ZF}, {x, y + 110, ZB}, {x, y, ZF}, {x, y, ZB}, oy, ox, 2.6f + oy, .9f + ox, a, a, b, b);
        }
        // the windows, and their light on what is across
        const float sx = m * (HALF - .5f), ox_ = -m * (HALF - .7f);
        for (int q = 0; q < 3; q++) {
            const float z0 = 600 + q * 140, z1 = z0 + 88, h0 = 118, h1 = 232; const u32 g1 = mul(SUNNY, .92f), g0 = mul(SUNNY, .80f);
            if (plan != 2) {
                w.plain({sx, y + h1, z0}, {sx, y + h1, z1}, {sx, y + h0, z0}, {sx, y + h0, z1}, g1, g0);
                const u32 a1 = clear(SUNNY, .34f), a0_ = clear(SUNNY, .46f);      // slanted: it falls towards the back
                w.plain({ox_, y + 146, z0 + 60}, {ox_, y + 146, z1 + 60}, {ox_, y + 26, z0 + 14}, {ox_, y + 26, z1 + 14}, a1, a0_);
            } else if (q == 0) {                                             // one long window up in the ceiling instead: a sheet of light across the back wall
                w.plain({-60, top - .5f, 930}, {60, top - .5f, 930}, {-60, top - .5f, 780}, {60, top - .5f, 780}, g1, g1);
                const u32 a1 = clear(SUNNY, .10f), a0_ = clear(SUNNY, .42f);
                w.plain({-64 - m * 14, y + 262, ZB - 1}, {-34 - m * 14, y + 262, ZB - 1}, {-90, y + 6, ZB - 1}, {-44, y + 6, ZB - 1}, a1, a0_);
                w.plain({44 - m * 6, y + 262, ZB - 1}, {68 - m * 6, y + 262, ZB - 1}, {40, y + 6, ZB - 1}, {82, y + 6, ZB - 1}, a1, a0_);
            }
        }
        // round things: a pillar, or a wall that bends away into the next room
        auto round = [&](float cx, float cz, float r, int from, int till, int of, float h, float less) {
            for (int q = from; q < till; q++) {
                const float a = PI_ * q / of, b = PI_ * (q + 1) / of, x0 = cx - r * std::cos(a), x1 = cx - r * std::cos(b), z0 = cz - r * std::sin(a), z1 = cz - r * std::sin(b);
                auto g = [&](float e) { return .22f - .62f * m * std::cos(e) + .22f * std::sin(e) - less; };
                lay({x0, y + h, z0}, {x1, y + h, z1}, {x0, y, z0}, {x1, y, z1}, r * a, r * (b - a), -h, h, g(a) - .42f, g(b) - .42f, g(a), g(b));
            }
            if (y < 20) { const u32 a = clear(CREAM, .34f), b = clear(CREAM, 0); w.plain({cx - r * .9f, y + .8f, cz - r * .5f}, {cx + r * .9f, y + .8f, cz - r * .5f}, {cx - r * .9f, y + .8f, cz - r * .5f - 110}, {cx + r * .9f, y + .8f, cz - r * .5f - 110}, a, b); }      // it stands on its head in the water
        };
        if (plan == 0) round(-m * (HALF + 34), 880, 92, m > 0 ? 3 : 0, m > 0 ? 8 : 5, 8, OPEN, .06f);
        if (plan == 1) { round(m * 34, 860, 15, 0, 6, 6, OPEN, .10f); round(-m * 46, 690, 17, 0, 6, 6, OPEN, 0); }
        if (plan == 2) {                                                     // steps that go down into it, and a rail beside them
            for (int q = 0; q < 5; q++) {
                const float z1 = ZB - q * 30, z0 = z1 - 30, h = 34 - q * 8, e0 = .30f - .05f * q, x0 = -m * 4 - 40, x1 = -m * 4 + 40;
                if (y + h < 0) lay({x0, y + h, z1}, {x1, y + h, z1}, {x0, y + h, z0}, {x1, y + h, z0}, x0, 80, 0, 30, e0 + .3f, e0 + .3f, e0 + .36f, e0 + .36f);
                lay({x0, y + h, z0}, {x1, y + h, z0}, {x0, y + h - 9, z0}, {x1, y + h - 9, z0}, x0, 80, 0, 9, e0 - .15f, e0 - .15f, e0 - .3f, e0 - .3f);
            }
            for (int q = 0; q < 2; q++) {
                const float x = -m * 4 + (q ? 44 : -47); const u32 a = RED, b = mul(RED, .62f);
                w.plain({x, y + 84, 1016}, {x + 3, y + 84, 1016}, {x, y, 1016}, {x + 3, y, 1016}, a, b);
                w.plain({x, y + 84, 1016}, {x + 3, y + 84, 1016}, {x, y + 44, 880}, {x + 3, y + 44, 880}, a, a);
                w.plain({x, y + 44, 880}, {x + 3, y + 44, 880}, {x, y, 880}, {x + 3, y, 880}, a, b);
            }
        }
        // the floor we go through: its edge, the lip of the pool on it, and the ceiling's edge under it
        const float yy = y + 7, zz = ZF + 26;
        if (yy < 0) lay({-HALF, yy, zz}, {HALF, yy, zz}, {-HALF, yy, ZF}, {HALF, yy, ZF}, -HALF, 2 * HALF, 0, 26, .55f, .55f, .66f, .66f);
        lay({-HALF, yy, ZF}, {HALF, yy, ZF}, {-HALF, y - SLAB, ZF}, {HALF, y - SLAB, ZF}, -HALF, 2 * HALF, 0, SLAB + 7, .22f, .22f, -.12f, -.12f);
        w.plain({-HALF, yy, ZF - .6f}, {HALF, yy, ZF - .6f}, {-HALF, yy - 2, ZF - .6f}, {HALF, yy - 2, ZF - .6f}, WHITE_, WHITE_);
        for (int q = 0; q < 14; q++) {                                      // the border the pool has upstairs: dark and light by turns
            const float x0 = -HALF + 2 * HALF * q / 14, x1 = -HALF + 2 * HALF * (q + 1) / 14; const u32 g = q % 2 ? WHITE_ : NAVY;
            w.plain({x0, y - 8, ZF - .6f}, {x1, y - 8, ZF - .6f}, {x0, y - 19, ZF - .6f}, {x1, y - 19, ZF - .6f}, mul(g, .86f), mul(g, .72f));
        }
        if (y < 20 && plan != 2) for (int q = 9; q >= 0; q--) {             // a lane somebody left in the water
            const float z = to(ZF + 60, ZB - 30, q / 9.f), x = -m * 6 + m * 5 * std::sin(q * .6f + t * .012f), bob = 1.2f * std::sin(t * .03f + q * .9f), r = 6.5f; const u32 g = q % 2 ? WHITE_ : RED;
            if (plan == 1 && q > 7) continue;
            w.plain({x - r, y + 5 + bob, z}, {x + r, y + 5 + bob, z}, {x - r, y - 1, z}, {x + r, y - 1, z}, g, mul(g, .66f));
            w.plain({x - r, y + 5 + bob, z + 26}, {x + r, y + 5 + bob, z + 26}, {x - r, y + 5 + bob, z}, {x + r, y + 5 + bob, z}, mul(g, 1.1f), g);
        }
        w.plain({-HALF, y - SLAB, ZF - .4f}, {HALF, y - SLAB, ZF - .4f}, {-HALF, y - SLAB - 34, ZF + 40}, {HALF, y - SLAB - 34, ZF + 40}, clear(DARK, .45f), clear(DARK, 0));
    }
    s.add(p, &mosaic.tex); s.add(l, &ripples.tex); s.add(w, nullptr);
    for (int e = 0; e < s.n; e++) for (int q = 0; q < 3; q++) s.out[e].tint[q] *= k;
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
    for (auto [q, name] : {std::pair{&tower, "romfs:/tower.t3x"}, {&bricks, "romfs:/bricks.t3x"}, {&ripples, "romfs:/ripples.t3x"}, {&washer, "romfs:/laundry.t3x"}, {&vinyl, "romfs:/vinyl.t3x"}, {&mosaic, "romfs:/mosaic.t3x"}}) {
        if (!gfx::load(*q, name)) return false;
        C3D_TexSetFilter(&q->tex, GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetWrap(&q->tex, GPU_REPEAT, GPU_REPEAT);
    }
    C3D_TexSetFilterMipmap(&mosaic.tex, GPU_LINEAR);                      // its tiles are so small that far off they would swarm
    C3D_TexSetFilter(&mosaic.tex, GPU_NEAREST, GPU_LINEAR);
    makeFish(); makeRider();
    return true;
}
const views::Skin* views::skin(int k) {
    static const Skin of[5] = {{&tower.tex, 96, rgb(58, 74, 90), rgb(78, 98, 110), rgb(40, 52, 68), rgb(150, 116, 140), rgb(92, 72, 94), rgb(112, 90, 112)},
                               {&bricks.tex, 58, rgb(34, 100, 114), rgb(50, 130, 140), rgb(20, 66, 80), rgb(184, 200, 192), rgb(104, 136, 138), rgb(120, 150, 150)},
                               {&tower.tex, 64, rgb(82, 98, 104), rgb(112, 126, 128), rgb(58, 70, 78), rgb(164, 176, 174), rgb(92, 106, 110), rgb(150, 160, 160)},
                               {&vinyl.tex, 88, rgb(74, 100, 142), rgb(152, 100, 128), rgb(64, 88, 126), rgb(190, 176, 150), rgb(110, 92, 110), rgb(196, 196, 186)},
                               {&mosaic.tex, 80, rgb(82, 132, 140), rgb(132, 178, 180), rgb(50, 88, 100), rgb(196, 80, 66), rgb(120, 48, 44), rgb(206, 216, 210)}};
    return k >= 2 && k < N ? &of[k - 2] : nullptr;
}
int views::build(int k, float tx, float ty, float deep, u32 t, const float tone[3], Item* out) {
    static void (*const paint[N])(Stage&, float, float) = {nullptr, kelp, slide, cistern, laundry, paddling, poolrooms};
    if (k < 1 || k >= N) return 0;
    Stage s;
    s.out = out; s.tex = &pic.tex; s.tone = {tone[0], tone[1], tone[2]};
    Mtx_Identity(&s.lean);
    s.lean.r[0].z = (tx - 140) / LENS; s.lean.r[1].z = (12 - ty) / LENS;
    paint[k](s, std::max(0.f, deep - 1), (float)(t % 1000000));
    return s.n;
}
