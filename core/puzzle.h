#pragma once
// Sand puzzles: a heap, a few pieces in a fixed order, and one thing to bring about with the last of them.
// A puzzle is 10 by 6 blocks of colour, up to five pieces and a goal. They are made on a PC by tools/puzzles.cpp and kept in puzzles.h.
// The same moves always give the same sand: every piece waits until all is still, and time starts again from nought when it lands.
#include "board.h"
#include <algorithm>
#include <cstring>

namespace sand {

struct Puzzle {
    enum Goal : u8 { COLOR, EMPTY, CHAIN };       // none of `what` left; nothing at all left; so many drains in a row, one for each piece
    static constexpr int COLS = 10, ROWS = 6, MOST = 5;
    static constexpr int CRUMBS = 60;             // so few grains of a colour nobody has to chase: they count as gone
    struct Move { s8 x = 0; u8 rot = 0; };        // x: the piece's box, in blocks from the left wall

    u8 cell[ROWS][COLS] = {};                     // from the top row down; 0 is empty
    u8 n = 0, shape[MOST] = {}, color[MOST] = {};
    Goal goal = COLOR; u8 what = 0;
    Move best[MOST];                              // one way to do it
    s16 hard = 0;                                 // how hard, in hundredths, 0 is the middle: see tools/puzzles.cpp

    // The heap as it stands before it crumbles. It is ready once nothing moves any more: tick it until then.
    void put(Board& b) const {
        b.gives = 0; b.start(1, false); b.rest(); b.wait(true);
        for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (cell[r][c])
            for (int y = 0; y < CELL; y++) for (int x = 0; x < CELL; x++)
                b.put(c * CELL + x, H - (ROWS - r) * CELL + y, (u8)(cell[r][c] | Board::shadeAt(x, y) << 3));
    }
    // False: it drained by itself or never stopped, so it is none.
    bool lay(Board& b) const { put(b); return settle(b) && !b.clears; }
    static bool settle(Board& b) {
        for (int t = 0; t < 1500; t++) { if (b.still()) return true; b.tick(0); }
        return false;
    }
    static bool fits(const Board& b, const Piece& p, int x) {
        for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (p.at(r, c) && (x + c < 0 || x + c >= COLS)) return false;
        (void)b; return true;
    }
    // Drops piece i there and lets everything come to rest. False: it cannot be there, or the tank is full.
    // `off` grains to the side and `phase` ticks late: for finding out how exact one has to be.
    bool drop(Board& b, int i, Move m, int off = 0, int phase = 0) const {
        Piece p; p.shape = shape[i]; p.color = color[i];
        Piece q = p; q.rot = m.rot;
        if (!fits(b, q, m.x)) return false;
        b.rest(); b.hand(p);
        if (b.over) return false;
        b.piece.rot = m.rot;
        b.px = m.x * CELL + off;
        if (off && b.collides(b.piece, b.px, b.py)) b.px = m.x * CELL;
        b.ticks = (u32)phase;
        b.tick(IN_SLAM);
        return settle(b) && !b.over;
    }
    static int left(const Board& b, int c) { int k = 0; for (int i = 0; i < NCELLS; i++) k += (b.cells()[i] & COLOR_BITS) == c; return k; }
    bool met(const Board& b) const {
        if (goal == CHAIN) return b.chain >= what;
        for (int c = 1; c <= 4; c++) if ((goal == EMPTY || c == what) && left(b, c) > CRUMBS) return false;
        return true;
    }

