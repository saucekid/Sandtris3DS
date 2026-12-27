#include "bed.h"
#include "tank.h"
#include <algorithm>
#include <cmath>
#include <cstring>

bool Bed::init() { return pic.init(512, 64, W, H); }
void Bed::show(int i) {
    if (i >= H * W) return;
    if (cell[i] & ICED) {
        const bool top = i >= W && !cell[i - W];
        pic.data()[gfx::swizX[i % W] + gfx::swizY[1][i / W]] = iceInk(cell[i] & 7, top || needle(i % W, i / W) ? 3 : (cell[i] >> 3 & 3) % 3);
        return;
    }
    const u8 v = cell[i], c = v & PALE ? (v & 24) | 5 : v;
    pic.data()[gfx::swizX[i % W] + gfx::swizY[1][i / W]] = !v ? 0 : i >= W && !cell[i - W] ? kCrust[c] : kGrain[c];
}
void Bed::set(int x, int y, u8 v) {
    cell[y * W + x] = v;
    show(y * W + x); show((y + 1) * W + x);
    for (int r = y - 1; r <= y + 1; r++) if (r >= 0 && r < H) awake[r] = true;
}
void Bed::fill(u32 seed) {
    rng = sand::Rng(seed);
    std::memset(cell, 0, sizeof cell);
    for (auto& f : fly) f.life = 0;
    const float a = rng.below(63) / 10.f, b = rng.below(63) / 10.f;
    static constexpr u8 ORDER[4] = {1, 3, 2, 4};
    for (int x = 0; x < W; x++) {
        const float w = 2.2f * std::sin(x * .055f + a) + 1.1f * std::sin(x * .13f + b);
        for (int y = std::max(0, H - 17 + (int)std::lround(w)); y < H; y++) cell[y * W + x] = (u8)(ORDER[(int)((y - w * .7f) / 4.6f + 8) & 3] | (1 + rng.below(3)) << 3);
    }
    std::memset(cell + H * W, 1, W);              // the grate
    for (int i = 0; i < H * W; i++) show(i);
    for (auto& r : awake) r = true;
}
Bed::Fly& Bed::launch() {                         // when all are in the air, the oldest sand comes down at once
    for (int k = 0; k < FLIES; k++) { next = (next + 1) % FLIES; if (!fly[next].life) return fly[next]; }
    next = (next + 1) % FLIES;
    if (fly[next].how == SAND) land(col(fly[next].x), fly[next].c);
    return fly[next];
}
void Bed::land(int x, u8 c) {
    int best = x, high = first(x);
    for (int d = 1; d < 3; d++) for (int s = -1; s <= 1; s += 2) { const int q = std::clamp(x + d * s, 0, W - 1), h = first(q); if (h > high + d) best = q, high = h; }
    for (int d = 0; !high && d < W; d++) if (first(d)) best = d, high = first(d);       // heaped to the top: it goes where there is room
    if (high) set(best, high - 1, (u8)(c | (1 + rng.below(3)) << 3));
}
float Bed::surface(float x) const { return TOP + 2 * first(col(x)); }
int Bed::take(float x) {
    const int c = col(x), y = first(c);
    if (y >= H - 2) return 0;                     // the last of it stays
    const int v = cell[y * W + c] & 7;
    set(c, y, 0);
    return v;
}
void Bed::toss(float x, float y, float vx, float vy, int c) { if (c) launch() = {x, y, vx, vy, 0, 0, (u8)c, SAND, 400}; }
void Bed::suck(float x, float y, float tx, float ty, int c) { if (c) launch() = {x, y, 0, -.6f, tx, ty, (u8)c, INTAKE, 60}; }
void Bed::water(float x, float y, float vx, float vy) { launch() = {x, y, vx, vy, 0, 0, 0, WATER, 90}; }
void Bed::bleach(float x, float y) { launch() = {x, y, 0, .4f, 0, 0, 0, BLEACH, 90}; }
void Bed::frost(float x, float y, float vx, float vy) { launch() = {x, y, vx, vy, 0, 0, 0, FROST, 40}; }
void Bed::paint(float x, float half, int deep, int c) {
    for (int q = col(x - half); q <= col(x + half); q++) for (int y = first(q), k = 0; k < deep && y < H; k++, y++) if ((cell[y * W + q] & 7) != c) { cell[y * W + q] = (u8)((cell[y * W + q] & 24) | c); show(y * W + q); }
}
void Bed::stir(float x, float y, float r, int n) {
    auto spot = [&](int& i) {
        const int cx = col(x + (rng.below(200) / 100.f - 1) * r), cy = (int)((y + (rng.below(200) / 100.f - 1) * r - TOP) / 2);
        i = cy * W + cx;
        return cy >= 0 && cy < H && cell[i];
    };
    for (int a, b; n > 0; n--) if (spot(a) && spot(b)) { std::swap(cell[a], cell[b]); show(a); show(b); }
}
void Bed::leak(float x, float y) {
    int best = 0, high = H;
    for (int q = 0; q < W; q += 1 + rng.below(3)) if (const int h = first(q); h < high) best = q, high = h;
    if (high >= H - 2) return;
    const u8 c = cell[(H - 1) * W + best] & 7;
    for (int r = H - 1; r > high; r--) cell[r * W + best] = cell[(r - 1) * W + best];
    cell[high * W + best] = 0;
    for (int r = high; r < H; r++) { show(r * W + best); awake[r] = true; }
    toss(x, y, 0, .2f, c);
}
void Bed::step() {
    for (int y = H - 2; y >= 0; y--) {
        if (!awake[y]) continue;
        awake[y] = false;
        const bool right = rng.below(2);
        for (int k = 0; k < W; k++) {
            const int x = right ? k : W - 1 - k, i = y * W + x;
            const u8 v = cell[i];
            if (!v) continue;
            int to = 0;
            if (!cell[i + W]) to = i + W;
            else for (int s = rng.below(2) ? 1 : -1, e = 0; e < 2 && !to; e++, s = -s) if (x + s >= 0 && x + s < W && !cell[i + s] && !cell[i + W + s]) to = i + W + s;
            if (!to) continue;
            cell[i] = 0;
            show(i); show(i + W);
            set(to % W, to / W, v);
            if (y) awake[y - 1] = true;
            awake[y] = true;
        }
    }
    for (int k = 0; k < 40; k++) if (const int i = rng.below(H * W); cell[i] & (PALE | ICED)) { cell[i] &= ~(PALE | ICED); show(i); }      // the colour comes back
    for (auto& f : fly) {
        if (!f.life) continue;
        f.life--;
        if (f.how == INTAKE) {
            const float dx = f.tx - f.x, dy = f.ty - f.y, d = std::max(1.f, std::sqrt(dx * dx + dy * dy));
            f.vx = (f.vx + dx / d * .55f) * .90f; f.vy = (f.vy + dy / d * .55f) * .90f;
            if (d < 4) f.life = 0;
        } else f.vy += .13f;
        f.x += f.vx; f.y += f.vy;
        if (f.x < 1 || f.x > 318) f.vx *= -.4f, f.x = std::clamp(f.x, 1.f, 318.f);
        if (f.how == INTAKE || (f.life && (f.vy < 0 || f.y < surface(f.x) - 2))) continue;
        f.life = 0;
        const int x = col(f.x);
        if (f.how == SAND) land(x, f.c);
        else if (f.how == WATER) {
            if (f.vx * f.vx > .3f || rng.below(3)) continue;                                  // only what comes straight down digs
            const int s = rng.below(2) ? 1 : -1;
            if (const int c = take(f.x)) toss(f.x, f.y - 3, s * (.5f + rng.below(8) * .1f), -.7f - rng.below(6) * .1f, c);
            for (int q = 0; q < 2; q++) launch() = {f.x, f.y - 3, (rng.below(20) - 10) * .12f, -.5f - rng.below(8) * .1f, 0, 0, 0, WATER, 20};
        } else if (f.how == FROST) {
            for (int y = first(x), dy = 0; dy < 6; dy++) for (int dx = -3; dx <= 3; dx++)
                if (const int cx = x + dx, cy = y + dy, i = cy * W + cx; dx * dx + dy * dy < 5 + (int)rng.below(20) && cx >= 0 && cx < W && cy < H && cell[i] && !(cell[i] & ICED)) { cell[i] |= ICED; show(i); }
            if (f.vy > 1.5f && !rng.below(3)) launch() = {f.x, f.y - 3, (rng.below(20) - 10) * .14f, -.5f - rng.below(8) * .1f, 0, 0, 0, FROST, 12};      // what does not stick flies off
        } else for (int y = first(x), dy = 0; dy < 7; dy++) for (int dx = -6; dx <= 6; dx++)
            if (const int cx = x + dx, cy = y + dy; dx * dx + dy * dy * 2 < 20 + (int)rng.below(16) && cx >= 0 && cx < W && cy < H && cell[cy * W + cx]) { cell[cy * W + cx] |= PALE; show(cy * W + cx); }
    }
    if (shineT) shineT--;
    pic.flush();
}
void Bed::draw() const {
    gfx::canvas(pic, 0, TOP, 2);
    if (shineT) for (int k = 0; k < 14; k++) for (int e = 0; e < 2; e++) {
        const int cx = col(shineX - 40 + (24 - shineT) * 5 - k + e * 2), cy = first(std::clamp(cx, 0, W - 1)) + k;
        if (cy < H && cell[cy * W + cx] & ICED) gfx::rect(cx * 2, TOP + cy * 2, 2, 2, 0xFFFFFFFF);
    }
    for (const auto& f : fly) if (f.life) {
        const float x = std::floor(f.x / 2) * 2, y = std::floor(f.y / 2) * 2;
        if (f.how == FROST) gfx::rect(x, y, 2, f.vy > 1.5f ? 6 : 2, (int)(x + y) / 2 % 3 ? 0xFFFFFFFF : 0xFFF8E0B0);
        else if (f.how == WATER || f.how == BLEACH) gfx::rect(x, y, 2, f.vy > 1 ? 4 : 2, f.how == WATER ? 0xE0F0D88C : 0xFF9CF6E2);
        else { if (f.how == INTAKE) gfx::rect(x - std::round(f.vx), y - std::round(f.vy * 1.5f), 2, 2, (kInk[f.c] & 0xFFFFFF) | 0x70000000); gfx::rect(x, y, 2, 2, kInk[f.c]); }
    }
}
