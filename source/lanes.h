#pragma once
// The menu on the bottom screen: swimming lanes. Sand is poured into the chosen one; it piles up, slides,
// and drops through the ropes when another is chosen.
#include "gfx.h"
#include "board.h"

struct Lane { const char* name; int color; int beads = -1; const char* note = nullptr; };   // beads: a setting, 0..5 floats

class LaneSand {                                  // grains of 2 x 2 pixels
public:
    bool init() { return pic.init(512, 128, W, H); }
    void dump();                                  // everything lets go and falls off the screen
    void step(int top, int bottom, int color, int reach);       // the lane, in grains; how far along it is poured
    void draw() const { gfx::canvas(pic, 0, 0, 2); }
private:
    static constexpr int W = 160, H = 120;
    u8 cell[(H + 2) * W] = {};
    bool awake[H + 2] = {};
    struct Grain { s16 x, y, vy; u8 c; } g[7000];
    int n = 0, y0 = 0, y1 = 0, head = 0;
    gfx::Canvas pic;
    sand::Rng rng;
    void show(int i);
    void wake(int y) { for (int r = y - 1; r <= y + 1; r++) if (r >= 0 && r < H) awake[r] = true; }
    void pass();
};

class Lanes {
public:
    static constexpr int NONE = -1, BACK = -2;
    bool init() { return sand.init() && gfx::load(floor, "romfs:/lanes.t3x"); }
    void show(const Lane* l, int n, int pick);    // a new list
    void refresh(const Lane* l, int n);           // the same list with other words or numbers
    int update(u32 down);                         // the lane confirmed, or BACK
    void draw() const;
    void backdrop() const { gfx::picture(floor); }
    const gfx::Picture& wall() const { return floor; }
    int pick = 0, n = 0;
    float fill = -1;                              // 0..1: the chosen lane fills only as far as this
    void spill() { sand.dump(); }
    void pour(int top, int bottom, int color, int reach) { sand.step(top, bottom, color, reach); }      // for a menu that draws its own lanes
    void sand_() const { sand.draw(); }
    int turned = 0;                               // -1 or 1: left or right was pressed on a lane with beads
private:
    gfx::Picture floor;
    Lane lane[7];
    LaneSand sand;
    float high[7] = {};
    int t = 0, going = 0;
};
void bar(const char* s, const char* right = nullptr, float sink = 0, float own = 1);     // (own: less where there is water already) the strip along the bottom with what to press
