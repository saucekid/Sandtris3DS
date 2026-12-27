#pragma once
// What the pool's staff reach into the tank with once a toy is won: a plug on its chain, a skimmer net, a bottle of dye.
// 3D: between Pail::screen and scene::end, a unit is a pixel.
#include "scene.h"

class Gear {
public:
    bool init();
    void plug(int color, V3 at, float swing, float turn, float size) const;      // at: the plug; its chain goes up out of the picture
    void net(int color, V3 at, float lean, float turn, float full) const;        // at: the middle of the hoop; full: sand in the bag, 0..1
    void bottle(int color, V3 at, float tip, float turn, float size, bool cork) const;
    void cork(V3 at, float turn) const;
    void drop(int color, V3 at, float size) const;
private:
    scene::Mesh rubber, brass, hoop, bag, dye, glass, stopper, bead;
};
