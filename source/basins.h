#pragma once
// The wall with the puzzles, on the lower screen: every one is a small tank full of sand that will not drain. One that has been solved is
// rinsed: clear water stands in it, and runs on through the pipe to the next. Four to a row, and as many rows as core/shelf.h needs.
#include "clubhouse.h"
#include "gfx.h"
#include "board.h"
#include <cstring>

// Which have been solved: sdmc:/sandtris/puzzles.bin, by what they are and not by where they stand, so the list may change.
namespace solved {
bool has(int i);
bool add(int i);                                  // false: it was already
int count();                                      // of those in the game
void forget();
void store();                                     // called by the thread that writes the saves, see save.cpp
}

class Basins {
public:
    static constexpr int NONE = -1, BACK = -2, COLS = 4;
    bool init(const gfx::Picture* wall);
    void open(int pick, bool anew = false);                          // before it is seen
    int update(u32 down);                         // the one confirmed, or BACK
    void idle() { move(); }
    void rinse(int i);                            // this one has just been solved: it runs out, fills with water, and the water runs on
    bool rinsing() const { return at >= 0; }
    void hurry();                                 // all of that at once
    void say(const char* wish);                   // once a frame: what the chosen one asks for
    void draw() const;
    int pick = 0;
private:
    static constexpr int GW = 60, GH = 36, SLOTS = 24, SIDE = 8;      // its glass; a grain is one pixel. As many are kept as a picture has room for, SIDE next to each other
    const gfx::Picture* wall = nullptr;
    gfx::Canvas pic;
    u8 cell[SLOTS][GH][GW] = {};
    int in[SLOTS];                                // which one is in each
    Corners frame;
    float roll = 0;                               // how far down the wall we have gone
    float turned = 0, spin = 0;                   // the meter: what its drums say, and its wheel
    char said[40] = {}; float hang = 0, fall = 0; int was = 0;      // the sign with what is asked for, and how far it is up behind the pipe
    void top() const;
    int cheer = 0;                                // all of them are clear: a wave goes through the wall
    int at = -1, t = 0, clock = 0;                // the one being rinsed, and for how long
    sand::Rng rng;
    void move(bool all = false);
    void aim(bool now);
    void bring(int i);
    bool settle(int s);
    void show(int s);
    float water(int i) const, flow(int i) const;  // how full of it that one is, and the pipe behind it
    float y(int i) const;
    void basin(int i) const;
};
