#pragma once
// Sound: effects from romfs:/sfx.bin, music unpacked block by block on a thread of its own.
#include "sounds.h"

namespace snd {
bool init();                                      // false without the console's DSP firmware; everything else still works
void quit();
void frame();                                     // once a frame
void play(Sfx s, float volume = 1, float pitch = 1, float pan = 0);     // pan -1 left .. 1 right
void later(Sfx s, int frames, float volume = 1, float pitch = 1, float pan = 0);      // when what is heard now has had its moment
void drone(Sfx loop, float level, float pitch = 1);      // the sound something big makes for as long as it does it; the same rule
void pour(float level);                           // sand running through the grate, 0 none .. 1 a flood; say it every frame
void song(Song s);                                // fades over; the same song goes on
// How the game is going, each 0..1: drums, tune, glitter, danger; rate 1 is the written speed. The layers slide to it.
void mood(float beat, float tune, float joy, float heat, float rate = 1);
void muffle(bool under);                          // as if heard under water: while paused
void duck(int frames);                            // the music steps back for something important
void volumes(int music, int effects);             // 0..5
bool working();
}
