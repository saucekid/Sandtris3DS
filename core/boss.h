#pragma once
// The boss fights (docs/bosses.md). A boss acts on a board from outside, after its tick; without one a board plays as ever.
#include "board.h"

namespace sand {

enum BossKind : u8 { HOSE, NECKS, TUBES, COIL, LANE, PIPES, ROLLER, CHILL, CLOCK, BOSSES };      // a new one goes at the end: the save's marks count on it
constexpr u8 WHITE = 5;                          // bleached sand: joins with nothing until a piece paints it
constexpr int NOZZLES = 5, MAX_THINGS = 5, SHAPES_THROWN = 9;
constexpr int MOUTH = 84;                        // PUSH: how far down the necks reach, in rows of the glass
constexpr int HITS = 3;                          // so many and it is mended
constexpr int HOLD = 180;                        // and how long one has to stay buried before it bursts
constexpr int PACE = 158;                        // pieces cross the tank in under six seconds instead of 3.6: there is a boss to watch. In Endless see Boss::pace
constexpr int SPURT = 26;                        // BAG FULL: ticks from one mouthful it blows out to the next
constexpr int SWATH = 11, UNPAINTED = 26, COMES = 50, FLAKES = 72;      // WET PAINT: how deep a coat goes, how wide a gap it leaves, and ticks until the roller is there and until the last plate of a dry coat has come off
constexpr int NARROW = 7 * CELL;                 // DO NOT SQUEEZE: how wide the tank is when squeezed
constexpr int PIPE_X[3] = {18, 63, 103};

constexpr int HANG_Y = 58;                       // LOST PROPERTY: where a thing hangs before it is let go, its middle, in rows of the glass
struct Thing {
    u8 kind = 0, id = 0, rot = 0;                // rot: sixteenths of a turn, clockwise
    s16 x = 0, y = 0;                            // the top left corner of the box it fills as it lies, y from the hidden top
    s8 vy = 0, spin = 1, tipped = 0;             // which way it turns as it falls, and which way it last tipped
    bool rest = false, freed = false, lies = false, led = false, bedded = false;      // led: on the end of the rope, being screwed into the sand; bedded: packed in there since
    u16 age = 0;
    u8 stuck = 0, shaken = 0;                    // how long it has been let go and got nowhere; how many drains have passed it by
};
constexpr u8 HEAVY[SHAPES_THROWN] = {5, 2, 3, 4, 1, 2, 3, 2, 4};      // how deep each goes in when it lands
constexpr u8 HANGS[SHAPES_THROWN] = {0, 4, 0, 4, 0, 0, 4, 4, 1};      // how each hangs from the rope
int thingW(int kind, int rot); int thingH(int kind, int rot);
constexpr int DYES = 1500;                        // so much white sand one piece can paint
constexpr int GRAINS = 40;                        // the square a thing is turned in
void thingGrains(int kind, int co, int si, char (&out)[GRAINS][GRAINS]);      // which grain of it is where, turned by an angle given as its cosine and sine in 256ths; 0 is nothing
void thingCorner(int kind, int rot, int& x, int& y);      // where its box begins in that square
int thingRow(int kind, int rot, int row);        // how many grains wide it is there


// Who turns up in an endless swim. Any of them can, any time, but not again within three visits. How often follows from how many
// games the computer players lost to each (docs/bosses.md): at first mostly the kind ones, after eight visits the hard ones a little more.
struct Turns {
    void start(u32 seed);
    BossKind next();
private:
    Rng rng;
    int visits = 0;
    u8 last[3] = {BOSSES, BOSSES, BOSSES};
};

class Boss {
public:
    enum Phase : u8 { ENTER, AWAY, WARN, ACT, HURT, LAST, BEATEN };
    void start(BossKind k, u32 seed);
    void prepare(Board& b);                      // right after the board has been started
    void dismiss() { if (phase < LAST) { go(BEATEN, 0); going = true; } }      // it has had enough: it undoes what it did while the game goes on
    bool settled(const Board& b) const { return phase == BEATEN && t > 260 && wide == W && !nthings && !floes && !upside && !b.pieceLive && !b.clearT; }
    void release(Board& b);                      // the tank is an ordinary one again
    void begin() { if (phase == ENTER) go(AWAY, 170); }      // the intro is over
    void tick(Board& b);                         // right after the board's tick
    void upright(Board& b) { if (upside) flip(b); }          // the fight is lost: down is down again
    void lose(Board& b) { upright(b); dismiss(); lost_ = true; }          // it stops whatever it is at, and undoes it: ebb() goes on with that
    void ebb(Board& b);                          // in place of both ticks once the game is over: no piece comes, but sand and boss come to rest
    void finish() { if (phase == LAST) go(BEATEN, 0); }      // the last move, made on the touch screen

