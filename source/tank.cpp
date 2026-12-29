#include "tank.h"
#include "toys.h"
#include "glyphs.h"
#include "selftest.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace sand;
const u32 kInk[6] = {gfx::WHITE, 0xFF3A4BFF, 0xFF1FC6FF, 0xFFFF6D3D, 0xFF5AD63C, 0xFFEAF2EE};

bool Tank::init() {
    for (auto& c : glass) if (!c.init(128, 256, W, VISIBLE)) return false;
    return Shaft::init();
}
void Tank::back(const Board& b, float x, float y, float deep, int eye, bool full) {
#ifdef SELFTEST
    if (const int v = test::value("view", 0)) shaft.view = v - 1;
    if (const int v = test::value("sunk", 0)) deep = v / 10.f;      // in tenths of a depth
#endif
    if (!eye) {
        shaft.look(b, upside, kGrain, b.clearT && !done ? b.clearT * (W + 30) / CLEAR_HOLD : 0, sunk);
        shaft.move(b, deep, jolt, tip, busy);
    }
    shaft.draw(b, x, y, std::round(jolt), eye, full && !done);
}
void Tank::reset() {
    shaft.fresh();
    bare = 0; shaft.sun = shaft.reach = 0;
    loose = nfall = 0;
    upside = false;
    jolt = vjolt = sway = 0;
    grate.reset();
    seen = ~0u;
    for (auto& d : dust) d.life = 0;
    for (auto& w : words) w.t = 0;
    for (auto& c : carried) c.kind = 0;
    gain.t = hangs = prize[0].t = prize[1].t = pull.t = haul.t = pour.t = 0;
    for (auto& q : queue) q = {};
}
// ---- words made of sand ----
namespace {
const Mask* mask(int px, char c) { for (const Mask& m : kMasks) if (m.px == px && m.c == c) return &m; return nullptr; }
constexpr u16 rgb(int r, int g, int b) { return (u16)((r >> 3) << 11 | (g >> 3) << 6 | (b >> 3) << 1 | 1); }
constexpr u16 DARK = rgb(4, 30, 42), HOLLOW = rgb(12, 62, 78), RIMLIGHT = rgb(236, 248, 244);
constexpr u16 CHALK[4] = {rgb(214, 228, 224), rgb(232, 242, 238), rgb(248, 252, 248), rgb(255, 255, 255)};
constexpr int CRUMBLE = 26;                                          // frames from the mould coming off to the last grain
constexpr u8 NONE = 0, ROOM = 1, SAND = 2, CLAIMED = 255;                           // a cell of a word: outside the letters, waiting for sand, from here on colour * 4 + shade
u16 inkOf(u8 v) { const int c = (v - SAND) >> 2, n = (v - SAND) & 3; return c > 5 ? iceInk(c - 5, n) : c ? kGrain[c | n << 3] : CHALK[n]; }
int colorOf_(u8 v) { const int c = (v - SAND) >> 2; return c > 5 ? c - 5 : c; }      // broken off it is sand again
u8 frozen_(int c, int r, int color, u32 n) { return (u8)(SAND + (color + Tank::ICE) * 4 + (needle(c, r) ? 3 : n % 3)); }
}
// Every word is made the way a sandcastle is. Its outline is a mould: sand is poured in from above, heaps up and runs into the
// corners. The mould comes off, the word stands by itself for a moment, and then gives way from below.
void Tank::say(const char* s, float x, float y, int color, How how, int px, int life) {
    Word& w = words[nextWord = (nextWord + 1) % WORDS];
    int wide = -std::max(1, px / 8);
    for (const char* c = s; *c; c++) if (const Mask* m = mask(px, *c)) wide += m->w + std::max(1, px / 8);
    w.h = (s16)std::min(px, ROWS); w.px = (u8)px; w.how = how; w.color = (u8)color; w.life = (s16)life; w.t = 1;
    w.w = (s16)std::clamp(wide, 1, W);
    w.x = (s16)std::clamp<int>((int)x - w.w / 2, 0, W - w.w); w.y = (s16)(y - w.h / 2);
    std::memset(w.cell, NONE, sizeof w.cell);
    w.room = w.poured = 0;
    w.eaten = false;
    int col = 0;
    for (const char* c = s; *c; c++) if (const Mask* m = mask(px, *c)) {
        for (int r = 0; r < std::min<int>(m->h, w.h); r++) for (u64 bits = kMaskRows[m->at + r]; bits; bits &= bits - 1) {
            const int k = col + __builtin_ctzll(bits);
            if (k < W) w.cell[r][k] = ROOM, w.room++;
        }
        col += m->w + std::max(1, px / 8);
    }
    // What each spot will be, worked out once: 1 the dark edge round a letter, 2 the lip of the mould, 3 inside.
    std::memset(w.look, 0, sizeof w.look);
    std::memset(w.hole, 0, sizeof w.hole);
    auto in = [&](int r, int c) { return r >= 0 && c >= 0 && r < w.h && c < w.w && w.cell[r][c] != NONE; };
    for (int r = -1; r < w.h + 3; r++) for (int c = -1; c < w.w + 2; c++) {
        u8& k = w.look[r + 1][c + 1];
        if (in(r, c)) { w.hole[r]++; k = in(r, c - 1) && in(r, c + 1) && in(r - 1, c) && in(r + 1, c) ? 3 : 2; }
        else k = in(r, c - 1) || in(r, c + 1) || in(r - 1, c) || in(r + 1, c) || in(r - 2, c) || in(r - 2, c - 1);
    }
    for (Fall& f : falls) if (f.w == nextWord) f.w = NOBODY;          // sand still on its way to the word that was here
    if (how == SIGN) {
        sign = nextWord; nsign = nshot = lit = 0; slabbed = false;
        std::memset(slab, 0, sizeof slab);
        int at = 0;
        for (const char* c = s; *c && nsign < LETTERS; c++) if (const Mask* m = mask(px, *c)) { let[nsign] = {(s16)at, (s16)(at + m->w)}; pose[nsign++] = {}; at += m->w + std::max(1, px / 8); }
    } else if (sign == nextWord) sign = -1, nsign = 0;
}
float Tank::lose(const char* s, int i) {
    Word& w = words[nextWord];
    int a = 0, b = 0;
    for (; *s && i >= 0; s++, i--) if (const Mask* m = mask(w.px, *s)) { a = b; b += m->w + std::max(1, w.px / 8); }
    b = std::min<int>(b - std::max(1, w.px / 8), w.w);
    for (int r = 0; r < w.h; r++) for (int c = a; c < b; c++) if (w.cell[r][c] == ROOM) w.cell[r][c] = CLAIMED, w.room--, w.hole[r]--;
    return w.x + (a + b) * .5f;
}
float Tank::letterX(int i) const { return words[sign].x + (let[i].a + let[i].b) * .5f; }
void Tank::spit(int i, float x, float y, int n, int frames) {
    if (sign < 0 || i >= nsign) return;
    Word& w = words[sign];
    const Pose& q = pose[i];
    for (; n > 0 && nshot < 420; n--) {
        int c = let[i].a + (int)rng.below(std::max(1, let[i].b - let[i].a)), r = w.h - 1;
        for (int k = let[i].a; k < let[i].b; k++, c = c + 1 < let[i].b ? c + 1 : let[i].a) { r = w.h - 1; while (r >= 0 && w.cell[r][c] != ROOM) r--; if (r >= 0) break; }
        if (r < 0) return;                                             // that one is full
        w.cell[r][c] = CLAIMED;
        if (r && w.cell[r - 1][c] == ROOM) w.cell[r - 1][c] = CLAIMED;
        const float T = frames * (.8f + .4f * rng.below(100) / 100.f), x0 = x + rng.below(9) - 4.f, tx = letterX(i) + q.x + (c + .5f - (let[i].a + let[i].b) * .5f) * q.sx, ty = letterY() + q.y + (r + .5f - w.h * .5f) * q.sy;
        const int k = w.color == 5 ? 4 - std::min(3, r * 4 / w.h) : w.color;
        shots[nshot++] = {x0, y, (tx - x0) / T, (ty - y) / T - .08f * T, (s16)T, (u8)r, (u8)c, (u8)(SAND + k * 4 + rng.below(4))};
    }
}
void Tank::fillIn(int i, int color) {
    if (sign < 0 || i >= nsign) return;
    Word& w = words[sign];
    for (int r = 0; r < w.h; r++) for (int c = let[i].a; c < let[i].b && c < w.w; c++) if (w.cell[r][c] != NONE) w.cell[r][c] = color > ICE ? frozen_(c, r, color - ICE, rng.below(3)) : (u8)(SAND + (color == 5 ? 4 - std::min(3, r * 4 / w.h) : color) * 4 + rng.below(4));
}
bool Tank::soak(int i, float upto, int color) {
    if (sign < 0 || i >= nsign) return true;
    Word& w = words[sign];
    for (int r = 0; r < w.h; r++) for (int c = let[i].a; c < let[i].b && c < w.w; c++) {      // it runs ahead here and there, as in cloth
        u8& v = w.cell[r][c];
        if (v >= SAND && v != CLAIMED && (v - SAND) >> 2 != color && r < upto * (w.h + 7) - (c * 7919 >> 3) % 7) v = (u8)(SAND + color * 4 + ((v - SAND) & 3));
    }
    return upto >= 1;
}
void Tank::cake(float full) {
    slabbed = true;
    for (int c = 0; c < SLABW; c++) {
        const int from = std::max(0, SLABH - (int)(full * (SLABH + 9) - 4.5f * (1 + std::sin(c * .13f + 1) * std::sin(c * .047f)) + (c * 7919 >> 4) % 3 - 1));
        for (int r = SLABH - 1; r >= from; r--) {
            const bool corner = (c < 3 || c >= SLABW - 3) && (r < 3 || r >= SLABH - 3) && std::min(c, SLABW - 1 - c) + std::min(r, SLABH - 1 - r) < 3;
            if (!slab[r][c] && !corner) slab[r][c] = (u8)(1 + ((r / 3 * 5 + c / 5) % 7 < 2) + rng.below(2));
        }
    }
}
int Tank::rinse(float x, float y, float rad) {
    if (sign < 0 || !slabbed) return 0;
    const Word& w = words[sign];
    const int x0 = w.x + w.w / 2 - SLABW / 2, y0 = w.y + w.h / 2 - SLABH / 2;
    int n = 0;
    for (int r = std::max(0, (int)(y - rad) - y0); r < SLABH && y0 + r <= y + rad; r++) for (int c = std::max(0, (int)(x - rad) - x0); c < SLABW && x0 + c <= x + rad; c++) {
        const float dx = x0 + c - x, dy = y0 + r - y;
        if (!slab[r][c] || dx * dx + dy * dy > rad * rad || (dx * dx + dy * dy > rad * rad * .5f && rng.below(4))) continue;
        slab[r][c] = 0; n++;
        if (loose < MAX && rng.below(3) == 0) g[loose++] = {(s16)(std::clamp(x0 + c, 0, W - 1) * 16), (s16)((y0 + r) * 16), (s16)(rng.below(13) - 6), (s16)(8 + rng.below(20)), 0};
    }
    return n;
}
void Tank::signTo(u16* px) const {
    const Word& w = words[sign];
    auto dot = [&](int x, int y, u16 v) { if (x >= 0 && x < W && y >= 0 && y < VISIBLE) px[gfx::swizX[x] + gfx::swizY[0][y]] = v; };
    constexpr int S = 48;
    static u16 pic[S][S];
    const int sweep = lit ? (w.t - lit) * 7 % 1400 : -99;
    for (int i = 0; i < nsign; i++) {
        const Pose& q = pose[i];
        if (std::fabs(q.sx) < .04f || std::fabs(q.sy) < .04f) continue;
        const float mx = letterX(i) + q.x, my = letterY() + q.y, s = std::sin(q.turn), k = std::cos(q.turn), wide = (let[i].b - let[i].a) * .5f, high = w.h * .5f;
        const int x0 = (int)std::floor(mx) - S / 2, y0 = (int)std::floor(my) - S / 2;
        // only as much of the square as this letter covers, with room for its edge
        const float ex = wide * std::fabs(q.sx * k) + high * std::fabs(q.sy * s) + 4, ey = wide * std::fabs(q.sx * s) + high * std::fabs(q.sy * k) + 4;
        const int l_ = std::max(0, (int)(S / 2 - ex)), r_ = std::min(S, (int)(S / 2 + ex) + 1), t_ = std::max(0, (int)(S / 2 - ey)), b_ = std::min(S, (int)(S / 2 + ey) + 1);
        const float kx = 1 / q.sx, ky = 1 / q.sy;
        for (int y = t_; y < b_; y++) for (int x = l_; x < r_; x++) {
            const float dx = x0 + x + .5f - mx, dy = y0 + y + .5f - my, u = (dx * k + dy * s) * kx + wide, v = (dy * k - dx * s) * ky + high;
            u8 c = NONE;
            if (u >= 0 && v >= 0 && u < 2 * wide && v < w.h) c = w.cell[(int)v][std::min(W - 1, let[i].a + (int)u)];
            pic[y][x] = c < SAND || c == CLAIMED ? 0 : x0 + x - w.x + y0 + y - w.y >= sweep - 5 && x0 + x - w.x + y0 + y - w.y < sweep ? 0xFFFF : inkOf(c);
        }
        auto on = [&](int y, int x) { return y >= t_ && x >= l_ && y < b_ && x < r_ && pic[y][x]; };
        for (int y = t_; y < b_; y++) for (int x = l_; x < r_; x++) {
            if (pic[y][x]) dot(x0 + x, y0 + y, pic[y][x]);
            else if (on(y, x - 1) || on(y, x + 1) || on(y - 1, x) || on(y + 1, x) || on(y - 2, x) || on(y - 2, x - 1)) dot(x0 + x, y0 + y, DARK);
        }
    }
    if (slabbed) {
        const int x0 = w.x + w.w / 2 - SLABW / 2, y0 = w.y + w.h / 2 - SLABH / 2;
        for (int r = 0; r < SLABH + 2; r++) for (int c = 0; c < SLABW; c++) {
            auto at = [&](int j) { return j >= 0 && j < SLABH ? slab[j][c] : 0; };
            if (at(r)) dot(x0 + c, y0 + r, at(r - 1) ? CHALK[at(r) - 1] : CHALK[3]);
            else if (at(r - 1) || at(r - 2)) dot(x0 + c, y0 + r, DARK);
        }
    }
    for (int i = 0; i < nshot; i++) for (int k = 0; k < 2; k++) dot((int)shots[i].x, (int)shots[i].y - k, inkOf(shots[i].v));
}
int Tank::take(int x0, int x1, int y0, int y1, int most, Taken* out) {
    int n = 0;
    for (Word& w : words) if (w.t && w.t < w.life - CRUMBLE && !w.eaten) std::memcpy(w.had, w.cell, sizeof w.had);
    for (Word& w : words) if (w.t && w.t < w.life - CRUMBLE) for (int c = std::max(0, x0 - w.x); c < std::min<int>(w.w, x1 - w.x); c++) for (int r = std::max(0, y0 - w.y); r < std::min<int>(w.h, y1 - w.y); r++) {
        u8& v = w.cell[r][c];
        if (v < SAND || v == CLAIMED || rng.below(3)) continue;
        if (n == most) return n;
        out[n++] = {(s16)(w.x + c), (s16)(w.y + r), (u8)colorOf_(v)};
        v = NONE;
        w.eaten = true;
    }
    return n;
}
int Tank::missing(int x0, int x1, int most, Taken* out) {
    int n = 0;
    for (const Word& w : words) if (w.t && w.eaten) for (int c = std::max(0, x0 - w.x), k = 0; c < std::min<int>(w.w, x1 - w.x); c++) for (int r = 0; r < w.h; r++) if (w.cell[r][c] == NONE && w.had[r][c] >= SAND && w.had[r][c] != CLAIMED && (c * 5 + ++k) % 7 == 0) {
        if (n == most) return n;
        out[n++] = {(s16)(w.x + c), (s16)(w.y + r), (u8)colorOf_(w.had[r][c])};
    }
    return n;
}
void Tank::untake(int x0, int x1) {
    for (Word& w : words) if (w.t && w.eaten) for (int c = std::max(0, x0 - w.x); c < std::min<int>(w.w, x1 - w.x); c++) for (int r = 0; r < w.h; r++) if (w.cell[r][c] == NONE) w.cell[r][c] = w.had[r][c];
}
void Tank::tint(int x0, int x1, int color, int y0, int y1) {
    for (Word& w : words) if (w.t && w.y + w.h / 2 >= y0 && w.y + w.h / 2 < y1) for (int c = std::max(0, x0 - w.x); c < std::min<int>(w.w, x1 - w.x); c++) for (int r = 0; r < w.h; r++) {
        u8& v = w.cell[r][c];
        if (v < SAND || v == CLAIMED || rng.below(5)) continue;
        if (color != ICE) v = (u8)(SAND + color * 4 + ((v - SAND) & 3));
        else if ((v - SAND) >> 2 < 5 && (v - SAND) >> 2) v = frozen_(c, r, (v - SAND) >> 2, v);      // each stays the colour it is
    }
}
void Tank::carryOff(int kind, int color, float x, float y) { carried[nextCarried = (nextCarried + 1) & 7] = {x, y, 1.2f, (u8)kind, (u8)color}; }
void Tank::hush() { for (Word& w : words) if (w.t && w.life - w.t > CRUMBLE) w.life = (s16)(w.t + CRUMBLE); }

