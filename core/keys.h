#pragma once
// What each button does. In a game every button has one job, and every job keeps at least one button; in the menus A and B can trade places.
#include "board.h"

namespace keys {
using sand::u8;
using sand::u32;
enum Button : u8 { A, B, X, Y, L, R, UP, ZL, ZR, BUTTONS };      // the last two are on a New 3DS only. A job with several shows the first of them
enum Job : u8 { RIGHT, LEFT, HOLD, DROP, JOBS };
constexpr u32 BIT[BUTTONS] = {1u << 0, 1u << 1, 1u << 10, 1u << 11, 1u << 9, 1u << 8, 1u << 6 | 1u << 30, 1u << 14, 1u << 15};      // as the console reports them: KEY_A and so on
constexpr u8 INPUT[JOBS] = {sand::IN_CW, sand::IN_CCW, sand::IN_HOLD, sand::IN_SLAM};
constexpr int there(bool isNew) { return isNew ? BUTTONS : ZL; }      // how many of them this console has

struct Kept {                                     // 12 bytes of the save
    u8 job[BUTTONS];
    u8 swap;                                      // in the menus B says yes and A goes back
    u8 speed;                                     // how fast the Circle Pad slides a piece, 1 to 5
    u8 spare;

    void first() { *this = {{RIGHT, LEFT, RIGHT, LEFT, HOLD, HOLD, DROP, HOLD, HOLD}, 0, 3, 0}; }
    bool usual() const { Kept k; k.first(); for (int i = 0; i < BUTTONS; i++) if (job[i] != k.job[i]) return false; return swap == k.swap && speed == k.speed; }
    void tidy(bool isNew) {                       // damaged, or the card has moved to a console without ZL and ZR
        bool ok = swap < 2 && speed > 0 && speed < 6;
        for (u8 j : job) ok &= j < JOBS;
        for (int j = 0; ok && j < JOBS; j++) ok = of(j, isNew) >= 0;
        if (!ok) first();
    }
    int of(int j, bool isNew) const { for (int i = 0; i < there(isNew); i++) if (job[i] == j) return i; return -1; }
    // The button gets this job. If that leaves its old job without one, a button of the new job goes the other way: that one is returned, else -1.
    int give(int button, int j, bool isNew) {
        const int was = job[button];
        if (was == j) return -1;
        const int other = of(j, isNew);
        job[button] = (u8)j;
        if (of(was, isNew) >= 0) return -1;
        job[other] = (u8)was;
        return other;
    }
    // In the menus: which key counts as which. Doing it twice undoes it.
    u32 menu(u32 k) const { return swap ? (k & ~3u) | (k & 1) << 1 | (k >> 1 & 1) : k; }
    u8 play(u32 k) const { u8 in = 0; for (int i = 0; i < BUTTONS; i++) if (k & BIT[i]) in |= INPUT[job[i]]; return in; }
};
static_assert(sizeof(Kept) == 12);
}  // namespace keys