    BossKind kind = HOSE;
    Phase phase = ENTER;
    int t = 0, len = 0;                          // ticks in this phase, and how many it is meant to last
    int hits = 0;                                // HITS win
    int x = W / 2, y = 0;                        // where it is at work, in grains; y in rows of the glass
    int x2 = W / 2;                              // KEEP DRY: the second bunch
    int belly = 0;                               // BAG FULL: grains it has swallowed and not given back
    int spit = 0;                                // and still to be coughed up
    u8 nozzle[NOZZLES] = {};                     // PUSH: 0 up, 1 dripping, 2 spraying, 3 blocked
    int plug = 0, plugged = -1;                  // how long a head has been buried, and which
    int mouth() const { return MOUTH - hits * 10; }
    int swayX(int k) const;
#ifdef SELFTEST
    void brew(Board& b, int c) { for (int i = NCELLS - 26 * W; i < NCELLS; i++) b.g[i] = (u8)((b.g[i] & ~7) | c); painted = c; paintT = 1300; b.changed = true; }
#endif
    int painted = 0, paintT = 0;                 // KEEP DRY: the colour white sand was last painted in, and how long that counts
    int spread = 0;                              // cells the paint still has to reach
    int wide = W;                                // DO NOT SQUEEZE: how wide the tank is
    int grip = NARROW;                           // and how wide it means to leave it. An endless swim comes to it with a heap, and a heap pushes back: up to two columns more, for two thirds of the time
    int narrow() const { return grip; }
    int drains = 0, gasp = 0;                    // drained since the last hit; it has let go a little, for so long
    int mayT = 0;                                // a join you have just made may still drain for so long; one the arm makes never does
    int heave = 0;                               // it is kneading, for so long already
    bool visit = false;                          // it only drops in, in an endless swim: one thing returned is a hit there
    int hold() const { return visit ? HOLD * 2 / 3 : HOLD; }
    int waited = 0;                               // ticks the next depth has waited for it: 40 seconds at the most, however well it goes
    int since = 0;                                // ticks since it was last hit
    int held() const { return kind == CHILL || kind == CLOCK ? 1800 : 1200; }             // the next depth never waits longer than this after a hit, and not at all for somebody who leaves it alone
    int misses = 0;                               // attacks it has got through since it came or was last hit
    int patience() const { return kind == LANE || kind == CLOCK ? 3 : kind == HOSE || kind == TUBES || kind == CHILL ? 2 : 1; }      // the others take their time over one
    bool stays(const Board& b) const;            // somebody may still be about to repair it: the next depth waits so long, but not in a tank that is filling up
    int near() const;                            // how close the next hit is, in hundredths; only to be shown
    int flat() const { return visit ? 1 : 2; }      // hard drops it takes to squeeze its other end flat
    bool blow = false;                           // its other attack. DO NOT SQUEEZE: its end is under the sand and is pumped up. BAG FULL: it blows. WET PAINT: one stripe straight down
    int blobX = W / 2, blobH = 0, blobTo = 0;    // the bulge that makes: its middle, how high it is, and will be
    bool turnB = true;                           // which of the two came last
    static constexpr int TELL = 22;               // once it has been hurt it does not wait to be hit again: it pokes up here and there, and for so long the grate rattles first
    int pokeT = 0;                                // since it went for this place
    bool pokes() const { return blow && hits; }
    int stays_() const { return hits > 1 ? 60 : 76; }      // how long it is up
    static constexpr int blobW(int h) { return 8 + h * 9 / 20; }
    bool blob(int c, int r, int h) const {       // its edge is as ragged as the sand it lies in: grains stick into it
        const int dx = c - blobX, up = H - 1 - r, w = blobW(h), rough = 100 - (int)(((u32)c * 73 ^ (u32)r * 151) % 17);
        return h > 0 && up >= 0 && up < h && (dx * dx * h * h + up * up * w * w) * 100 < w * w * h * h * rough;
    }
    int pushed = 0, thud = 0, thudX = 0, thudY = 0;      // grains the last move put aside; how hard something has just landed, and where
    Thing things[MAX_THINGS];                    // LOST PROPERTY
    int nthings = 0, back = 0;                   // back: returned since the last hit, see wants()
    u8 holding = 0;                              // what hangs from the rope, + 1
    int wants() const { return visit ? 1 : hits == 2 ? 3 : 2; }      // how many have to go back for a hit
    bool plant = false, dig = false;             // its other attack: it screws the thing into the sand; and whether that comes next
    int deep = 0, stuckT = 0;                    // the row its top is to get to, and for how long it has not got on
    int pipe = 0, pipe2 = -1;                    // BACKWASH
    int heap = 0;
    int borne = 0;                               // how deep the sand over `pipe` hangs now
    // WET PAINT
    int tint = 0;                                // the colour drained last: it is in the tray
    int coat = 0;                                // the one on the roller, and on the sand once it has been there
    u8 open = 0;                                 // what it leaves open: 0 along the right wall, 1 the left one, 2 the middle, 3 both walls
    bool back_ = false;                          // it rolls from the right to the left
    bool answered = false;                       // a piece of the coat's colour has come down: from now on it may drain
    int shut = 0;                                // how much of the gap has that colour in it, in hundredths
    int cut = W / 2, brow = 0;                   // its other attack: the middle of the stripe that cuts the sand in two, and the row it begins at
    static constexpr int STRIPE = 13;            // half as wide as that
    u8 under[2 * STRIPE + 1][VISIBLE] = {};      // the colours it has gone over: they come back when it is beaten
    int doneT = 0;                               // the tick it got to the floor
    u8 trail[2][4][6] = {};                      // the colours it passed last beside its edges: it drags them down with it
    static bool striped(int c, int r, int cut, int less = 0) { const int d = c < cut ? cut - c : c - cut; return d < STRIPE - less - (int)((u32)(r / 3 * 5 + (c < cut)) * 2654435761u >> 30); }      // its edges are a little ragged
    bool bare(int c) const { return blow ? false : open == 0 ? c >= W - UNPAINTED : open == 1 ? c < UNPAINTED : open == 2 ? c >= (W - UNPAINTED) / 2 && c < (W + UNPAINTED) / 2 : c < UNPAINTED || c >= W - UNPAINTED; }
    int way() const { return blow ? VISIBLE - brow : W; }      // how far it rolls: rows of a stripe, columns of a coat
    int comes() const { return blow ? COMES + 26 : COMES; }      // when it touches the sand: before a stripe it takes its time to aim
    int pull() const { const int u = t - comes(); return u < 10 ? u / 3 : 3 + (u - 10) + (u - 10) * (u - 10) / 26; }      // a stripe: it sticks, comes loose, and gets faster all the way down
    int rolled() const { const int n = blow ? pull() : (t - COMES) * 2 / 3; return phase != ACT || t < comes() ? 0 : n < way() ? n : way(); }
    int peeled() const { const int n = (t - 10) * way() / 34; return n < 0 ? 0 : n < way() ? n : way(); }      // beaten: how many rows of the stripe it has wound up again
    // Once it has been hurt it comes back over a wet coat and touches it up in another colour: one more place to close
    static constexpr int TOUCH = 7, SEEN = 110;  // half as wide as that; for so long you see it coming
    int second = 0, touchX = 0;                  // the colour, 0 for none, and the middle
    int touchAt() const { return COMES + W * 3 / 2 + SEEN; }
    bool touched(int c) const { return second && phase == ACT && t >= touchAt() && c >= touchX - TOUCH && c <= touchX + TOUCH; }
    int laidFor() const { return blow && laid() ? t - doneT : 0; }
    bool laid() const { return phase == ACT && rolled() >= way(); }
    int dries() const { return comes() + (blow ? 110 + 520 : W * 3 / 2 + (hits == 2 ? 960 : 780)) - hits * 60; }      // when its coat is dry
    int drying() const { return phase == ACT ? (t - dries() + 200) * 100 / 200 : -1; }      // below 0 it is wet; at 100 it cracks up
    int surface(const Board& b, int x) const;    // the first row of the glass with settled sand in this column
    // HEATING OFF: what is frozen is solid and in one piece. It holds up what lies on it, and lies on what is under it
    struct Floe { s16 x0, y0, x1, y1; u8 id, vy; s16 fell; u16 age; bool sheet; };      // id 0: none
    static constexpr int FLOES = 4, SPREADS = 24, FROZEN = 124;      // ticks from the start of the attack until the cold is there, and until the sheet is whole
    Floe floe[FLOES] = {};
    int floes = 0, broad = 40, held_ = 100;       // half as wide as the sheet; how much of it still lies on something, in hundredths
    int cracks = 0;                              // from pieces that came down on it frozen: two and it is done for, the first sheet with one
    static constexpr int THROUGH = 18;           // so much sand on top of it softens the blow
    int needs_ = 34;                             // it goes when no more than this of it lies on something: what lies on top of it pushes, too
    int groan = 0;                               // it is about to go, for so long
    bool cold = false;                           // it is after a piece: it takes aim, and then the piece it hits freezes in mid-air. One that lands sooner has got away
    static constexpr int AIMS = 18, ICES = 34;    // ticks
    s16 chilled = 0, seenY = 0;
    bool iced() const { return cold && chilled >= AIMS + ICES; }
    static bool icy(u8 c) { return (c & COLOR) == FIXED; }
    static u8 inIce(u8 c) { return (u8)(1 + (c >> 3 & 3)); }        // the colour frozen in there
    static int whose(int c, int r);              // which floe that grain is in, 0 for none
    int icing() const { return phase == ACT && !blow ? t < SPREADS ? 0 : t < FROZEN ? broad * (t - SPREADS) / (FROZEN - SPREADS) : broad : 0; }
    static constexpr int DROPSTO = 4;            // how far it has to fall to break
    int brokeX = 0, brokeY = 0; bool broke = false, cracked = false, froze = false, landed_ = false;
    // RUNS FAST: a loop in time. The hand goes on a notch with every piece that lands. At the last one it swings back: the sand runs backwards,
    // the pieces come out of it and are the next ones again, and it winds on too far, so sand that had been drained comes back up. A drain before that breaks it.
    static constexpr int HUB = -12, LOOPMOST = 8, RISES = 3;      // the hub's row; ticks for each row that comes back up
    enum Loop : u8 { READY, COUNT, HOLDS, WIND, FLIES, RISE } loop = READY;      // waiting for the moment it begins; pieces land; the last one comes to rest; back it goes; the last piece is on its way out; and too far
    int notch = 0, notches = 5, fails = 0, loopT = 0;      // how far the hand is, and is to go; times it has gone back; ticks in this state
    int down = 0;                                // pieces that have come down in this loop
    int owed = 0, risen = 0, lastDrain = 0; u8 lastColor = 0;      // rows still to come back, and that have; the last drain
    u8 also = 0;                                 // a second one, if that drain was a chain through two colours. It never learns more: something has to be left
    bool known(int c) const { return c && (c == knows || c == also); }
    u8 knows = 0;                                // the colour of the first drain of an attack: it goes on unharmed when that one drains again, and takes it back. Only another one breaks it
    bool provoked = false;                       // that was just now: it has gone straight to the last notch
    bool undid = false;                          // something was drained in this loop already: that is what comes back
    struct Drop { Piece p; s16 px = 0, py = 0; } drop[LOOPMOST];      // where each piece of this loop came down, 
    int gone = 0;                                // what has drained in this loop
    Piece heldWas; bool gives = false;           // just now: what had been put aside goes back to where it was
    int out = 0;                                 // pieces that have come out of the sand again
    bool shrugs = false, snapped = false, lifted = false, began = false, rose = false;      // just now: the colour it knows drained; it learned one; a piece came out; a loop begins; a row came back
    int tries() const { return (visit ? 2 : 3) + spared; }
    bool spared = false;                         // time went back because of a drain: that does not count as one of its tries
    int left() const { return notches - notch; }
    float wound() const;                         // how far back it is, 0 .. 1
    static constexpr int BACKFOR = 22, TAPEROOM = 110000;      // ticks it takes for each piece; room for what the sand did, in words
    static int taped();                          // how many bytes the last one took
    bool ticked = false;                         // just now
    bool turnsBack() const { return kind == CLOCK && phase == ACT && !blow && loop >= WIND; }      // time runs backwards
    int usual = 0;                               // how fast pieces fall in Endless where it turned up: time in jumps has to be faster than that
    int briefer(int ticks, int least) const { const int n = ticks * PACE / pace(); return n < least ? least : n; }      // faster pieces, less time for it to do harm
    int pace() const { return visit && usual * 3 / 4 > PACE ? usual * 3 / 4 : PACE; }      // of the pieces while it is there: in Endless three quarters of what you came with
    int beat() const { return visit ? 20 : 22; }
    int leap() const { const int n = (usual * 27 / 20 * beat() + 1399) / 1400; return n < 6 ? 6 : n > 15 ? 15 : n; }      // ticks of each beat in which it falls, in Endless
    bool lost_ = false;                          // the game is over: it has only a second to be gone
    bool going = false;                          // dismissed, not beaten
    static constexpr int TILT = 70;              // BACKWASH: ticks from the first sign until down is up
    int tilt = 0;                                // counts down to it
    bool primed = false;                         // it has blown: the tank turns over next
    bool loaded = false;                         // the pile overhead is too heavy to stay up: it comes down into the pipe's mouth
    int mark = 0, bears = 0, gulped = 0;          // how deep the sand over `pipe` has to hang, for how long it has, and the grains swallowed since
    static constexpr int PILE[3] = {34, 52, 70}; // how much deeper than it was, for each hit
    bool upside = false;                         // the board is upside down: its row 0 is drawn at the bottom

