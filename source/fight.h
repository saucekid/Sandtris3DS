#pragma once
// What a boss looks like: limbs that reach into the tank and into the pump room (rules: core/boss.h).
// Every point of a limb and every swelling follows its target on a spring, and all of them come and go past the edge of a
// screen. So nothing here can jump, and nothing is switched on or off while it can be seen.
#include <functional>
#include "boss.h"
#include "scene.h"
#include "bag.h"
#include "bucket.h"

class Tank;
class Below;

struct Soft {                                     // a number that follows another
    float x = 0, v = 0;
    void go(float to, float k = .03f, float c = .80f) { v = (v + (to - x) * k) * c; x += v; }
};
struct Chain {                                    // the points a limb is bent through
    static constexpr int MOST = 8;
    V3 p[MOST], v[MOST];
    int n = 0;
    void set(const V3* q, int count) { n = count; for (int i = 0; i < n; i++) p[i] = q[i], v[i] = {}; }
    void go(const V3* q, int count, float k, float c) {      // the end comes a little after the rest
        if (!n) return set(q, count);
        for (int i = 0; i < n; i++) { v[i] = (v[i] + (q[i] - p[i]) * (k * (1 - .05f * i))) * c; p[i] = p[i] + v[i]; }
    }
};

class Fight {
public:
    static void load();                           // builds every limb and prop, once: call it where a slow frame is not seen
    void start(sand::BossKind k, Tank* tank, Below* below, bool visit);      // visit: it turns up in a game that is already going
    bool gone() const { return over && away.x < .02f && leave.x > .96f && !spilt(); }
    void update(const sand::Boss& q, const sand::Board& b, bool over);      // once a frame, after the board; over: the player has lost, or the show is
    bool ready() const { return stage != INTRO; }           // the intro is over
    int waits = 0;                               // how long the roller has held back for its tray
    int came = 0, camedown = 0;                   // for how long what stands in the room has been on its way in; the same for what hangs there
    bool unseen() const { return kind == sand::HOSE && stage == FIGHT && pain < BURSTS; }      // it is hurt, but nobody can tell yet
    bool glad() const { return cheer > 0; }
    void hurry() { rush = true; }
    void win();                                   // the last move has been made
    bool poke(int x, int y) { return kind == sand::HOSE ? bag.poke(x, y) : kind == sand::CHILL ? snap(x, y) : kind == sand::CLOCK && flick(x, y); }      // on the lower screen
    bool done() const { return stage == WIN && s > (kind == sand::LANE ? END - 80 : END) && !(visiting && spilt()); }
    const char* move() const;                     // what the last move is
    void top(int eye);                            // over the tank
    void bottom();                                // in the pump room, between its walls and its Mii
    void flat();                                  // what is flat there
    float flooded() const { const float f = (level.x - .10f) * 5; return kind != sand::NECKS || f < 0 ? 0 : f > 1 ? 1 : f; }      // how much of the bottom edge is under this fight's own water
    float gravity() const { return grav.x; }                                        // 0 down, 1 up
    void things(const sand::Boss& q, const std::function<void(int, int, u16)>& dot) const;      // thrown in, among the grains of the tank's picture
private:
    static constexpr int END = 350, BITS = 380, LUMPS = 7;
    enum Stage { INTRO, FIGHT, WIN } stage = INTRO;
    Bag bag;                                      // BAG FULL: what it has swallowed
    Bucket bucket;                                // KEEP DRY: what the tubes drink
    Soft dip;                                     // how far their lower ends hang in it
    float head = 0, tail = 0, flow = 0, flowing = 0;      // the liquid in the tubes: how far it has come, how far the air behind it, how far it has moved along
    int letT = -1;                                // since the colour reached their ends
    u32 juice(float at_, float odd) const;
    int shown_ = 0;                  // for how long the game has been over
    static constexpr int ROOM = 100;              // after this long everything on the wall and the floor makes room
    int stowed = 0;
    sand::BossKind kind = sand::HOSE;
    Tank* tank = nullptr;
    Below* below = nullptr;
    int s = 0, cheer = 0, last = 0;               // frames in this stage; the Mii is glad; waiting for the last move
    float t = 0;                                  // seconds
    int pain = 999, sore = 0;                     // frames since you last hurt it; which of its limbs that was
    // BACKWASH: what goes into the open mouth, and what stands in it
    static constexpr int POUR = 150, CROWN = 11;
    struct Pour { float x, y, vx, vy; u8 c, k; s16 wait; } pour[POUR] = {};      // on its way in: it is worked out so that it comes down in the mouth
    int nextPour = 0, gulpT = 0;
    u8 crown[3][CROWN] = {};                      // the colours of the top layer
    float mound[3] = {}, jolt[3] = {}, lumpAt[3] = {.6f, .6f, .6f}, feed = 0;      // how high it stands, from below the rim up; and where in the pipe the lump is
    bool packed[3] = {};                          // it is stuck, and stays in there until the pipe gets it out
    float rimX(int k) const, rimY(int k) const, rimW(int k) const;
    void drawMouths();
    u8 choke[3] = {1, 1, 1};                      // the colour that did it, each time: it stays in there
    float at[5] = {.62f, .62f, .62f, .62f, .62f}, surge = -1;      // where a neck is swollen; pressure on its way back down the pipes
    float acrossOf(V3 p) const; float downOf(V3 p) const;      // where on the top screen something is
    float slantAt[1] = {};
    bool visiting = false;
    bool shutting = false;                        // the lid has been heard
    bool rush = false, fresh = true, over = false;
    sand::Boss::Phase was = sand::Boss::ENTER;
    Chain up[13], low[8];
    float blobW_ = 0, blobHigh = 0, atBlob = 60;                               // the bulge in the tank as the arm sees it: half its width, its height, where
    u16 rubber(const sand::Boss& q, int x, int y) const;
    bool burst = false;
    float swallow = 2;                                                      // a gulp of air on its way along the arm
    Soft beneath, grav, leave, away, air, suck, stuck[3], press, level, lid, front, in, spray[5], swell[5], blow[3], peel, knock, limp, bright, box[2];
    float march = 0, wheel = 0;
    static constexpr int INTO = 84, FULL_ = 106, BURSTS = 122;      // BAG FULL, hurt: when what you drained is up the hose, when it is in the bag, and when that gives way
    int seams = 0;                                // seams that have gone
    Soft clog;                                    // how big that clump is
    float clogAt() const;                         // where it is in the hose: 1 at the brush
    struct Lump { float u, v; u8 c; } lump[LUMPS] = {};      // sand on its way along the hose: where, how fast (0: none), its colour
    void sign(const sand::Boss& q, const sand::Board& b);                         // how it says that it is fixed: each makes the word the way it broke
    float wordAt = sand::VISIBLE / 2.f;                      // the middle, or above the heap when that is higher: letters on coloured sand cannot be read
    float signY() const { return visiting ? sand::VISIBLE / 2.f : kind == sand::ROLLER ? 30.f : wordAt; }
    Soft plump[8], knocks[8];
    void swallowed(int c); void coming(int c);              // one goes in at the brush; one starts down from the far end
    void jet(int n, float hard, int only = 0);                            // out of the brush
    void drawAir() const;
    float mouthX = 160, mouthY_ = 0;                         // of the brush, on the top screen
    u8 dye = 1;
    struct Bit { float x, y, vx, vy, tx, ty; u8 c, home; s16 life; } bit[BITS] = {};      // home 2: a fall played backwards, from (vx, vy) up to (tx, ty)
    static constexpr int BACKFALL = 26;
    int nextBit = 0;
    // Water in the tank, drop by drop, in grains of the board: it falls, breaks on what it hits, runs downhill and soaks away.
    struct Stream { float x = 160, head = 0, tail = 0; int wait = 0; } run_[5];      // what the showers let down, on its way out of the grate
    static constexpr int DROPS = 420, SKIN = 61;
    struct Drop { float x, y, vx, vy; s16 life; u8 how; } drops[DROPS] = {};      // how: 0 none, 1 falling, 2 a splash, 3 running over something
    int nextDrop = 0;
    float skin[SKIN] = {}, skinV[SKIN] = {};      // the surface of standing water: a row of springs, each pulling at the next
    struct Fizz { float x, y, sway; s16 life, whole; u8 kind, c; } fizz[150] = {};      // bleach at work. 0 a grain flashing as it turns, 1 a bubble, 2 the colour leaving it
    int nextFizz = 0;
    void bleach(float x, float y, int c, int n);
    int turnT = 0; bool turnUp = false;                                      // gravity changing over: frames since the first sign
    void drip(float x, float y, float vx, float vy, int how, int life);
    void water(const sand::Board& b);
    void drawWater() const;
    struct { float x, y, vx, vy, a; int t; } loose = {};      // the brush, once it has been pulled off
    struct { float t; u8 kind; float x; } drop[8] = {};       // things on their way into the box, and in it
    int ndrop = 0;
    static constexpr float BOX = 175;             // where the box stands: under the grate, beside the starting block
    Soft leafs[3], latch[3]; bool clicked[3] = {};      // the three leaves of its lid, and what holds each shut
    float into(const sand::Boss& q) const; void inBox(V3 c);
    // LOST PROPERTY, once it is over: what is left comes down through both screens, bounces, and lies about on the floor
    struct Spill { float x, y, vx, vy, a, va, b; u8 kind; bool on, high, low; } spill[12] = {};      // high: still on the top screen; low: it has landed
    u8 sent = 0;                                  // which things of the board are on their way already, by id
    int overT = 0;
    bool spilt() const { for (const Spill& e : spill) if (e.on) return true; return false; }
    void let(float x, float y, int k, bool high, float vx, float vy);
    void tumble(bool sweep);
    bool struck = false;
    float beaten = 0;                             // where its end was when it last hit the title
    struct Look { float a = 0, x = 0, y = 0; u8 rot = 0; } look[8];      // how each thing is seen: its turn, and how far it still is from where the board has it
    Soft hang;                                    // the swing of what hangs from the rope
    float hx = 0, hy = 0, from = 1;               // where it hung a frame ago; the side the rope comes in from
    int nthings = 0;
    // The rope screws a thing in: how far it is wound up, and turned; hanging straight down; the row its end is at, that of the sand there, and how far above the thing's middle it holds it
    Soft wound, plumb;
    float twirl = 0, tip = -99, surf = sand::VISIBLE, grip = 0, bored = 0;
    bool drives = false, pulls = false;
    // WET PAINT: the pole's elbow (which side), how much paint is on the roller, how far the pole is folded, its lean; how fast the roller turns, and how far it has
    Soft elbow, soak, fold, slope, fill;
    float turns = 0, whirl = 0, beforeX = 0, tray[3] = {.9f, .9f, .9f}, stripe = 0, stripeGone = 0;
    float dipTurn = 0, dipX = 0, blotY = 0;
    struct Chip { static constexpr int MOST = 250; s16 n = 0, age = 0; float x = 0, y = 0, v = 0, vx = 0, a = 0, my = 0; u8 c[MOST], r[MOST]; } chip[36] = {};      // plates of dry paint on their way down
    int quiet = 0;                                // ticks until the next landing may be heard
    bool down_ = false;                           // that coat is a stripe
    Soft across, squeeze, fat;                    // pressed against the glass; what it has wound up
    const sand::Boss* paints = nullptr;           // whose stripe it is
    // HEATING OFF (heating.cpp): how far the frost has come up the pipe, how warm it is, how hard it blows; and what hangs from the pipe down there
    Soft rime, heat, breath, thaw;
    // The radiator down there, frozen in in three blocks. What still sticks to it is what is left to do.
    struct Block { float grown = 0, y = 0, vy = 0, a = 0, va = 0, shake = 0; bool off = false; } block[3];
    Soft glow[3]; float gulp = -1;                // how warm each part of it is; where the heat is in the pipe
    void radiator(const sand::Boss& q);
    struct Icicle { float grown = 0, y = 0, vy = 0, a = 0; int wait = 0; bool off = false; } ice[8];
    float ripe = 1, thud_ = 0;                    // how pale the ice is; it has landed
    struct Break { float x = 0, y = 0; int age = 999; } snapAt;      // where it was struck, for the cracks
    void chill(const sand::Boss& q, const sand::Board& b); void drawChill(); void drawBoiler(); bool snap(int x, int y); void shed(int k, float vy);
    static constexpr int SHARDS = 20;
    struct Shard { float x, y, vx, vy, a; s16 life; } shard[SHARDS] = {};
    int nextShard = 0;
    float tank_x(int at) const;
public:
    void frosting() const { if (kind == sand::CHILL) drawIced(); if (kind == sand::CLOCK) drawFlights(); }      // goes on after the piece, which lies over the limbs
private:
public:
    // RUNS FAST, when it turns time back: how far the coming pieces have moved over for the one that flies to them (1: they stand still), the one that has to go for it, and how fast the music runs
    int gap = 0; bool trades = false;             // the place among the next ones that is still empty; one from HOLD is on its way there, and that one's to HOLD
    u8 dulls() const { return kind == sand::CLOCK ? dull_ : 0; }      // the colours it knows are struck out, in the tank and on the pieces
    float dulled() const { return dyed; }
    float slides() const { return kind == sand::CLOCK && slid < FLIGHT ? (slid + 1.f) / (FLIGHT + 1) : 1; }
    sand::Piece shoved;
    float pace() const { return turning ? .5f : 1; }
private:
    static constexpr int FLIGHT = 12;
    struct Flight { sand::Piece p; float x = 0, y = 0; int t = 99; float tx = 314, ty = 50; } flight[8];
    int slid = 99, nextFlight = 0; bool turning = false; float dyed = 0; u32 learnt[2] = {}; u8 dull_ = 0; int wag = 99; float turned = 0;      // the whole turn it goes too far
    sand::Piece lastOne, wasNext[3];
    void drawFlights() const; void studs(const sand::Boss& q, const std::function<void(int, int, u16)>& dot) const;
    void drawIced() const;                        // the frost on the piece that is still falling: over the piece, so not in the tank's picture
    s16 soilAt[sand::W] = {}, grew[sand::W] = {};   // the row the ground begins at in each column; when the frost got there (0: not yet)
    void feel(const sand::Board& b); float soil(float c) const; float downhill(float c) const { return (soil(c + 5) - soil(c - 5)) * .1f; }      // the ground, evened out a little; how steeply it goes down to the right
    float dirX = 0, dirY = 1; int aimSide = 1, icedT = 0; s16 chilledAt = 0; Soft frostOn;      // where the bell points, which side of the piece it is on, how long the piece has been ice
    float hitX = 24, hitY = 12, jetL = 0;         // where the jet meets it, from the piece's own corner; and how far it is from the bell
    void frozen(const sand::Boss& q, const std::function<void(int, int, u16)>& dot) const;
    // RUNS FAST (paceclock.cpp): the two hands, how long the first one is, how it bends; the works
    Soft hand_[2], length, bent, drive, wound_;
    float spun = 0, goesTo = 0, lately = 0;
    int sweptTo = -99;
    struct Cog { float x = 0, y = 0, vx = 0, vy = 0, a = 0, va = 0; bool off = false; } cog[3];
    void clock(const sand::Boss& q, const sand::Board& b); void drawClock(); void drawGears(); float falls(int k) const; bool flick(int x, int y); void beat(float hard); void loosen(int n); float cogTurn(int k) const;
    V3 tipOf(int k, float u) const; V3 cogAt(int k) const;
    int wetAt = 999;                              // the row the stripe is still running at
    bool floored = false, snapped = false;
    float setX = 0, setY = 0;                     // where the roller was when it set off for the sand
    float beforeY = 0;
    u8 coated = 0;                                // the colour of the coat on the sand, for as long as any of it is there
    void enamel(int dry, const std::function<void(int, int, u16)>& dot) const; void chips(const sand::Boss& q);
    u8 paintOf = 1; int poured = 0; bool trayOut = false;
    const sand::Board* board = nullptr;
    u8 carried = 0, painted = 0;
    float hung = 0, sways = 0, tilt = 0, tiltV = 0;                    // LOST PROPERTY: how high its box still hangs, and how far to the side
    float gapX = 0;                               // LOST PROPERTY: where the O of its name is missing
    float cx = 0, cy = 0;                         // the thing on the end of the rope, on the top screen
    u8 noz[5] = {};
    int mouthY[5] = {};
    int atX = 60, atX2 = 60, atY = 100, wide = sand::W, hits = 0, pipe = 0, pipe2 = -1;
    void move(Chain& c, const V3* q, int n, float k = .035f, float damp = .80f) { if (fresh) c.set(q, n); else c.go(q, n, k, damp); }
    void puff(float x, float y, float vx, float vy, int c, int life = 90) { bit[nextBit = (nextBit + 1) % BITS] = {x, y, vx, vy, 0, 0, (u8)c, 0, (s16)life}; }
    void unfall(float x, float y, float tx, float ty, int c) { bit[nextBit = (nextBit + 1) % BITS] = {x, y, x, y, tx, ty, (u8)c, 2, BACKFALL}; }
    void fly(float x, float y, float tx, float ty, int c) { bit[nextBit = (nextBit + 1) % BITS] = {x, y, 0, -.5f, tx, ty, (u8)c, 1, 60}; }
    void hose(const sand::Boss& q, const sand::Board& b); void necks(const sand::Boss& q, const sand::Board& b); void tubes(const sand::Boss& q); void coil(const sand::Boss& q); void lane(const sand::Boss& q, const sand::Board& b); void pipes(const sand::Boss& q, const sand::Board& b); void roller(const sand::Boss& q, const sand::Board& b);
    void drawHose(); void drawNecks(); void drawTubes(); void drawCoil(); void drawLane(); void drawPipes(); void drawRoller(); void drawTray(); void marks(const sand::Boss& q, const std::function<void(int, int, u16)>& dot) const;
};
