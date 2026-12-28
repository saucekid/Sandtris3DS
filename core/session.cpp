#include "session.h"

#include <cstring>
#include <initializer_list>

namespace sand {
namespace {

enum Msg : u8 { M_HELLO = 1, M_READY, M_START, M_TICKS, M_POURED, M_ATTACK, M_HASH, M_DEAD, M_NEED, M_SNAP, M_EMOTE, M_BYE, M_RULES };

constexpr int FLUSH = 4;                 // ticks gathered into one message
constexpr u32 SILENT = 9000;             // ms without a word: gone
constexpr u32 HASH_EVERY = 120;
constexpr u32 SHOWN = 5000;              // ms a result stays up when the other side leaves at once
constexpr u32 NEVER = 0xffffffff;        // in M_DEAD, from the side that is still playing when it hears that the other is out: you lost. 1.2.6 and before take it for a very late end, which comes to the same

void w32(u8* p, u32 v) { for (int i = 0; i < 4; i++) p[i] = (u8)(v >> (8 * i)); }
u32 r32(const u8* p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
void wPour(u8* p, const Pour& q) { p[0] = q.color; p[1] = q.x; p[2] = (u8)q.amount; p[3] = (u8)(q.amount >> 8); }
bool rPour(const u8* p, Pour& q) {
    q = {p[0], p[1], (u16)(p[2] | p[3] << 8), 0};
    return q.color >= 1 && q.color <= 4 && q.x < W && q.amount && q.amount <= POUR_MAX;
}

}  // namespace

// Offsets as in 3ds/mii.h: system ID 4-11, Mii ID 12-15, MAC 16-21, author 72-91.
void scrubMii(u8* m) {
    std::memset(m + 4, 0, 18);
    std::memset(m + 72, 0, 20);
}

void Session::online(Link* link, bool isHost, const Profile& p, u32 seed, u32 nowMs) {
    stream.reset(link);
    cpu = false;
    host = isHost;
    me = p;
    scrubMii(me.mii);
    seedNext = seed | 1;
    if (!isHost || !fair(rules)) rules = USUAL;
    phase = Phase::Hello;
    outcome = Outcome::None;
    why = parting = Why::None;
    ready = theirReady = false;
    myWins = theirWins = 0;
    theirEmote = 0xff;
    repairs = 0;
    lagMs = 0;
    now = nowMs;
    u8 m[3 + MII_SIZE + sizeof me.wear];
    m[0] = PROTOCOL;
    m[1] = (u8)me.wins;
    m[2] = (u8)(me.wins >> 8);
    std::memcpy(m + 3, me.mii, MII_SIZE);
    std::memcpy(m + 3 + MII_SIZE, me.wear, sizeof me.wear);
    stream.put(M_HELLO, m, sizeof m);
    if (host) stream.put(M_RULES, &rules, 1);
    stream.update(nowMs);
}

void Session::computer(int skill, const Profile& p, u32 seed) {
    cpu = true;
    host = true;
    me = p;
    seedNext = seed | 1;
    why = parting = Why::None;
    myWins = theirWins = 0;
    theirEmote = 0xff;
    repairs = 0;
    lagMs = 0;
    bot.start(skill, seed ^ 0x77);
    theirReady = true;
    ready = false;
    outcome = Outcome::None;
    phase = Phase::Lobby;
}

void Session::leave() {
    if (!cpu && phase != Phase::Off && phase != Phase::Lost) {
        flushRun();
        stream.put(M_BYE, nullptr, 0);
    }
    phase = Phase::Off;
}

void Session::startMatch(u32 seed) {
    for (Board* b : {&mine, &theirs}) b->buckets = (u8)buckets(), b->gives = (u8)toys();
    mine.start(seed, true);
    theirs.start(seed, true);
    opRead = opEnd = 0;
    ninbox = nmarks = 0;
    runLen = sinceFlush = 0;
    myDead = theirDead = 0;
    wantSnapshot = won = false;
    ready = false;
    theirReady = cpu;
    outcome = Outcome::None;
    behind = 0;
    count = COUNTDOWN;
    phase = Phase::Countdown;
}

void Session::setReady(bool r) {
    if (phase != Phase::Lobby && phase != Phase::Result) return;
    if (ready == r) return;
    ready = r;
    if (cpu) { if (r) startMatch(seedNext = seedNext * 1664525u + 1013904223u); return; }
    const u8 m[2] = {r, rules};
    stream.put(M_READY, m, 2);
}

bool Session::setRules(u8 r) {
    if (!host || !fair(r) || (phase != Phase::Lobby && phase != Phase::Result)) return false;
    if (r == rules) return true;
    rules = r;
    ready = false;
    theirReady = cpu;
    if (!cpu) stream.put(M_RULES, &rules, 1);
    return true;
}

void Session::emote(u8 e) {
    if (!cpu) stream.put(M_EMOTE, &e, 1);
}

void Session::flushRun() {
    if (!runLen) return;
    u8 m[3] = {runInput, (u8)runLen, (u8)(runLen >> 8)};
    stream.put(M_TICKS, m, 3);
    runLen = 0;
}

void Session::lose(Why w) {
    if (phase == Phase::Off || phase == Phase::Lost) return;
    if (w == Why::Left || w == Why::Silent) {          // whoever fills up and walks out has still lost
        if (phase == Phase::Playing && (myDead || theirDead)) finish(myDead && theirDead ? lower() : myDead ? Outcome::Lose : Outcome::Win);
        if (phase == Phase::Result && now - endedAt < SHOWN) { parting = w; return; }
    }
    why = w;
    phase = Phase::Lost;
}

void Session::finish(Outcome o) {
    if (!cpu) flushRun();                              // the rival needs my timeline up to here to agree
    outcome = o;
    endedAt = now;
    if (o == Outcome::Win) myWins++;
    if (o == Outcome::Lose) theirWins++;
    phase = Phase::Result;
}

// Who hears that the other is out while still playing has won and says so at once: two consoles drift apart, and the one that is ahead must not wait
// for the other to play up to its last tick. If both filled up before either heard, the lower tick loses. So both decide alike.
void Session::settle() {
    if (phase != Phase::Playing) return;
    if (won) { if (opRead == opEnd) finish(Outcome::Win); }      // their last moments are shown first
    else if (myDead && theirDead) finish(lower());
    else if (cpu && theirDead) finish(Outcome::Win);
    else if (myDead && theirs.ticks >= myDead && !theirs.over) finish(Outcome::Lose);
}

void Session::tick(u8 in) {
    if (phase == Phase::Countdown) {
        if (--count <= 0) phase = Phase::Playing;
        return;
    }
    if (phase != Phase::Playing) return;

    if (cpu) {
        u8 b = bot.think(theirs);
        mine.tick(in);
        theirs.tick(b);
        if (onTheirTick) onTheirTick(user, theirs);
        Pour p;
        while (mine.takeAttack(p)) theirs.addPour(p);
        while (theirs.takeAttack(p)) mine.addPour(p);
        if (mine.over) myDead = mine.ticks;
        if (theirs.over) theirDead = theirs.ticks;
        settle();
        return;
    }

    if (theirDead && !mine.over && !won) {
        won = true;
        flushRun();
        u8 m[4];
        w32(m, NEVER);
        stream.put(M_DEAD, m, 4);
    }
    if (!mine.over && !won) {
        // buckets join my timeline here, and the rival hears where
        while (ninbox && mine.npours < MAX_POURS) {
            Pour p = inbox[0];
            for (int i = 1; i < ninbox; i++) inbox[i - 1] = inbox[i];
            ninbox--;
            flushRun();
            mine.addPour(p);
            u8 m[4];
            wPour(m, p);
            stream.put(M_POURED, m, 4);
        }
        if (runLen && (in != runInput || runLen >= 1000)) flushRun();
        runInput = in;
        runLen++;
        mine.tick(in);
        Pour p;
        while (mine.takeAttack(p)) {
            u8 m[4];
            wPour(m, p);
            stream.put(M_ATTACK, m, 4);
        }
        if (mine.ticks % HASH_EVERY == 0) {
            flushRun();
            u8 m[8];
            w32(m, mine.ticks);
            w32(m + 4, mine.hash());
            stream.put(M_HASH, m, 8);
        }
        if (++sinceFlush >= FLUSH || mine.over) { flushRun(); sinceFlush = 0; }
        if (mine.over) {
            myDead = mine.ticks;
            u8 m[4];
            w32(m, myDead);
            stream.put(M_DEAD, m, 4);
        }
    }
    // play the rival at its own pace, hurrying a little when it gets old
    replay(behind > 90 || won ? 6 : behind > 24 ? 2 : 1);
    settle();
}

void Session::replay(int most) {
    while (most > 0 && opRead != opEnd) {
        Op& o = ops[opRead % OPS];
        if (o.kind == 1) { theirs.addPour(o.pour); opRead++; continue; }
        theirs.tick(o.input);
        Pour drop;
        while (theirs.takeAttack(drop)) {}            // it tells us itself
        if (onTheirTick) onTheirTick(user, theirs);
        behind--;
        most--;
        if (--o.count == 0) opRead++;
        if (nmarks && marks[0].tick == theirs.ticks) {
            if (marks[0].hash != theirs.hash() && !wantSnapshot) { wantSnapshot = true; repairs++; stream.put(M_NEED, nullptr, 0); }
            for (int i = 1; i < nmarks; i++) marks[i - 1] = marks[i];
            nmarks--;
        }
        // full here but still playing over there: this copy went wrong, and its ticks stand still, so no mark would ever be reached
        if (theirs.over && nmarks && marks[0].tick > theirs.ticks && !wantSnapshot) { wantSnapshot = true; repairs++; stream.put(M_NEED, nullptr, 0); }
    }
}

void Session::message(u8 type, const u8* p, size_t n) {
    bool inMatch = phase == Phase::Countdown || phase == Phase::Playing || phase == Phase::Result;
    auto push = [&](const Op& o) {
        if (opEnd - opRead >= OPS) return lose(Why::Garbage);
        ops[opEnd++ % OPS] = o;
    };
    switch (type) {
    case M_HELLO:
        if (n < 1 || p[0] != PROTOCOL) return lose(Why::Version);
        if (n != 3 + MII_SIZE + sizeof them.wear || phase != Phase::Hello) return lose(Why::Garbage);
        them.wins = (u16)(p[1] | p[2] << 8);
        std::memcpy(them.mii, p + 3, MII_SIZE);
        std::memcpy(them.wear, p + 3 + MII_SIZE, sizeof them.wear);
        phase = Phase::Lobby;
        return;
    case M_READY:
        if (n != 2) return lose(Why::Garbage);
        if (phase != Phase::Countdown) theirReady = p[0] != 0 && p[1] == rules;      // sent before they heard the start: it was about this match, not about the next. Or before they heard of new rules: it was about the old ones
        return;
    case M_RULES:
        if (n != 1 || host || !fair(p[0]) || (phase != Phase::Lobby && phase != Phase::Result && phase != Phase::Playing)) return lose(Why::Garbage);
        rules = p[0];
        ready = theirReady = false;
        return;
    case M_START:
        if (n != 5 || host || !fair(p[4]) || (phase != Phase::Lobby && phase != Phase::Result)) return lose(Why::Garbage);
        rules = p[4];
        return startMatch(r32(p));
    case M_TICKS: {
        if (n != 3 || !inMatch) return lose(Why::Garbage);
        int c = p[1] | p[2] << 8;
        if (!c || c > 1000) return lose(Why::Garbage);
        push({0, p[0], (u16)c, {}});
        behind += c;
        return;
    }
    case M_POURED: {
        Pour q;
        if (n != 4 || !inMatch || !rPour(p, q)) return lose(Why::Garbage);
        push({1, 0, 0, q});
        return;
    }
    case M_ATTACK: {
        Pour q;
        if (n != 4 || !inMatch || !rPour(p, q)) return lose(Why::Garbage);
        if (ninbox < 16) inbox[ninbox++] = q;
        return;
    }
    case M_HASH:
        if (n != 8) return lose(Why::Garbage);
        if (nmarks < HASHES) marks[nmarks++] = {r32(p), r32(p + 4)};
        return;
    case M_DEAD:
        if (n != 4) return lose(Why::Garbage);
        theirDead = r32(p);
        if (!theirDead || (theirDead == NEVER && phase == Phase::Playing && !myDead)) return lose(Why::Garbage);
        return;
    case M_NEED: {
        static u8 snap[MSG_MAX];
        flushRun();                                    // everything before the snapshot is in it
        size_t k = mine.save(snap, sizeof snap);
        if (k) stream.put(M_SNAP, snap, k);
        return;
    }
    case M_SNAP:
        if (!wantSnapshot) return;                     // asked for in the match before this one
        wantSnapshot = false;
        if (!theirs.load(p, n)) return lose(Why::Garbage);
        opRead = opEnd;
        behind = 0;
        nmarks = 0;
        return;
    case M_EMOTE:
        if (n == 1 && p[0] < 20) theirEmote = p[0];
        return;
    case M_BYE:
        return lose(Why::Left);
    default:
        return lose(Why::Garbage);
    }
}

void Session::update(u32 nowMs) {
    now = nowMs;
    if (cpu) return;
    if (parting != Why::None && phase == Phase::Result) { if (now - endedAt >= SHOWN) lose(parting); return; }
    stream.update(nowMs);
    if (phase == Phase::Off || phase == Phase::Lost) return;
    u8 type;
    const u8* p;
    size_t n;
    while (phase != Phase::Lost && parting == Why::None && stream.get(type, p, n)) message(type, p, n);
    if (phase == Phase::Lost || parting != Why::None) return;
    lagMs = stream.silentFor(nowMs);
    if (stream.broken) return lose(Why::Garbage);
    if (stream.closed) return lose(Why::Left);
    if (lagMs > SILENT) return lose(Why::Silent);
    if (host && ready && theirReady && (phase == Phase::Lobby || phase == Phase::Result)) {
        u32 s = seedNext = seedNext * 1664525u + 1013904223u;
        s |= 1;
        u8 m[5];
        w32(m, s);
        m[4] = rules;
        stream.put(M_START, m, 5);
        startMatch(s);
    }
}

}  // namespace sand
