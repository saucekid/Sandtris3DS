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
    BADGES
};
struct Text { const char *name, *how; };
constexpr Text BADGE[BADGES] = {
    {"FIRST DROP", "DRAIN SAND ONCE."}, {"BATHTUB", "DRAIN 500,000 IN ALL."}, {"WHOLE POOL", "DRAIN 3,000,000 IN ALL."}, {"BIG FLUSH", "DRAIN 5,000 AT ONCE."}, {"DEEP END", "REACH DEPTH 10 IN ENDLESS."}, {"NIGHT SHIFT", "REACH DEPTH 20 IN ENDLESS."},
    {"RIPPLE", "MAKE A CHAIN OF 4."}, {"WAVE", "MAKE A CHAIN OF 5."}, {"LAST GASP", "DRAIN WITH SAND AT THE VERY TOP."}, {"SPOTLESS", "EMPTY THE WHOLE TANK."}, {"NO POCKETS", "REACH DEPTH 8 WITHOUT HOLD."}, {"TOOLBOX", "PLUG, NET AND DYE IN ONE GAME."},
    {"HOSE", "REPAIR THE VACUUM."}, {"SHOWER", "REPAIR THE SHOWER."}, {"TUBES", "REPAIR THE TUBES."}, {"ARM", "REPAIR THE ARM."}, {"ROPE", "REPAIR THE ROPE."}, {"PIPES", "REPAIR THE PIPES."},
    {"PADDLER", "BEAT THE PADDLER."}, {"SWIMMER", "BEAT THE SWIMMER."}, {"CHAMPION", "BEAT THE CHAMPION."}, {"BONE DRY", "WIN WITH NO BUCKET ON YOU."}, {"NO THANKS", "STOP 3 BUCKETS IN ONE MATCH."}, {"SHARED POOL", "FINISH A MATCH WITH A PERSON."},
    {"ROLLER", "REPAIR THE ROLLER."}, {"HEATER", "REPAIR THE HEATER."}, {"HANDS", "REPAIR THE HANDS."}, {"HANDYMAN", "REPAIR 3 PARTS IN ONE ENDLESS."}, {"REGULAR", "FINISH THE PLAN ON 10 DAYS."}, {"EGG TIMER", "DRAIN 60,000 IN 3 MIN."},
    {"THE TRENCH", "REACH DEPTH 35 IN ENDLESS."}, {"BARE HANDS", "REACH DEPTH 20 WITHOUT HOLD."}, {"SEVENTH WAVE", "MAKE A CHAIN OF 7."}, {"SPLOSH", "DRAIN 8,000 AT ONCE."}, {"UNTOUCHED", "BEAT THE CHAMPION, NO BUCKETS."}, {"SEA BED", "DRAIN 10,000,000 IN ALL."},
    {"TEN TANKS", "SOLVE 10 PUZZLES."}, {"CLEAR WATER", "SOLVE EVERY PUZZLE."}, {"OPENING DAY", "REPAIR EVERY PART."}};
// What only a badge gets you, or something that has none. The kiosk shows it all the same, and says how.
struct Prize { int thing; int badge; const char* how; };
constexpr Prize PRIZE[] = {
    {locker::FIRST[locker::HEAD] + 7, -1, "WIN 10 MATCHES"}, {locker::FIRST[locker::TOWELS] + 7, OPENING, "FINISH ALL REPAIRS"}, {locker::FIRST[locker::ALONG] + 9, CLEARWATER, "SOLVE ALL PUZZLES"},
    {locker::FIRST[locker::SUITS] + 11, TRENCH, "REACH DEPTH 35"}, {locker::FIRST[locker::EYES] + 5, BAREHANDS, "DEPTH 20 WITHOUT HOLD"}, {locker::FIRST[locker::TOWELS] + 16, TIDE, "MAKE A CHAIN OF 7"},
    {locker::FIRST[locker::SHOUTS] + 6, SPLOSH, "DRAIN 8,000 AT ONCE"}, {locker::FIRST[locker::ALONG] + 8, UNTOUCHED, "BEAT CHAMPION, NO BUCKETS"}, {locker::FIRST[locker::SUITS] + 10, SEABED, "DRAIN 10,000,000 IN ALL"}};
constexpr int prizeOf(int badge) { for (const Prize& p : PRIZE) if (p.badge == badge) return p.thing; return -1; }
constexpr const char* howTo(int thing) { for (const Prize& p : PRIZE) if (p.thing == thing) return p.how; return ""; }
constexpr bool allWon() { for (int i = 0; i < locker::THINGS; i++) if (!locker::COST[i].a != (howTo(i)[0] != 0)) return false; return true; }
static_assert(allWon(), "whatever has no price has to say how to get it");

// Six more that nobody is told about. Each comes from doing something odd, and with each goes a hat that is not for sale.
enum Secret : u8 { SULK, STILL, SPILT, DRYRUN, ONECOLOR, THREE, SECRETS };
constexpr Text SECRET[SECRETS] = {{"SULK", "POKED UNTIL IT TURNED ITS BACK."}, {"STILL WATER", "LEFT ALONE FOR TWO MINUTES."}, {"SPILT", "HELD ON ITS SIDE."},
    {"DRY RUN", "25 PIECES AND NOT ONE DRAIN."}, {"ONE COLOUR", "THREE DRAINS, ALL ONE COLOUR."}, {"THREE BUCKETS", "HIT BY THREE AND STILL WON."}};
