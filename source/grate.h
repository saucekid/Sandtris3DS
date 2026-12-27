#pragma once
// The grate between the screens: twelve enamel flaps in six pairs, each hinged on a pin. They sag under the sand that lies on
// them, whatever drains pushes them open, and they clap shut behind it. Seen from above in the tank, from below in the pump room.
#include "board.h"

class Grate {
public:
    static constexpr int N = 12, SLAT = sand::W / N;
    void reset() { for (auto& f : flap) f = {}; wide = 0; }
    void push(int x, float how = .035f);          // a grain goes through at column x
    void rattle(float how);                       // a slam
    void weigh(const sand::Board& b);             // how much lies on each
    void hold(float how) { wide = how; }          // kept open while daylight comes through, 0 to 1
    void step();
    void draw(float x, float y, bool fromBelow) const;       // x: column 0; y: the pins
private:
    struct { float a, v, sag, load; } flap[N] = {};           // a: how far open, in radians
    int t = 0;
    float wide = 0;
};
