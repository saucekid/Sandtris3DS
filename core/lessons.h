#pragma once
// The first swim: five boards that each want one thing of you. The sand rains in by itself, the piece hangs still until it is over its place,
// and nothing that would spoil the board is let through, so there is no way to fail one. Which way round it is matters only in TURN: it is
// sand as soon as it lands, but a bar that stands becomes a narrow heap, and one that lies reaches further.
#include <cstdlib>
#include "board.h"

namespace sand {

class Lessons {
public:
    enum { MOVE, TURN, HILL, HOLD, CHAIN, COUNT };
    enum Stage : u8 { RAIN, ASK, RUNS, DONE };    // sand comes in; it is your turn; what you did runs its course; the tank is empty
    int at = 0;
    Stage stage = RAIN;
    int t = 0;                                    // ticks in this stage
    int no = 0;                                   // ticks since a press that was not let through, counted down

    void start(Board& b, int which, bool lies = false) {      // lies: the sand has been there all night, so it is your turn at once
        at = which; stage = RAIN; t = no = quiet = best = fin = 0;
        for (s16& n : laid) n = 0;
        b.rest(); b.only = 0; b.base = 0; b.ramp = 0; b.chain = 0;
        b.held = which == CHAIN ? of(HOLD).first : Piece{};      // put there a lesson ago
        for (Piece& p : b.next) p = {(u8)O, 4, 0};
        b.next[0] = of(which).then;
        if (!lies) return;
        for (int x = 0; x < W; x++) for (int h = 0; h < TALL; h++) if (const int c = lay(at, x, h)) b.put(x, H - 1 - h, (u8)(c | Board::shadeAt(x, H - 1 - h) << 3));
        for (s16& n : laid) n = TALL;
        fin = 90 - FALLS;
    }
    // The input that is let through this tick. Call b.tick() with it.
    u8 step(Board& b, u8 in) {
        t++; if (no) no--;
        if (stage == RAIN) {
            bool more = false;                                        // it sweeps in as a loose curtain: each column a moment after the one beside it, with gaps in it
            for (int x = 0; x < W; x++) if (laid[x] < TALL) {
                more = true;
                if (t < after(x) || (at == CHAIN ? (t - after(x)) % 9 > 5 : (h32((u32)(x * 7919 + t / 2 * 104729)) & 7) < 3)) continue;      // the last one in bands: its layers have to stay clean
                for (int y = RIM + 1; y >= RIM && laid[x] < TALL && !b.cell(x, y); y--) {
                    const int c = lay(at, x, laid[x]);
                    if (!c) { laid[x] = TALL; break; }
                    b.put(x, y, (u8)(c | Board::shadeAt(x, H - 1 - laid[x]) << 3)); laid[x]++;
                }
            }
            if (!more && !fin) fin = t;
            b.rush = 2;
            if (more || t - fin < FALLS) return 0;
            b.only = 0xFF; b.hand(of(at).first); if (at == TURN) b.piece.rot = 1;      // it comes standing
            to(ASK);
            return 0;
        }
        if (stage == ASK) {
            if (!b.pieceLive) { to(RUNS); return 0; }
            if (b.py < RIM + 10 && !b.collides(b.piece, b.px, b.py + 1)) b.py++;      // it comes out of the hatch, and there it hangs
            const u8 want = wants(b), turns = IN_CW | IN_CCW, sides = IN_LEFT | IN_RIGHT;
            u8 may = (u8)(sides | IN_FINE | (want == IN_HOLD ? IN_HOLD : turns));
            if (want == IN_SLAM) may |= IN_SLAM | IN_DOWN;
            if (at == MOVE && b.py > RIM + 10) may = 0;               // once it is on its way it stays on its line, or it could be steered into the slope
            if (want == IN_DOWN) may |= IN_DOWN;                      // the first one is let down by hand: held, it goes on; let go, it hangs again
            if (in & ~may & (IN_SLAM | IN_HOLD)) no = 20;
            if (want & (IN_SLAM | IN_DOWN) && in & may & (IN_SLAM | IN_DOWN)) {        // on its way down it goes to the exact middle: a few grains at most
                may &= (u8)~(turns | sides);
                if (const int x = goalX(b); !b.collides(b.piece, x, b.py)) b.px = x;
            }
            return in & may;
        }
        if (stage == RUNS) {
            quiet = b.clearT || b.workT ? 0 : quiet + 1;
            if (b.chain > best) best = b.chain;
            if (t > 40 && !b.clearT && !left(b)) { if (best < (at == CHAIN ? 3 : 1)) start(b, at); else to(DONE); }
            else if (quiet > (best ? 26 : 110)) b.drain(2);      // a bridge can close before the last piece has crumbled into it: what is left over sinks away
        }
        return 0;
    }
    // What to press next: one of Input.
    u8 wants(const Board& b) const {
        const Goal& g = of(at);
        if (b.piece.color != g.color) return IN_HOLD;
        if (at == TURN && b.piece.rot & 1) return IN_CW;
        const int d = b.px - goalX(b);
        const int near_ = at == HILL ? 3 : NEAR;      // on a peak it has to be the middle. A tap goes 6 grains, so it can always be reached
        return d > near_ ? IN_LEFT : d < -near_ ? IN_RIGHT : at == MOVE ? IN_DOWN : IN_SLAM;
    }
    Piece goal(const Board& b) const { const Goal& g = of(at); return b.piece.color == g.color && !(at == TURN && b.piece.rot & 1) ? b.piece : Piece{g.shape, g.color, g.rot}; }      // the way you are holding it
    int middle() const { const Goal& g = of(at); return g.x + mid({g.shape, g.color, g.rot}); }
    int goalX(const Board& b) const { return middle() - mid(goal(b)); }
    int goalY(const Board& b) const { const Piece p = goal(b); int y = RIM - 2 * CELL; while (y < H && !b.collides(p, goalX(b), y + 1)) y++; return y; }

