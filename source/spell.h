#pragma once
// A small glass tank that fills with sand and spells a version with it: a grain that comes to rest inside the number is yellow, all others
// are blue. How full it is, is how far a download is. When that ends early, the floor opens and it all runs out.
#include "gfx.h"
class Spell {
public:
    static constexpr int W = 80, H = 38;
    bool init() { return pic.init(128, 64, W, H); }
    void begin(const char* version);              // empty, with the number faintly on the back wall
    void step(int permille, bool leak);
    bool full() const { return grains == W * H; }
    bool empty() const { return !grains; }
    int part() const { return grains * 1000 / (W * H); }
    bool busy() const { return moving; }
    const gfx::Canvas& canvas() const { return pic; }
private:
    gfx::Canvas pic;
    u8 cell[H][W] = {};                           // 0 is empty; else its shade, and FELL if it moved just now
    bool mask[H][W] = {};
    int grains = 0, t = 0, open = 0;
    u32 seed = 1;
    bool moving = false, fresh = true;
    u32 roll() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
    void paint();
};
