#include "watch.h"
#include "selftest.h"
#include <3ds.h>
#include <cstdio>
#include <sys/stat.h>

namespace watch {
namespace {
const char* volatile doing = "starting";
volatile u32 beats = 0;
volatile int where = 0, sand[2] = {};
LightEvent over;
Thread thread = nullptr;
void write(const char* how, const char* text) {
    if (FILE* f = std::fopen("sdmc:/sandtris/report.txt", how)) { std::fputs(text, f); std::fclose(f); }
}
void look(void*) {
    u32 last = 0;
    int still = 0;
    while (LightEvent_WaitTimeout(&over, 1'000'000'000)) {
        if (beats != last || !aptIsActive()) { last = beats; still = 0; continue; }       // the HOME Menu and the Mii picker may take their time
        if (++still != 5) continue;                                                        // once for every time it stands still
        char s[160];
        std::snprintf(s, sizeof s, "stood still after %lu frames while %s, screen %d, sand %d/%d, linear free %lu K\n", (unsigned long)last, doing, where, sand[0], sand[1], (unsigned long)linearSpaceFree() / 1024);
        test::log("%s", s);
        write("a", s);
    }
}
}
void start(const char* note) {
    mkdir("sdmc:/sandtris", 0777);
    char s[200];
    std::snprintf(s, sizeof s, "Sandtris %s\n%s\n", VERSION, *note ? note : "hair: our own parts");
    write("w", s);
    LightEvent_Init(&over, RESET_STICKY);
    s32 prio = 0x30;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    thread = threadCreate(look, nullptr, 0x2000, prio - 1, -2, false);        // above the game, or it could not cut in on a loop without end
}
void at(const char* what) { doing = what; beats = beats + 1; }
void scene(int screen, int a, int b) { where = screen; sand[0] = a; sand[1] = b; }
void stop() {
    if (!thread) return;
    LightEvent_Signal(&over);
    threadJoin(thread, U64_MAX);
    threadFree(thread);
}
}
