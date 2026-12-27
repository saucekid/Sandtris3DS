#pragma once
// Asks once, behind the scenes, whether there is a newer version. Without an address (UPDATE in the Makefile) it never touches the
// network. It only looks: fetching and installing are not written yet, and must not be before the note is signed (docs/updates.md).
#include "release.h"
namespace updater {
enum State { OFF, LOOKING, SAME, NEWER, FAILED };
void start();                                    // again, if the last time is over
void stop();
State state();
const release::Release& found();
// Fetching it. There is nothing behind this yet but a rehearsal for test builds: canGet() is false in every other, so nobody is offered it.
enum Job { IDLE, GOING, GOT, BROKE };
bool canGet();
void get();
void drop();                                      // stop, or put away what became of it
Job job();
int part();                                       // of a thousand
const char* newest();                             // "1.1.0", once it is NEWER
}
