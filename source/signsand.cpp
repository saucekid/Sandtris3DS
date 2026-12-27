#include "signsand.h"
#include "pump.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

bool SignSand::init() {
    FILE* f = std::fopen("romfs:/letters.map", "rb");
    if (!f) return false;
    const bool ok = std::fread(kind, 1, sizeof kind, f) == sizeof kind;
    std::fclose(f);
    if (!ok || !pic.init(W, H, W, H)) return false;
    C3D_TexSetFilter(&pic.tex, GPU_LINEAR, GPU_LINEAR);
    auto tone = [](u16 c, int kind) {
        int out = c & 1;
        for (int s : {1, 6, 11}) { int v = c >> s & 31; v = kind == 2 ? v * 66 / 100 : kind == 3 ? v / 2 + 15 : v; out |= v << s; }
        return (u16)out;
    };
    const u16 glass = 2 << 11 | 10 << 6 | 13 << 1 | 1;
    for (int k = 0; k < 4; k++) {
        empty[k] = k ? tone(glass, k) : 1 << 11 | 6 << 6 | 8 << 1;      // around the hollow: clear, but dark, so the edge blends into the rim
        for (int g = 0; g < 32; g++) { dye[k][0][g] = tone(kGrain[g], k); dye[k][1][g] = tone(kCrust[g], k); }
    }
    // about as full as they were painted, in bands; the first steps settle it
    static const u8 order[4][4] = {{3, 4, 2, 1}, {1, 2, 4, 3}, {4, 3, 1, 2}, {2, 1, 3, 4}};
    static const float level[8] = {.13f, .42f, .06f, .22f, .36f, .52f, .10f, .18f};
    std::memset(cell, 0, sizeof cell);
    for (int k = 0; k < 8; k++) {
        const Letter& l = kLetters[k];
        for (int y = 0; y < l.h; y++) for (int x = 0; x < l.w; x++) {
            const int i = (l.y + y) * W + l.x + x;
            if (!kind[i]) continue;
            room[k]++;
            const float d = (y + 2.5f * std::sin(x / 9.f + k) - 9) / 74.f;
            if (d < level[k]) continue;
            const int band = std::clamp((int)((d - level[k]) / (1 - level[k]) * 4), 0, 3);
            cell[i] = (u8)(order[k % 4][band] | (roll() & 3) << 3);
            have[k]++;
        }
        in[k].color = order[k % 4][3];
        for (auto& a : awake[k]) a = true;
    }
    for (int i = 0; i < W * H; i++) show(i);
    pic.flush();
    for (int pass = 0; pass < 40; pass++) for (int k = 0; k < 8; k++) step(k, 0);
    return true;
}
void SignSand::show(int i) {
    const u8 k = kind[i], c = cell[i];
    pic.data()[gfx::swizX[i & (W - 1)] + gfx::swizY[1][i / W]] = c ? dye[k][!cell[i - W] && kind[i - W]][c & 31] : empty[k];
}
void SignSand::wake(int k, int row) {
    for (int r = std::max(0, row - 1); r <= std::min(99, row + 1); r++) awake[k][r] = true;
}
void SignSand::step(int k, float lean) {
    const Letter& l = kLetters[k];
    const int way = lean < 0 ? -1 : 1;
    const float pull = std::min(1.f, std::fabs(lean));
    const u32 favour = 128 + (u32)(120 * std::min(1.f, pull * 5));                  // of 256: how often a grain tries the low side first
    const u32 slide = pull > .10f ? (u32)((pull - .10f) * 420) : 0;                 // steep enough, and the top layer runs
    if (slide && ++beat[k] & 1) for (auto& a : awake[k]) a = true;                   // every other time: held at a slope for long, it would never sleep
    bool moved = false;
    for (int y = l.h - 2; y >= 0; y--) {
        if (!awake[k][y]) continue;
        awake[k][y] = false;
        const int row = (l.y + y) * W + l.x;
        const bool right = roll() & 1;
        for (int n = 0; n < l.w; n++) {
            const int i = row + (right ? n : l.w - 1 - n);
            const u8 c = cell[i];
            if (!c) continue;
            auto open = [&](int j) { return kind[j] && !cell[j]; };
            int to = 0;
            if (open(i + W)) to = open(i + 2 * W) ? i + 2 * W : i + W;               // two at once, or it looks like syrup
            else {
                const u32 r = roll();
                const int s = (r & 255) < favour ? way : -way;
                if (open(i + W + s) && kind[i + s]) to = i + W + s;
                else if (open(i + W - s) && kind[i - s]) to = i + W - s;
                else if (slide && !cell[i - W] && (r >> 8 & 255) < slide && open(i + way)) to = i + way;
            }
            if (!to) continue;
            cell[to] = c; cell[i] = 0;
            show(i); show(to); show(i + W); if (to + W < W * H) show(to + W);
            wake(k, y); wake(k, to / W - l.y);
            moved = true;
        }
    }
    dirty |= moved;
    if (k == 7 && dirty) { pic.flush(); dirty = false; }
}
u8 SignSand::leak(int k, int e, int t) {
    static const u8 every[8] = {9, 6, 11, 8, 5, 10, 7, 9};
    const Letter& l = kLetters[k];
    if ((t + e * 3) % every[k]) return 0;
    const int i = (l.y + l.out[e].y) * W + l.x + l.out[e].x;
    const u8 c = cell[i] & 7;
    if (c) { cell[i] = 0; have[k]--; show(i); wake(k, l.out[e].y); }
    if (in[k].left <= 0 && have[k] < room[k] * (38 + k * 5 % 17) / 100) {            // low: the next colour is on its way
        in[k].left = room[k] * 44 / 100;
        in[k].color = (u8)(in[k].color % 4 + 1);
        in[k].mouth = l.nin > 1 ? !in[k].mouth : 0;
    }
    return c;
}
void SignSand::pour(int k, int e, u8 c) {
    const Letter& l = kLetters[k];
    for (int n = 0; n < 6; n++) {                 // each grain that is seen to fall stands for a few
        const int y = l.in[e].y + n / 3, i = (l.y + y) * W + l.x + l.in[e].x + n % 3 - 1;
        if (!kind[i]) continue;
        in[k].left--;
        if (cell[i]) { if (n < 3) in[k].left -= 20; continue; }                      // full to the brim: gives up soon
        cell[i] = (u8)(c | (roll() & 3) << 3);
        have[k]++;
        show(i); show(i + W); wake(k, y);
    }
}
