#pragma once
// The boards that how to play starts from. Every heap lies at 45 degrees or less, so it is at rest from the first tick:
// a wall of sand slumps, and then its colours meet, or fail to, before the piece is even down.
#include <algorithm>
#include "board.h"

namespace sand::shows {

// Red on both sides of a gap, one piece short of joining. The green below it does not join either: blue is in its way.
// With layers there is other sand on top, and red in it that the drain does not reach.
inline void gap(Board& b, bool layers, int top = 1) {
    constexpr int A = 44, Z = 64, FLOOR = 24;
    for (int x = 0; x < W; x++) {
        const int rise = std::min(x < A ? A - x : x > Z ? x - Z : 0, layers ? 50 : 36);
        for (int h = 0; h < FLOOR + rise; h++) {
            const int u = h - FLOOR, y = H - 1 - h;
            const bool in = layers && u >= 24 && u < 34 && ((x >= 2 && x < 12) || (x >= 102 && x < 112));
            const int c = u < 0 ? (x >= 48 && x < 60 ? 3 : 4) : !layers || u < 18 || in ? top : x < A ? 2 : 3;
            b.put(x, y, (u8)(c | Board::shadeAt(x, y) << 3));
        }
    }
    b.piece = {3, 1, 0};
    b.py = RIM + 24; b.px = 36;
}
inline void toy(Board& b, int kind) { gap(b, true); b.addToy(kind, 1, 24, H - 1 - 24 - 8); }

// A moment of a real game: its snapshot and the buttons that were pressed from there on. File: two lengths, then both.
struct Moment {
    const u8* snap = nullptr; const u8* in = nullptr; int n = 0, m = 0;
    bool open(const u8* p, size_t size) {
        auto w = [&](int i) { return p[i] | p[i + 1] << 8 | p[i + 2] << 16 | p[i + 3] << 24; };
        if (size < 8) return false;
        n = w(0); m = w(4);
        if (n < 1 || m < 1 || (size_t)n > size || (size_t)m > size || (size_t)n + (size_t)m + 8 != size) return n = m = 0, false;
        snap = p + 8; in = snap + n;
        return true;
    }
    u8 at(int t) const { return t >= 0 && t < m ? in[t] : 0; }
};

}  // namespace sand::shows