// Sand on its way into a mould, and what it does once it is in.
void Tank::fill(Word& w, int me) {
    const int span = w.how == STAY ? 44 : 11;                        // frames of pouring
    const int until = std::min<int>(w.room, w.room * std::min<int>(w.t, span) / span);
    for (int tries = 0; w.poured < until && tries < 900; tries++) {
        if (nfall == FALLS) break;
        // the stream goes from side to side; where that column is full it looks further along
        const float at = .5f - .5f * std::cos((w.t + rng.below(3)) * (float)M_PI / (span * .5f));
        int c = std::clamp((int)(at * w.w) + (int)rng.below(w.w / 3 + 9) - w.w / 6 - 4, 0, w.w - 1);
        if (tries & 1) c = rng.below(w.w);
        int r = w.h - 1;
        while (r >= 0 && w.cell[r][c] != ROOM) r--;
        if (r < 0) continue;
        const int k = w.color == 5 ? 1 + std::min(3, w.poured * 4 / w.room) : w.color;       // four colours go in one after the other
        falls[nfall++] = {(s16)(-(int)rng.below(160)), (s16)(96 + rng.below(40)), (u8)(w.x + c), (u8)r, (u8)me, (u8)(SAND + k * 4 + rng.below(4))};
        w.poured += 2;                                                 // each lands as two, one on the other
    }
    for (int pass = 0; pass < 2; pass++) for (int r = w.h - 2; r >= 0; r--) if (w.hole[r + 1]) for (int c = 0; c < w.w; c++) {      // nothing sinks into a full row
        u8& v = w.cell[r][c];
        if (v < SAND) continue;
        u8* low = w.cell[r + 1];
        const int d = rng.next() & 1 ? 1 : -1;
        for (int q : {c, c + d, c - d}) if (q >= 0 && q < w.w && low[q] == ROOM) { low[q] = v; v = ROOM; w.hole[r + 1]--; w.hole[r]++; break; }
    }
}
// Without the mould a grain stays only while there is sand under it, and lets go a moment after that has gone.
void Tank::giveWay(Word& w) {
    const int since = w.t - (w.life - CRUMBLE);
    for (int pass = 0; pass < 3; pass++) for (int r = 0; r < w.h; r++) for (int c = 0; c < w.w; c++) {
        u8& v = w.cell[r][c];
        if (v == CLAIMED) v = NONE;
        if (v < SAND) continue;
        const bool held = r + 1 < w.h && w.cell[r + 1][c] >= SAND;
        const u32 n = rng.next();
        if (since < CRUMBLE - 3 && (held ? n % 400 != 0 : n % 100 > 62)) continue;           // here and there a crack starts higher up
        if (loose < MAX && w.y + r >= 0 && (n >> 20) % 4 == 0) g[loose++] = {(s16)((w.x + c) * 16), (s16)((w.y + r) * 16), (s16)((int)(n >> 9) % 9 - 4), (s16)((n >> 13) % 14), (u8)colorOf_(v)};
        v = NONE;
    }
}
void Tank::pourWords() {
    int m = 0;
    for (int i = 0; i < nfall; i++) {
        Fall f = falls[i];
        f.vy += 5; f.y += f.vy;
        if (f.w == NOBODY) { if (f.y >> 4 < VISIBLE) falls[m++] = f; continue; }
        Word& w = words[f.w];
        if (f.y >> 4 < w.y + f.row) { falls[m++] = f; continue; }
        int r = f.row, c = f.x - w.x;
        for (int two = 0; two < 2; two++) {
            while (r >= 0 && w.cell[r][c] != ROOM) r--;              // others got there first: it lies on top of them, or finds the next gap
            for (int q = w.h - 1; r < 0 && q >= 0; q--) if (w.hole[q]) for (int k = 0; k < w.w; k++) if (w.cell[q][k] == ROOM) { r = q; c = k; break; }
            if (r < 0) break;
            w.cell[r][c] = two ? f.v ^ 1 : f.v;
            w.hole[r]--;
        }
    }
    nfall = m;
    m = 0;
    for (int i = 0; i < nshot && sign >= 0; i++) {
        Shot q = shots[i];
        q.x += q.vx; q.vy += .16f; q.y += q.vy;
        if (--q.wait > 0) { shots[m++] = q; continue; }
        words[sign].cell[q.r][q.c] = q.v;
        if (q.r && words[sign].cell[q.r - 1][q.c] == CLAIMED) words[sign].cell[q.r - 1][q.c] = q.v ^ 1;
    }
    nshot = m;
    for (int k = 0; k < WORDS; k++) {
        Word& w = words[k];
        if (!w.t) continue;
        if (w.t >= w.life - CRUMBLE) giveWay(w);
        else if (w.how != SIGN && w.t < 150) fill(w, k);
        if (w.life < 9000 || w.t < 2000) w.t++;
        if (w.t > w.life) { w.t = 0; if (k == sign) sign = -1, nsign = nshot = 0; for (Fall& f : falls) if (f.w == k) f.w = NOBODY; }
    }
}

