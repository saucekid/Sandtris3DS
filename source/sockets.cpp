#include "sockets.h"
#include <3ds.h>
#include <cstdlib>
#include <curl/curl.h>
#include <malloc.h>
#include <poll.h>
namespace sockets {
namespace {
constexpr u32 ROOM = 0x100000;
struct Door { LightLock l; Door() { LightLock_Init(&l); } } door;
u32* room = nullptr;
int users = 0;
void shut() { socExit(); sslcExit(); std::free(room); room = nullptr; }
}
bool wifi() {
    u32 to = 0;
    if (R_FAILED(acInit())) return true;
    const Result r = ACU_GetWifiStatus(&to);
    acExit();
    return R_FAILED(r) || to;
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
// Every poll(), curl's too, comes through here (-Wl,--wrap=poll in the Makefile). The console's network service answers one call at a time: a
// thread that waits inside it holds up all the others, and it turns down a poll() without sockets, which is how curl pauses. So it is only ever
// asked for the state of things, and the waiting is done out here.
extern "C" {
int __real_poll(pollfd* p, nfds_t n, int ms);
int __wrap_poll(pollfd* p, nfds_t n, int ms) {
    if (!n) { if (ms > 0) svcSleepThread((s64)ms * 1'000'000); return 0; }
    const u64 t0 = osGetTime();
    for (;;) {
        const int k = __real_poll(p, n, 0);
        const s64 t = (s64)(osGetTime() - t0);
        if (k || !ms || (ms > 0 && t >= ms)) return k;
        s64 nap = t < 5 ? 1 : t < 50 ? 5 : 20;
        if (ms > 0 && nap > ms - t) nap = ms - t;
        svcSleepThread(nap * 1'000'000);
    }
}
}
