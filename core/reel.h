#pragma once
// The last few seconds of a board, tick by tick, so that they can be wound back and forth: of every tick what changed, which undoes
// itself when it is applied a second time. It takes what the board looks like, not what was pressed, so it does not matter who moved the sand.
// It keeps the ticks around the biggest clear, or, as `CHAIN`, from the first to the last clear of the longest chain. There are two halves:
// when one would run over what is kept, it goes on in the other. Of a chain with no room for all of it the end is kept.
#include "board.h"
#include <algorithm>
#include <cstring>

namespace sand {

class Reel {
public:
    enum What { BIGGEST, CHAIN };
    static constexpr int MARKS = 16, BEFORE = 150, AFTER = 100, WORDS = NCELLS / 4;
    static constexpr u32 MOST = WORDS * 3 / 2 + 2 + 1800;      // words one tick can take: every other word changed, and the grains of a clear
    struct Tick {                                             // how things stood after it
        u32 at = 0; u16 runs = 0, gone = 0;                   // where its changes are, how many runs of them, and the grains that left
        s32 score = 0, grains = 0;
        s16 px = 0, py = 0, workT = 0, level = 1;
        Piece piece, held, next[3];
        Sunk toys[MAX_TOYS];
        u8 ntoys = 0, clearT = 0, clearColor = 0, work = 0, workColor = 0;
        bool live = false, slam = false, upside = false;
    };
    struct Mark { int clear = 0, done = 0, link = 0; };       // the tick it lit up, the one its last grain left, and which of its chain it was
    explicit Reel(What w = BIGGEST) : what(w) {}
    // Room for so many ticks a half, and what is left over is for what changed in them.
    void give(void* mem, size_t n, int ticks = 512) {
        TICKS = ticks;
        const u32 list = (u32)(sizeof(Tick) * ticks + 3) / 4;
        cap = (u32)(n / 8) - list;
        for (int k = 0; k < 2; k++) { u32* p = mem ? (u32*)mem + k * (n / 8) : nullptr; half[k].t = (Tick*)p; half[k].m = p ? p + list : nullptr; }
    }

    void start(const Board& b) {
        std::memcpy(was, b.cells(), NCELLS);
        for (Half& h : half) h.head = h.n0 = h.n1 = 0;
        on = 0; kept = {}; next = {}; best = what == CHAIN ? 1 : b.biggest; clears = b.clears; clearing = went = listed = nrun = 0;
    }
    // After every tick of the board, and of whoever else moves its sand.
    void see(const Board& b, bool upside = false) {
        if (!half[0].m) return;
        room();
        Half& h = half[on];
        Tick& t = h.t[h.n1 % TICKS];
        t = Tick();
        t.at = h.head;
        u32* w = h.m + h.head;
        const u32* now = (const u32*)b.cells(); u32* old = (u32*)was;
        for (int i = 0; i < WORDS;) {
            if (now[i] == old[i]) { i++; continue; }
            u32* top = w++;
            const int from = i;
            for (; i < WORDS && now[i] != old[i]; i++) { *w++ = now[i] ^ old[i]; old[i] = now[i]; }
            *top = (u32)from << 16 | (u32)(i - from);
            t.runs++;
        }
        // On the tick a clear ends the board has already put its list away; what was left of it goes then.
        const bool ends = listed && !b.clearT;
        const int a = ends ? went : b.goneFrom, z = ends ? listed : b.goneTo;
        went = b.goneTo; listed = b.clearT ? b.orderN : 0;
        t.gone = (u16)std::clamp(z - a, 0, 3600);
        std::memcpy(w, b.order + a, t.gone * 2u);
        w += (t.gone + 1) / 2;
        h.head = (u32)(w - h.m);
        t.score = b.score; t.grains = b.grains; t.px = (s16)b.px; t.py = (s16)b.py; t.workT = (s16)b.workT; t.level = (s16)b.level;
        t.piece = b.piece; t.held = b.held; for (int i = 0; i < 3; i++) t.next[i] = b.next[i];
        for (int i = 0; i < b.ntoys; i++) t.toys[i] = b.toys[i];
        t.ntoys = (u8)b.ntoys; t.clearT = (u8)b.clearT; t.clearColor = b.clearColor; t.work = b.work; t.workColor = b.workColor; t.live = b.pieceLive; t.upside = upside;
        for (int i = 0; i < b.nevents; i++) t.slam |= b.events[i].type == Ev::Slam;
        const int me = h.n1++;
        if (b.clearT == 1) clearing = me;
        if (what == CHAIN) {
            if (next.on && b.chain < next.m[next.n - 1].link) { clears = b.clears; close(); return; }      // the next piece brought nothing down
            if (b.clears != clears) {
                if (b.chain < 2) nrun = 0;
                if (nrun == MARKS) { std::memmove(run, run + 1, sizeof(Mark) * (MARKS - 1)); nrun--; }
                run[nrun++] = {clearing, me, b.chain};
                if (b.chain > best && nrun > 1) {
                    best = b.chain;
                    next.on = true; next.half = on; next.n = nrun; next.to = me + AFTER; next.from = std::max(half[on].n0, run[0].clear - BEFORE);
                    std::memcpy(next.m, run, sizeof run);
                }
            }
            clears = b.clears;
            return;
        }
        if (b.biggest > best) {
            best = b.biggest;
            next.on = true; next.half = on; next.from = std::max(h.n0, clearing - BEFORE); next.to = me + AFTER; next.n = 1; next.m[0] = {clearing, me, b.chain};
        }
        if (next.on && me >= next.to) close();
    }
    void stop() { if (next.on) close(); }      // the game is over: it ends here
    bool have() const { return kept.on; }

