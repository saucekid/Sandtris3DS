#pragma once
// For the trailer only: a list of frames made by trailer/film.py, drawn with the game's own Miis, hall and light, each one saved as a picture.
#ifdef SELFTEST
#include <3ds.h>
class Hall;
struct MiiParts;
namespace film {
bool on();
bool between();                              // a picture is half drawn: nothing may move
void step(MiiParts& parts);                  // the next frame of the film
void draw(Hall& hall);
void shoot();                                // after the picture is done: the film's, or every so many frames of a game ("record")
u32 ground();                                // what is behind everything
}
#endif