void Tank::letter(const Word& w, u16* px) const {
    auto dot = [&](int x, int y, u16 v) { if (x >= 0 && x < W && y >= 0 && y < VISIBLE) px[gfx::swizX[x] + gfx::swizY[0][y]] = v; };
    const bool still_ = w.t < w.life - CRUMBLE, on = still_ && !w.eaten, big = w.px > 30, clear = on && w.t < 34;           // the mould is there; and can be seen
    auto cell = [&](int r, int c) -> u8 { return r < 0 || c < 0 || r >= w.h || c >= w.w ? NONE : w.cell[r][c]; };
    auto there = [&](int r, int c) { return cell(r, c) >= SAND && cell(r, c) != CLAIMED; };
    const int sweep = w.how == STAY ? (w.t - 70) * 7 % 1400 : -99;                            // light runs over a word that stays
    for (int r = -1; r < w.h + 3; r++) for (int c = -1; c < w.w + 2; c++) {
        const u8 k = w.look[r + 1][c + 1];
        if (!k) continue;
        const int x = w.x + c, y = w.y + r;
        const u8 v = k == 1 ? NONE : w.cell[r][c];
        if (k == 1 || (!on && (v < SAND || v == CLAIMED))) {                                                     // a dark edge, so it can be read over any sand
            if (on || there(r, c - 1) || there(r, c + 1) || there(r - 1, c) || there(r + 1, c) || there(r - 2, c) || there(r - 2, c - 1)) dot(x, y, DARK);
        } else if (k == 2 && big && clear) dot(x, y, RIMLIGHT);
        else if (v == ROOM || v == CLAIMED) dot(x, y, HOLLOW);
        else dot(x, y, c + r >= sweep - 5 && c + r < sweep ? 0xFFFF : inkOf(v));
    }
}