    // Winding. `load` puts the board where the kept part ends; `back` undoes a tick, `forth` does it again.
    int first() const { return kept.from; }
    int last() const { return kept.to; }
    int marks() const { return kept.n; }                      // the clears it is about
    const Mark& mark(int i) const { return kept.m[i]; }
    int clear() const { return kept.m[0].clear; }
    int cleared() const { return kept.m[kept.n - 1].done; }
    const Tick& at(int i) const { return half[kept.half].t[i % TICKS]; }
    const u16* gone(int i) const { const Half& h = half[kept.half]; const Tick& t = h.t[i % TICKS]; const u32* w = h.m + t.at; for (int k = 0; k < t.runs; k++) w += 1 + (*w & 0xFFFF); return (const u16*)w; }
    void load(u8* cells) { std::memcpy(cells, end, NCELLS); pos = kept.to; }
    int now() const { return pos; }
    bool back(u8* cells) { if (pos <= kept.from) return false; apply(cells, pos--); return true; }
    bool forth(u8* cells) { if (pos >= kept.to) return false; apply(cells, ++pos); return true; }
    u32 used() const { return kept.on ? half[kept.half].head : 0; }

private:
    struct Half { u32* m = nullptr; u32 head = 0; int n0 = 0, n1 = 0; Tick* t = nullptr; } half[2];
    struct Part { bool on = false; int half = 0, from = 0, to = 0, n = 0; Mark m[MARKS]; } kept, next;      // the best so far, and the one still going on
    u32 cap = 0;
    int TICKS = 512;
    What what;
    Mark run[MARKS]; int nrun = 0, clears = 0;      // the chain going on now
    int on = 0, best = 0, clearing = 0, pos = 0, went = 0, listed = 0;
    alignas(4) u8 was[NCELLS], end[NCELLS];

    void close() {
        if (what == CHAIN) {                                  // one that came to nothing does not cost us the one we have
            int left = 0;
            for (int i = 0; i < next.n; i++) left += next.from <= next.m[i].clear;
            if (left < 2) { next.on = false; best = kept.on ? kept.m[kept.n - 1].link : 1; nrun = 0; return; }
        }
        const int now = half[on].n1 - 1, to = std::min(now, next.to);
        kept = next; kept.to = to; next.on = false;
        std::memcpy(end, was, NCELLS);
        for (int i = now; i > to; i--) apply(end, i);         // (it was only known later that this was the end)
        int lost = 0;
        while (lost < kept.n && kept.from > kept.m[lost].clear) lost++;      // there was no room for its beginning
        if (lost) std::memmove(kept.m, kept.m + lost, sizeof(Mark) * (kept.n - lost));
        kept.n -= lost;
        if (kept.n < (what == CHAIN ? 2 : 1)) kept.on = false;
        if (lost && kept.on) kept.from = std::max(kept.from, kept.m[0].clear - BEFORE);
        if (what == CHAIN) { on ^= 1; half[on].head = 0; half[on].n0 = half[on].n1 = 0; nrun = 0; clearing = 0; }      // what is kept stays as it is; from here on in the other half
    }
    void apply(u8* cells, int i) const {
        const Half& h = half[kept.half]; const Tick& t = h.t[i % TICKS];
        const u32* w = h.m + t.at; u32* c = (u32*)cells;
        for (int k = 0; k < t.runs; k++) { const u32 r = *w++; u32* q = c + (r >> 16); for (u32 n = r & 0xFFFF; n--;) *q++ ^= *w++; }
    }
    // Makes sure the next tick has somewhere to go. The oldest ones give way.
    void room() {
        for (int tries = 0; tries < 2; tries++) {
            Half& h = half[on];
            u32 head = h.head;
            if (head + MOST > cap) head = 0;
            int n0 = h.n0;
            const auto tail = [&](int i) { return i + 1 < h.n1 ? h.t[(i + 1) % TICKS].at : h.head; };
            while (n0 < h.n1 && (h.n1 - n0 >= TICKS || head != h.head || h.t[n0 % TICKS].at >= h.head)) {      // it lies ahead of us
                const u32 a = h.t[n0 % TICKS].at, z = tail(n0) > a ? tail(n0) : cap;
                if (h.n1 - n0 < TICKS && (a >= head + MOST || z <= head)) break;
                n0++;
            }
            if (kept.on && kept.half == on && n0 > kept.from) {
                on ^= 1;                                      // what is kept stays as it is; from here on in the other half
                Half& o = half[on];
                if (next.on) {                                // a better one is under way: the old one is given up for it
                    on ^= 1; kept.on = false; tries--;
                    continue;
                }
                o.head = 0; o.n0 = o.n1 = 0;
                clearing = 0;
                return;
            }
            h.n0 = n0; h.head = head;
            if (next.on) next.from = std::max(next.from, n0);
            return;
        }
    }
};

}  // namespace sand
