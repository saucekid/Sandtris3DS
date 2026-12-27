#pragma once
// How a coat of paint breaks: into plates, as mud does. Which plate a place in the tank belongs to is the same for the rules, which
// let a plate go, and for the picture, which shows its edges opening.
#include "board.h"

namespace sand {
struct Crack { u8 plate, edge, when, up; };       // edge: quarter pixels to the nearest border; when: how dry it has to be (0 to 100) for that border to open here; up: above the plate's middle
constexpr int PLATE_W = 14, PLATE_H = 11, PLATES_X = (W + PLATE_W - 1) / PLATE_W, PLATES_Y = (VISIBLE + PLATE_H - 1) / PLATE_H, PLATES = PLATES_X * PLATES_Y;
static_assert(PLATES <= 256);
const Crack& crack(int c, int r);                 // r counted from the rim down
int lets(int plate, int within);                  // when this one comes off, of so many ticks
}