constexpr const char* ODDHAT[SECRETS] = {"RAIN CLOUD", "SNAIL", "HOURGLASS", "HAIR TOWEL", "PAINT TIN", "BUCKET STACK"};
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
struct Task { const char *a, *b; int goal; };           // two short lines
constexpr int PARTS = 3, FIRSTOF[PARTS + 1] = {0, 4, 11, 16}, TASKS = 16;
constexpr Task TASK[TASKS] = {
    {"FINISH", "5 GAMES", 5}, {"DRAIN", "60 TIMES", 60}, {"USE HOLD", "100 TIMES", 100}, {"DROP", "500 PIECES", 500},                  // warm up: a few good games
    {"DRAIN", "RED SAND", 80000}, {"DRAIN", "YELLOW SAND", 80000}, {"DRAIN", "BLUE SAND", 80000}, {"DRAIN", "GREEN SAND", 80000},          // main set: an evening
    {"DRAIN ANY", "SAND", 300000}, {"REACH DEPTH", "20 TWICE", 2}, {"WIN", "5 MATCHES", 5},
    {"MAKE A", "CHAIN OF 4", 1}, {"WIN", "20 TOYS", 20}, {"DRAIN 5,000", "AT ONCE", 1}, {"HIT A BOSS", "18 TIMES", 18}, {"DRAIN 50", "IN ONE GAME", 1}};      // cool down: one neat thing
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
    case 9: return g.level >= 20;
    case 10: return g.kind == VERSUS && g.won;
    case 11: return g.chain >= 4;
    case 12: return g.toys;
    case 13: return g.biggest >= 5000;
    case 14: return g.hits;
    case 15: return g.clears >= 50;
    default: return 0;
    }
}

// How far a badge is, for those that count something: 0 to `of`; of is 0 for the rest.
inline void toward(int b, const Known& w, int days, int& now, int& of) {
    now = of = 0;
    switch (b) {
    case BATHTUB: now = w.drained; of = 500000; break;
    case WHOLEPOOL: now = w.drained; of = 3000000; break;
    case FLUSH: now = w.biggest; of = 5000; break;
    case RIPPLE: now = w.chain; of = 4; break;
    case WAVE: now = w.chain; of = 5; break;
    case TIDE: now = w.chain; of = 7; break;
    case SPLOSH: now = w.biggest; of = 8000; break;
    case SEABED: now = w.drained; of = 10000000; break;
    case REGULAR: now = days; of = 10; break;
    case TENTANKS: now = w.solved; of = 10; break;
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
        if (g.kind == ENDLESS && g.level >= 10) k.sew(DEEPEND, r);
        if (g.kind == ENDLESS && g.level >= 20) k.sew(NIGHT, r);
        if (g.kind == ENDLESS && g.level >= 35) k.sew(TRENCH, r);
        if (g.kind == ENDLESS && g.level >= 20 && !g.holds) k.sew(BAREHANDS, r);
        if (g.kind == ENDLESS && std::popcount((unsigned)g.fixed) >= 3) k.sew(HANDY, r);
        if (g.kind == TIMED && g.sand() >= 60000) k.sew(EGGTIMER, r);
        if (g.gasp) k.sew(GASP, r);
        if (g.bare) k.sew(SPOTLESS, r);
        if (g.kind == ENDLESS && g.level >= 8 && !g.holds) k.sew(POCKETS, r);
        if ((g.tools & 14) == 14) k.sew(TOOLBOX, r);
        if (g.kind == VERSUS) {
            if (g.won && g.skill >= 0 && g.skill < 3) k.sew(BEAT0 + g.skill, r);
            if (g.won && !g.tipped) k.sew(BONEDRY, r);
            if (g.won && !g.tipped && g.skill == 2) k.sew(UNTOUCHED, r);
            if (g.refused >= 3) k.sew(NOTHANKS, r);
            if (g.ended && g.person) k.sew(SHARED, r);
            if (g.won && g.tipped >= 3) k.find(THREE, purse, r);
        }
        if (g.ended && g.kind != VERSUS && !g.won && !g.clears && g.pieces >= 25) k.find(DRYRUN, purse, r);
        if (g.ended && g.clears >= 3 && (g.by[1] > 0) + (g.by[2] > 0) + (g.by[3] > 0) + (g.by[4] > 0) == 1) k.find(ONECOLOR, purse, r);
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
    if (w.drained >= 500000) k.sew(BATHTUB, r);
    if (w.drained >= 3000000) k.sew(WHOLEPOOL, r);
    if (w.drained >= 10000000) k.sew(SEABED, r);
    if (k.days >= 10) k.sew(REGULAR, r);
    if (std::max<int>(w.biggest, g.biggest) >= 5000) k.sew(FLUSH, r);
    if (std::max<int>(w.biggest, g.biggest) >= 8000) k.sew(SPLOSH, r);
    if (std::max<int>(w.chain, g.chain) >= 4) k.sew(RIPPLE, r);
    if (std::max<int>(w.chain, g.chain) >= 5) k.sew(WAVE, r);
    if (std::max<int>(w.chain, g.chain) >= 7) k.sew(TIDE, r);
    for (int i = 0; i < sand::BOSSES; i++) if (w.fixed >> i & 1) k.sew(i < 6 ? FIX0 + i : FIX6 + i - 6, r);
    for (int b = TENTANKS; b < BADGES; b++) { int now, of; toward(b, w, k.days, now, of); if (of && now >= of) k.sew(b, r); }
    auto give = [&](int thing) { if (!purse.has(thing)) purse.get(thing), r.add(News::THING, thing); };
    if (w.wins >= 10) give(WINCAP);
    for (const Prize& p : PRIZE) if (p.badge >= 0 && k.has(p.badge)) give(p.thing);
    return r;
}
}
