#pragma once
// The sand you have drained is money, colour by colour, and this is what it buys. No console in here, so the PC tests can shop, too.
#include <algorithm>
#include <cstdint>
#include <cstring>

namespace locker {
enum { HEAD, EYES, MOVES, SHOUTS, TOWELS, LINES, HATS, SUITS, VIEWS, ALONG, ROWS };      // a new kind goes at the end: saves count on it
constexpr int FIRST[ROWS + 1] = {0, 8, 15, 31, 38, 55, 66, 79, 91, 98, 109}, THINGS = 109;
constexpr const char* SHOUT[7] = {"NICE!", "OOPS!", "SORRY", "LUCKY", "AGAIN", "HA HA", "SPLOSH"};      // over your tank when you win
constexpr int ODD = 7;                             // hats that are nowhere to be seen until they are earned (club.h)
constexpr int EARLY = 12;                          // so many hats there were when the secret ones got their numbers: those come next, and what the kiosk has got since comes after them. So an older version never shows the wrong one
constexpr int hatOf(int w) { return w < EARLY ? w : w + ODD; }
constexpr int32_t FULL = 9999999, GIFT = 10000;
struct Cost { uint8_t a, b; int much; };           // one or two colours of sand; none: only a badge gets it. A decent game brings some 10,000 of each
constexpr Cost COST[THINGS] = {{1, 0, 25000}, {3, 0, 25000}, {2, 0, 25000}, {4, 0, 45000}, {1, 2, 45000}, {3, 0, 80000}, {1, 4, 45000}, {0, 0, 0},
    {3, 0, 25000}, {2, 0, 25000}, {1, 0, 25000}, {4, 0, 80000}, {3, 1, 60000}, {0, 0, 0}, {2, 1, 60000},
    {1, 0, 0}, {1, 0, 0}, {1, 0, 0}, {1, 0, 25000}, {4, 2, 45000}, {1, 0, 0}, {3, 0, 25000}, {3, 4, 60000},
    {3, 0, 25000}, {2, 0, 25000}, {1, 0, 25000}, {1, 3, 60000}, {2, 0, 45000}, {4, 0, 25000}, {4, 3, 60000}, {2, 1, 45000},
    {3, 0, 12000}, {1, 0, 12000}, {4, 0, 12000}, {2, 0, 12000}, {3, 0, 12000}, {1, 0, 25000}, {0, 0, 0},
    {1, 0, 25000}, {3, 0, 25000}, {2, 0, 25000}, {4, 0, 45000}, {1, 2, 45000}, {2, 0, 80000}, {3, 0, 45000}, {0, 0, 0}, {1, 3, 60000}, {1, 0, 45000}, {2, 4, 45000}, {4, 0, 60000}, {3, 1, 80000}, {3, 0, 80000}, {2, 1, 80000}, {4, 3, 80000}, {0, 0, 0},
    {1, 0, 0}, {3, 0, 25000}, {4, 0, 25000}, {1, 3, 45000}, {2, 0, 80000}, {3, 1, 80000}, {2, 0, 45000}, {1, 4, 45000}, {2, 0, 25000}, {1, 2, 60000}, {4, 3, 100000},
    {1, 0, 25000}, {1, 0, 45000}, {3, 0, 25000}, {4, 2, 45000}, {2, 1, 45000}, {1, 3, 80000}, {2, 3, 80000}, {2, 4, 150000}, {4, 1, 45000}, {3, 2, 80000}, {3, 4, 80000}, {1, 3, 150000}, {3, 1, 60000},
    {3, 0, 45000}, {3, 0, 80000}, {1, 2, 45000}, {4, 1, 80000}, {3, 4, 80000}, {2, 0, 80000}, {4, 0, 45000}, {1, 4, 60000}, {1, 0, 45000}, {3, 2, 100000}, {0, 0, 0}, {0, 0, 0},
    {1, 0, 0}, {4, 0, 25000}, {3, 0, 80000}, {1, 3, 60000}, {2, 0, 45000}, {1, 4, 60000}, {2, 4, 80000},      // what is behind the tank
    {2, 0, 25000}, {3, 0, 45000}, {1, 2, 80000}, {4, 3, 80000}, {1, 0, 45000}, {3, 1, 60000}, {2, 0, 80000}, {4, 0, 25000}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}};      // and what comes along with you
static_assert(THINGS <= 120);

