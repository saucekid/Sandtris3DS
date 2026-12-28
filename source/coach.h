#pragma once
// One big button on the lower screen: the one to press next. It says what to do without a word, goes down by itself in a slow beat,
// and goes down with yours.
#include "gfx.h"

class Coach {
public:
    void reset();
    void show(u8 want, u8 pressed, bool beats = false);      // each frame: one of sand::Input, or 0 for none; what is pressed right now
    void draw(float x, float y, float lamp) const;           // where its foot stands; how strong the lamp over it is
    u8 shown() const { return next; }
    bool stick = false;                                      // to the sides with the Circle Pad, not with the +Control Pad
private:
    u8 key = 0, next = 0;
    float up = 0, push = 0, ring = 0;
    float rock[2] = {}, speed[2] = {};                       // how far the pad has tipped to the right and away, on its soft middle
    void solid(int button, float x, float y, float u) const;
    int button() const;                                      // the one that does it, as set in the controls menu
    int t = 0;
};
