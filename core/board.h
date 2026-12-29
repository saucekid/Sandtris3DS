#pragma once
// The rules: one sand board. Portable, no allocation, no floats: the same seed and the same ticks give the same board
// on every machine, which is what versus play relies on (see docs/design.md).
#include <cstdint>
#include <cstddef>

namespace sand {

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using s16 = int16_t;
using s8 = std::int8_t;
using s32 = int32_t;

constexpr int CELL = 12;             // grains along one block
constexpr int W = 10 * CELL;         // 120
constexpr int RIM = 4 * CELL;        // hidden rows above the glass
constexpr int VISIBLE = 18 * CELL;   // 216
constexpr int H = RIM + VISIBLE;     // 264
constexpr int NCELLS = W * H;

// A grain: bits 0-2 colour (0 empty, 1-4), 3-4 shade, 5-6 how wet (3 soaked .. 0 dry), 7 going in the current clear.
constexpr u8 COLOR = 0x07, SHADE = 0x18, WET = 0x60, GOING = 0x80;
constexpr u8 SOLID = 7;                           // in place of a colour: part of a toy, whose own colour is in the shade bits
constexpr u8 FIXED = 6;                           // in place of a colour, in a boss fight only: the squeezed wall, or a thing thrown in
inline bool fixed(u8 c) { return (c & COLOR) >= FIXED; }                       // does not move by itself
inline bool solid(u8 c) { return (c & COLOR) == SOLID; }
inline u8 colorOf(u8 c) { return solid(c) ? (u8)(1 + ((c & SHADE) >> 3)) : (u8)(c & COLOR); }
inline int wetness(u8 c) { return (c >> 5) & 3; }

enum Input : u8 {
    IN_LEFT = 1, IN_RIGHT = 2, IN_DOWN = 4,             // held
    IN_CW = 8, IN_CCW = 16, IN_SLAM = 32, IN_HOLD = 64, // on the tick they are pressed
    IN_FINE = 128                                       // with left or right: one grain, for a stick leaned a little
};

struct Rng {
    u32 s = 1;
    u32 next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    int below(int n) { return (int)(((uint64_t)next() * (u32)n) >> 32); }
};

// Dive toys. Now and then a piece brings one along; it sinks into the sand and is won by draining its own colour round it.
enum Toy : u8 { NO_TOY, PLUG, NET, DYE };
struct Sunk { u8 kind = 0, color = 0; s16 x = 0, y = 0; s8 vx = 0, vy = 0; u8 dig = 0; };      // its middle, its speed, and how far it still has to sink in

struct Piece {
    u8 shape = 0, color = 0, rot = 0, toy = 0;
    void toyAt(int& row, int& col) const;               // the block it is in
    u16 mask() const;                                   // 4x4, bit 15 is the top left
    bool at(int row, int col) const { return mask() >> (15 - row * 4 - col) & 1; }
};

// A bucket of wet sand on its way.
struct Pour {
    u8 color = 0, x = 0;       // x: middle column, in grains
    u16 amount = 0, wait = 0;  // grains left; ticks until it tips
};

enum class Ev : u8 { Move, Rotate, Land, Slam, Hold, Clear, ClearEnd, LevelUp, PourStart, PourAdded, PourBlocked, Dry, Over, Thin, ToyWon, Bare };
struct Event { Ev type; s16 x, y; s32 a, b; };

constexpr int MAX_POURS = 3;
constexpr int CLEAR_HOLD = 12, CLEAR_RUN = 28;   // ticks: the flash, then the sand going
constexpr int PIECE = 4 * CELL * CELL;            // grains in one piece
constexpr int THICK = PIECE * 5 / 4;              // a bridge needs more than one piece's sand, else it is a film and holds
constexpr int GOOD = 1500;                        // smaller clears than this are worth less for each grain
constexpr int BUCKET = 1200;                      // a clear has to be bigger than this to send one: thin ones do no harm
constexpr int TOY = 5;                            // half its size
constexpr int MAX_TOYS = 2;
constexpr int TOY_CLEAR = 1100, TOY_NEAR = 12;     // a clear of a toy's own colour this big wins it, touching it or this many grains off
constexpr int PLUG_ROWS = 2 * CELL;               // the plug lets this much run out, a row a tick
constexpr int WARN = 36;                          // before either of them starts, so it can be seen what it is about to take
constexpr int HANG = 76;                          // ticks a heap takes to crumble from its surface to its base when the tank is turned over
constexpr int SWEEP = 40;                         // the net takes this many ticks from wall to wall
constexpr int POUR_WAIT = 180;
constexpr int POUR_MAX = 600;                     // about one piece
constexpr int POUR_WIDE = 30;                     // so a full bucket stands 20 grains high, not in a tower
constexpr int POUR_GAP = 150;                     // ticks from one bucket to the next: time for a piece or two
constexpr int POUR_TOP = RIM + 5 * CELL;          // wet sand never stands higher than this: a bucket alone cannot shut the way in

class Board {
public:
    u8 buckets = 1, gives = 1;         // the rules of the room: 0 none, 1 as ever, 2 many. Set before start(); a snapshot leaves them alone
    void start(u32 seed, bool versus, int startLevel = 1);
    void tick(u8 input);

