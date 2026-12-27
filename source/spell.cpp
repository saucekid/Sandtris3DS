#include "spell.h"
#include "digits.h"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace {
constexpr u8 FELL = 0x80;
constexpr u16 rgb(int r, int g, int b) { return (u16)((r >> 3) << 11 | (g >> 3) << 6 | (b >> 3) << 1 | 1); }
constexpr u16 BLUE[4] = {rgb(46, 98, 232), rgb(56, 110, 246), rgb(38, 86, 212), rgb(74, 128, 250)}, GOLD[4] = {rgb(255, 198, 31), rgb(255, 210, 70), rgb(240, 178, 20), rgb(255, 224, 110)},
              WALL = rgb(12, 48, 72), MARK = rgb(24, 74, 98);
}
void Spell::begin(const char* s) {
    std::memset(cell, 0, sizeof cell);
    std::memset(mask, 0, sizeof mask);
    grains = open = 0; fresh = true;
    int wide = 0;
    auto of = [](char c) { return c == '.' ? 10 : c >= '0' && c <= '9' ? c - '0' : -1; };
    for (const char* c = s; *c; c++) if (of(*c) >= 0) wide += DIGITS[of(*c)].w + 2;
    wide -= 2;
    if (wide <= 0) return;
    const float k = std::min(1.f, (W - 6) / (float)wide);                 // a long one is made narrower
    const int left = (int)((W - wide * k) / 2), top = (H - DIGIT_H) / 2;
    for (int x = 0; x < W; x++) {
        int at = (int)((x - left) / k);
        if (x < left) continue;
        for (const char* c = s; *c && at >= 0; c++) {
            if (of(*c) < 0) continue;
            const Digit& d = DIGITS[of(*c)];
            if (at < d.w) for (int y = 0; y < DIGIT_H; y++) mask[top + y][x] = d.row[y] >> at & 1;
            at -= d.w + 2;
        }
    }
}
void Spell::step(int permille, bool leak) {
    t++;
    moving = false;
    for (auto& r : cell) for (u8& c : r) c &= ~FELL;
    open = leak ? open + 1 : 0;
    if (leak) for (int x = 0; x < W; x++) if (cell[H - 1][x] && (open > 50 || x % 10 >= 3)) cell[H - 1][x] = 0, grains--, moving = true;      // slots in the floor, and at last the bars between them too
    for (int y = H - 2; y >= 0; y--) {
        const bool right = roll() & 1;
        for (int k = 0; k < W; k++) {
            const int x = right ? k : W - 1 - k;
            u8& c = cell[y][x];
            if (!c || c & FELL) continue;
            int to = -1;
            if (!cell[y + 1][x]) to = x;
            else { const int s = roll() & 1 ? 1 : -1; for (int j : {x + s, x - s}) if (j >= 0 && j < W && !cell[y + 1][j] && !cell[y][j]) { to = j; break; } }
            if (to < 0) continue;
            cell[y + 1][to] = c | FELL; c = 0; moving = true;
        }
    }
    if (!leak) {                                                          // it pours from a spout that wanders from wall to wall
        const int want = std::clamp(permille, 0, 1000) * (W * H) / 1000;
        const float at = W / 2.f + (W / 2.f - 2) * (std::fabs(std::fmod(t * .021f, 4.f) - 2) - 1);
        for (int k = 0, n = std::min(10, want - grains); k < n; k++) {
            int x = std::clamp((int)at + (int)(roll() % 9) - 4, 0, W - 1);
            if (cell[0][x]) { int j = 1; while (j < W && (x - j < 0 || cell[0][x - j]) && (x + j >= W || cell[0][x + j])) j++; if (j == W) break; x = x - j >= 0 && !cell[0][x - j] ? x - j : x + j; }      // the nearest free place
            cell[0][x] = (u8)(1 + (roll() >> 7 & 3)) | FELL; grains++; moving = true;
        }
    }
    if (moving || fresh) paint();
}
void Spell::paint() {
    u16* p = pic.data();
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        const u8 c = cell[y][x];
        p[gfx::swizX[x] + gfx::swizY[0][y]] = !c ? mask[y][x] ? MARK : WALL : (mask[y][x] && !(c & FELL) ? GOLD : BLUE)[(c & 7) - 1];
    }
    pic.flush();
    fresh = moving;                                                       // once more after the last one lay down
}
