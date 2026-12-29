#pragma once
// Badges for the towel, and today's training plan. No console in here, so the PC tests can swim, too.
#include "boss.h"
#include "purse.h"
#include "shelf.h"
#include <algorithm>
#include <bit>
#include <cstring>

namespace club {
using sand::u8; using sand::u16; using sand::u32; using sand::s32;

enum Badge : u8 {
    DROP, BATHTUB, WHOLEPOOL, FLUSH, DEEPEND, NIGHT,          // sand
    RIPPLE, WAVE, GASP, SPOTLESS, POCKETS, TOOLBOX,           // hands
    FIX0, FIX1, FIX2, FIX3, FIX4, FIX5,                       // repairs, in the order of the bosses
    BEAT0, BEAT1, BEAT2, BONEDRY, NOTHANKS, SHARED,           // versus
    FIX6, FIX7, FIX8, HANDY, REGULAR, EGGTIMER,               // odd jobs
    TRENCH, BAREHANDS, TIDE, SPLOSH, UNTOUCHED, SEABED,       // the hard ones: each wins you something to wear or to shout
    TENTANKS, CLEARWATER, OPENING,                            // the ones that count, with a stitch round them for each: ten puzzles, all there are, all repairs
    PRESSURE,                                                 // and the deepest anybody is told about
    BADGES
};
// Every number a badge asks for stands here once: the rules below, the signs and the kiosk all look it up. In a text it is written #.
constexpr s32 num(int badge) {
    switch (badge) {
    case BATHTUB: return 500000;
    case WHOLEPOOL: return 3000000;
    case FLUSH: return 5000;
    case DEEPEND: return 10;
    case NIGHT: return 20;
    case RIPPLE: return 4;
    case WAVE: return 5;
    case POCKETS: return 8;
    case NOTHANKS: return 3;
    case HANDY: return 3;
    case REGULAR: return 10;
    case EGGTIMER: return 60000;
    case TRENCH: return 35;
    case BAREHANDS: return 20;
    case TIDE: return 7;
    case SPLOSH: return 8000;
    case SEABED: return 10000000;
    case TENTANKS: return 10;
    case PRESSURE: return 50;
    default: return 0;
    }
}
constexpr int WINS = 10, MINUTES = 3, DRY = 25, SAME = 3, TIPPED = 3, BOTTOM = 100, ALONE = 2;      // matches for the champion's cap; the short game; and what the secrets ask for
// Puts n where the # is, with commas.
inline const char* fill(char* out, size_t cap, const char* text, s32 n) {
    size_t k = 0;
    for (; *text && k + 1 < cap; text++) if (*text != '#') out[k++] = *text; else {
        char d[12]; int m = 0; do d[m++] = (char)('0' + n % 10); while ((n /= 10) && m < 11);
        while (m-- && k + 1 < cap) { out[k++] = d[m]; if (m && m % 3 == 0 && k + 1 < cap) out[k++] = ','; }
    }
    out[k] = 0; return out;
}
struct Text { const char *name, *how; };
constexpr Text BADGE[BADGES] = {
    {"FIRST DROP", "DRAIN SAND ONCE."}, {"BATHTUB", "DRAIN # IN ALL."}, {"WHOLE POOL", "DRAIN # IN ALL."}, {"BIG FLUSH", "DRAIN # AT ONCE."}, {"DEEP END", "REACH DEPTH # IN ENDLESS."}, {"NIGHT SHIFT", "REACH DEPTH # IN ENDLESS."},
    {"RIPPLE", "MAKE A CHAIN OF #."}, {"WAVE", "MAKE A CHAIN OF #."}, {"LAST GASP", "DRAIN WITH SAND AT THE VERY TOP."}, {"SPOTLESS", "EMPTY THE WHOLE TANK."}, {"NO POCKETS", "REACH DEPTH # WITHOUT HOLD."}, {"TOOLBOX", "USE PLUG, NET AND DYE IN ONE GAME."},
    {"HOSE", "REPAIR THE VACUUM."}, {"SHOWER", "REPAIR THE SHOWER."}, {"TUBES", "REPAIR THE TUBES."}, {"ARM", "REPAIR THE ARM."}, {"ROPE", "REPAIR THE ROPE."}, {"PIPES", "REPAIR THE PIPES."},
    {"PADDLER", "BEAT THE PADDLER."}, {"SWIMMER", "BEAT THE SWIMMER."}, {"CHAMPION", "BEAT THE CHAMPION."}, {"BONE DRY", "WIN WITHOUT TAKING A BUCKET."}, {"NO THANKS", "STOP # BUCKETS IN ONE MATCH."}, {"SHARED POOL", "PLAY A MATCH WITH A REAL PERSON."},
    {"ROLLER", "REPAIR THE ROLLER."}, {"HEATER", "REPAIR THE HEATER."}, {"HANDS", "REPAIR THE HANDS."}, {"HANDYMAN", "# REPAIRS IN ONE ENDLESS GAME."}, {"REGULAR", "FINISH DAILY GOALS ON # DAYS."}, {"EGG TIMER", "DRAIN # IN 3 MINUTES."},
    {"THE TRENCH", "REACH DEPTH # IN ENDLESS."}, {"BARE HANDS", "REACH DEPTH # WITHOUT HOLD."}, {"SEVENTH WAVE", "MAKE A CHAIN OF #."}, {"SPLOSH", "DRAIN # AT ONCE."}, {"UNTOUCHED", "BEAT THE CHAMPION, NO BUCKETS."}, {"SEA BED", "DRAIN # IN ALL."},
    {"TEN TANKS", "SOLVE # PUZZLES."}, {"CLEAR WATER", "SOLVE EVERY PUZZLE."}, {"OPENING DAY", "REPAIR EVERY PART."}, {"UNDER PRESSURE", "REACH DEPTH # IN ENDLESS."}};
// What only a badge gets you, or something that has none. The kiosk shows it all the same, and says how.
struct Prize { int thing; int badge; const char* how; };
static_assert(num(TIDE) == 7 && num(TENTANKS) == 10 && MINUTES == 3);      // the names SEVENTH WAVE and TEN TANKS, 3 MIN on the menu and in EGG TIMER say so
constexpr Prize PRIZE[] = {
    {locker::FIRST[locker::HEAD] + 7, -1, "WIN # MATCHES"}, {locker::FIRST[locker::TOWELS] + 7, OPENING, "FINISH ALL REPAIRS"}, {locker::FIRST[locker::ALONG] + 9, CLEARWATER, "SOLVE ALL PUZZLES"},
    {locker::FIRST[locker::SUITS] + 11, TRENCH, "REACH DEPTH #"}, {locker::FIRST[locker::EYES] + 5, BAREHANDS, "DEPTH # WITHOUT HOLD"}, {locker::FIRST[locker::TOWELS] + 16, TIDE, "MAKE A CHAIN OF #"},
    {locker::FIRST[locker::SHOUTS] + 6, SPLOSH, "DRAIN # AT ONCE"}, {locker::FIRST[locker::ALONG] + 8, UNTOUCHED, "BEAT CHAMPION, NO BUCKETS"}, {locker::FIRST[locker::SUITS] + 10, SEABED, "DRAIN # IN ALL"},
    {locker::FIRST[locker::ALONG] + 10, PRESSURE, "REACH DEPTH #"}};
constexpr int prizeOf(int badge) { for (const Prize& p : PRIZE) if (p.badge == badge) return p.thing; return -1; }
constexpr s32 askedOf(int thing) { for (const Prize& p : PRIZE) if (p.thing == thing) return p.badge < 0 ? WINS : num(p.badge); return 0; }
constexpr const char* howTo(int thing) { for (const Prize& p : PRIZE) if (p.thing == thing) return p.how; return ""; }
constexpr bool allWon() { for (int i = 0; i < locker::THINGS; i++) if (!locker::COST[i].a != (howTo(i)[0] != 0)) return false; return true; }
static_assert(allWon(), "whatever has no price has to say how to get it");

// Seven more that nobody is told about. Each comes from doing something odd, and with each goes a hat that is not for sale.
enum Secret : u8 { SULK, STILL, SPILT, DRYRUN, ONECOLOR, THREE, AROUND, SECRETS };
constexpr Text SECRET[SECRETS] = {{"SULK", "POKED UNTIL IT TURNED ITS BACK."}, {"STILL WATER", "LEFT ALONE FOR # MINUTES."}, {"SPILT", "HELD ON ITS SIDE."},
    {"DRY RUN", "# PIECES AND NOT ONE DRAIN."}, {"ONE COLOUR", "# DRAINS, ALL ONE COLOUR."}, {"THREE BUCKETS", "HIT BY # AND STILL WON."}, {"OTHER END", "DEPTH #, AND OUT AT THE TOP."}};
constexpr s32 SECRETNUM[SECRETS] = {0, ALONE, 0, DRY, SAME, TIPPED, BOTTOM};
constexpr const char* ODDHAT[SECRETS] = {"RAIN CLOUD", "SNAIL", "HOURGLASS", "HAIR TOWEL", "PAINT TIN", "BUCKET STACK", "PAIR OF LEGS"};
static_assert((int)SECRETS == locker::ODD);
constexpr int OLD = 24;                            // so many badges there were at first: theirs are the low bits, the secrets lie over them, and what came later has a word of its own

enum Kind : u8 { ENDLESS, TIMED, REPAIR, VERSUS };

// What happened in one game, noted down as it goes.
struct Game {
    Kind kind = ENDLESS;
    bool on = false;                                   // somebody is swimming; a lesson is nobody
    s32 by[5] = {};                                    // drained, by colour
    int clears = 0, chain = 0, biggest = 0, level = 1, pieces = 0, holds = 0, toys = 0, tools = 0, hits = 0, tipped = 0, refused = 0;
    bool gasp = false, bare = false, ended = false, won = false, person = false;
    int skill = -1, fixed = 0;                         // who was played; a bit for each boss repaired in it
    int left = 0;                                      // buckets that hung there a tick ago
    s32 sand() const { return by[1] + by[2] + by[3] + by[4]; }
    void start(Kind k) { *this = Game(); kind = k; on = true; }
    void see(const sand::Board& b) {                   // after every tick
        if (!on) return;
        bool shrank = false, tips = false;
        for (int i = 0; i < b.nevents; i++) switch (const sand::Event& e = b.events[i]; e.type) {
        case sand::Ev::Clear: clears++; chain = std::max(chain, (int)e.b); gasp |= b.topRow() < sand::RIM + 2 * sand::CELL; break;
        case sand::Ev::Hold: holds++; break;
        case sand::Ev::ToyWon: toys++; tools |= 1 << e.a; break;
        case sand::Ev::Bare: bare = true; break;
        case sand::Ev::PourAdded: left++; break;
        case sand::Ev::PourStart: tipped++; tips = true; break;
        case sand::Ev::PourBlocked: shrank = true; break;
        default: break;
        }
        if (shrank && !tips && b.npours < left) refused++;
        left = b.npours;
        biggest = std::max(biggest, b.biggest); level = std::max(level, b.level); pieces = std::max(pieces, b.pieces);
    }
    void drained(const s32 from[5]) { if (on) for (int c = 1; c < 5; c++) by[c] += std::max<s32>(0, from[c]); }
};

// ---- today: a swimmer's training plan, in three parts
struct Task { const char *a, *b; int goal; s32 n = 0; };           // two short lines
constexpr int PARTS = 3, FIRSTOF[PARTS + 1] = {0, 4, 11, 16}, TASKS = 16;
constexpr Task TASK[TASKS] = {
    {"FINISH", "# GAMES", 5}, {"DRAIN", "# TIMES", 60}, {"USE HOLD", "# TIMES", 100}, {"DROP", "# PIECES", 500},                  // warm up: a few good games
    {"DRAIN", "RED SAND", 80000}, {"DRAIN", "YELLOW SAND", 80000}, {"DRAIN", "BLUE SAND", 80000}, {"DRAIN", "GREEN SAND", 80000},          // main set: an evening
    {"DRAIN ANY", "SAND", 300000}, {"REACH DEPTH", "# TWICE", 2, 20}, {"WIN", "# MATCHES", 5},
    {"MAKE A", "CHAIN OF #", 1, 4}, {"WIN", "# TOYS", 20}, {"DRAIN #", "AT ONCE", 1, 5000}, {"HIT A BOSS", "# TIMES", 18}, {"DRAIN #", "IN ONE GAME", 1, 50}};      // cool down: one neat thing
constexpr s32 asks(const Task& t) { return t.n ? t.n : t.goal; }      // what stands where the # is
constexpr int PAYS[PARTS] = {5000, 15000, 12000}, HOLES = 10, CARD = 50000;
constexpr const char* PART[PARTS] = {"WARM UP", "MAIN SET", "COOL DOWN"};

constexpr u32 mix(u32 x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ x >> 16; }
// Every task of a part comes once before any comes again, in an order that is new each round, and never the same two days running.
inline int taskOf(u32 day, int part) {
    const int n = FIRSTOF[part + 1] - FIRSTOF[part];
    auto order = [&](u32 round, u8* o) {
        for (int i = 0; i < n; i++) o[i] = (u8)i;
        for (int i = n - 1; i > 0; i--) std::swap(o[i], o[mix(round * 97 + part * 7919 + i) % (i + 1)]);
    };
    u8 now[8] = {}, before[8] = {};
    order(day / n, now); order(day / n - 1, before);
    if (now[0] == before[n - 1]) std::swap(now[0], now[1]);      // its last is never moved by this, so a day before can be looked up without looking further back
    return FIRSTOF[part] + now[day % n];
}
constexpr int colorOf(u32 day) { return 1 + (int)(mix(day * 31 + 5) % 4); }      // what it pays in

struct News { enum What : u8 { BADGE, TASK, CARD, THING, SECRET } what; u8 which; };
struct Report { News n[BADGES + (int)SECRETS + 16]; int count = 0; void add(News::What w, int k) { if (count < (int)(sizeof n / sizeof *n)) n[count++] = {w, (u8)k}; } };

struct Kept {                                          // lies in the save as it is
    u32 badges, fresh;                                 // a bit for each, see OLD; fresh: not yet looked at on the towel
    u32 day;                                           // the day the plan below is for
    s32 done[PARTS];
    u8 paid, holes, cards, spare;                      // a bit for each part that is paid; holes in the card; cards filled so far, 255 at most
    u16 days, unused;                                  // days finished in all
    u32 more, moreFresh;                               // the badges from OLD on
    u32 later[6];

