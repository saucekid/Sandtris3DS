#pragma once
// Glass tanks set into the wall of the lower screen. Each is filled from its hatch and let out through its grate until it holds what it should.
#include "gfx.h"
#include "board.h"

class Vats {                                      // grains of 2 x 2 pixels
public:
    static constexpr int MOST = 9;
    bool init(const char* art, const Rect* outside, int n, int plated = 99);      // from that one on they have a name plate below
    void color(int k, int c) { v[k].color = (u8)c; }
    void want(int k, float full) { v[k].want = (int)(full * (v[k].x1 - v[k].x0) * (v[k].y1 - v[k].y0)); }      // 0 to 1
    void fill(int k);                             // at once, for before anybody looks
    void clear(int k);
    void step(int live = -1);                     // live: the one where it never quite stops
    void draw() const;                            // the tanks and their sand
    void front() const;                           // the wall around them: what belongs inside goes between
    float full(int k) const { return v[k].n / (float)((v[k].x1 - v[k].x0) * (v[k].y1 - v[k].y0)); }
    bool pouring() const { return busy; }
private:
    static constexpr int W = 160, H = 120;
    struct Vat { int x0, x1, y0, y1, want, n; float wide, open; u8 color; } v[MOST] = {};
    int count = 0;
    bool busy = false;
    u8 cell[(H + 1) * W] = {};
    bool awake[MOST][H + 1] = {};
    gfx::Picture art;
    gfx::Canvas pic;
    sand::Rng rng;
    void show(int i);
    void set(int k, int i, u8 c) { cell[i] = c; show(i); show(i + W); wake(k, i / W); }
    void wake(int k, int y) { for (int r = std::max(y - 1, v[k].y0); r <= std::min(y + 1, v[k].y1 - 1); r++) awake[k][r] = true; }
    u8 grain(int c) { return (u8)(c | "\1\1\2\1\2\2\1\2\1\2\2\1\3\2\1\0"[rng.below(16)] << 3); }
};
