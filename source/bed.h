#pragma once
// A bed of loose sand across the lower screen, and everything that can be done to it. It lies on a grate; no grain is made or lost
// while it is played with. It knows nothing about who is playing.
#include "gfx.h"
#include "board.h"

class Bed {                                       // grains of 2 x 2 pixels; every place below is in pixels of the screen
public:
    static constexpr int TOP = 76, FLOOR = 172;
    bool init();
    void fill(u32 seed);                          // level again, in waves of four colours
    void step();
    void draw() const;
    float surface(float x) const;                 // where the sand begins there
    int take(float x);                            // lifts the top grain off: its colour, or 0
    void toss(float x, float y, float vx, float vy, int c);         // one grain, let go: it lands and stays
    void suck(float x, float y, float tx, float ty, int c);         // one grain, on its way to a mouth, where it is gone: whoever took it keeps it
    void water(float x, float y, float vx, float vy);               // a drop: it takes the top grain along to the side
    void bleach(float x, float y);                // a drop that leaves a white patch; the colour comes back
    void frost(float x, float y, float vx, float vy);               // cold air: where it meets the sand it freezes, each grain in its own colour. It thaws again
    void glint(float x) { shineX = x; shineT = 24; }                // light runs over the ice there
    void paint(float x, float half, int deep, int c);
    void stir(float x, float y, float r, int n);
    void leak(float x, float y);                  // a grain falls from there. It is one that slipped through the grate under the highest heap
private:
    static constexpr int W = 160, H = (FLOOR - TOP) / 2, FLIES = 280, PALE = 32, ICED = 64;
    enum How : u8 { SAND, INTAKE, WATER, BLEACH, FROST };
    struct Fly { float x, y, vx, vy, tx, ty; u8 c; How how; s16 life; } fly[FLIES] = {};
    u8 cell[(H + 1) * W] = {};                    // colour, shade, and whether it is bleached just now
    bool awake[H + 1] = {};
    int next = 0, shineT = 0;
    float shineX = 0;
    gfx::Canvas pic;
    sand::Rng rng;
    int col(float x) const { return x < 0 ? 0 : x > 319 ? W - 1 : (int)x / 2; }
    int first(int x) const { int y = 0; while (y < H && !cell[y * W + x]) y++; return y; }
    void set(int x, int y, u8 v);
    void show(int i);
    void land(int x, u8 c);
    Fly& launch();
};
