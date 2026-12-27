#pragma once
// What you can say to a rival: four swim floats on the wall between you. Touch one and your Mii takes it down and holds
// it up; its outline stays on the wall. The rival's are thrown to them from above.
#include "mii.h"

class Floats {
public:
    static constexpr int N = 4;
    bool init();
    void hang(bool on, bool later) { up = on; if (on) set = later; }      // later: after a match, with other words on them
    void hold(int who, int which) { held[who] = which; }                  // -1: puts it back
    int at(int x, int y) const;                                           // which one is under a finger, or -1
    bool caught(int who) const { return held[who] >= 0 && out[who][held[who]].x > .5f; }
    void step();
    void draw(const Mii* mii, const V3* feet, const float* yaw, const C3D_Mtx* onto) const;
private:
    struct Spring { float x = 0, v = 0; void go(float to, float k, float c) { v += (to - x) * k; v *= c; x += v; } };
    scene::Mesh board[N], ghost, pegs, word[2][N];
    Spring out[2][N], drop[N];                                            // 1: in the hands; 1: on the wall
    float gone[N] = {};                                                   // how far it has fallen off the wall
    int held[2] = {-1, -1}, wait = 0;
    bool up = false, set = false;
};
