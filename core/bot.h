#pragma once
// The computer player: looks at where a piece can land and steers there with the same buttons as a person.
// The better ones try their best few ideas out first, on a small copy of the sand: it slides there as it will in the tank, and then
// they see how far each colour still is from joining both walls, and what the next piece could do about it.
#include "board.h"

namespace sand {

class Bot {
public:
    u8 shun = 0;                          // a colour that is no use to it now
    void start(int skill, u32 seed);      // 0 easy .. 2 hard
    u8 think(const Board& b);             // this tick's buttons

private:
    static constexpr int S = 3, GW = W / S, GH = H / S, N = CELL / S;      // it looks at every third grain
    static constexpr int IDEAS = 14, DEEP = 4, NEXT = 3;      // how many it tries, how many of those with the next piece as well, and in how many places
    enum : u8 { ALIEN = 5, FAST = 6 };    // in place of a colour: joins nothing (wet, bleached); does not move
    struct Idea { s32 v; s16 x; u8 rot, option; };
    int skill = 1;
    Rng rng;
    int forPiece = -1, stage = 0, wait = 0, calm = 0;
    int bestRot = 0, bestX = 0, option = 0;
    bool bestHold = false, fooled[5] = {};
    s32 best = 0;
    u8 now[GH][GW], sim[GH][GW];          // the sand as it is, and as it would be
    u8 high[GW];                          // of sim: the first row with sand in each column
    u8 mid[GH][GW];                       // the same after one piece
    Idea idea[IDEAS], then[NEXT];
    int edge = GW - 1, nidea = 0, nthen = 0, at = 0, part = 0;
    s32 sofar = 0;
    s16 top[W];
    u16 group[GH][GW];                    // which patch of colour each spot belongs to, 0 none
    struct Patch { u8 color, x0, x1; u16 n; } patch[700];
    int npatch = 0, reachOf[5] = {};
    int tryX = 0, tryRot = 0;
    u8 last = 0;
    static constexpr int LIMIT = 12;      // how much it may think in one tick, in the units of cost()
    int cost() const;                     // of the next step
    u8 step(const Board& b);
    u8 steer(const Board& b, int rot, int x);
    bool reaches(const Board& b, Piece p, int x, bool fresh) const;
    void copy(const Board& b);
    void look(const u8 (&g)[GH][GW]);
    s32 rate(Piece p, int x) const;
    static void offer(Idea* list, int& n, int most, const Idea& i);
    static void put(u8 (&to)[GH][GW], const u8 (&from)[GH][GW]);
    int drop(Piece p, int x);             // into sim; the row it lands in, or -1 if it does not fit
    int bridges(int* sure);
    s32 drained();                        // from sim, as long as anything joins both walls: what that is worth
    int gapOf(int color) const;           // how much is missing for a bridge of it
    s32 judge();
    Piece meant(const Board& b, int opt) const { return opt ? b.held.color ? b.held : b.next[0] : b.piece; }
};

}  // namespace sand
