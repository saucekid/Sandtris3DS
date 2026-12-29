#include "selftest.h"
#ifdef SELFTEST
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>

namespace test {
namespace {
constexpr const char* DIR = "sdmc:/sandtris/";
struct Cmd { char op[12], a[24]; int x, y; } cmds[1800];
struct { char key[24]; int v; } vals[24];
int ncmds = 0, pc = 0, waiting = 0, nvals = 0, botSkill = -1;
u32 kDown = 0, kHeld = 0;
bool on = false, done = false, touching = false;
touchPosition spot, from, goal; int gliding = 0;
s16 leanX = 0, leanY = 0;
char shot[24] = "";
FILE* open(const char* name, const char* mode) { char p[64]; std::snprintf(p, sizeof p, "%s%s", DIR, name); return std::fopen(p, mode); }
u32 key(const char* n) {
    static const struct { const char* n; u32 k; } m[] = {{"a", KEY_A}, {"b", KEY_B}, {"x", KEY_X}, {"y", KEY_Y}, {"l", KEY_L}, {"r", KEY_R}, {"start", KEY_START},
        {"select", KEY_SELECT}, {"up", KEY_DUP}, {"down", KEY_DDOWN}, {"left", KEY_DLEFT}, {"right", KEY_DRIGHT}, {"zl", KEY_ZL}, {"zr", KEY_ZR}};
    for (auto& e : m) if (!std::strcmp(n, e.n)) return e.k;
    return 0;
}
}
void init() {
    FILE* f = open("test.txt", "r");
    if (!f) return;
    char line[96];
    while (ncmds < 1800 && std::fgets(line, sizeof line, f)) {
        Cmd c{};
        int n = std::sscanf(line, "%11s %23s %d %d", c.op, c.a, &c.x, &c.y);
        if (n > 0 && !ncmds && !std::strcmp(c.op, "set") && nvals < 24) { std::strcpy(vals[nvals].key, c.a); vals[nvals++].v = c.x; continue; }
        if (n > 0 && c.op[0] != '#') cmds[ncmds++] = c;
    }
    std::fclose(f);
    on = true;
}
void frame() {
    kDown = 0;
    if (!on || done || shot[0]) return;
    if (waiting > 0) { waiting--; if (gliding && touching) { spot.px = (u16)(goal.px + (from.px - goal.px) * waiting / gliding); spot.py = (u16)(goal.py + (from.py - goal.py) * waiting / gliding); kHeld = KEY_TOUCH; } return; }
    gliding = 0;
    kHeld = 0;
    if (pc >= ncmds || (std::strcmp(cmds[pc].op, "shot") && std::strcmp(cmds[pc].op, "drag"))) touching = false;      // a picture does not lift the finger
    if (touching) kHeld = KEY_TOUCH;
    leanX = leanY = 0;
    while (pc < ncmds) {
        const Cmd& c = cmds[pc++];
        if (!std::strcmp(c.op, "wait")) { waiting = std::atoi(c.a); return; }
        if (!std::strcmp(c.op, "press")) { kDown = kHeld = key(c.a); waiting = 1; if (c.x) std::snprintf(shot, sizeof shot, "press%d", c.x); return; }      // press a 7: with a picture of that very frame
        if (!std::strcmp(c.op, "hold")) { kDown = kHeld = key(c.a); waiting = c.x; return; }
        if (!std::strcmp(c.op, "touch")) { spot = {(u16)std::atoi(c.a), (u16)c.x}; touching = true; kDown = kHeld = KEY_TOUCH; waiting = c.y; return; }
        if (!std::strcmp(c.op, "drag")) { from = spot; goal = {(u16)std::atoi(c.a), (u16)c.x}; touching = true; kHeld = KEY_TOUCH; waiting = gliding = c.y > 0 ? c.y : 1; return; }      // on from where the last touch was
        if (!std::strcmp(c.op, "lean")) { leanX = (s16)std::atoi(c.a); leanY = (s16)c.x; waiting = c.y; return; }
        if (!std::strcmp(c.op, "bot")) botSkill = std::atoi(c.a);
        if (!std::strcmp(c.op, "set")) { int i = 0; while (i < nvals && std::strcmp(vals[i].key, c.a)) i++; if (i < 24) { if (i == nvals) std::strcpy(vals[nvals++].key, c.a); vals[i].v = c.x; } }
        if (!std::strcmp(c.op, "shot")) { std::strcpy(shot, c.a); return; }
        if (!std::strcmp(c.op, "quit")) break;
    }
    done = true;
    if (FILE* f = open("done.txt", "w")) { std::fputs("done\n", f); std::fclose(f); }
}
void stop() { if (done) return; done = true; if (FILE* f = open("done.txt", "w")) { std::fputs("done\n", f); std::fclose(f); } }
u32 down() { return on && !done ? kDown : ::hidKeysDown() | kDown; }          // a script is not disturbed by somebody typing
u32 held() { return on && !done ? kHeld : ::hidKeysHeld() | kHeld; }
bool touch(touchPosition& t) { if (touching) { t = spot; return true; } if (on && !done) return false; hidTouchRead(&t); return ::hidKeysHeld() & KEY_TOUCH; }
void stick(s16& x, s16& y) { if (leanX || leanY) { x = leanX; y = leanY; } }
int bot() { return botSkill; }
int value(const char* k, int otherwise) { for (int i = nvals; i--;) if (!std::strcmp(vals[i].key, k)) return vals[i].v; return otherwise; }
const char* wantShot() { return shot[0] ? shot : nullptr; }
void tookShot() { shot[0] = 0; }
bool finished() { return done; }
void log(const char* fmt, ...) {
    if (!on) return;
    FILE* f = open("log.txt", "a");
    if (!f) return;
    va_list ap; va_start(ap, fmt); std::vfprintf(f, fmt, ap); va_end(ap);
    std::fputc('\n', f); std::fclose(f);
}
}
#endif
