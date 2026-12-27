#pragma once
// The dust bag of BAG FULL, in the pump room. What the hose swallows comes down here and shows through the cloth, in layers of its own
// colours. To blow it back the bag wrings itself out. It hangs on springs: it swings, sags, jiggles and unwinds. It has no part in the rules.
#include "pump.h"
#include "limbs.h"

class Bag {
public:
    static constexpr int LAYERS = 14, FULL = 850;
    void swallow(int c) { send(c, .034f); }       // a lump leaves the ceiling on its way down into it
    void cough(int c) { send(c, -.034f); }        // and one goes up
    void hit(int which, int c);                   // a seam bursts, and that colour runs out of it until it has been patched
    void land() { fillV += .03f; sagV += 7; av += .012f; tight = 1; }      // that clump drops into it
    bool poke(float x, float y);
    void clump(float u, float size, int c) { big = {u, size, (u8)c}; }      // the one that is too much for it, on its way through that hose; size 0: none
    void taste(int c) { if (c > 0 && c < 5) tasted[c]++; }
    // held: grains in it; air: it is blown up a little; wring: turns it is to be wound up by; out: it is pulled up through the ceiling
    void update(int held, float air, float wring, bool shake, bool out, Pump& pump);
    void draw();
    V3 neck() const;                              // where the hose goes in
    float swell(float u) const; u32 ink(float u, u32 c) const;      // what is on its way through that hose
    bool gone() const { return lift > 249; }
    float lifted() const { return lift; }
private:
    static constexpr int RINGS = 23, SIDES = 13;
    struct { float u, v; u8 c; } lump[4] = {};
    struct { float u, size; u8 c; } big = {0, 0, 1};
    float tight = 0, swollen = 0, swollenV = 0;   // more in it than it can hold
    float shown_ = 0;                             // how many layers are to be seen: a new one grows up out of the one below it
    struct Tear { int age = -1; u8 c = 1; float size = 0, v = 0; } tear[3];
    u8 layer[LAYERS] = {1, 3, 2, 4, 1, 2, 3, 4, 2, 1, 3, 4, 2, 1};
    int tasted[5] = {}, layers = 0, n = 0;
    float fill = 0, fillV = 0, puffed = 0, twist = 0, twistV = 0, sag = 0, sagV = 0, a = 0, av = 0, b = 0, bv = 0, lift = 250, liftV = 0;
    void send(int c, float v);
    struct Ring { float r, deep, on; };           // its radius there, how deep its folds are, and where they begin
    Ring ring(float v) const;
    static float fold(const Ring& q, float angle, float& slope);      // how far the cloth is from its middle; slope: how steep the fold is
    V3 middle(float v) const;
    float tall() const { return 90 + 26 * fill + sag - 12 * std::min(1.6f, std::fabs(twist)); }
    float turned(float v) const { return twist * 6.2832f * limbs::smooth(.02f, .95f, v); }
    float level() const { return std::pow(std::max(0.f, fill), .62f) * .93f; }
    V3 skin(float v, float angle) const;          // a point of the cloth, by its place on it
};
