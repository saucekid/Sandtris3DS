#include "sample.h"
#include "pump.h"
#include "tank.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

static void commas(char* out, size_t cap, int v) {
    if (v < 1000) std::snprintf(out, cap, "%d", v);
    else if (v < 1000000) std::snprintf(out, cap, "%d,%03d", v / 1000, v % 1000);
    else std::snprintf(out, cap, "%d,%03d,%03d", v / 1000000, v / 1000 % 1000, v % 1000);
}

void Sample::see(const sand::Board& b) {
    if (b.clears == clears) return;
    clears = b.clears;
    int c = 0; s32 much = 0;
    for (int i = 1; i < 5; i++) { if (b.by[i] - by[i] > much) much = b.by[i] - by[i], c = i; by[i] = b.by[i]; }
    if (!c) return;
    if (n == 600) {                               // a very long game: neighbours become one layer
        for (int i = 0; i < 300; i++) { const Clear &p = log[2 * i], &q = log[2 * i + 1]; log[i] = {p.n + q.n, p.n > q.n ? p.c : q.c}; }
        n = 300; big /= 2; last /= 2; run = (run + 1) / 2;
    }
    if (much >= b.biggest) big = n;
    if (b.chain >= b.bestChain && b.chain > 1) last = n, run = b.chain;
    log[n++] = {(u32)much, (u8)c};
}

#ifdef SELFTEST
void Sample::pretend(sand::Board& b, int k) {
    sand::Rng r; r.s = 7;
    for (int i = 0; i < k; i++) {
        const int c = 1 + r.below(4), m = 300 + r.below(500) + (r.below(6) ? 0 : 900);
        b.by[c] += m; b.grains += m; b.clears++; b.chain = r.below(3) ? 1 : b.chain + 1; b.score += m * b.chain;
        b.bestChain = std::max(b.bestChain, b.chain); b.biggest = std::max(b.biggest, m);
        see(b);
    }
    b.chain = 0;
}
#endif
void Sample::pour(int v, int most, int rows, int bestWas, int much, int links, const char* ride) {
    on = true; going = 0; sunk = 0; t = drops = poured = at = resting = 0; upto = 0;
    value = v; best = bestWas; biggest = much; chain = links; high = rows;
    std::snprintf(rider, sizeof rider, "%s", ride ? ride : "");
    std::memset(cell, 0, sizeof cell); std::memset(top, 0, sizeof top);
    total = 0;
    for (int i = 0; i < n; i++) total += log[i].n;
    bands = 0;
    const u32 least = n > BANDS - 4 ? total / (BANDS - 8) : 0;
    u32 sum[5] = {}, all = 0;
    u8 mark_ = 0;
    for (int i = 0; i < n; i++) {
        sum[log[i].c] += log[i].n; all += log[i].n;
        mark_ |= (u8)((i == big ? 32 : 0) | (run > 1 && i <= last && i > last - run ? 64 : 0));
        if (all <= least && i < n - 1) continue;
        band[bands++] = {all, (u8)(std::max_element(sum + 1, sum + 5) - sum), mark_};
        std::fill(sum, sum + 5, 0u); all = 0; mark_ = 0;
    }
    goal = total && most > 0 ? (int)((long long)rows * W * std::min(v, most) / most) : 0;
    rate = std::max(12, goal / (70 + 90 * goal / (rows * W)));
    lift = best >= 0 && most > 0 ? (float)rows * best / most : 0; vlift = 0;
    for (int i = 0; i < 4; i++) mark[i & 1] = 0, lo[i] = H, hi[i] = 0;
    won = 0;
}