    // As text: 60 cells, then the goal, the pieces, the way to do it, and how hard.
    static constexpr int CODE = COLS * ROWS + 2 + 1 + MOST * 4 + 1;
    void write(char* s) const {
        for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) *s++ = ".1234"[cell[r][c]];
        *s++ = "CEH"[goal]; *s++ = (char)('0' + what); *s++ = (char)('0' + n);
        for (int i = 0; i < n; i++) *s++ = (char)('0' + shape[i]), *s++ = (char)('0' + color[i]), *s++ = (char)('d' + best[i].x), *s++ = (char)('0' + best[i].rot);
        *s = 0;
    }
    bool read(const char* s) {
        if (std::strlen(s) < COLS * ROWS + 3) return false;
        *this = Puzzle();
        for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++, s++) { if (*s != '.' && (*s < '1' || *s > '4')) return false; cell[r][c] = *s == '.' ? 0 : (u8)(*s - '0'); }
        const char g = *s++; if (g != 'C' && g != 'E' && g != 'H') return false;
        goal = g == 'C' ? COLOR : g == 'E' ? EMPTY : CHAIN;
        what = (u8)(*s++ - '0'); n = (u8)(*s++ - '0');
        if (n < 1 || n > MOST || what > MOST || std::strlen(s) != n * 4u) return false;
        for (int i = 0; i < n; i++, s += 4) {
            shape[i] = (u8)(s[0] - '0'); color[i] = (u8)(s[1] - '0'); best[i] = {(s8)(s[2] - 'd'), (u8)(s[3] - '0')};
            if (shape[i] > 6 || color[i] < 1 || color[i] > 4 || best[i].x < -3 || best[i].x > 9 || best[i].rot > 3) return false;
        }
        return true;
    }
private:
    static constexpr u8 COLOR_BITS = 0x07;
};

// What the sand did, so that it can be wound back: every other tick, what changed since the one before, which undoes itself when it is applied again.
class Tape {
public:
    static constexpr int MOST = 6000, WORDS = NCELLS / 4;
    void give(void* mem, size_t n) { at = (u32*)mem; m = mem ? at + MOST : nullptr; cap = mem ? (u32)(n / 4) - MOST : 0; }
    void start(const u8* cells) { std::memcpy(was, cells, NCELLS); n = 0; head = 0; skip = 0; whole = true; }
    int length() const { return n; }
    bool good() const { return m && whole; }      // nothing is missing from it
    void see(const u8* cells, bool now = false) {
        if (!good() || (!now && ++skip % 2)) return;
        if (n == MOST || head + WORDS * 3 / 2 + 2 > cap) { whole = false; return; }
        at[n++] = head;
        u32* w = m + head++; *w = 0;
        const u32* c = (const u32*)cells; u32* old = (u32*)was;
        for (int i = 0; i < WORDS;) {
            if (c[i] == old[i]) { i++; continue; }
            u32* top = m + head++; const int from = i;
            for (; i < WORDS && c[i] != old[i]; i++) m[head++] = c[i] ^ old[i], old[i] = c[i];
            *top = (u32)from << 16 | (u32)(i - from); ++*w;
        }
        if (!*w) head = at[--n];                  // nothing moved: that is not worth a place
    }
    void back(u8* cells) {
        if (!n) return;
        head = at[--n];
        const u32* w = m + head; u32* c = (u32*)cells; u32* old = (u32*)was;
        for (u32 k = *w++; k--;) { const u32 r = *w++; const u32 i = r >> 16; for (u32 q = 0; q < (r & 0xFFFF); q++, w++) c[i + q] ^= *w, old[i + q] ^= *w; }
    }
    u32 used() const { return head * 4; }
private:
    u32 *at = nullptr, *m = nullptr, cap = 0, head = 0;
    int n = 0, skip = 0;
    bool whole = true;
    alignas(4) u8 was[NCELLS];
};

// Somebody at a puzzle. A piece hangs still until it is dropped or pulled down, and there is nothing to put aside. Starting over runs the sand backwards.
// Where it lands is all that counts: the tick is evened out just before, so the same place always gives the same sand.
struct Solving {
    enum State : u8 { LAY, READY, ASK, WAIT, BACK, WON, LOST };      // the heap comes to rest; it has; a piece hangs; it is on its way; that, backwards
    static constexpr int HANGS = RIM + 10, ROOM = sizeof(Board) * Puzzle::MOST;
    Puzzle p; State state = LAY; int at = 0, low = 0;
    int dropped = 0;                              // pieces that are down