struct Kept {                                          // lies in the save as it is
    int32_t sand[5], seen[5];                          // by colour, from 1; seen: what stood in the glasses at the last visit. There is no colour 0: its places hold what came later
    uint8_t have[8];                                   // a bit for each thing; from 64 on in seen[0], from 96 on in sand[0] above its lowest byte
    int8_t on6[6];                                     // the thing in use, by row; -1 for none. Rows that came later are in on2
    uint8_t key[4];                                    // the moves on X, Y, L and R
    uint8_t ready;                                     // 1: from before there were twelve hats; 2: from before there were sixteen towels; 3: from before there were sixteen moves, and things only a badge gets you; 4: from before there were seven rooms; 5: from before the disguise and the drain snake; 6: from before the foam cup, five more ropes and the comb jelly; 7: as it is now
    uint8_t found;                              // found: a bit for each secret hat. They are not for sale, so they are none of the THINGS
    int8_t on2[3];
    int8_t odd;                                        // the secret hat that is worn, from 1; 0 for none

    int8_t& on(int r) { return r < 6 ? on6[r] : r < 9 ? on2[r - 6] : ((int8_t*)sand)[r - 9]; }
    int8_t on(int r) const { return r < 6 ? on6[r] : r < 9 ? on2[r - 6] : ((const int8_t*)sand)[r - 9]; }
    bool bit(int i) const { return i < 64 ? have[i >> 3] >> (i & 7) & 1 : i < 96 ? (uint32_t)seen[0] >> (i - 64) & 1 : (uint32_t)sand[0] >> (i - 88) & 1; }
    uint8_t hatWorn() const { return odd > 0 ? (uint8_t)(EARLY + odd - 1) : on(HATS) < 0 ? 0xff : (uint8_t)hatOf(worn(HATS)); }      // as a rival is told
    bool put(int k) {                                  // a secret hat on, or off again when k is worn already
        if (k < 0 || k >= ODD || !(found >> k & 1)) return false;
        if (odd == k + 1) odd = 0; else odd = (int8_t)(k + 1), on(HEAD) = on(HATS) = -1;
        return true;
    }
    int8_t top() const { return on(HATS) >= 0 ? on(HATS) : on(HEAD); }      // one head, one thing on it

