#include "sockets.h"
#include <3ds.h>
#include <cstdlib>
#include <curl/curl.h>
#include <malloc.h>
namespace sockets {
namespace {
constexpr u32 ROOM = 0x80000;
struct Door { LightLock l; Door() { LightLock_Init(&l); } } door;
u32* room = nullptr;
int users = 0;
void shut() { socExit(); sslcExit(); std::free(room); room = nullptr; }
}
bool take() {
    LightLock_Lock(&door.l);
    if (!users) {
        room = (u32*)memalign(0x1000, ROOM);
        const bool ssl = room && R_SUCCEEDED(sslcInit(0));      // the random numbers of a safe connection come from there
        if (!ssl || R_FAILED(socInit(room, ROOM))) { if (ssl) sslcExit(); std::free(room); room = nullptr; LightLock_Unlock(&door.l); return false; }
        if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) { shut(); LightLock_Unlock(&door.l); return false; }
    }
    users++;
    LightLock_Unlock(&door.l);
    return true;
}
void give() {
    LightLock_Lock(&door.l);
    if (users && !--users) { curl_global_cleanup(); shut(); }
    LightLock_Unlock(&door.l);
}
}