    // b: a badge, or BADGES and a secret
    static u32 bitOf(int b) { return 1u << (b < OLD ? b : b < BADGES ? b - OLD : b - BADGES + OLD); }
    static bool newer(int b) { return b >= OLD && b < BADGES; }
    bool has(int b) const { return (newer(b) ? more : badges) & bitOf(b); }
    bool isFresh(int b) const { return (newer(b) ? moreFresh : fresh) & bitOf(b); }
    bool anyFresh() const { return fresh || moreFresh; }
    void looked() { fresh = moreFresh = 0; }
    void set(int b) { (newer(b) ? more : badges) |= bitOf(b); (newer(b) ? moreFresh : fresh) |= bitOf(b); }
    int count() const { int n = 0; for (int i = 0; i < BADGES; i++) n += has(i); return n; }
    int goal(int part) const { return TASK[taskOf(day, part)].goal; }
    bool finished() const { return (paid & 7) == 7; }
    void tidy() {
        badges &= (1u << (OLD + (int)SECRETS)) - 1; fresh &= badges; more &= (1u << (BADGES - OLD)) - 1; moreFresh &= more;
        for (int p = 0; p < PARTS; p++) done[p] = std::clamp<s32>(done[p], 0, goal(p));
        paid &= 7; holes = (u8)std::min<int>(holes, HOLES - 1);
        for (int p = 0; p < PARTS; p++) if (paid >> p & 1) done[p] = goal(p);
    }
    bool today(u32 d) {                                // another date is another plan, whichever way the clock went. Only asked in the menu
        if (d == day) return false;
        day = d; paid = 0;
        for (s32& x : done) x = 0;
        return true;
    }
    void sew(int b, Report& r) { if (!has(b)) { set(b); r.add(News::BADGE, b); } }
    u32 secrets() const { return badges >> OLD; }
    bool find(int s, locker::Kept& purse, Report& r) {      // and it puts the hat on at once
        if (s < 0 || s >= SECRETS || has(BADGES + s)) return false;
        set(BADGES + s);
        purse.found |= (u8)(1 << s); purse.odd = 0; purse.put(s);
        r.add(News::SECRET, s);
        return true;
    }
};
static_assert(sizeof(Kept) == 64);

// What the rest of the save already knows.
struct Known { s32 drained, chain, biggest; int wins, fixed, solved = 0, puzzles = sand::SHELF; };      // puzzles: so many there are. The list may grow with an update, and what is asked grows with it; a badge that is sewn on stays
constexpr int WINCAP = locker::FIRST[locker::HEAD] + 7, FIXTOWEL = locker::FIRST[locker::TOWELS] + 7;      // what no sand can buy

inline int progress(int task, const Game& g) {
    switch (task) {
    case 0: return g.ended;
    case 1: return g.clears;
    case 2: return g.holds;
    case 3: return g.pieces;
    case 4: case 5: case 6: case 7: return g.by[task - 3];
    case 8: return g.sand();
    case 9: return g.level >= asks(TASK[task]);
    case 10: return g.kind == VERSUS && g.won;
    case 11: return g.chain >= asks(TASK[task]);
    case 12: return g.toys;
    case 13: return g.biggest >= asks(TASK[task]);
    case 14: return g.hits;
    case 15: return g.clears >= asks(TASK[task]);
    default: return 0;
    }
}

// How far a badge is, for those that count something: 0 to `of`; of is 0 for the rest.
inline void toward(int b, const Known& w, int days, int& now, int& of) {
    now = of = 0;
    switch (b) {
    case BATHTUB: now = w.drained; of = num(b); break;
    case WHOLEPOOL: now = w.drained; of = num(b); break;
    case FLUSH: now = w.biggest; of = num(b); break;
    case RIPPLE: now = w.chain; of = num(b); break;
    case WAVE: now = w.chain; of = num(b); break;
    case TIDE: now = w.chain; of = num(b); break;
    case SPLOSH: now = w.biggest; of = num(b); break;
    case SEABED: now = w.drained; of = num(b); break;
    case REGULAR: now = days; of = num(b); break;
    case TENTANKS: now = w.solved; of = num(b); break;
    case CLEARWATER: now = w.solved; of = w.puzzles; break;
    case OPENING: now = std::popcount((unsigned)w.fixed & ((1u << sand::BOSSES) - 1)); of = sand::BOSSES; break;
    default: break;
    }
    now = std::min(now, of);
}

// A game is over, or was left: badges, the plan and what they pay, all at once, so that one write of the save keeps it.
// Asking again gives nothing again.
inline Report settle(Kept& k, locker::Kept& purse, Game& g, const Known& w) {
    Report r;
    if (g.on) {
        g.on = false;
        if (g.clears || g.sand()) k.sew(DROP, r);
        if (g.kind == ENDLESS && g.level >= num(DEEPEND)) k.sew(DEEPEND, r);
        if (g.kind == ENDLESS && g.level >= num(NIGHT)) k.sew(NIGHT, r);
        if (g.kind == ENDLESS && g.level >= num(TRENCH)) k.sew(TRENCH, r);
        if (g.kind == ENDLESS && g.level >= num(PRESSURE)) k.sew(PRESSURE, r);
        if (g.kind == ENDLESS && g.level >= BOTTOM) k.find(AROUND, purse, r);
        if (g.kind == ENDLESS && g.level >= num(BAREHANDS) && !g.holds) k.sew(BAREHANDS, r);
        if (g.kind == ENDLESS && std::popcount((unsigned)g.fixed) >= num(HANDY)) k.sew(HANDY, r);
        if (g.kind == TIMED && g.sand() >= num(EGGTIMER)) k.sew(EGGTIMER, r);
        if (g.gasp) k.sew(GASP, r);
        if (g.bare) k.sew(SPOTLESS, r);
        if (g.kind == ENDLESS && g.level >= num(POCKETS) && !g.holds) k.sew(POCKETS, r);
        if ((g.tools & 14) == 14) k.sew(TOOLBOX, r);
        if (g.kind == VERSUS) {
            if (g.won && g.skill >= 0 && g.skill < 3) k.sew(BEAT0 + g.skill, r);
            if (g.won && !g.tipped) k.sew(BONEDRY, r);
            if (g.won && !g.tipped && g.skill == 2) k.sew(UNTOUCHED, r);
            if (g.refused >= num(NOTHANKS)) k.sew(NOTHANKS, r);
            if (g.ended && g.person) k.sew(SHARED, r);
            if (g.won && g.tipped >= TIPPED) k.find(THREE, purse, r);
        }
        if (g.ended && g.kind != VERSUS && !g.won && !g.clears && g.pieces >= DRY) k.find(DRYRUN, purse, r);
        if (g.ended && g.clears >= SAME && (g.by[1] > 0) + (g.by[2] > 0) + (g.by[3] > 0) + (g.by[4] > 0) == 1) k.find(ONECOLOR, purse, r);
        const bool whole = k.finished();
        for (int p = 0; p < PARTS && k.day; p++) {
            const int goal = k.goal(p);
            k.done[p] = std::min<s32>(goal, k.done[p] + std::clamp(progress(taskOf(k.day, p), g), 0, goal));
            if (k.done[p] < goal || k.paid >> p & 1) continue;
            k.paid |= (u8)(1 << p);
            s32 pay[5] = {}; pay[colorOf(k.day)] = PAYS[p];
            purse.earn(pay);
            r.add(News::TASK, p);
        }
        if (!whole && k.finished()) {
            if (k.days < 0xffff) k.days++;
            if (++k.holes >= HOLES) {
                k.holes = 0;
                if (k.cards < 255) k.cards++;
                const s32 pay[5] = {0, CARD, CARD, CARD, CARD};
                purse.earn(pay);
                r.add(News::CARD, 0);
            }
        }
    }
    // and what counts over all games; also true for whoever swam here before there was a towel
    if (w.drained > 0) k.sew(DROP, r);
    if (w.drained >= num(BATHTUB)) k.sew(BATHTUB, r);
    if (w.drained >= num(WHOLEPOOL)) k.sew(WHOLEPOOL, r);
    if (w.drained >= num(SEABED)) k.sew(SEABED, r);
    if (k.days >= num(REGULAR)) k.sew(REGULAR, r);
    if (std::max<int>(w.biggest, g.biggest) >= num(FLUSH)) k.sew(FLUSH, r);
    if (std::max<int>(w.biggest, g.biggest) >= num(SPLOSH)) k.sew(SPLOSH, r);
    if (std::max<int>(w.chain, g.chain) >= num(RIPPLE)) k.sew(RIPPLE, r);
    if (std::max<int>(w.chain, g.chain) >= num(WAVE)) k.sew(WAVE, r);
    if (std::max<int>(w.chain, g.chain) >= num(TIDE)) k.sew(TIDE, r);
    for (int i = 0; i < sand::BOSSES; i++) if (w.fixed >> i & 1) k.sew(i < 6 ? FIX0 + i : FIX6 + i - 6, r);
    for (int b = TENTANKS; b < BADGES; b++) { int now, of; toward(b, w, k.days, now, of); if (of && now >= of) k.sew(b, r); }
    auto give = [&](int thing) { if (!purse.has(thing)) purse.get(thing), r.add(News::THING, thing); };
    if (w.wins >= WINS) give(WINCAP);
    for (const Prize& p : PRIZE) if (p.badge >= 0 && k.has(p.badge)) give(p.thing);
    return r;
}
}