// Matches the buckets on the cord to the board's list: the front one leaves once it is empty, blocked ones from the back.
void Tank::hangUp(const Board& b) {
    int live[MAX_POURS + 3], n = 0;
    for (int i = 0; i < hangs; i++) if (!hang[i].going) live[n++] = i;
    if (n && hang[live[0]].pouring && (!b.npours || b.pours[0].wait)) { hang[live[0]].going = true; for (int i = 1; i < n; i++) live[i - 1] = live[i]; n--; }
    while (n > b.npours) hang[live[--n]].going = true;
    while (n < b.npours) {
        if (hangs == MAX_POURS + 3) {                                  // the one that left first makes room
            int k = 0;
            while (!hang[k].going) k++;
            for (int i = k + 1; i < hangs; i++) hang[i - 1] = hang[i];
            for (int i = 0; i < n; i++) if (live[i] > k) live[i]--;
            hangs--;
        }
        Hang& h = hang[live[n] = hangs++];
        h = {};
        h.x = std::clamp<float>(b.pours[n].x, 14, W - 14); h.y = -26; h.z = h.toZ = n * 14; h.fill = 1; h.age = (int)rng.below(90);
        n++;
    }
    for (int i = 0; i < n; i++) {
        const Pour& p = b.pours[i];
        Hang& h = hang[live[i]];
        h.color = p.color;
        h.toZ = i * 14;
        h.pouring = !i && !p.wait;
        if (h.pouring) {                                               // level with its lip as the sand starts, all the way over at the end
            h.full = std::max<int>(h.full, p.amount);
            const float out = 1 - p.amount / (float)std::max(1, h.full);
            h.toTip = .66f + .3f * out; h.fill = 1 - out; h.toY = 11; h.toAside = 9 * std::sin(2 * (float)M_PI * out);
        } else {
            const float lean = i ? 0 : std::clamp(1 - p.wait / 48.f, 0.f, 1.f);
            h.toTip = .62f * lean * lean * (3 - 2 * lean); h.toY = 18 - i * 5 - 7 * lean; h.toAside = 0;
        }
    }
}

static constexpr int PRIZE = 84;                    // frames a won toy's name stays up
static constexpr int TAUT = 24, OUT = WARN;          // the plug has dropped to the floor by then, and leaves it
//                       // frames until the chain has hold of the plug

// The next pieces are dyed at once in the rules. On the screen each keeps its old colour until the dye has run down to it,
// unless the row moves up first.
Piece Tank::coming(const Board& b, int i) const {
    Piece p = b.next[i];
    if (pour.t && pour.t < POURS + 6 + i * REACH && p.shape == plainQueue[i].shape && b.next[0].shape == plainQueue[0].shape && plainQueue[i].color) p.color = plainQueue[i].color;
    return p;
}