    static constexpr int NEAR = 4;
private:
    enum { I, O, T, S };
    struct Goal { u8 shape, color, rot; s16 x; Piece first, then; };
    static const Goal& of(int k) {
        static const Goal g[COUNT] = {
            {O, 4, 0, 12, {O, 4, 0}, {I, 1, 0}},
            {I, 1, 0, 36, {I, 1, 0}, {O, 3, 0}},              // a gap that it only bridges lying down
            {O, 3, 0, 52, {O, 3, 0}, {S, 1, 0}},              // on top of a hill: it runs down on both sides
            {T, 2, 0, 42, {S, 1, 0}, {T, 2, 0}},              // the red one is no use: put it aside, and the blue one comes
            {S, 1, 0, 54, {O, 4, 0}, {O, 3, 0}}};             // and now it is the one that is missing
        return g[k];
    }
    static constexpr int TALL = 96;
static constexpr int FALLS = 126;             // ticks from the last grain in to the last one lying still
    static u32 h32(u32 v) { v = (v ^ v >> 15) * 2246822519u; v = (v ^ v >> 13) * 3266489917u; return v ^ v >> 16; }
    int after(int x) const {                      // which way the curtain comes in: from the middle, from the left, from both walls
        const int d = x < 60 ? 60 - x : x - 60;
        return at == MOVE || at == TURN || at == CHAIN ? d / 2 : at == HILL ? x / 3 : (60 - d) / 2;
    }
    static int mid(const Piece& p) { int sum = 0, n = 0; for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (p.at(r, c)) sum += c * CELL + CELL / 2, n++; return sum / (n ? n : 1); }
    // The colour at x, so high above the floor.
    static int lay(int k, int x, int h) {
        auto valley = [&](int a, int b, int top, int c) { const int y = x < a ? a - x : x > b ? x - b : 0; return h < (y < top ? y : top) ? c : 0; };
        if (k == MOVE) return valley(24, 48, 46, 4);
        if (k == TURN) return valley(34, 85, 34, 1);      // 52 wide: test `lessons` drops it both ways
        if (k == HILL) { const int d = x > 76 ? x - 76 : 76 - x; return h < 42 - d ? 2 : h < 14 ? 3 : 0; }
        if (k == HOLD) return valley(48, 72, 48, 2);
        const bool plug = x >= 66 && x < 78;       // each layer has a plug in it of the colour above: when that goes, the two halves meet
        return h < 22 ? (plug ? 3 : 2) : h < 44 ? (plug ? 1 : 3) : h - 44 < (x < 57 ? 57 - x : x > 87 ? x - 87 : 0) && h < 74 ? 1 : 0;
    }
    static bool left(const Board& b) { for (int i = 0; i < NCELLS; i++) if (b.cells()[i]) return true; return false; }
    void to(Stage s) { stage = s; t = 0; }
    int quiet = 0, best = 0, fin = 0;             // when the last grain went in
    s16 laid[W] = {};                             // how much of each column has
};

}  // namespace sand
