#pragma once
// A tank on the top screen: the board's picture, the sand leaving it, dust, and numbers that jump out of a clear.
#include <functional>
#include "board.h"
#include "gear.h"
#include "gfx.h"
#include "grate.h"
#include "pail.h"
#include "pump.h"
#include "shaft.h"

u16 iceInk(int color, int n);      // a grain of that colour as ice, 3: with frost across it (heating.cpp)
bool needle(int c, int r);         // where the frost grows
class Sample;
class Tank {
public:
    const Sample* sample = nullptr;               // stands in the tank after a game
    void stir() { seen = ~0u; }                   // something in it moved that the board knows nothing of
    float part = 0;                               // of the way to the next tick, when time goes slowly
    u8 dulls = 0; float dull = 0;                 // a bit for each colour that is no use now, and how far that shows
    int sunk = 0;                                 // the board is drawn so many rows lower, or higher if it is less than 0: it runs out or comes in, and the board itself knows nothing of it
    static constexpr int VISIBLE_ROWS = sand::VISIBLE;
    bool init();
    void reset();
    void tick(const sand::Board& b);              // after each tick of the board: takes what just left it
    void move(Pump* pump);                        // once a frame: everything loose falls; what reaches the grate goes to the pump
    void paint(const sand::Board& b);             // the picture, if the board or anything loose moved
    void draw(const sand::Board& b, float x, float y, bool mine = true);        // sand, ghost, piece, dust
    void back(const sand::Board& b, float x, float y, float deep, int eye, bool full = true);      // the shaft behind it. Then Shaft::close()
    bool hanging() const { return hangs; }
    void buckets(const Pail& pail, float x) const;
    float sun() const { return shaft.sun; }       // the daylight that then falls through it
    int emptied() const { return bare; }
    bool working() const { return pull.t || haul.t || pour.t; }
    void tools(const Gear& gear, float x, float y) const;                       // what a won toy does, in 3D over everything
    void nextAt(float x, float y, float step) { nx = x; ny = y; nstep = step; } // where the coming pieces are shown
    sand::Piece coming(const sand::Board& b, int i) const;                      // the next piece as it looks: dye takes a moment to reach it
    // Words made of sand that is poured into a mould of them. Colours 1-4 are the sands, 0 is white, 5 all four in layers.
    enum How : u8 {
        QUICK,                                    // poured at once, stands, falls apart
        STAY,                                     // poured slowly from side to side; stands until hush()
        SIGN                                      // whoever says it makes it, letter by letter: see below
    };
    void say(const char* s, float x, float y, int color, How how = QUICK, int px = 22, int life = 74);
    float lose(const char* s, int i);                                            // the word just said has no sand for that letter, only its mould: where its middle is
    // A SIGN starts as nothing at all. Its letters fill up grain by grain and can be moved, turned and stretched about their middles.
    static constexpr int ICE = 5;                                                // added to a colour: that colour, frozen
    struct Pose { float x = 0, y = 0, sx = 1, sy = 1, turn = 0; };
    static constexpr int LETTERS = 8;
    Pose pose[LETTERS];
    int letters() const { return nsign; }
    float letterX(int i) const, letterY() const { return words[sign].y + words[sign].h * .5f; }
    void spit(int i, float x, float y, int n, int frames);                      // so many grains fly there from x, y and stick
    void fillIn(int i, int color);                                              // all of it at once: only where it cannot be seen
    bool soak(int i, float upto, int color);                                    // colour runs down into it, 0 .. 1
    void cake(float full);                                                      // buries the sign in a slab of white, from the bottom up, 0 .. 1
    int rinse(float x, float y, float r);                                       // washes a hole into that; how much came off
    void raise(int y) { if (sign >= 0) words[sign].y = (s16)(y - words[sign].h / 2); }      // its middle from now on
    void shine() { if (sign >= 0) lit = words[sign].t; }                        // it is finished: light runs over it
    // Points stand where the clear was, then fly to the score (in the tank's pixels) or, with nowhere to go, rise and fade.
    void points(float x, float y) { goalX = x; goalY = y; homing = true; }
    bool carrying() const { return gain.t && gain.t < LANDS; }
    // For the bosses. Takes sand out of the words that stand between these lines; colours it; gives the tank a knock.
    struct Taken { s16 x, y; u8 c; };
    int take(int x0, int x1, int y0, int y1, int most, Taken* out);
    bool frozen(int c, int r) const { for (const Word& w : words) if (w.t && r >= w.y && r < w.y + w.h && c >= w.x && c < w.x + w.w) { const u8 v = w.cell[r - w.y][c - w.x]; if (v != 255 && v >= 2 + 24) return true; } return false; }      // a letter stands there, and it is ice
    int missing(int x0, int x1, int most, Taken* out);                              // where some of what was taken belongs
    void untake(int x0, int x1);                                                  // and there it is again, as if nobody had taken any
    void tint(int x0, int x1, int color, int y0 = 0, int y1 = 999);
    void bump(float v) { vjolt += v; }
    void spray(float x, float y, int color, int n, float hard);                 // grains that jump up and to the sides
    float sway = 0;                                                            // how far the sand wavers while it works itself loose
    void pieceOver(const sand::Board& b, float x, float y) const;               // the falling piece once more, in front of a limb
    void behind(int view) { shaft.view = view < 0 ? 0 : view; }      // the view from the kiosk
    bool busy = false;                            // a boss is about: the inside of the tank keeps still quieter
    float tip = 0;                                // which way things fall in it, 0 down to 1 up
    bool upside = false;                          // the board's top is at the bottom
    std::function<void(const std::function<void(int, int, u16)>&)> among;       // paints things among the grains
    void carryOff(int kind, int color, float x, float y);                       // a toy goes up and out of the picture
    void hush();                                  // whatever still stands crumbles
    bool done = false;                            // the match is over: no piece any more
    int loose = 0;                                // grains on their way out
    Grate grate;                                  // under the tank, where there is room for one
    void through(float x, float y) const;         // the sand between the flaps
    int before = 1;                               // the depth a tick ago: what is drained counts for that one, even if it leads to the next
    int fell = 0;                                 // where the piece was a tick ago
    float jolt = 0;                               // a slam pushes the whole tank down for a moment
private:
    Shaft shaft;
    int shut = 0;                                 // the grate closes as soon as sand comes down on it again
    int bare = 0;                                 // frames since the tank was emptied to the last grain
    u8 last[sand::Board::DREGS] = {};             // the colours of what leaves last
    gfx::Canvas glass[2];                         // the GPU reads one while the other is written
    int page = 0;
    struct Grain { s16 x, y, vx, vy; u8 c; };     // 1/16 pixels
    static constexpr int MAX = 9000, DUST = 90, WORDS = 6;
    Grain g[MAX];
    struct { float x, y, vx, vy; u8 c, life; } dust[DUST] = {};
    static constexpr int ROWS = 68, FALLS = 3000;
    static constexpr u8 NOBODY = 255;
    struct Word { u8 cell[ROWS][sand::W], look[ROWS + 4][sand::W + 3], hole[ROWS], had[ROWS][sand::W]; s16 x, y, w, h, t, life; bool eaten; int room, poured; u8 color, px; How how; } words[WORDS] = {};      // x, y: its top left
    struct Fall { s16 y, vy; u8 x, row, w, v; } falls[FALLS];         // on its way into word w; 1/16 pixels
    int nfall = 0;
    struct Shot { float x, y, vx, vy; s16 wait; u8 r, c, v; } shots[420];       // on its way into the sign
    static constexpr int SLABW = 116, SLABH = 34;
    u8 slab[SLABH][SLABW];
    int nshot = 0, sign = -1, nsign = 0, lit = 0;
    struct { s16 a, b; } let[LETTERS] = {};
    bool slabbed = false;
    void sampled(u16* px) const;
    void signTo(u16* px) const;
    void pourWords();
    void fill(Word& w, int me);
    void giveWay(Word& w);
    void letter(const Word& w, u16* px) const;
    static constexpr int LANDS = 58, SUNNY = 260;
    struct { float x, y; int n, chain, t; u8 color; } gain = {};
    struct { float turn; s16 x; } roll[sand::MAX_TOYS] = {};                   // toys roll as they go and right themselves when they stop
    struct { float x, y; int t; u8 kind, color; } prize[2] = {};         // a toy that has just been won
    // The plug on its chain, the net on its pole and the bottle, each counting its own frames from 1; 0 is away.
    struct { int t; float x, y; u8 color; } pull = {}, pour = {};
    struct { int t, out; float x, y, vy, full; u8 color; } haul = {};
    sand::Piece queue[3];                         // the coming pieces of the last tick, and of the moment before the dye
    sand::Piece plainQueue[3];
    float nx = 0, ny = 0, nstep = 0;
    static constexpr int POURS = 38, REACH = 7;   // the bottle tips; from one piece to the next
    float goalX = 0, goalY = 0;
    bool homing = false;
    struct { float x, y, v; u8 kind, color; } carried[8] = {};
    int nextCarried = 0;
    // A bucket over the tank. The board only knows how long each still waits; this one swings, and leaves in its own time.
    struct Hang { float x, y, vy, z, tip, vtip, aside, fill, toY, toZ, toTip, toAside; int age, full; u8 color; bool pouring, going; } hang[sand::MAX_POURS + 3] = {};
    int hangs = 0;
    void hangUp(const sand::Board& b);
    int seamSum = 0, seamN = 0;                   // how high the sand that is leaving was
    int nextDust = 0, nextWord = 0;
    float vjolt = 0;
    u32 seen = ~0u;
    bool still = false;
    sand::Rng rng;
};
void strike(u8 colors, float how);             // pieces in these colours are drawn grey and struck out from here on; 0: none
void drawPiece(const sand::Piece& p, float cx, float cy, float scale);           // centred
extern const u32 kInk[6];                         // white, the four sands, bleached: as drawing colours
