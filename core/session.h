#pragma once
// A versus match: this console's board, the rival's board replayed from what it tells us, and the lobby around them.
#include "board.h"
#include "bot.h"
#include "stream.h"

namespace sand {

constexpr u8 PROTOCOL = 22;
constexpr size_t MII_SIZE = 92;          // libctru's MiiData

struct Profile {
    u8 mii[MII_SIZE] = {};
    u16 wins = 0;
    u8 wear[9] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};      // cap, eyes, shout, towel, rope, hat, suit, view, what comes along: places in the kiosk's rows
};
void scrubMii(u8* mii);                  // blanks the console's identity inside a Mii before it leaves

enum class Phase : u8 { Off, Hello, Lobby, Countdown, Playing, Result, Lost };
enum class Outcome : u8 { None, Win, Lose, Draw };
enum class Why : u8 { None, Left, Silent, Version, Garbage };

class Session {
public:
    static constexpr int COUNTDOWN = 200;         // ticks

    void online(Link* link, bool host, const Profile& me, u32 seed, u32 nowMs);
    void computer(int skill, const Profile& me, u32 seed);
    void leave();                                 // says goodbye; call update a few times before closing the link

    void update(u32 nowMs);                       // the network; call every frame
    void tick(u8 input);                          // 60 times a second in Countdown and Playing
    void setReady(bool r);
    // The room's rules: how many buckets are thrown and how many toys lie about, 0 none, 1 as ever, 2 many. The host decides, between matches,
    // and a change takes back both players' READY: nobody starts under rules they have not seen.
    static constexpr u8 USUAL = 1 | 1 << 2;
    static constexpr bool fair(u8 r) { return (r & 3) < 3 && r >> 2 < 3; }
    u8 rules = USUAL;
    int buckets() const { return rules & 3; }
    int toys() const { return rules >> 2; }
    bool setRules(u8 r);                          // false: not now, or not yours to say
    void emote(u8 e);                             // 0..3 the words on the floats, from 4 on a move

    Phase phase = Phase::Off;
    Outcome outcome = Outcome::None;
    Why why = Why::None;
    bool ready = false, theirReady = false, cpu = false, host = false;
    int count = 0;                                // ticks left to the whistle
    Profile me, them;
    int myWins = 0, theirWins = 0;
    Board mine, theirs;
    u8 theirEmote = 0xff;                         // set when one arrives; the caller clears it
    u32 lagMs = 0;                                // since the rival was last heard
    int behind = 0;                               // ticks of theirs waiting to be shown
    u32 repairs = 0;                              // snapshots needed; stays 0 unless there is a bug or a version mix-up
    void (*onTheirTick)(void* user, const Board& b) = nullptr;   // after every replayed tick, for effects
    void* user = nullptr;
    Stream stream;

private:
    struct Op { u8 kind, input; u16 count; Pour pour; };   // the rival's timeline: ticks and buckets
    static constexpr int OPS = 2048, HASHES = 64;
    Op ops[OPS];
    u32 opRead = 0, opEnd = 0;
    Pour inbox[16];
    int ninbox = 0;
    u8 runInput = 0;
    int runLen = 0, sinceFlush = 0;
    struct Mark { u32 tick, hash; } marks[HASHES];
    int nmarks = 0;
    u32 myDead = 0, theirDead = 0, endedAt = 0, now = 0;
    Why parting = Why::None;                       // they are gone, but how it went is still being shown
    bool wantSnapshot = false, won = false;        // won: they filled up while this side still played, and have been told
    Bot bot;
    u32 seedNext = 1;

    void startMatch(u32 seed);
    void flushRun();
    void replay(int most);
    void message(u8 type, const u8* p, size_t n);
    void settle();
    void finish(Outcome o);
    Outcome lower() const { return myDead == theirDead ? Outcome::Draw : myDead < theirDead ? Outcome::Lose : Outcome::Win; }
    void lose(Why w);
};

}  // namespace sand