    // Versus
    bool addPour(Pour p);              // a rival's bucket arrives
    bool takeAttack(Pour& out);        // what this board has sent since last asked

    // State for drawing
    const u8* cells() const { return g; }
    u8* raw() { return g; }            // for a picture of a board that nobody plays on (see reel.h)
    void addToy(int kind, int color, int x, int y);
    u8 cell(int x, int y) const { return g[y * W + x]; }
    Piece piece, held, next[3];
    int px = 0, py = 0;                // the piece's 4x4 box, in grains from the hidden top
    bool pieceLive = false, holdUsed = false, over = false;
    void rest() { pieceLive = false; spawnT = gap = 1 << 28; }      // no piece comes until one is handed over
    void hand(Piece p) { spawn(p); holdUsed = false; }
    // The clock's loop: pieces that are known already and come before any new one is dealt. While `keeps`, every new one is written down there.
    Piece again[16]; u8 nagain = 0, atAgain = 0; bool keeps = false;
    int ghostY() const;
    int speed() const { return gravity(); }      // of the piece, in 1/256 grain a tick
    static u8 shadeAt(int gx, int gy); // the shade a block's grain gets

    u32 ticks = 0;
    s32 score = 0;
    s32 grains = 0;                    // cleared in all
    s32 by[5] = {};                    // the same by colour. For the purse: no part of the rules, the hash or a snapshot
    s32 lag = 0, told = 0;             // while a boss is about only three grains in five count towards the next depth: what did not, and how far that is reckoned
    bool guarded = false, waits = false, brim = false;       // waits: the next depth is not reached yet, however much drains; brim: it would have been
    void guard(bool on) { deeper(); guarded = on; }
    void wait(bool on) { if (waits && !on && brim) lag--; waits = on; if (!on) brim = false; deeper(); }
    s32 depth() const { return grains - lag; }
    int wide = W;                      // how far to the right the tank goes: less only while a boss squeezes it
    u8 only = 0xFF;                    // a bit for each colour that may drain: all of them, unless a boss is pushing the sand about
    bool paint = false;                          // wet sand joins like any other: it is wet paint (see Boss::roller)
    int gap = 15;                      // ticks between a piece landing and the next: the sand needs them to settle. A boss gives you fewer
    int rush = 0;                      // ticks for which sand still falls at twice its speed: while the tank is turned over
    int hang = 0, hung = 0;            // only when a boss turns the tank over: ticks until the last of the heap lets go, and the row its surface was in. It crumbles from there back to its base
    int base = 256;                    // how fast a piece falls at depth 1, in 1/256 grain a tick; slower only in a boss fight
    int ramp = 62;                     // how much faster each depth is, in 1/256 grain a tick; set by the game mode, never in versus
    int level = 1, chain = 0, bestChain = 0, biggest = 0, clears = 0, pieces = 0;
    Pour pours[MAX_POURS];
    int npours = 0;

