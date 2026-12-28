#pragma once
// What the hard badges win you does something: the lantern fish has a lure with plankton round it, the suit of sand runs off its wearer, gold
// catches the light. Made new each frame, in the wearer's own units, like what dangles.
#include "scene.h"
#include "dangle.h"

class Regalia {
public:
    struct On {
        int suit = -1, along = -1; bool cap = false, lens = false;      // cap: the champion's; lens: the golden ones
        V3 glass[2], out[2];                     // the middle of each lens and which way it looks
        V3 crown[3];                             // three places on the cap
        V3 medal, face;                          // where it hangs, and which way it looks
        V3 foot[2];
        float stir = 0;                          // how much the wearer moves
    };
    void step(const Dangle::Body& b, const On& w);
    void build(const Dangle::Body& b, const On& w);
    scene::Mesh solid, light;                    // light: shines by itself, and is drawn after everything else
    static bool any(const On& w);
    static u32 sand(float level);                // the colour that runs past there
    float flow = 0;                              // how far the sand has run; layers
private:
    struct Star { V3 off; int t = 0, on = 0; float r = 0; } star[6];
    struct Grain { V3 p, v; int t = 0; u32 c = 0; } grain[30];
    struct Mote { float a = 0, h = 0, t = 0; } mote[8];
    V3 tip, tipV, bulb, bulbV, last;
    int was = -1, nextStar = 0, nextGrain = 0, wait = 40;
    float swept = 0;                             // of the medal's own movement
    V3 place(const On& w, const Star& s) const;
};
