#pragma once
// The rules of the room, as what is there: the buckets that will be thrown hang on a rail, the toys lie on a shelf under it.
// None, some or many of each. A change takes them down or brings them in; what they are set to is what you see.
#include "clubhouse.h"
#include "pail.h"

class Hooks {
public:
    void reset(u8 rules);
    void show(bool on) { up = on; }
    bool shown() const { return up; }
    void set(u8 rules);                           // with a clatter, if it is another
    void edit(bool may, bool at) { mine = may; here = at; }      // may: yours to change; at: the buttons are on it
    bool key(u32 down, u8& rules);                // up and down choose a row, left, right and A change it. True: rules is new
    bool touch(int x, int y, u8& rules);
    void step();
    void draw(const Pail& pail, const C3D_Mtx* onto) const;
    void flat() const;                            // the board, the toys and the words, in front
private:
    static constexpr int L = 113, W = 116, RAIL = 26, SHELF = 104, HIGH = 14;
    struct Thing { float y = -150, v = 0, sway = 0, sv = 0; bool on = false; int wait = 0; } thing[2][3];
    u8 now = 0;
    bool up = false, mine = false, here = false;
    int row = 0, t = 0;
    float slide = 0, sv = 0, hop[2] = {}, lamp = 0;
    Corners frame;
    int level(int r) const { return r ? now >> 2 : now & 3; }
    void turn(int r, int by, u8& rules) const;
    float off() const { return -160 * (1 - slide); }
};
