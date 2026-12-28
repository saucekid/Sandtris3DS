#pragma once
// One big button on the lower screen: the one to press next. It says what to do without a word, goes down by itself in a slow beat,
// and goes down with yours.
#include "gfx.h"

class Coach {
public:
    void reset() { key = next = 0; up = push = ring = 0; t = 0; }
    void show(u8 want, u8 pressed, bool beats = false);      // each frame: one of sand::Input, or 0 for none; what is pressed right now
    void draw(float x, float y, float lamp) const;           // where its foot stands; how strong the lamp over it is
    u8 shown() const { return next; }
private:
    u8 key = 0, next = 0;
    float up = 0, push = 0, ring = 0;
    int t = 0;
};