    Sunk toys[MAX_TOYS];
    int ntoys = 0;
    u8 work = NO_TOY;                  // what a toy is doing right now, and for how many ticks more; all else waits
    u8 workColor = 0;                  // the net's
    int workT = 0;

    // The clear in progress: order[] lists its cells along the bridge, [goneFrom, goneTo) went this tick.
    int clearT = 0;                    // 0 none, else counts up to CLEAR_HOLD + CLEAR_RUN
    int orderN = 0, goneFrom = 0, goneTo = 0;
    u8 clearColor = 0;
    u16 order[NCELLS];

    void drain(int rows);
    void sift();                                 // nothing but the sand goes on: what still hangs in the air comes down              // after the end: everything sinks this far, out through the bottom
    bool still() const { if (clearT || workT || changed) return false; for (int y = 0; y < H - 1; y++) if (lo[y] <= hi[y]) return false; return true; }      // nothing moves any more (the lowest row never can)
    bool awake(int y) const { return lo[y] <= hi[y]; }
    int topRow() const;                // highest row with settled sand (H if empty)

    static constexpr int MAX_EVENTS = 24;
    static constexpr int DREGS = W * VISIBLE / 100, PLENTY = 1500;      // when so little is left of the whole tank and so much goes, the rest goes with it: Ev::Bare
    Event events[MAX_EVENTS];          // of the last tick
    int nevents = 0;

    u32 hash() const;
    size_t save(u8* out, size_t cap) const;            // snapshot, run-length coded; 0 if it does not fit
    bool load(const u8* in, size_t n);                 // checks everything; false leaves the board unusable

    // For tests
    void put(int x, int y, u8 c) { g[y * W + x] = c; wake(x, y); changed = true; }
    bool collides(const Piece& p, int x, int y) const;

private:
    friend class Boss;
    alignas(4) u8 g[NCELLS];
    s16 lo[H], hi[H];                  // the part of each row that may move next tick
    Rng gifts;                         // toys, apart as well
    int toyIn = 0;                     // pieces until the next one
    u8 due[MAX_TOYS] = {};             // won in the same clear, waiting for their turn: kind | colour << 4
    Rng rng, spray;                    // pieces; wet sand (apart, so both players are dealt the same pieces)
    u8 shapeBag[7], colorBag[8];
    int shapeN = 0, colorN = 0;
    u8 later = 0;                      // a drop or a hold asked for during a clear: done as soon as the sand moves again
    int fallAcc = 0, lockT = 0, spawnT = 0, das = 0, dir = 0, chainT = 0, dryT = 0;
    bool versus = false, changed = false, thin = false;
    Pour sent[4];
    int nsent = 0;

    void emit(Ev t, int x = 0, int y = 0, s32 a = 0, s32 b = 0);
    void wake(int x, int y);
    Piece deal();
    void spawn(Piece p);
    void advance();
    bool tryRotate(int d);
    void stepPiece(u8 in, bool still);
    void merge(bool slam);
    void stepSand();
    void stepPours();
    void dry();
    bool findBridges();
    void stepClear();
    void finishClear();
    void dregs();
    void buildOrder();
    int gravity() const;
    bool aside(int cell, int left, int right);      // a grain makes room for something between those two columns
    void stepToys();
    void award(int i);
    void stamp(const Sunk& t, bool on);
    bool shift(Sunk& t, int dx, int dy, int push);
    bool roomFor(int which, int x, int y) const;
    void stepWork();
    void startWork();
    void deeper();
    void win();
};

}  // namespace sand