void Tank::tick(const Board& b) {
    hangUp(b);
    for (int i = 0; i < b.ntoys; i++) {
        auto& r = roll[i];
        const int d = b.toys[i].x - r.x;
        r.x = b.toys[i].x;
        if (std::abs(d) > 8) r.turn = 0;                               // another toy
        else if (d) r.turn += d / 5.5f;
        else if (b.toys[i].vy > 1) r.turn += .07f * (b.toys[i].color & 1 ? 1 : -1);      // nothing under it: it turns as it falls
    }
    if (b.work == PLUG && b.workT && b.workT <= PLUG_ROWS) for (int x = rng.below(3); x < W && loose < MAX; x += 3) {      // what the plug lets out goes on down
        const u8 c = colorOf(b.cell(x, H - 1));
        if (c) g[loose++] = {(s16)(x * 16), (s16)((VISIBLE - 1) * 16), (s16)(rng.below(9) - 4), (s16)(10 + rng.below(20)), c};
    }
    for (int i = b.goneFrom; i < b.goneTo && loose < MAX; i++) {
        const int x = b.order[i] % W, y0 = b.order[i] / W - RIM, y = upside && y0 >= 0 ? VISIBLE - 1 - y0 : y0;
        seamSum += y; seamN++;
        if (y >= 0) g[loose++] = {(s16)(x * 16), (s16)(y * 16), (s16)(rng.below(13) - 6), (s16)(6 + rng.below(26)), i < b.orderN - Board::DREGS ? b.clearColor : last[i - std::max(0, b.orderN - Board::DREGS)]};
    }
    for (int i = 0; i < b.nevents; i++) {
        const Event& e = b.events[i];
        if (e.type == Ev::Land || e.type == Ev::Slam) {
            const bool hard = e.type == Ev::Slam;
            // As heavy as the fall was long, and in the direction things fall. Many in a row do not add up.
            const float kick = (hard ? .8f + 1.7f * std::clamp((e.y - fell) / 170.f, 0.f, 1.f) : .45f) * std::max(0.f, 1 - std::fabs(jolt) / 3.5f);
            vjolt += upside ? -kick : kick;
            for (int k = 0; k < (hard ? 26 : 9); k++) {
                auto& d = dust[nextDust = (nextDust + 1) % DUST];
                const float side = rng.below(2) ? 1.f : -1.f;
                d.x = e.x + side * rng.below(e.b / 2 + 2); d.y = upside ? VISIBLE - (e.y - RIM) + rng.below(5) : e.y - RIM - rng.below(5);
                d.vx = side * (.3f + rng.below(100) * (hard ? .021f : .010f)); d.vy = -.3f - rng.below(100) * (hard ? .024f : .012f);
                d.c = (u8)e.a; d.life = (u8)(16 + rng.below(18));
            }
        }
        if (e.type == Ev::ToyWon) prize[prize[0].t ? 1 : 0] = {(float)e.x, (float)(e.y - RIM), 1, (u8)e.a, (u8)e.b};
        if (e.type == Ev::ToyWon && e.a == DYE) { pour = {1, (float)e.x, (float)(e.y - RIM), (u8)e.b}; std::copy(queue, queue + 3, plainQueue); }
        if (e.type == Ev::Clear) for (int k = std::max(0, b.orderN - Board::DREGS), q = 0; k < b.orderN; k++, q++) last[q] = colorOf(b.cells()[b.order[k]]);
        if (e.type == Ev::Bare) bare = bare ? std::min(bare, 42) : 1, shut = 0;
        if (bare && !shut && (e.type == Ev::Land || e.type == Ev::Slam)) shut = 1;
        if (e.type == Ev::Thin) say("TOO THIN", W / 2, 150, 0, QUICK, 16, 84);
        if (e.type == Ev::ClearEnd) {
            const int seam = std::clamp(seamN ? seamSum / seamN : VISIBLE, 60, VISIBLE - 24);
            seamSum = seamN = 0;
            gain = {std::clamp<float>(e.x, 34, W - 34), (float)seam, (int)((e.a < GOOD ? e.a * e.a / GOOD : e.a) * (1 + e.b) / 2 * (9 + before) / 10), e.b, 1, b.clearColor};
        }
    }
    // the tools follow what the board is doing: the plug's sand sinks and the net's goes from wall to wall
    if (b.work == PLUG && b.workT == PLUG_ROWS + WARN) for (auto& p : prize) if (p.t && p.kind == PLUG) pull = {1, p.x, p.y, p.color};
    if (b.work == NET && b.workT) {
        const float x = std::max(0.f, (1 - b.workT / (float)SWEEP) * W);     // it waits at the wall while its colour lights up
        if (!haul.t || haul.out) haul = {1, 0, x, -30, 0, 0, b.workColor};
        haul.x = x;
        int top = RIM;                                                 // it goes along just under the top of the sand
        while (top < H - 1 && !b.cell(std::min(W - 1, (int)x + 2), top)) top++;
        const float to = std::min<float>(top - RIM + 9, VISIBLE - 17);
        haul.y += (to - haul.y) * (haul.t < 7 ? .42f : .2f);
        haul.full = std::min(1.f, x / W);
    } else if (haul.t && !haul.out) haul.out = 1;
    std::copy(b.next, b.next + 3, queue);
    if (b.pieceLive) fell = b.py;
    before = b.level;
}

void Tank::spray(float x, float y, int color, int n, float hard) {
    for (int k = 0; k < n; k++) {
        auto& d = dust[nextDust = (nextDust + 1) % DUST];
        const float side = rng.below(2) ? 1.f : -1.f;
        d.x = x + side * rng.below(4); d.y = y - rng.below(3);
        d.vx = side * hard * (.25f + rng.below(100) * .016f); d.vy = -hard * (.4f + rng.below(100) * .012f);
        d.c = (u8)color; d.life = (u8)(14 + rng.below(16));
    }
}
void Tank::move(Pump* pump) {
    auto drip = [&](float x, float y, u8 c) { if (loose < MAX && y >= 0 && y < VISIBLE) g[loose++] = {(s16)(std::clamp<float>(x, 1, W - 2) * 16), (s16)(y * 16), (s16)(rng.below(9) - 4), (s16)rng.below(12), c}; };
    if (pull.t && ++pull.t > 96) pull.t = 0;
    if (pull.t == OUT) for (int k = 0; k < 90; k++) drip(pull.x - 12 + rng.below(25), VISIBLE - 14 + rng.below(12), pull.color);
    if (haul.t) {
        haul.t++;
        if (done && !haul.out) haul.out = 1;
        if (haul.out) {                                                // up and away, dripping
            haul.out++;
            haul.vy -= .22f; haul.y += haul.vy; haul.x += .25f;
            for (int k = 0; k < 3; k++) if (rng.below(3) == 0) drip(haul.x - 16 + rng.below(20), haul.y + 14, haul.color);
            if (haul.y < -60) haul.t = 0;
        }
    }
    if (pour.t && ++pour.t > 84) pour.t = 0;
    if (bare) {                                                          // nothing is in the way of the skylight any more
        if (shut) { shut++; if (bare >= 100 && bare < SUNNY - 90) bare = SUNNY - 90; }
        const float in = std::clamp((bare - 8) / 34.f, 0.f, 1.f), out = std::clamp((SUNNY - bare) / 90.f, 0.f, 1.f);
        shaft.reach = in * in * (3 - 2 * in);
        shaft.sun = std::min(1.f, in * 2) * out * out * (3 - 2 * out);
        const float open = std::min(std::clamp((SUNNY - 60 - bare) / 40.f, 0.f, 1.f), std::max(0.f, 1 - shut / 12.f));
        grate.hold(shaft.reach * open);
        if (pump) pump->grate.hold(std::clamp((bare - 24) / 24.f, 0.f, 1.f) * open);
        if (++bare > SUNNY) { bare = 0; shaft.sun = shaft.reach = 0; }
    }
    int m = 0;
    for (int i = 0; i < loose; i++) {
        Grain q = g[i];
        q.vy += 4;
        q.x = (s16)std::clamp(q.x + q.vx, 0, (W - 1) * 16);
        if (q.y < VISIBLE * 16 && q.y + q.vy >= VISIBLE * 16) grate.push(q.x >> 4);
        q.y += q.vy;
        if (q.y >= (VISIBLE + 46) * 16) {                            // 46: the grate and the hinge
            if (pump && q.c) pump->drop(q.x >> 4, q.c, .8f + rng.below(40) / 16.f);
            continue;
        }
        g[m++] = q;
    }
    loose = m;
    if (jolt > 1.5f && vjolt > 0) grate.rattle(.03f);
    grate.step();
    vjolt += -jolt * .09f; vjolt *= .55f; jolt += vjolt;                  // down at once, back slowly, and never up past where it was
    for (auto& d : dust) if (d.life) { d.life--; d.vy += .13f; d.x += d.vx; d.y += d.vy; d.vx *= .97f; if (d.x < 0 || d.x >= W || d.y >= VISIBLE) d.life = 0; }
    if (gain.t && ++gain.t > LANDS + 4) gain.t = 0;
    for (auto& p : prize) if (p.t && ++p.t > PRIZE) p.t = 0;
    for (auto& c : carried) if (c.kind) { c.v -= .16f; c.y += c.v; if (c.y < -30) c.kind = 0; }
    int kept = 0;
    for (int i = 0; i < hangs; i++) {
        Hang h = hang[i];
        h.age++;
        h.going |= done;
        if (h.going) {                                                 // swings back, and is pulled up as it does
            h.toTip = h.toAside = 0;
            h.vtip = h.vtip * .80f - h.tip * .035f;
            h.vy = h.vy * .97f - .11f * std::clamp(1.3f - h.tip, .2f, 1.f);
        } else {
            h.vtip = h.vtip * .52f + (h.toTip - h.tip) * .06f;
            h.vy = h.vy * .66f + (h.toY - h.y) * .032f;
        }
        h.tip += h.vtip; h.y += h.vy;
        h.z += (h.toZ - h.z) * .10f; h.aside += (h.toAside - h.aside) * .14f;
        if (!h.going || h.y > -34) hang[kept++] = h;
    }
    hangs = kept;
    pourWords();
    bool words_ = nfall;
    for (const Word& w : words) words_ |= w.t > 0;
    still = !loose && !words_;
}