    // What happened in this tick
    bool hit = false, coughed = false, thrown = false, fell = false, letGo = false, turned = false, blew = false, eased = false, heavy = false, squeezed = false, pumped = false;
    int fellX = 0; u8 fellKind = 0;
    int took = 0; u8 tookColor[8] = {}; u8 tookX[8] = {}; s16 tookY[8] = {};      // grains sucked up

private:
    Rng rng;
    int more = 0, given = 0, lastKind = 0, lost = 0;
    void go(Phase p, int n) { phase = p; t = 0; len = n; }
    void hurt();
    int highest(const Board& b, int half, int from, int to) const;
    void hose(Board& b); void necks(Board& b); void tubes(Board& b); void coil(Board& b); void lane(Board& b); void pipes(Board& b); void roller(Board& b); void chill(Board& b); void clock(Board& b);
    int crust(const Board& b, int c) const;
    void melt(Board& b, int id);
    bool sink(Board& b, Floe& f);
    void freeze(Board& b); void shatter(Board& b);
    void shake(Board& b, int rolls, int swaps);
    void begins(Board& b); void frees(Board& b); void rise(Board& b); void looping(Board& b); void landing(Board& b); void counted(Board& b, int cleared); bool holdsTime = false; int full = 0;
    Piece next0[3], held0; u8 patch[16][6] = {};
    void paint(Board& b);
    bool squeeze(Board& b);
    void swell(Board& b, int h);
    void widen(Board& b);
    void knead(Board& b);
    void flip(Board& b);
    void stamp(Board& b, const Thing& q, bool on);
    bool shift(Board& b, Thing& q, int dx, int dy, int push, int turn = 0);
    int nuisance(const Board& b, int w);
    bool seam(const Board& b, int w, int h);
    int widest(const Board& b, bool (&has)[5][W]) const;
    void bore(Board& b, Thing& q);
    void tip(Board& b, Thing& q);
    bool clearOfPiece(const Board& b, const Thing& q) const;
};

}  // namespace sand
