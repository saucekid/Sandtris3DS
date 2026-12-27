#pragma once
// Looks once, behind the scenes, whether there is a newer version, and fetches and installs it when asked to (docs/updates.md).
// Without an address (UPDATE in the Makefile) it never touches the network.
#include "release.h"
namespace updater {
enum State { OFF, LOOKING, SAME, NEWER, FAILED };
void init(const char* self);                      // argv[0]: where a .3dsx lies on the card
void start();                                     // look again, if the last time is over
void stop();                                      // at the end of the game, before the romfs is closed...
void settle();                                    // ...and after: a new .3dsx can only take the place of the old one when nothing is open
State state();
const release::Release& found();
const release::File& file();                      // the one of the two this console needs
const char* newest();                             // "1.2.0", once it is NEWER
enum Job { IDLE, GOING, CHECKING, PLACING, GOT, BROKE };
bool canGet();
void get();
void drop();                                      // stop, or put away what became of it; not while it is PLACING, or after
Job job();
int part();                                       // how much has been fetched, of a thousand
int placed();                                     // how much has been installed or checked, of a hundred
const char* why();                                // what went wrong, for the plate
const char* silent();                             // FAILED: why nothing was heard...
int error();                                      // ...and curl's number for it (100 and up: the server's), or 0
bool restarts();                                  // closing starts the new version; a .3dsx has to be opened again
void tend();                                      // once a frame: keeps the console awake, and the HOME button away from an installation
void close();                                     // GOT, and it has been seen: the game ends
bool closing();
}
