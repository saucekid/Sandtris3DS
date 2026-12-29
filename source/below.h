#pragma once
// The bottom screen while playing: the pump room, its sand, and whoever stands there.
#include "floats.h"
#include "hooks.h"
#include "omen.h"
#include "mii.h"
#include "pail.h"
#include "pump.h"
#include "works.h"
#include <functional>

class Fight;
class Tag;
class Below {
public:
    void clear() { aside = true; up = 1; }      // they are not there to begin with
    bool roomy() const { return !works.clock || up > .7f; }      // on their way out, and out before anything can come down as far
    bool aside = false;                           // the clock and the depth scale make room
    Fight* guest = nullptr;                       // a boss has a limb down here, too
    const Tag* hung = nullptr;                    // on the title something hangs from the ceiling
    Omen omen;                                    // who is coming, or here
    Pump pump;
    Works works;
    Floats floats;
    Hooks hooks;                                  // the rules of the room, in their place
    bool lone = false;                            // the second block is still empty
    void arrive() { lone = false; high = 190; fast = 0; }      // and now somebody lands on it
    Mii mii[2];
    bool init(const MiiParts& p);
#ifdef SELFTEST
    static void cast(int k, MiiLook* l, int& cap, int& eyes, int& suit);        // `set pair 1`: him and her of the trailer; 2: the other way round
#endif
    void dress(int k, MiiLook l, int cap = -1, int eyes = -1, int suit = -1, int along = -1, int towel = -1) {
#ifdef SELFTEST
        cast(k, &l, cap, eyes, suit);
#endif
        mii[k].wear(-1, -1); mii[k].make(*parts, l); mii[k].wear(cap, eyes, suit, along, towel); }      // what it wears is fitted to its head
    void cast(int n);                             // one player, or two facing each other
    void update(bool running);                    // running: sand is on its way, so the valve turns
    void build() { pump.build(); for (int k = 0; k < who(); k++) mii[k].build(); }
    float sun = 0;                               // daylight comes down through the empty tank and falls on the first Mii
    float leap = 0;                              // how high the first Mii has jumped, on its way up to the hall
    void draw();
    void toss(bool away, int color);              // a bucket of wet sand goes across, 'away' from you
    float beside = 0;                             // the first Mii has stepped over to it, 0..1
    float turned = 0;                             // the valve, by hand
    bool byHand = false;                          // and only by hand: running sand does not turn it. The block stands closer to it then
    void nearer(bool on);
    std::function<void()> wall;                   // something on the wall, behind the sand that falls
    float needle = 0;                             // the pace clock, in turns
    void sound(float depth, bool now = false) { want = depth; if (now) { deep = depth; rush = 0; lit = 0; } }     // how deep it is, with the part of the way to the next depth
    bool finger(bool down, bool held, int x, int y);      // on the touch screen; true if it landed on somebody
    int count() const { return n; }
private:
    Pail pail;
    V3 flight(int t, bool away) const;
    const MiiParts* parts = nullptr;
    int n = 1;
    u32 t = 0;
    float wheel = 0, up = 0;
    bool busy = false;
    struct { int t; bool away; u8 c; } fly[4] = {};
    struct { float x, y, vx, vy; u8 c, life; } bit[80] = {};
    int next = 0;
    float high = 0, fast = 0;                     // the second Mii, on its way down to its block
    int who() const { return lone ? 1 : n; }
    V3 feet(int k) const; float yaw(int k) const;      // where it stands, and which way it faces
    void reach();                                 // its hands, on the wheel
    float deep = 1, want = 1, rush = 0;           // the depths painted on the wall climb past a marker
    int lit = 0;                                  // frames since one arrived, counted down
    void scale() const;
};
