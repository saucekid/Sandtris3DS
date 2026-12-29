#pragma once
// KEEP DRY: the bucket of bleach under the grate. The tubes drink from it. Sand that falls in goes white and is gone; sand
// that has been bleached before and painted since keeps its colour, and spoils the lot.
#include "scene.h"
class Pump;

class Bucket {
public:
    static constexpr float X = 175;               // under the grate, beside the starting block
    static constexpr float EDGE = -65;            // the height of its rim
    static void prepare();
    void update(Pump& p, float in, bool open, bool drinks, int hits, u8 dye, bool spoilt, float t);      // in: how far it has come into the room; dye, spoilt: the colour that ruins it, and whether it is in there
    void draw(float t) const;
    void front(float t) const;                    // its near side, its lid, what runs over: after the tubes that hang in it
    void drops() const;                           // what splashes, flat over it all
    float top() const { return level; }           // of the bleach, in the room
    float open() const { return lid.x; }
    float stew() const { return mix; }            // how much of it has turned
    float slide() const { return off; }
    void stain(int k, u8 c) { if (k >= 0 && k < 3) run[k] = c, runs[k] = 0; }
private:
    struct Ease { float x = 0, v = 0; void go(float to, float k, float c) { v = (v + (to - x) * k) * c; x += v; } };
    static constexpr int BITS = 70, RINGS = 5, SIDES = 22, HEADS = 13;
    Ease lid, jolt, foam, rock, wobble, lean, slosh, swing;      // the lid where it leans, and lying down; the bucket; what is in it; its handle
    float level = -70, mix = 0, off = 300, stir = 0;
    u8 ink = 1, run[3] = {};
    float runs[3] = {};
    bool shut = true;
    bool fresh = true;
    int knocks = 0;
    float gone = 0, spin = 0, ripple = 1, hitX = 0;      // how far the lid has come off; which way it wobbles; the last ring on the bleach
    int seen = 0, since = 0, n = 0;
    struct Bit { float x, y, vx, vy; s16 life; u8 c; } bit[BITS] = {};
    int next = 0;
    void splash(float x, u8 c, float hard);
};