void Sample::update() {
    if (!on) return;
    t++;
    if (going) {
        going++;
        sunk += (rises ? -1 : 1) * (1 + going * .12f);
        for (float& m : mark) m = std::max(0.f, m - .12f);
        if (std::fabs(sunk) > (rises ? sand::VISIBLE : H) + 20) { clean(); return; }
    }
    // it comes down over the whole width, thickest under a spout that wanders from wall to wall
    for (int k = going ? 0 : std::min(goal - poured, rate); k-- > 0 && drops < 3200;) {
        const u32 here = (u32)((unsigned long long)poured * total / goal);
        while (at < bands - 1 && here >= upto + band[at].n) upto += band[at++].n;
        const float way = std::fabs(std::fmod(t / 46.f, 2.f) - 1) * W;
        int x = rng.below(3) ? rng.below(W) : (int)way + rng.below(41) - 20;
        x = x < 0 ? -x : x >= W ? 2 * W - 1 - x : x;
        const u8 kind = (u8)(band[at].c | "\1\1\2\1\2\2\1\2\1\2\2\1\3\2\1\0"[rng.below(16)] << 3 | band[at].mark);
        drop[drops++] = {(s16)x, (s16)(-(int)rng.below(48)), (s16)(40 + rng.below(16)), kind};
        poured++;
    }
    int m = 0;
    for (int i = 0; i < drops; i++) {
        Drop d = drop[i];
        d.vy = (s16)std::min(d.vy + 6, 120);
        d.y = (s16)(d.y + d.vy);
        int x = d.x;
        if ((d.y >> 4) + (int)sunk >= sand::VISIBLE - 1 - top[x]) {                         // down: it rolls to the foot of its slope
            for (int k = 0; k < 40; k++) {
                const int l = x ? top[x - 1] : H, r = x < W - 1 ? top[x + 1] : H, s = l < r || (l == r && rng.below(2)) ? -1 : 1;
                if (std::min(l, r) + 1 >= top[x]) break;
                x += s;
            }
            if (top[x] < H) {
                const int y = top[x]++;
                cell[y][x] = d.c;
                for (int k = 0; k < 4; k++) if (d.c & 32 << (k & 1) && (k > 1 || (k ? x > W - 16 : x < W / 2))) lo[k] = std::min<float>(lo[k], y), hi[k] = std::max<float>(hi[k], y + 1);
            }
            continue;
        }
        drop[m++] = d;
    }
    drops = m;
    if (poured >= goal && !drops && !going) resting++;
    if (beaten()) won++;
    // the rope floats: sand that comes higher takes it along
    if (best >= 0) {
        const float up = level() + 1.5f;
        if (value > best && up > lift) { vlift += (up - lift) * .10f; }
        vlift *= .80f; lift += vlift;
    }
    if (!going) for (int k = 0; k < 2; k++) if (resting > 14 + k * 16) mark[k] = std::min(1.f, mark[k] + .05f);
}

template <class F> void Sample::paint(F put) const {
    const int off = (int)sunk;
    for (int x = 0; x < W; x++) for (int y = 0; y < top[x]; y++) {
        const int py = sand::VISIBLE - 1 - y + off;
        if (py >= sand::VISIBLE) continue;
        if (py < 0) break;
        const u8 c = cell[y][x];
        u16 v = y + 1 >= top[x] ? kCrust[c & 31] : kGrain[c & 31];
        if (c & 32 && mark[0] > 0) {              // light runs through the biggest one, and some of it stays
            const float a = std::clamp(1 - std::fabs(x - (mark[0] * 2 - .5f) * W * 1.2f) / 26, 0.f, 1.f) * .7f + .22f * mark[0];
            const int f = (int)(a * 32);
            int o = 1;
            for (int s : {1, 6, 11}) { const int q = v >> s & 31; o |= (q + ((31 - q) * f >> 5)) << s; }
            v = (u16)o;
        }
        put(x, py, v);
    }
    for (int i = 0; i < drops; i++) {
        const int y = drop[i].y >> 4;
        if (y < 0 || y >= sand::VISIBLE) continue;
        put(drop[i].x, y, kGrain[drop[i].c & 31]);
        if (y) put(drop[i].x, y - 1, kGrain[drop[i].c & 31]);
    }
}

// An enamel tag, its middle at y; align 0: from x, .5: around it, 1: up to it.
static void tag(const char* s, float x, float y, float align, float in, u32 ground = 0xFFF0FAFA) {
    if (in <= 0) return;
    const float k = in >= 1 ? 1 : 1 - std::exp(-in * 7) * std::cos(in * 13), w = (gfx::width(FONT_SMALL, s) + 10) * k, h = 15 * k;
    const float l = std::floor(x - (gfx::width(FONT_SMALL, s) + 10) * align + (gfx::width(FONT_SMALL, s) + 10 - w) * .5f + .5f), t = std::floor(y - h / 2 + .5f);
    gfx::rect(l + 1, t + 2, w, h, 0x60281400);
    gfx::rect(l, t, w, h, ground);
    gfx::rect(l, t + h - 2, w, 2, 0x30281400);
    gfx::text(FONT_SMALL, s, l + w / 2, t + h / 2 - 6 * k, gfx::INK, .5f, k);
}

