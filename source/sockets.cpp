#include "sockets.h"
#include <3ds.h>
#include <cstdlib>
#include <malloc.h>
namespace sockets {
namespace {
constexpr u32 ROOM = 0x80000;
struct Door { LightLock l; Door() { LightLock_Init(&l); } } door;
u32* room = nullptr;
int users = 0;
}
bool take() {
    LightLock_Lock(&door.l);
    if (!users) {
        room = (u32*)memalign(0x1000, ROOM);
        if (!room || R_FAILED(socInit(room, ROOM))) { std::free(room); room = nullptr; LightLock_Unlock(&door.l); return false; }
    }
    users++;
    LightLock_Unlock(&door.l);
    return true;
}
void give() {
    LightLock_Lock(&door.l);
    if (users && !--users) { socExit(); std::free(room); room = nullptr; }
    LightLock_Unlock(&door.l);
}
}
