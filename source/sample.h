#pragma once
// How a game went, as a core sample: everything that was drained pours back into the empty tank, clear by clear
// in the order it left, as high as the score stands against the best one.
#include "board.h"
#include "gfx.h"

class Sample {
public:
    void forget() { n = clears = 0; big = last = -1; run = 0; for (s32& v : by) v = 0; }       // a new game: what is shown may still stand
    void see(const sand::Board& b);               // after each tick: notes a clear
    void pretend(sand::Board& b, int k);          // for the self-test: k clears
    void clean() { on = false; drops = 0; }       // nothing in the tank, at once
    // value fills high rows if it is as much as most. best: where a rope is strung from wall to wall, -1 for none.
    void pour(int value, int most, int high, int best, int biggest, int chain, const char* rider = nullptr);
    void leave(bool up = false) { if (on && !going) going = 1, rises = up; } // sinks through the grate again, or is drawn up out of the tank
    void update();
    void draw(float x, float y) const;            // rope and tags, over the tank's picture
    template <class F> void paint(F put) const;
    bool showing() const { return on; }
    bool beaten() const { return on && best >= 0 && value > best && (poured - drops) * (long long)value >= (long long)best * std::max(goal, 1); }
    int falling() const { return drops; }
    static constexpr int W = sand::W, H = 160;    // the tallest it can be
private:
    struct Clear { u32 n; u8 c; } log[600];
    static constexpr int BANDS = 40;
    struct { u32 n; u8 c, mark; } band[BANDS];     // as it is shown: in a long game neighbours share a layer, or it would be nothing but specks
    int bands = 0;
    int n = 0, clears = 0, big = -1, last = -1, run = 0;       // the biggest; the end and the length of the longest chain
    s32 by[5] = {};
    struct Drop { s16 x, y, vy; u8 c; } drop[3200];
    u8 cell[H][W];                                // from the bottom up. Colour, shade, 32: the biggest clear, 64: the longest chain
    s16 top[W];
    bool on = false, rises = false;
    int drops = 0, going = 0, t = 0, goal = 0, poured = 0, rate = 1, at = 0, resting = 0, high = 0, won = 0;
    int value = 0, best = -1, biggest = 0, chain = 0;
    u32 total = 0, upto = 0;
    float sunk = 0, lift = 0, vlift = 0, mark[2] = {}, lo[4] = {}, hi[4] = {};      // where the two lie: beside their tags, and anywhere
    char rider[16] = "";
    sand::Rng rng;
    float level() const { return poured ? (float)(poured - drops) / W : 0; }
};
