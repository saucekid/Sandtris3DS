#pragma once
// The pump room's sand: grains fall from the grate, land, slide and pile up. The pile is a heap in the room: it leans on
// the back wall and runs out over the floor, up against the starting blocks. Its layers are painted grain by grain.
#include <algorithm>
#include <functional>
#include "scene.h"
#include "board.h"
#include "grate.h"

class Pump {
public:
    bool init();
    void reset();
    void bounds(int l, int r) { left = l; right = r; }   // the piles stay between these: the blocks stand there
    void drop(int x, u8 color, float speed);       // a grain comes through the grate at column x of the tank
    void rise(int x, u8 color);                    // and one goes the whole way back up through it
    void spill(float x, float y, float vx, u8 color);      // one from somewhere in the room
    void step();
    void build();                                  // this frame's heap
    void heap(const C3D_Mtx* onto) const;          // onto: flattens it into its shadow
    void draw() { if (flying) gfx::canvas(air, 0, 0); }        // what is still falling
    int falling() const { return n; }
    int catchL = 999, catchR = 0, caught = 0;       // what comes down between these goes into the tray that stands there
    bool empty = false;                              // pump it all away, down to the floor
    bool clear() const { for (int x = left; x <= right; x += 3) if (top[x] < FLOOR) return false; return true; }
    // LOST PROPERTY stands under the grate: what comes down between l and r goes into it, and lies there in a heap of its own
    static constexpr int BINW = 100, BINROWS = 22, BINY = 185, BINFULL = 21;
    bool boxed = false;
    int binL = 0;
    u8 shutLids = 0;                                 // which thirds of it have their lid down: what falls on one rolls on to the next that is open
    bool wet = false;                                // it is a bucket of bleach: what comes into it is gone
    int dunked[8] = {}; float dunkX = 0;             // how many of each colour since somebody looked, and where the last one went in
    void bin(bool on, int l = 0) { boxed = on; if (on) binL = l; }
    float binHeight(int x) const { return bin_[std::clamp(x - binL, 0, BINW - 1)]; }
    const C3D_Tex* picture() const { return &pic.tex; }
    static constexpr int BINAT = 330;                // where its heap is on that picture
    void tray(int l = 999, int r = 0) { catchL = l; catchR = r; caught = 0; }
    Grate grate;                                   // the way in, seen from below
    int height(int x) const { return top[x]; }
    int leftmost() const { return left; }
    int rightmost() const { return right; }
    // For the replay, which knows where each grain is: one put on the heap, one taken off it again, and those in the air at a moment.
    void lay(int x, u8 c);
    void lift(int x);
    std::function<void(float at, float v, const std::function<void(int, int, u8)>&)> ghost;
    float ghostAt = 0, ghostV = 0, ghostWas = 0, ghostU = 0;        // the moment and the pace now, and as drawn
private:
    static constexpr int MAX = 7000, FLOOR = 226, FULL = 118;
    struct Grain { s16 x, y, vx, vy; u8 c; bool up = false; } g[MAX];      // 1/16 pixels
    int n = 0, left = 2, right = 317;
    s16 top[320];
    u8 pile[240][320];
    gfx::Canvas pic, air;                          // the heap's layers; the grains in the air
    scene::Mesh body, foot;
    bool flying = false, dirty = false;
    sand::Rng rng;
    bool sinking = false;
    float bin_[BINW] = {};
    u8 binPile[BINROWS][BINW] = {};
    void intoBin(int x, u8 c);
    bool atBin(Grain& q);                            // it has gone in
    void put(int x, int y, u16 c) { pic.data()[gfx::swizX[x] + gfx::swizY[1][y]] = c; }
    u16 under(int x, int y) const;
    void land(int x, u8 c);
    void sink();
};
extern u16 kGrain[256], kCrust[256];               // the colour of a grain byte; the same at the lit surface
void makeColors();