    // Room for the boards to go back to, and for how the sand got from one to the next. Without it nothing can be taken back.
    void give(void* mem, size_t n) { const bool ok = mem && n > ROOM + 1000000; past = ok ? (Board*)mem : nullptr; tape.give(ok ? (u8*)mem + ROOM : nullptr, ok ? n - ROOM : 0); }
    bool put(Board& b, const char* code) {
        at = low = dropped = back_ = 0; up = out = false; state = LAY;
        const bool ok = p.read(code);
        p.put(b); b.nevents = 0;
        for (int i = 0; i < 3; i++) b.next[i] = piece(i);
        return ok;
    }
    void lay(Board& b) { if (state != LAY) return; if (b.still()) state = READY; else b.tick(0); }
    void go(Board& b) { b.base = b.ramp = 0; tape.start(b.cells()); state = ASK; hand(b); }
    bool start(Board& b, const char* code) {
        const bool ok = put(b, code) && Puzzle::settle(b) && !b.clears;
        b.nevents = 0; go(b);
        return ok;
    }
    u8 step(Board& b, u8 in) {                    // before every tick: what goes into it
        in &= (u8)~IN_HOLD;
        if (state == WAIT) {
            tape.see(b.cells());
            if (b.over) state = LOST;
            else if (b.still()) { tape.see(b.cells(), true); if (p.met(b)) state = WON; else if (++at < p.n) state = ASK, hand(b); else state = LOST; }
        }
        if (state != ASK || !b.pieceLive) return 0;
        if (b.py < HANGS && !b.collides(b.piece, b.px, b.py + 6)) in |= IN_DOWN;      // it comes in as far as it can be seen
        low = b.collides(b.piece, b.px, b.py + 1) ? low + (in & IN_DOWN ? 3 : 1) : 0;
        if (low >= 16) in |= IN_SLAM;             // it lies on the sand: let go, a little before the board would
        if (in & IN_SLAM) {
            if (past) past[at] = b, from[at] = tape.length();
            dropped = at + 1;
            b.ticks += (6 - b.ticks % 6) % 6; state = WAIT;      // (all the sand asks of the tick is whether it can be halved, and thirds)
        }
        return in;
    }
    // From the start again: what hangs goes up and out, and then piece by piece the sand runs back until it is a piece again, and that goes up as well.
    // The first one stays where it was let go. `wind` once a frame until it says so.
    bool canBack() const { return past && dropped && (state == ASK || state == WAIT || state == LOST); }
    void back(Board& b) {
        if (!canBack()) return;
        on = dropped - 1; out = up = state == ASK && b.pieceLive; pace = 1;
        if (!up) b.pieceLive = false;
        b.clearT = 0; b.nevents = 0;
        tape.see(b.cells(), true);
        all_ = tape.length(); had = b.grains;
        back_ = tape.good() ? std::max(1, (all_ - from[0] + 15 + 16 * dropped) / (16 + 16 * dropped)) : 0;
        state = BACK;
    }
    bool wind(Board& b) {                         // true: the first piece hangs again
        if (up) {
            const int top = out || on ? RIM - 4 * CELL : past[0].py;
            b.py = std::max(top, b.py - pace); pace = std::min(out ? 5 : 12, pace + (out ? 1 : 2));      // slow enough to be seen going
            if (b.py > top) return false;
            up = false;
            if (!out && !on) { b = past[0]; state = ASK; low = 0; return true; }
            b.pieceLive = false;
            if (out) out = false; else on--;
            return false;
        }
        for (int i = 0; i < back_ && tape.length() > from[on]; i++) tape.back(b.raw());
        if (back_ && tape.length() > from[on]) return false;
        b = past[on]; at = dropped = on;
        if (!on && !tape.good()) tape.start(b.cells());
        b.py = std::max<int>(past[on].py, b.ghostY()); up = true; pace = 3;
        return false;
    }
    // How much has been drained, while it runs back
    s32 grains(const Board& b) const { return state == BACK ? (s32)(had * (float)(back_ ? tape.length() - from[0] : 0) / std::max(1, all_ - from[0])) : b.grains; }
    int winding() const { return back_ ? tape.length() - from[0] : 0; }
    u32 used() const { return tape.used(); }
private:
    Board* past = nullptr; Tape tape; int from[Puzzle::MOST] = {}, on = 0, back_ = 0, all_ = 0, pace = 0; s32 had = 0; bool up = false, out = false;      // the piece it has come to; pieces go up; the one that hung there, first
    Piece piece(int i) const { Piece q; if (i < p.n) q.shape = p.shape[i], q.color = p.color[i]; return q; }
    void hand(Board& b) {
        b.rest(); b.hand(piece(at));
        for (int i = 0; i < 3; i++) b.next[i] = piece(at + 1 + i);
        low = 0;
    }
};

}  // namespace sand