void Tank::through(float x, float y) const {
    grate.draw(x, y, false);
    int most = 90;
    for (int i = 0; i < loose && most; i += 1 + loose / 400) {
        const int k = (g[i].y >> 4) - VISIBLE;
        if (k < 1 || k > 12 || !g[i].c) continue;
        most--;
        gfx::rect(x + (g[i].x >> 4), y - 3 + k, 1, 3, kInk[g[i].c]);
    }
}

static void grainsOf(const Sunk& q, float turn, u16* px);

// The board, straight into the picture the GPU reads.
void Tank::paint(const Board& b) {
    if (seen == b.ticks && still && !sample && !sunk) return;
    seen = b.ticks;
    page ^= 1;
    u16* px = glass[page].data();
    const int way = upside ? -W : W;                                 // the picture is always written from the top
    const u8* c0 = b.cells() + (upside ? H - 1 : RIM - (sunk < VISIBLE ? sunk : 0)) * W;
    const u8* over = c0 - W;
    const int front = b.clearT && !done ? (int)((b.clearT + part) * (W + 30) / CLEAR_HOLD) : 0;
    // what a tool is about to take lights up: the rows the plug lets out, or every grain of the net's colour
    static u16 hot[2][128];
    const bool plug = b.work == PLUG && b.workT && !done, net = b.work == NET && b.workT && !done;
    if (plug || net) {
        const int full = plug ? PLUG_ROWS : SWEEP;
        const float glow = b.workT > full ? .18f + .42f * std::fabs(std::sin((b.workT - full) * (float)M_PI / 18)) : .32f;
        const int f = (int)(glow * 32);
        for (int i = 0; i < 128; i++) for (int k = 0; k < 2; k++) {
            const u16 v = (k ? kCrust : kGrain)[i];
            int o = 1;
            for (int at : {1, 6, 11}) { const int q = v >> at & 31; o |= (q + ((31 - q) * f >> 5)) << at; }
            hot[k][i] = plug || (i & COLOR) == b.workColor ? (u16)o : v;
        }
    }
    static u16 bar[2][128];                                          // the stripes across a colour that is no use
    const bool dulled = !plug && !net && dulls && dull > .01f;
    if (dulled) {
        const int f = (int)(dull * 32);
        for (int i = 0; i < 128; i++) for (int k = 0; k < 2; k++) {
            const u16 v = (k ? kCrust : kGrain)[i];
            hot[k][i] = bar[k][i] = v;
            if (!(dulls >> (i & COLOR) & 1)) continue;
            const int r = v >> 11 & 31, g = v >> 6 & 31, b_ = v >> 1 & 31, grey = 7 + (r * 5 + g * 8 + b_ * 3) / 48;
            auto ink = [&](int mul, int own) { auto to = [&](int q) { const int d = (grey + q / own) * mul >> 4; return q + ((d - q) * f >> 5); }; return (u16)(to(r) << 11 | to(g) << 6 | to(b_) << 1 | 1); };
            hot[k][i] = ink(16, 4); bar[k][i] = ink(8, 5);
        }
    }
    const bool spent = dulled && dull > .8f;                         // and no flash for it either
    const int lit = net || dulled ? 0 : plug ? VISIBLE - std::min(b.workT, PLUG_ROWS) : VISIBLE;
    for (int y = 0; y < VISIBLE; y++, c0 += way, over += way) {
        const u16 *grain = y >= lit ? hot[0] : kGrain, *crust = y >= lit ? hot[1] : kCrust;
        u16* row = px + gfx::swizY[0][y];
        for (int x = 0; x < W; x++) {
            const u8 c = y - sunk < -RIM + 1 || sunk >= VISIBLE || y - sunk >= VISIBLE ? 0 : c0[x];
            u16 v = 0;
            if (c && !fixed(c)) {
                v = (over[x] & COLOR) ? grain[c & 127] : crust[c & 127];
                const bool no = dulled && dulls >> (c & COLOR) & 1;
                if (no && (x + y) % 12 < 5) v = bar[!(over[x] & COLOR)][c & 127];
                if ((c & GOING) && x < front && !(no && spent)) v = front - x < 60 ? 0xFFFF : (u16)(((v & 0xF7BC) >> 1) + 0x7BDF) | 1;
            }
            row[gfx::swizX[x]] = v;
        }
    }
    if (among) among([&](int x, int y, u16 v) { px[gfx::swizX[x] + gfx::swizY[0][y]] = v; });
    for (int i = 0; i < b.ntoys; i++) { Sunk q = b.toys[i]; q.y = (decltype(q.y))(q.y + sunk); if (q.y < H + 6) grainsOf(q, roll[i].turn, px); }
    if (sample) sampled(px);
    for (int i = 0; i < loose; i++) {
        const int x = g[i].x >> 4, y = g[i].y >> 4;
        if (y < 0 || y >= VISIBLE) continue;
        const u16* ink = dulled ? hot[0] : kGrain;
        px[gfx::swizX[x] + gfx::swizY[0][y]] = g[i].c ? ink[g[i].c | 16] : CHALK[2];
        if (y) px[gfx::swizX[x] + gfx::swizY[0][y - 1]] = g[i].c ? ink[g[i].c] : CHALK[0];
    }
    for (const Word& w : words) if (w.t) { if (&w - words == sign) signTo(px); else letter(w, px); }
    for (int i = 0; i < nfall; i++) {
        const int y = falls[i].y >> 4;
        for (int k = 0; k < 3; k++) if (y - k >= 0 && y - k < VISIBLE) px[gfx::swizX[falls[i].x] + gfx::swizY[0][y - k]] = inkOf(falls[i].v);
    }
    if (sway > .05f) for (int y = 0; y < VISIBLE; y++) {
        const int off = (int)std::lround(sway * std::sin(y * .085f + b.ticks * .16f));
        if (!off) continue;
        u16 line[W], *row = px + gfx::swizY[0][y];
        for (int x = 0; x < W; x++) line[x] = row[gfx::swizX[x]];
        for (int x = 0; x < W; x++) row[gfx::swizX[x]] = x - off >= 0 && x - off < W ? line[x - off] : 0;
    }
    glass[page].flush();
}

