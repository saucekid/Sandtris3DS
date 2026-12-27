#pragma once
// The page where you choose which part of the pool to repair: all of them hang through the ceiling side by side, and the chosen one
// comes down and does to a bed of sand what it will do to yours. What they are and do is in exhibits.h.
#include "clubhouse.h"
#include "exhibits.h"

class Repairs {
public:
    static constexpr int NONE = -1, BACK = -2;
    bool init() { return bed.init(); }
    void open(u32 fixed);                         // before it is seen; fixed: a bit for each that has been repaired
    int update(u32 down);                         // the one confirmed, or BACK
    void idle() { move(false); }                  // on its way out
    void draw(const gfx::Picture& wall) const;
    int pick = 0;
private:
    static constexpr int N = sand::BOSSES;
    static constexpr float PITCH = N <= 8 ? 320.f / N : 42.6f, ROW = N * PITCH - 320;      // more than eight do not fit side by side: then the row goes past, and there is always half of one more to be seen
    Soft past;                                    // how far it has gone
    float home(int i) const { return PITCH * (i + .5f) - past.x; }
    float wants() const { return std::clamp(PITCH * (pick + .5f) - 160, 0.f, ROW); }
    Stall stall[N];
    Bed bed;
    Corners frame;
    Soft tag[N];                                  // the plates of the repaired ones: 0 up in the duct, 1 hanging
    u32 fixed = 0, known = ~0u;                   // known: whose plate has been seen to come down
    int t = 0, going = 0;
    void move(bool chosen);
};