void Sample::draw(float x, float y) const {
    if (!on) return;
    char s[28], num[16];
    const float floor = y + sand::VISIBLE + sunk, out = going ? std::max(0.f, 1 - going / 10.f) : 1;
    if (floor - sunk < y || (going && out <= 0)) return;
    float over = floor - level();                                                         // the lowest a loose tag may hang
    if (best >= 0 && (best || value)) {
        const float u = std::min(1.f, t / 24.f) * out, e = 1 - (1 - u) * (1 - u), ry = floor - lift - 1.5f;
        gfx::rope(x, x + W * e, ry, t / 60.f, 2, .7f);
        commas(num, sizeof num, won ? std::max(best, (int)((long long)value * (poured - drops) / std::max(goal, 1))) : best);
        std::snprintf(s, sizeof s, "BEST %s", num);
        tag(s, x + W / 2.f, ry - 12 - 5 * std::sin(std::min(1.f, won / 18.f) * (float)M_PI), .5f, std::clamp((t - 18) / 24.f, 0.f, 1.f) * out, won ? 0xFF4AD2FF : 0xFFF0FAFA);
        if (lift - level() < 40) over = std::min(over, ry - 20);
    }
    if (*rider) {                                                                         // the number that counts rides on the sand
        const float in = std::clamp((t - 6) / 24.f, 0.f, 1.f) * out, k = in >= 1 ? 1 : 1 - std::exp(-in * 7) * std::cos(in * 13);
        if (in > 0) gfx::label(FONT_NUMBER, rider, x + W / 2.f, over - 14 - 8 * k, gfx::WHITE, .5f, k);
        over -= 25;
    }
    // on their layers if the sample is high enough to carry them, above it if not
    const bool low = level() < 46;
    float ty[2], lo[2], hi[2];
    for (int k = 0; k < 2; k++) { const int q = this->hi[k] > this->lo[k] ? k : k + 2; lo[k] = this->lo[q]; hi[k] = this->hi[q]; }
    for (int k = 0; k < 2; k++) ty[k] = low ? over - 11 - k * 18 : std::clamp(floor - (lo[k] + hi[k]) / 2, floor - level() + 14, floor - 11);
    const bool chained = chain > 1 && hi[1] > lo[1], one = biggest > 0 && hi[0] > lo[0];
    if (!low && chained && one && std::fabs(ty[0] - ty[1]) < 18) {
        const float mid = std::clamp((ty[0] + ty[1]) / 2, floor - level() + 23, floor - 20);
        const bool up = ty[0] <= ty[1];
        ty[up ? 0 : 1] = mid - 9; ty[up ? 1 : 0] = mid + 9;
    }
    if (one) { commas(num, sizeof num, biggest); std::snprintf(s, sizeof s, "BIGGEST %s", num); tag(s, low ? x + W / 2.f : x + 4, ty[0], low ? .5f : 0, mark[0] * out); }
    if (chained) {
        std::snprintf(s, sizeof s, "CHAIN %d", chain);
        if (mark[1] > 0 && !low) {                                                               // a bracket along the layers that followed each other
            const float a = mark[1] * out, y0 = floor - hi[1], h = (hi[1] - lo[1]) * a, bx = x + W - 8;
            const float m = y0 + (hi[1] - lo[1]) / 2 - h / 2;
            gfx::rect(bx - 1, m - 1, 4, h + 2, 0x90281400);
            gfx::rect(bx, m, 2, h, gfx::WHITE); gfx::rect(bx - 3, m, 3, 2, gfx::WHITE); gfx::rect(bx - 3, m + h - 2, 3, 2, gfx::WHITE);
        }
        tag(s, low ? x + W / 2.f : x + W - 14, ty[1], low ? .5f : 1, mark[1] * out);
    }
}

void Tank::sampled(u16* px) const {
    sample->paint([&](int x, int y, u16 v) { px[gfx::swizX[x] + gfx::swizY[0][y]] = v; });
}