// A toy on its own, on whole pixels; its middle at (x, y).
static void drawToy(int kind, int color, float x, float y, int s, float alpha = 1) {
    static const int first[4] = {0, SPR_PLUG_1, SPR_NET_1, SPR_DYE_1};
    if (!kind || !color) return;
    if (s > 1) gfx::crisp(true);
    gfx::sprite(first[kind] + color - 1, std::floor(x - 5.5f * s + .5f), std::floor(y - 5.5f * s + .5f), (float)s, alpha);
    if (s > 1) gfx::crisp(false);
}

// One in the tank: its grains, among the others.
static void grainsOf(const Sunk& q, float turn, u16* px) {
    static u16 ink[5][16];
    if (!ink[1][1]) for (int c = 1; c < 5; c++) for (int i = 0; i < 16; i++) {
        const int m = i & 3, sh = i >> 2;
        auto pack = [](float r, float g, float b) { auto f = [](float v) { return (u16)std::min(31.f, v / 8.23f + .5f); }; return (u16)(f(r) << 11 | f(g) << 6 | f(b) << 1 | 1); };
        const u16 mid = kGrain[c | 2 << 3];
        auto of = [&](int at) { return (mid >> at & 31) * 8.23f * kDeep[sh]; };
        ink[c][i] = m == 1 ? kGrain[c | sh << 3] : m == 2 ? pack(of(11), of(6), of(1)) : pack(kEnamel[sh][0], kEnamel[sh][1], kEnamel[sh][2]);
    }
    const u8* art = kToys[q.kind - 1][(int)std::lround(turn * 16 / 6.2832f) & 15];
    for (int i = 0; i < 121; i++) {
        const int x = q.x - 5 + i % 11, y = q.y - 5 - RIM + i / 11;
        if (art[i] && x >= 0 && x < W && y >= 0 && y < VISIBLE) px[gfx::swizX[x] + gfx::swizY[0][y]] = ink[q.color][art[i]];
    }
}

static u8 struck = 0; static float struckBy = 0;
void strike(u8 colors, float how) { struck = colors; struckBy = how; }
static u32 spent(int color, u32 c) {                                   // the ink of a colour that is no use now
    if (!(struck >> color & 1)) return c;
    u32 to = c & 0xFF000000;
    for (int k = 0; k < 24; k += 8) { const float a = (float)(c >> k & 255), b = (float)(0x8098A8 >> k & 255); to |= (u32)(a + (b - a) * struckBy) << k; }
    return to;
}
static void strikeCell(int color, float x, float y, float size) {      // grey, with the stripes the sand of that colour has
    if (!(struck >> color & 1) || struckBy < .02f) return;
    const u32 a = (u32)(190 * struckBy) << 24, d = (u32)(200 * struckBy) << 24;
    gfx::rect(x, y, size, size, 0x5C6058 | a);
    gfx::line(x + 1, y + size - 1, x + size - 1, y + 1, size * .3f, 0x2C2A20 | d);
}
void drawPiece(const Piece& p, float cx, float cy, float s) {
    if (!p.color) return;
    int r0 = 4, r1 = 0, c0 = 4, c1 = 0;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (p.at(r, c)) { r0 = std::min(r0, r); r1 = std::max(r1, r); c0 = std::min(c0, c); c1 = std::max(c1, c); }
    const float k = CELL * s, x = cx - (c0 + c1 + 1) * k / 2, y = cy - (r0 + r1 + 1) * k / 2;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (p.at(r, c)) gfx::sprite(SPR_CELL_1 + p.color - 1, x + c * k, y + r * k, s), strikeCell(p.color, x + c * k, y + r * k, k);
    if (p.toy) { int r, c; p.toyAt(r, c); drawToy(p.toy, p.color, x + (c + .5f) * k, y + (r + .5f) * k, 1); }
}

void Tank::pieceOver(const Board& b, float tx, float ty) const {
    if (!b.pieceLive || b.over || done) return;
    const Piece& p = b.piece;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (p.at(r, c)) {
        const int by = b.py - RIM + r * CELL;
        const float y = upside ? ty + VISIBLE - by - CELL : ty + by;
        if (by >= -2) gfx::sprite(SPR_CELL_1 + p.color - 1, tx + b.px + c * CELL, y), strikeCell(p.color, tx + b.px + c * CELL, y, CELL);
    }
}

static bool plug_(const Board& b) { return b.work == PLUG && b.workT; }

