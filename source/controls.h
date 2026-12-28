#pragma once
// The controls menu. Every job has a lane with a block in it that shows what the job is, and the buttons that do it float there.
// Choose a lane, press the button you want, and it swims over. Any other press only shows what that button does now.
#include "keys.h"
#include "lanes.h"

class Controls {
public:
    enum Row { MENUS = keys::JOBS, STICK, ROWS };
    void open();
    bool update(u32 raw, u32 held, Lanes& lanes);      // what is really pressed; true: go back
    void draw(const Lanes& lanes) const;
    void idle();                                       // while the floors go by
    int pick = 0;
    bool asks = false;                                 // the next button pressed goes into the lane
    int hops = 0;                                      // a button has just come home: your Mii is pleased
private:
    struct Float { float x, y, vx, vy, press, roll; int lane; } f[keys::BUTTONS] = {};
    struct Ring { float x, y; int t; } ring[8] = {};
    float act[ROWS] = {};                              // each lane's block: 0 at rest, else how far it is in what it does
    float cross = 0, wait = 0, slot = 0;               // A and B past each other; how long it has asked; the empty place
    int t = 0, rings = 0, quiet = 0, grab = -1;
    u8 turns[2] = {};                                  // how far round the two turning blocks are
    void home(int i, float& x, float& y) const;
    void splash(float x, float y);
    void give(int button, int job);
    void show(int job);
    void swim();
    void block(int job, float x, float y) const;
};
