#pragma once
// Which boss is on its way, told by the shadow of its limb: it reaches in over the depth it comes at, on the wall of the pump room.
// While it is in the tank a skull takes the number's place on the depth board.
#include "gfx.h"
#include <algorithm>
struct Omen {
    static constexpr int W = 84, H = 22;          // a shadow; tools/shades.py draws them
    int kind = -1, at = 0;                        // whose it is, and the depth it lies over
    float reach = 0, board = 0;                   // 0 to 1: on the wall, and on the board on top
    bool init() { return gfx::load(art, "romfs:/shades.t3x"); }
    void clear() { kind = -1; reach = board = v = w = 0; }
    void update(int who, int depth, float far, bool here);   // who: -1 for nobody
    void skull(float x, float y) const { if (board > .3f) gfx::patch(art, 96, 1, 24, 22, x, y, std::min(1.f, (board - .3f) * 2)); }      // it keeps still: the sand is what to look at
    void draw(float x, float y, float wide, float reach, float alpha) const;      // on so wide a strip, in from its right end
private:
    gfx::Picture art;
    float v = 0, w = 0;
    int t = 0;
};
