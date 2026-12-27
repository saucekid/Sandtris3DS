#pragma once
// How a boss is doing, on the two lane ropes the tank hangs between. In Repairs, on the right, three floats: they sit at the top while it is
// well, and each hit sends one down to the floor. The next one creeps down while a hit is building, and back up if that is lost.
// On the left, in Endless, the number of the next depth comes down: when it lands, the boss goes.
#include "boss.h"
#include "gfx.h"

class Tally {
public:
    void reset();
    void update(const sand::Boss& foe, bool here, bool endless, int level, float way);      // here: it is fighting; way: 0..1 of the way to the next depth
    void draw(float ty) const;
    void ropes(const gfx::Picture& frame) const;                 // the ropes' own red floats go plain meanwhile: they would be counted, too
    float dull() const { return plain; }
    int news() const { return said; }            // counts down after a hit
private:
    struct Float { float y = -40, v = 0, green = 0; bool down = false; } f[3];
    float depthY = -40, depthV = 0;
    int number = 0, said = 0, hits = 0, t = 0;
    bool shown = false, both = true;             // both: the repairs are counted on the right rope as well
    float plain = 0;
};
