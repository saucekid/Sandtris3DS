#pragma once
// The kiosk: a wall of lockers, a row for each kind of thing. What you drained stands in four glasses on the top screen.
#include "gfx.h"
#include "purse.h"
#include "shaft.h"

class Mii;
class Kiosk {
public:
    static const char* called(int thing);
    bool init();
    void open();
    bool update(u32 down, u32 held, Mii& you, Mii& them);      // true: back to the menu
    void drawTop(int eye) const;                         // flat, in front of the hall
    void drawBottom() const;
    float guest() const { return guest_; }        // 0..1: how far somebody to play with has come up; for what only others see
    static void prize(int which, float x, float wide, float px, float top, float low, float t, float a = 1);      // what the two towels that are won do: a column of it
    void towel(int which, int x, int top, int wide, int rows, float px, float py) const;      // two columns of its cloth, for the line in versus
private:
    mutable Shaft window;                         // a tank let down to show what could be behind yours
    sand::Board air;
    float hung = 0; int behind = 0;
    static constexpr int ROWS = locker::ROWS, THINGS = locker::THINGS;
    gfx::Picture art;
    bool have[THINGS] = {};
    int purse[5] = {}, old[5] = {}, fall[5] = {};
    float most = 20000;                           // what a glass holds. The same for all four and for a whole visit: more stands higher, and what goes down is what you pay
    int on[ROWS] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1}, key[4] = {13, 14, 15, 18};
public:
    bool takesLR() const { return row == locker::MOVES || hung > .01f || row == locker::VIEWS; }      // there L and R are places to put a move, or a tank hangs in front
private:
    int row = 0, col[ROWS] = {}, t = 0, since = 0, buying = 0, no = 0, was[5] = {};
    bool pouring = false;
    void note() const;
    void bare();
    void dress(Mii& you, bool trying) const;
    float slide[ROWS] = {}, rise = 0, guest_ = 0, shown[5] = {}, lift = 0, door[THINGS] = {}, hop = 0;
    int px = -1, py = 0, grabbed = -1; float from = 0; bool dragged = false;
    int item() const;
    int lacks(int c) const;
    bool canPay() const;
    void take(int i);
    void show(Mii& you, Mii& them);
    void put(const Rect& r, float x, float y, float alpha = 1) const { gfx::patch(art, r.x, r.y, r.w, r.h, x, y, alpha); }
    void glass(int c) const;
    void locker(int i, float x, float y, bool chosen) const;
    float swing[ROWS] = {}, vswing[ROWS] = {}, last[ROWS] = {}, lamp[THINGS] = {};      // how far the things in a row hang to one side
    // nothing jumps: each of these runs after what it should be
    float cut[5] = {}, up[5] = {}, miss[5] = {}, pale[5] = {}, lit[ROWS] = {}, tick[THINGS] = {}, frameX = 0, frameY = 0, plate = 0;
    int gone = -1, goneFor = 0, seen = 0, named = 0;      // what is on its way out up there, and how long the last thing was there
    void shown_(int i, int in, int out) const;
};