void Tank::draw(const Board& b, float tx, float ty, bool mine) {
    static const u32 pale[5] = {0, 0xFFB4C0FF, 0xFFA0E8FF, 0xFFFFC8A8, 0xFFB8F4B0};
    auto toyWords = [&] {                                              // like all words, behind the piece you are steering
        for (const auto& p : prize) if (p.t) {                               // its name; what it does is done in 3D, see tools()
            static const char* const name[4] = {"", "PLUG!", "NET!", "DYE!"};
            const float t = p.t, a = std::clamp((PRIZE - t) / 14, 0.f, 1.f), k = 1 + .6f * std::exp(-t * .22f) * std::cos(t * .45f);
            gfx::text(FONT_HEAD, name[p.kind], tx + W / 2.f, ty + (&p == prize ? 74 : 112) - 11 * k, (gfx::WHITE & 0xFFFFFF) | (u32)(255 * a * std::min(1.f, t / 5)) << 24, .5f, k);       // the second of two below the first
        }
    };
    if (b.pieceLive && !b.over && !done) {
        const Piece& p = b.piece;
        const u32 line_ = spent(p.color, pale[p.color]);
        const float gy = ty + b.ghostY() - RIM, gx = tx + b.px;
        if (mine) for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) {
            if (!p.at(r, c)) continue;
            const int up = upside ? r + 1 : r - 1, low = upside ? r - 1 : r + 1;      // which of its rows is drawn above, which below
            const float x = gx + c * CELL, y = upside ? 2 * ty + VISIBLE - gy - (r + 1) * CELL : gy + r * CELL;
            if (y < ty || y + CELL > ty + VISIBLE) continue;
            gfx::rect(x, y, CELL, CELL, (line_ & 0xFFFFFF) | 0x26000000);
            if (up < 0 || up > 3 || !p.at(up, c)) gfx::rect(x, y, CELL, 1, line_);
            if (low < 0 || low > 3 || !p.at(low, c)) gfx::rect(x, y + CELL - 1, CELL, 1, line_);
            if (c == 0 || !p.at(r, c - 1)) gfx::rect(x, y, 1, CELL, line_);
            if (c == 3 || !p.at(r, c + 1)) gfx::rect(x + CELL - 1, y, 1, CELL, line_);
        }
        gfx::canvas(glass[page], tx, ty);
        toyWords();                                                      // words and loose sand stay behind the piece you are steering
        for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) {
            const int by = b.py - RIM + r * CELL;
            const float x = tx + b.px + c * CELL, y = upside ? ty + VISIBLE - by - CELL : ty + by;
            if (p.at(r, c) && by >= -2) gfx::sprite(SPR_CELL_1 + p.color - 1, x, y), strikeCell(p.color, x, y, CELL);
        }
        if (p.toy) { int r, c; p.toyAt(r, c); const float y = b.py - RIM + r * CELL + 6; if (y > 0) drawToy(p.toy, p.color, tx + b.px + c * CELL + 6, ty + y, 1); }
    } else { gfx::canvas(glass[page], tx, ty); toyWords(); }
    if (plug_(b) && !done) {                                             // how far down it will all go
        const float line = ty + VISIBLE - std::min(b.workT, PLUG_ROWS);
        for (int x = (int)(b.ticks / 2) % 8 - 8; x < W; x += 8) { const float l = std::max(0, x), r = std::min(W, x + 5); if (r > l) gfx::rect(tx + l, line - 1, r - l, 1, gfx::WHITE); }
    }
    for (const auto& d : dust) if (d.life && d.y >= 0) gfx::rect(tx + (int)d.x, ty + (int)d.y, 2, 2, (spent(d.c, kInk[d.c]) & 0xFFFFFF) | (u32)std::min(255, d.life * 16) << 24);
    for (const auto& c : carried) if (c.kind) drawToy(c.kind, c.color, tx + c.x, ty + c.y, 1);
    if (gain.t) {
        // out with a snap, a breath to read it, and off
        const float t = gain.t, pop = t < 5 ? .5f + .16f * t : 1 + .3f * std::exp(-(t - 5) * .3f) * std::cos((t - 5) * .6f), go = std::clamp((t - 40) / (LANDS - 40), 0.f, 1.f), k = go * go * (3 - 2 * go);
        char w[20];
        if (gain.n > 999) std::snprintf(w, sizeof w, "+%d,%03d", gain.n / 1000, gain.n % 1000); else std::snprintf(w, sizeof w, "+%d", gain.n);
        const float wide = gfx::width(FONT_HEAD, w), fits = std::min(1.f, 112 / wide), half = wide * fits / 2 + 3;      // between the walls, however much it was
        float x = tx + std::clamp(gain.x, half, W - half), y = ty + gain.y - 10 * (1 - std::exp(-t * .09f)), s = pop * fits;
        u32 a = 0xFF;
        if (homing) { x += (tx + goalX - x) * k; y += (ty + goalY - y) * k - 26 * std::sin(k * (float)M_PI); s *= 1 - .45f * k; a = (u32)(255 * std::clamp((.86f - k) / .3f, 0.f, 1.f)); }
        else { y -= 14 * k; a = (u32)(255 * (1 - k)); }
        auto outlined = [&](int font, const char* w, float cy, float z, u32 c) {
            static const s8 ring[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, 2}, {1, 2}, {-1, -1}, {1, -1}};
            for (auto& r : ring) gfx::text(font, w, x + r[0], cy + r[1], (gfx::INK & 0xFFFFFF) | a << 24, .5f, z);
            gfx::text(font, w, x, cy, (c & 0xFFFFFF) | a << 24, .5f, z);
        };
        outlined(FONT_HEAD, w, y - 11 * s, s, gfx::WHITE);
        if (gain.chain > 1) { std::snprintf(w, sizeof w, "CHAIN %d", gain.chain); outlined(FONT_NUMBER, w, y - 11 * s - 17 * s, s, kInk[2]); }
    }
}

// Buckets on their cords, the next one lowest and in front. 3D: between Pail::screen and scene::end.
void Tank::buckets(const Pail& pail, float tx) const {
    for (int i = hangs; i--;) {
        const Hang& h = hang[i];
        V3 at = Pail::pixel(tx + h.x + h.aside, h.y + jolt);
        at.z += h.z;
        const float sway = .11f * std::sin(h.age * .06f) * (1 - .8f * std::clamp(h.tip, 0.f, 1.f)) - h.aside * .012f;
        pail.draw(h.color, at, h.tip, sway, 1.05f, nullptr, h.fill);
    }
}

void Tank::tools(const Gear& gear, float tx, float ty) const {
    if (pull.t) {                                                      // the chain comes down, catches, and the plug is out over the rim
        const float t = pull.t, u = std::min(1.f, t / TAUT);
        const float low = VISIBLE - 8;                                 // it drops to the floor first: that is where the sand goes out
        const float d = std::min(1.f, t / 16), floor_ = pull.y + (low - pull.y) * d * d;
        float y = low, x = pull.x, swing = 0, size = 1;
        if (t < TAUT) gear.plug(pull.color, Pail::pixel(tx + x, ty + floor_ + jolt), 0, t * .3f, .8f + .2f * u);
        else if (t <= OUT) y -= 1.5f * std::fabs(std::sin((t - TAUT) * .8f));      // it is being pulled at
        if (t > OUT) {
            const float s = t - OUT, tug = s < 7 ? 3 * std::sin(s * 1.8f) : 0;
            y -= tug + (s > 7 ? .17f * (s - 7) * (s - 7) : 0);
            swing = .30f * std::sin(s * .19f) * std::min(1.f, s / 14);
            x += (W / 2.f - x) * std::min(1.f, s / 40);
            size = 1.12f;
        }
        // before it has hold of the plug the chain is still on its way down
        if (t >= TAUT) gear.plug(pull.color, Pail::pixel(tx + x + swing * 60, ty + y + jolt), swing, t * .14f, size);
    }
    if (haul.t) {
        const float out = haul.out, u = std::min(1.f, haul.t / 8.f);
        gear.net(haul.color, Pail::pixel(tx + haul.x - 2, ty + haul.y + jolt), -.16f * u + (out ? .16f * std::min(1.f, out / 14) : 0) + .03f * std::sin(haul.t * .5f), -1.05f, haul.full);
    }
    if (pour.t) {                                                      // out of the tank to the coming pieces, and over them
        const float t = pour.t, u = std::clamp((t - 4) / (POURS - 10.f), 0.f, 1.f), k = u * u * (3 - 2 * u);
        const float x0 = tx + pour.x, y0 = ty + pour.y, side = nx > 350 ? 1 : -1, x1 = nx - side * 19, y1 = ny - 19;       // leans in from the side with more room
        float x = x0 + (x1 - x0) * k, y = y0 + (y1 - y0) * k - 34 * std::sin(k * (float)M_PI), size = .5f + .5f * std::min(1.f, t / 14);
        const float over = std::clamp((t - (POURS - 6)) / 8, 0.f, 1.f), back = std::clamp((t - 64) / 10, 0.f, 1.f);
        const float tip = 2 * (float)M_PI * k * side + side * -1.95f * over * over * (3 - 2 * over) * (1 - back);
        if (t > 62) { const float s = t - 62; y += -2.2f * s + .16f * s * s; x -= side * s * 1.1f; size *= 1 - .4f * std::min(1.f, s / 20); }
        gear.bottle(pour.color, Pail::pixel(x, y), tip, t * .05f, size * 1.15f, t < POURS - 4);
        if (t >= POURS - 4) { const float s = t - POURS + 4; gear.cork(Pail::pixel(x1 + side * (8 + 1.6f * s), y1 - 10 - 2.6f * s + .19f * s * s), s * .4f); }
        for (int i = 0; i < 16; i++) {
            const float s = t - POURS - i * 1.35f;
            if (s < 0) continue;
            const float dy = 1.1f * s + .17f * s * s, end = nstep * 2 + 24;
            if (dy < end) gear.drop(pour.color, Pail::pixel(nx + 5 * std::sin(i * 2.4f) * std::min(1.f, s / 8), y1 + 4 + dy), 1.5f + .8f * (i % 3 == 0));
        }
    }
}
