#pragma once
// sandtris/report.txt on the SD card: what this console's own parts file looks like and, if the game ever stands still for five
// seconds, what it was doing. A frozen console cannot be looked into, so it has to be written down while it happens.
namespace watch {
void start(const char* note);
void at(const char* doing);                      // what the frame has got to; the text must stay where it is
void scene(int screen, int a, int b);            // the screen, and the sand that is going in each tank
void stop();
}