    bool has(int i) const { return i >= 0 && i < THINGS && (bit(i) || (COST[i].a && !COST[i].much)); }
    void get(int i) { if (i < 64) have[i >> 3] |= (uint8_t)(1 << (i & 7)); else if (i < 96) seen[0] = (int32_t)((uint32_t)seen[0] | 1u << (i - 64)); else sand[0] = (int32_t)((uint32_t)sand[0] | 1u << (i - 88)); }
    bool enough(int i) const { const Cost& k = COST[i]; return k.a && sand[k.a] >= k.much && (!k.b || sand[k.b] >= k.much); }
    bool buy(int i) {                                  // all of it or nothing
        if (i < 0 || i >= THINGS || has(i) || !enough(i)) return false;
        sand[COST[i].a] -= COST[i].much;
        if (COST[i].b) sand[COST[i].b] -= COST[i].much;
        get(i);
        return true;
    }
    void earn(const int32_t by[5]) { for (int c = 1; c < 5; c++) sand[c] = (int32_t)std::clamp<int64_t>((int64_t)sand[c] + std::max<int32_t>(0, by[c]), 0, FULL); }
    void first(int32_t drained) {                      // whoever swam here before there was a kiosk has something to spend
        std::memset(this, 0, sizeof *this);
        for (int c = 1; c < 5; c++) sand[c] = std::clamp<int32_t>(drained / 16, 0, GIFT);      // nobody wrote down the colours: a quarter of it, in equal parts
        for (int r = 0; r < ROWS; r++) on(r) = -1;
        on(LINES) = (int8_t)FIRST[LINES]; on(VIEWS) = (int8_t)FIRST[VIEWS];
        usual();
        ready = 7;
    }
    void usual() { key[0] = FIRST[MOVES]; key[1] = FIRST[MOVES] + 1; key[2] = FIRST[MOVES] + 2; key[3] = FIRST[MOVES] + 5; }      // wave, clap, shrug, laugh
    void moreHats() {                                  // four hats came in between: what was behind them moves up
        constexpr int AT = 49, N = 4, WAS = 61;
        seen[0] = 0;
        for (int i = WAS - 1; i >= AT; i--) if (bit(i)) have[i >> 3] &= (uint8_t)~(1 << (i & 7)), get(i + N);
        for (int r : {(int)SUITS, (int)VIEWS}) if (on(r) >= AT) on(r) = (int8_t)(on(r) + N);
        on(ALONG) = -1; ready = 2;
    }
    void moreTowels() {                                // eight towels and two suits came in between
        for (int i = 68; i >= 35; i--) if (bit(i)) {
            if (i < 64) have[i >> 3] &= (uint8_t)~(1 << (i & 7)); else seen[0] = (int32_t)((uint32_t)seen[0] & ~(1u << (i - 64)));
            get(i + (i < 61 ? 8 : 10));
        }
        for (int r : {(int)LINES, (int)HATS, (int)SUITS, (int)VIEWS, (int)ALONG}) if (on(r) >= 35) on(r) = (int8_t)(on(r) + (on(r) < 61 ? 8 : 10));
        ready = 3;
    }
    void more() {                                      // since then new things only ever came at the end of their row
        constexpr int THEN[4][ROWS + 1] = {{0, 8, 13, 21, 27, 43, 49, 61, 71, 75, 79}, {0, 8, 14, 30, 37, 54, 60, 72, 84, 90, 99}, {0, 8, 14, 30, 37, 54, 60, 72, 84, 91, 100}, {0, 8, 15, 31, 38, 55, 61, 73, 85, 92, 102}};
        const int (&WAS)[ROWS + 1] = THEN[ready - 3];
        bool had[THINGS] = {};
        for (int i = 0; i < WAS[ROWS]; i++) had[i] = bit(i);
        std::memset(have, 0, sizeof have); seen[0] = 0; sand[0] &= 0xff;
        for (int r = 0; r < ROWS; r++) {
            const int up = FIRST[r] - WAS[r];
            for (int i = WAS[r]; i < WAS[r + 1]; i++) if (had[i]) get(i + up);
            if (on(r) >= 0) on(r) = (int8_t)(on(r) + up);
        }
        for (uint8_t& k : key) k = (uint8_t)(k + FIRST[MOVES] - WAS[MOVES]);
        ready = 7;
    }
    void tidy() {                                      // nothing in here can point outside, whatever the file said
        if (ready == 1) moreHats();
        if (ready == 2) moreTowels();
        if (ready >= 3 && ready <= 6) more();
        sand[0] = (int32_t)((uint32_t)sand[0] & ((1u << (THINGS - 88)) - 1));
        for (int c = 1; c < 5; c++) { sand[c] = std::clamp<int32_t>(sand[c], 0, FULL); seen[c] = std::clamp<int32_t>(seen[c], 0, FULL); }
        for (int r = 0; r < ROWS; r++) if (on(r) < FIRST[r] || on(r) >= FIRST[r + 1] || !has(on(r))) on(r) = r == LINES || r == VIEWS ? (int8_t)FIRST[r] : -1;
        found &= (1 << ODD) - 1;
        if (odd < 0 || odd > ODD || !(odd && found >> (odd - 1) & 1)) odd = 0;
        if (odd) on(HATS) = -1;
        if (odd || on(HATS) >= 0) on(HEAD) = -1;
        bool good = true;
        for (int k = 0; k < 4; k++) { good &= key[k] >= FIRST[MOVES] && key[k] < FIRST[MOVES + 1] && has(key[k]); for (int j = 0; j < k; j++) good &= key[j] != key[k]; }
        if (!good) usual();
    }
    uint8_t worn(int r) const { return on(r) < 0 ? 0xff : (uint8_t)(on(r) - FIRST[r]); }      // as a place in its row: this is what a rival is told
};
static_assert(sizeof(Kept) == 64);
constexpr int known(int r, uint8_t w) { return w < FIRST[r + 1] - FIRST[r] ? w : -1; }
constexpr int crown(uint8_t cap, uint8_t hat) { return hat < FIRST[HATS + 1] - FIRST[HATS] + ODD ? FIRST[EYES] + hat : known(HEAD, cap); }      // caps and hats in one row, as a Mii wears them          // and what comes from one is looked up, never believed
}

// A save may only ever grow at its end. An older one is shorter: what it has is kept, the rest stays as it was in `into`.
// The file is: magic, its own size, anything, and last a sum over all before it.
namespace saved {
inline uint32_t sum(const uint8_t* p, size_t n) { uint32_t h = 2166136261u; while (n--) h = (h ^ *p++) * 16777619u; return h; }
inline bool unpack(const uint8_t* file, size_t n, uint32_t magic, void* into, size_t size) {
    uint32_t m, s, z;
    if (n < 12 || n % 4) return false;
    std::memcpy(&m, file, 4); std::memcpy(&z, file + 4, 4); std::memcpy(&s, file + n - 4, 4);
    if (m != magic || z != n || s != sum(file, n - 4)) return false;
    std::memcpy(into, file, std::min(n, size) - 4);
    z = (uint32_t)size;
    std::memcpy((uint8_t*)into + 4, &z, 4);
    return true;
}
}
