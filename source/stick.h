#pragma once
// The Circle Pad and the C-Stick (New 3DS) steer by how far they lean: a touch moves the piece one grain, a little more
// makes it creep, all the way slides it as fast as the +Control Pad does. How soon is a setting.
#include "board.h"
#include <3ds.h>

namespace stick {
void init();
void quit();
bool second();                   // a New 3DS: it has the C-Stick, ZL and ZR
sand::u8 steer(u32 held);        // once a tick: IN_LEFT, IN_RIGHT, IN_DOWN and IN_FINE from the +Control Pad and both sticks
}
