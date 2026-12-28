#pragma once
// The buttons of the console, cut out of two sheets of pool foam, in 3D. The tutorial shows one big, the controls menu floats all of them.
#include "keys.h"
#include "scene.h"

namespace foam {
constexpr int STICK = keys::BUTTONS;                                   // the Circle Pad: a cap that slides on its plate
constexpr int NORTH = 1, WEST = 2, SOUTH = 4, EAST = 8;                  // arms of the pad that are meant: their arrows are red.
void cut();                                                      // builds them, once
void begin();                                                    // on the lower screen, in front of all that has been drawn
void end();
void draw(int button, const C3D_Mtx& at, float alpha, int arms = NORTH, float beat = 0, float slide = 0);      // 66 to 76 wide at size 1; facing you, its face 10 in front of its middle
}
