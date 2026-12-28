#include "stick.h"
#include "save.h"
#include "selftest.h"
#include <algorithm>
#include <cstdlib>
using namespace sand;

namespace stick {
namespace {
constexpr float REST = 26, FULL[5] = {138, 138, 138, 108, 80};        // of about 156: how far it leans before it counts, and where it is all the way, at each speed
constexpr float SLOW = .10f, FAST[5] = {1, 1.8f, 3, 3, 3};        // grains a tick
bool isNew = false, nub = false;
int way = 0;
float owed = 0;
bool moved = false;
}
void init() {
    APT_CheckNew3DS(&isNew);
    nub = isNew && R_SUCCEEDED(irrstInit());
}
void quit() { if (nub) irrstExit(); nub = false; }
bool second() { return test::value("new", isNew); }

u8 steer(u32 held) {
    u8 in = 0;
    if (held & KEY_DDOWN) in |= IN_DOWN;
    if (held & (KEY_DLEFT | KEY_DRIGHT)) {
        way = 0;
        if (held & KEY_DLEFT) in |= IN_LEFT;
        if (held & KEY_DRIGHT) in |= IN_RIGHT;
        return in;
    }
    circlePosition p = {}, c = {};
    hidCircleRead(&p);
    if (nub) irrstCstickRead(&c);
    if (std::abs(c.dx) + std::abs(c.dy) > std::abs(p.dx) + std::abs(p.dy)) p = c;
    test::stick(p.dx, p.dy);
    // leaning mostly down is down: it must not push the piece aside as well
    if (p.dy < -60 && std::abs(p.dy) > std::abs(p.dx)) { way = 0; return in | IN_DOWN; }
    const int k = save.keys.speed - 1;
    const float lean = std::clamp((std::abs(p.dx) - REST) / (FULL[k] - REST), 0.f, 1.f);
    const int d = lean <= 0 ? 0 : p.dx < 0 ? -1 : 1;
    if (d != way) { way = d; owed = 1; moved = false; }          // the first grain at once
    if (!d) return in;
    owed += SLOW + (FAST[k] - SLOW) * lean * lean;
    const u8 side = d < 0 ? IN_LEFT : IN_RIGHT;
    // a fine tick is one grain; after one, a plain tick goes on at three
    if (owed >= 3 && moved) { owed -= 3; in |= side; }
    else if (owed >= 1) { owed -= 1; in |= side | IN_FINE; moved = true; }
    else moved = false;
    owed = std::min(owed, 3.f);
    return in;
}
}
