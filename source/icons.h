#pragma once
// What stands in the four small tanks of the menu: a clipboard, a badge, a kiosk and three sliders, as small models. The chosen one turns
// about; the others stand still, a little askew.
#include "gfx.h"
namespace icons {
constexpr int N = 4;
bool init();
void draw(const float (*at)[2], const float awake[N], int t, int ticks);      // where their middles are; how awake each is; which lines of the plan are ticked
}
