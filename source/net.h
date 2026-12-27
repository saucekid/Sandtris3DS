#pragma once
// Finding somebody to play: 3DS consoles nearby (local wireless), or anyone through our own small server (server/).
#include "stream.h"
#include <3ds.h>

namespace net {
enum State { IDLE, WORKING, WAITING, READY, FAILED };      // WORKING: something slow is running; WAITING: open, nobody there yet
struct Found { u16 name[11]; u8 mii[92]; u16 wins; udsNetworkStruct where; };

void host(const u16* name, const u8* mii, u16 wins);       // nearby: be found
void scan();                                               // nearby: look around; found() has the result when it stops WORKING
int found();
const Found& at(int i);
void join(int i);
bool everybodys();                                         // there is a server for everybody (SERVER in the Makefile)
void online(const char* server, int port, const char* want);    // no server: that one. want: "ANY", "MAKE" or "JOIN ABCD"

void update();                                             // once a frame
State state();
const char* trouble();                                     // why it FAILED, in words for the screen
const char* code();                                        // of the room that was made
bool hosting();                                            // this console speaks first in the match
sand::Link* link();                                        // valid while READY
void close();                                              // quick; what is slow happens behind the scenes
void quit();
}
