#include "shows.h"
#include "versus.h"
#include "audio.h"
#include "kiosk.h"
#include "lanes.h"
#include "clubhouse.h"
#include "save.h"
#include "selftest.h"
#include "stick.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

using namespace sand;
namespace {
constexpr int TX[2] = {50, 230}, TY = 20;
constexpr int HX[2] = {21, 379};
constexpr int ROW[9] = {locker::HEAD, locker::EYES, locker::SHOUTS, locker::TOWELS, locker::LINES, locker::HATS, locker::SUITS, locker::VIEWS, locker::ALONG};
enum { CAP, SPECS, SHOUT, TOWEL, ROPE, HAT, SUIT, VIEW, WITH };
const char* const SKILL[3] = {"PADDLER", "SWIMMER", "CHAMPION"};
}

// A player's towel, pegged to the line the flags hang on. It has the colour of their Mii's shirt, and pegs of their side's.
static void towel(float cx, const u16* name, u32 cloth, u32 peg, float t, float jerk, const Kiosk* kiosk = nullptr, int kind = -1) {
    auto part = [&](int k) { return (float)(cloth >> 8 * k & 255); };
    auto dyed = [&](float f, float white) { u32 c = 0xFF000000; for (int k = 0; k < 3; k++) c |= (u32)std::clamp(part(k) * f * (1 - white) + 246 * std::min(f, 1.02f) * white, 0.f, 255.f) << 8 * k; return c; };
    const bool pale = kind >= 0 || part(0) * .3f + part(1) * .6f + part(2) * .1f > 150;                    // a dark name on a light towel
    const int wide = std::clamp((int)gfx::name(name, 0, 0, 13, 0, 0, 88, true) + 40, 84, 124) / 2 * 2;
    const int x0 = (int)cx - wide / 2;
    const float gust = .6f + .4f * std::sin(t * .7f - cx * .015f);                            // the wind the flags have
    gfx::rect(x0 + 2, 4, wide, 16, 0x48281400);                                               // its shadow on the wall
    if (kind < 0) for (int x = 0; x < wide; x += 2) {
        const float in = x / (float)wide, hang = std::sin(in * (float)M_PI);
        const float a = x * .13f + t * 2.1f, fold = std::sin(a) + .5f * std::sin(x * .31f - t * 1.3f);
        const int top = (int)std::lround(1.6f * hang), low = 17 + (int)std::lround(hang + gust * fold * 1.1f + jerk * (.5f + .5f * std::sin(x * .4f)));
        const float light = 1 + .13f * std::cos(a) * gust;
        const int edge = std::min(x, wide - 2 - x);
        const float white = edge == 8 || edge == 12 ? .92f : edge == 10 ? .25f : 0;            // woven stripes at both ends
        gfx::rect(x0 + x, top, 2, low - top, dyed(light, white));
        gfx::rect(x0 + x, top, 2, 1, dyed(light * 1.18f, white));
        gfx::rect(x0 + x, low - 3, 2, 1, dyed(light * .78f, white));                          // the seam, and a fringe below the hem
        if (x & 2) gfx::rect(x0 + x, low, 1, 2, dyed(light * .92f, .55f));
    }
    if (kind >= 0) {                                                                         // one from the kiosk: its pattern first, then the light on it
        for (int pass = 0; pass < 2; pass++) for (int x = 0; x < wide; x += 2) {
            const float hang = std::sin(x / (float)wide * (float)M_PI), a = x * .13f + t * 2.1f, fold = std::sin(a) + .5f * std::sin(x * .31f - t * 1.3f);
            const int top = (int)std::lround(1.6f * hang), low = 17 + (int)std::lround(hang + gust * fold * 1.1f + jerk * (.5f + .5f * std::sin(x * .4f)));
            const float light = std::cos(a) * gust;
            if (!pass) { kiosk->towel(kind, x, 4, wide, std::clamp(low - top, 2, 22), x0 + x, top); continue; }
            gfx::rect(x0 + x, top, 2, low - top, light > 0 ? 0xFFFFFF | (u32)(light * 46) << 24 : 0x503010 | (u32)(-light * 56) << 24);
            gfx::rect(x0 + x, low - 2, 2, 1, 0x50281400);
            Kiosk::prize(kind, x, wide, x0 + x, top, low, t);
        }
        const int w = (int)gfx::name(name, 0, 0, 13, 0, 0, 88, true) + 8;
        gfx::rect((int)cx - w / 2, 2, w, 13, 0xECF2FCFC);                                    // the name is on a label sewn to it
        gfx::rect((int)cx - w / 2, 14, w, 1, 0xFFCECCB0);
    }
    for (int s = 0; s < 2; s++) {
        const int x = s ? x0 + wide - 6 : x0 + 2;
        gfx::rect(x + 1, 0, 4, 8, 0x60281400);
        gfx::rect(x, 0, 4, 7, peg);
        gfx::rect(x, 0, 1, 7, 0x60FFFFFF);
        gfx::rect(x, 3, 4, 1, 0xFFD8DAD2);                                                    // its spring
    }
    gfx::plain = true;
    if (!pale) gfx::name(name, cx + 1, 2, 13, 0x90000000 | (dyed(.35f, 0) & 0xFFFFFF), .5f, 88);
    gfx::name(name, cx, 1, 13, pale ? 0xFF4A2E08 : gfx::WHITE, .5f, 88);
    gfx::plain = false;
}

bool Versus::init(Below* b, Wall* w) {
    below = b; wall = w;
    return tank[0].init() && tank[1].init() && pail.init() && gear.init() && gfx::load(frame, "romfs:/duel.t3x");
}
void Versus::begin() {
    showing = false;
    below->cast(2);
    below->pump.reset();
    for (int k = 0; k < 2; k++) { tank[k].reset(); tank[k].sunk = 0; sample[k].forget(); sample[k].clean(); tank[k].sample = &sample[k]; tank[k].nextAt(HX[k], 100, 25); pours[k] = saidT[k] = joy[k] = 0; }
    after = 0; said = theirSaid = -1; lastCount = 0; takings.clear(); sorted = false;
    doT[0] = doT[1] = 0;
    for (int r = 0; r < 9; r++) wear[0][r] = locker::known(ROW[r], save.locker.worn(ROW[r])), wear[1][r] = -1;
#ifdef SELFTEST
    if (const int k = test::value("mytowel", 0)) wear[0][TOWEL] = k - 1;
    if (const int k = test::value("myshout", 0)) wear[0][SHOUT] = k - 1;
#endif
    shirt[0] = save.hasMii == 1 ? MiiLook::of(save.mii).shirt : MiiLook{}.shirt;
    shirt[1] = 10;
    tank[0].behind(wear[0][VIEW]); tank[1].behind(0);
    was = Phase::Off;
    dressed = false;
    door = gone = peek = 0; seen = 0xff; lit = editing = usual = false; cloth = 1; clothV = 0;
    s.rules = Session::fair(save.club.spare ^ Session::USUAL) ? save.club.spare ^ Session::USUAL : Session::USUAL;
    below->hooks.reset(s.rules);
    s.onTheirTick = theirTick;
    s.user = this;
}
void Versus::computer(int skill, u32 seed) {
    sand::Profile p;
    begin();
    botSay = rival = skill; replyT = 0;
    s.computer(skill, p, seed);
    wear[1][CAP] = RIVALCAP[skill]; wear[1][SPECS] = RIVALEYES[skill]; wear[1][SUIT] = RIVALSUIT[skill];
    below->dress(1, rivalLook(skill), wear[1][CAP], wear[1][SPECS], wear[1][SUIT]);
    if (skill == 2) wear[1][TOWEL] = 7, wear[1][SHOUT] = 5;      // finish line, HA HA
    shirt[1] = rivalLook(skill).shirt;
    const char* n = SKILL[skill];
#ifdef SELFTEST
    if (test::value("pair", 0)) n = test::value("pair", 0) == 1 ? "PAPER HAT" : "RED BUCKET";
#endif
    for (int i = 0; i < 11; i++) theirName[i] = (u8)n[std::min<int>(i, std::strlen(n))];
    if (test::value("long", 0)) for (int i = 0; i < 10; i++) theirName[i] = test::value("long", 0) > 1 ? 0x3042 + i * 2 : 'W';
    dressed = true;
}
void Versus::show(int which) {
    computer(0, 3);
    showing = true; turn = which; s.rules = Session::USUAL;
    s.setReady(true);
}
void Versus::online(Link* link, bool host, u32 seed) {
    sand::Profile p;
    if (save.hasMii == 1) std::memcpy(p.mii, &save.mii, sizeof p.mii);
    p.wins = save.wins;
    for (int r = 0; r < 9; r++) p.wear[r] = r == HAT ? save.locker.hatWorn() : save.locker.worn(ROW[r]);
    if (door) { door = 0; gone = s.mine.ticks ? 1 : 0; editing = false; tank[1].hush(); std::memset(s.mine.by, 0, sizeof s.mine.by); } else begin();
    below->lone = true; cloth = clothV = 0;
    std::memset(theirName, 0, sizeof theirName);
    s.online(link, host, p, seed, (u32)osGetTime());
    if (!host) below->hooks.reset(s.rules);         // theirs, not what yours were last time
}
void Versus::meet() {                              // the rival's Mii has arrived
    dressed = true;
    below->arrive();
    below->hooks.set(s.rules); if (s.rules != Session::USUAL) peek = 260; else if (s.host && !s.cpu && !usual) peek = 150;      // see what you are in for
    MiiData d;
    std::memcpy(&d, s.them.mii, sizeof d);
    for (int r = 0; r < 9; r++) wear[1][r] = locker::known(ROW[r], s.them.wear[r]);
    below->dress(1, lookOf(&d), locker::crown(s.them.wear[CAP], s.them.wear[HAT]), wear[1][SPECS], wear[1][SUIT], wear[1][WITH], wear[1][TOWEL]);
    shirt[1] = lookOf(&d).shirt;
    tank[1].behind(wear[1][VIEW]);
    std::memcpy(theirName, d.mii_name, 20);
    if (!theirName[0]) { const char* n = "GUEST"; for (int i = 0; i < 6; i++) theirName[i] = (u8)n[i]; }
    snd::play(SFX_JOIN);
    test::log("versus: rival is here, %d wins", s.them.wins);
}
void Versus::open(Door d, u32 seed) {
    begin();
    s.leave(); s.cpu = false; s.myWins = s.theirWins = 0; s.ready = s.theirReady = false; s.outcome = Outcome::None;
    door = d;
    if ((usual = d == ANYONE)) s.rules = Session::USUAL, below->hooks.reset(s.rules);       // what you chose for friends is kept for friends
    below->lone = true; cloth = 0;
    s.mine.buckets = (u8)s.buckets(); s.mine.gives = (u8)s.toys();
    s.theirs.start(1, true); s.mine.start(seed, true);
    snd::song(SONG_EVENING);
}
void Versus::sign(bool isOpen, const char* code) {
    if (!isOpen || lit) return;
    lit = true;
    tank[1].say(door == ROOM ? code : "OPEN", W / 2, 74, 2, Tank::STAY, 22, 9999);
    snd::play(SFX_YES);
}
void Versus::rule(u8 r) {
    if (usual) return;
    if (door) s.rules = r, s.mine.buckets = (u8)s.buckets(), s.mine.gives = (u8)s.toys(); else if (!s.setRules(r)) return;
    save.club.spare = r ^ Session::USUAL;
}
bool Versus::back() {
    if (peek != OPEN || !waiting()) return false;
    peek = 0;
    return true;
}
bool Versus::runOut() {
    if (!gone) return true;
    gone++;
    s.mine.pieceLive = false;
    if (tank[0].sunk < VISIBLE) {
        for (int i = 0; i < 30; i++) { const int x = std::rand() % W, y = H - 1 - tank[0].sunk - std::rand() % 4; if (y >= 0) if (const u8 c = colorOf(s.mine.cell(x, y)); c && c < 6) below->pump.drop(x, c, .8f + (std::rand() % 40) / 16.f); }
        tank[0].sunk += 1 + gone / 16;
        return false;
    }
    s.mine.start(s.mine.ticks + 77, true);
    tank[0].reset(); tank[0].sunk = 0;
    gone = 0;
    return true;
}
// Nothing counts here: no sand for the kiosk, no badge, no goal.
void Versus::practise(u32 down, u8 in) {
    if (down & KEY_SELECT && !usual) { editing = !editing; snd::play(editing ? SFX_FLICK : SFX_BACK); }
    else if (editing && down & (KEY_B | KEY_A)) { editing = false; snd::play(SFX_BACK); in = 0; }
    below->hooks.show(!usual); below->hooks.edit(true, editing);
    u8 r = s.rules;
    touchPosition at;
    if ((editing && below->hooks.key(down, r)) || (!usual && down & KEY_TOUCH && test::touch(at) && below->hooks.touch(at.px, at.py, r))) rule(r);
    below->hooks.set(s.rules);
    if (gone) { runOut(); return; }
    if (editing) return;                           // the tank waits
#ifdef SELFTEST
    if (botSkill >= 0 && s.mine.pieceLive) in = bot.think(s.mine);
#endif
    s.mine.tick(in);
    Pour p;
    while (s.mine.takeAttack(p)) {}                // nobody to throw them at
    cue(s.mine, false);
    tank[0].tick(s.mine);
    if (s.mine.over) { gone = 1; snd::play(SFX_OVER, .7f); }
}
void Versus::theirTick(void* self, const Board& b) {
    Versus& v = *(Versus*)self;
    v.tank[1].tick(b);
    v.sample[1].see(b);
    cue(b, true);
}
void Versus::emote(int k, int e) {
    if (e > 3) {                                   // one of the moves
        doing[k] = e - 4; doT[k] = MOVE; saidT[k] = 0;
        if (!k && s.cpu) { reply = botSay == 2 ? 2 : 4 + Mii::answer(e - 4); replyT = 70 + std::rand() % 40; }      // the best of them is not impressed, the others answer it
        snd::play(SFX_HOP, k ? .7f : 1, 1, k ? .5f : -.5f);
        return;
    }
    doT[k] = 0;
    int& now = k ? theirSaid : said;
    if (now == e && saidT[k] > 110) return;        // it is only just up
    now = e;
    saidT[k] = 150;
    if (!k && s.cpu) {                             // what suits it; the best of them thinks everything is easy
        static constexpr u8 before[4] = {0, 3, 1, 2}, later[4] = {0, 1, 3, 2};
        reply = botSay == 2 && e && !after ? 2 : (after ? later : before)[e];
        replyT = 55 + std::rand() % 40;
    }
    below->mii[k].hop(1.6f);
    snd::play(SFX_HOP, k ? .7f : 1, 1 + e * .12f, k ? .5f : -.5f);
}

void Versus::update(u32 down, u32 held, bool away) {
    clock++;
    hush += ((door && editing ? 1.f : 0.f) - hush) * .18f;
    s.update((u32)osGetTime());
    if (!dressed && !gone && s.phase >= Phase::Lobby && s.phase != Phase::Lost) meet();
    if (!door) {
        if (gone) runOut();
        cloth += clothV = (clothV + ((dressed ? 1.f : 0.f) - cloth) * .05f) * .80f;
        if (peek > 0) peek--;
        if (waiting() && !away && !showing && !s.ready && down & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)) {
            u8 r = s.rules;
            if (peek && !usual && below->hooks.key(down, r)) rule(r);
            if (!usual || s.rules != Session::USUAL) peek = OPEN;      // against anyone there is nothing to see, unless an older version hosts with other rules
        }
        if (waiting() && seen != s.rules) { if (dressed && seen != 0xff && !s.host) snd::play(SFX_FLICK); if (dressed && seen != 0xff && peek != OPEN) peek = 260; }
        seen = s.rules;
        if (!waiting()) peek = 0;
        below->hooks.show((peek || (s.host && !dressed && !usual)) && !news::pending());      // it stays where it was while they come in
        below->hooks.edit(s.host && !usual, true); below->hooks.set(s.rules);
    }
    if (waiting() && !away && !showing) {
        if (down & KEY_A && !s.ready && !gone) { s.setReady(true); snd::play(SFX_YES); peek = 0; }
        const int q = down & KEY_X ? 0 : down & KEY_Y ? 1 : down & KEY_L ? 2 : down & KEY_R ? 3 : -1, e = q < 0 ? -1 : 4 + save.locker.key[q] - locker::FIRST[locker::MOVES];      // the keys move, a finger takes down a float
        touchPosition at;
        u8 r = s.rules;
        if (peek && !usual && down & KEY_TOUCH && test::touch(at) && below->hooks.touch(at.px, at.py, r)) rule(r), peek = OPEN;
        const int t = e < 0 && !peek && down & KEY_TOUCH && test::touch(at) ? below->floats.at(at.px, at.py) : e;
        if (t >= 0) { emote(0, t); s.emote((u8)t); }
        if (s.cpu && after == 170) { reply = s.outcome == Outcome::Lose ? (botSay == 2 ? 2 : 0) : s.outcome == Outcome::Win ? (botSay ? 3 : 0) : 1; replyT = 1; }
        if (replyT && --replyT == 0) emote(1, reply);
    }
    below->floats.hang(waiting() && dressed && !peek && !news::pending(), after);      // a card would hang in front of them
    if (s.theirEmote != 0xff) { emote(1, s.theirEmote); s.theirEmote = 0xff; }
    u8 in = 0;
    if (!away) {
        in = stick::steer(held);
        in |= save.keys.play(save.keys.menu(down));
    }
    if (test::bot() != botSkill) { botSkill = test::bot(); if (botSkill >= 0) bot.start(botSkill, 5); }
    if (door && !away) practise(down, in);
    if (s.phase != was) {
        test::log("versus: phase %d, outcome %d, why %d, ticks %lu/%lu, repairs %lu, lag %d ms", (int)s.phase, (int)s.outcome, (int)s.why, (unsigned long)s.mine.ticks, (unsigned long)s.theirs.ticks, (unsigned long)s.repairs, (int)s.lagMs);
        if (s.phase == Phase::Countdown) { for (auto& t : tank) t.reset(), t.sunk = 0; for (auto& q : sample) q.forget(), q.leave(); below->pump.reset(); takings.clear(); sorted = false; after = 0; pours[0] = pours[1] = 0; game.start(club::VERSUS); game.person = !s.cpu; game.skill = s.cpu ? rival : -1; snd::song(SONG_NONE); }
        if (s.phase == Phase::Playing && !s.buckets()) game.tipped = 1;      // staying dry is no feat where nothing is thrown
        if (s.phase == Phase::Playing && !showing) { snd::play(SFX_GO); snd::song(SONG_VERSUS); for (Tank& q : tank) q.say("GO!", W / 2, 92, 4, Tank::QUICK, 40, 74); }
        if (s.phase == Phase::Lobby && !showing) snd::song(SONG_EVENING);
        if (s.phase == Phase::Result) {
            snd::song(SONG_NONE);
            for (int k = 0; k < 2; k++) {
                const bool won = (s.outcome == Outcome::Win) == (k == 0);
                tank[k].hush();
                tank[k].say(s.outcome == Outcome::Draw ? "DRAW" : won ? wear[k][SHOUT] >= 0 ? locker::SHOUT[wear[k][SHOUT]] : "WINS!" : "FULL", W / 2, 76, s.outcome == Outcome::Draw ? 0 : won ? 5 : 0, Tank::STAY, 22, 9999);
            }
            snd::play(SFX_WHISTLE);
            snd::later(s.outcome == Outcome::Win ? SFX_WIN : SFX_LOSE, 44);      // first the whistle, then how it went
            if (s.outcome == Outcome::Win) save.wins++;
            if (s.outcome == Outcome::Lose) save.losses++;
            game.ended = true; game.won = s.outcome == Outcome::Win;
            bank(s.mine);
            settle();
            storeSave();
            after = 1;
        }
        was = s.phase;
    }
    if (live()) {
        if (s.phase == Phase::Countdown) {
            const int n = showing ? 0 : (s.count + 49) / 50;
            if (n != lastCount && n && n < 4) { snd::play(SFX_COUNT); const char d[2] = {(char)('0' + n), 0}; for (Tank& q : tank) q.say(d, W / 2, 92, n, Tank::QUICK, 66, 60); }
            lastCount = n;
        }
        if (botSkill >= 0 && s.phase == Phase::Playing && s.mine.pieceLive) in = bot.think(s.mine);
        if (s.phase == Phase::Playing && test::value("bucket", 0) && (s.mine.ticks == 20 || s.mine.ticks == 60)) s.mine.addPour({(u8)(s.mine.ticks == 20 ? 1 : 3), 50, 600, 0});       // only in the self-test
#ifdef SELFTEST
        if (test::value("full", 0) && s.phase == Phase::Playing && s.mine.ticks == 5) { Board& q = test::value("full", 0) > 1 ? s.theirs : s.mine; for (int x = 0; x < W; x++) for (int y = 0; y < H; y++) q.put(x, y, 1 + (x / 12 + y / 12) % 4); }
        if (const int toy = s.phase == Phase::Playing && s.cpu && s.mine.ticks == 5 ? test::value("toy", 0) : 0)       // one for each, about to be won
            for (Board* q : {&s.mine, &s.theirs}) { for (int x = 0; x < W; x++) for (int y = H - 50; y < H; y++) q->put(x, y, y >= H - 20 ? 1 : 2 + (x / 12 + y / 12) % 3); q->addToy(toy - 10, 1, 34, H - 7); }
#endif
#ifdef SELFTEST
        if (const int k = s.phase == Phase::Playing && s.mine.ticks == 5 ? test::value("bare", 0) : 0) { Board& q = k > 1 ? s.theirs : s.mine; for (int x = 0; x < W; x++) for (int y = H - 40; y < H; y++) q.put(x, y, y == H - 40 && x > 8 ? 2 + x / 40 : 1); }
#endif
#ifdef SELFTEST
        if (const int k = s.phase == Phase::Playing && s.mine.ticks == 5 && s.cpu ? test::value("past", 0) : 0) sample[0].pretend(s.mine, k), sample[1].pretend(s.theirs, k * 2 / 3);
        if (test::value("stop", 0) && s.phase == Phase::Playing && s.cpu) (test::value("stop", 0) > 1 ? s.theirs : s.mine).over = true;
#endif
        if (showing && s.phase == Phase::Countdown) s.count = 1;
        if (showing && s.phase == Phase::Playing) {
            const u32 t = s.mine.ticks;
            if (t == 1) { shows::gap(s.mine, false); shows::gap(s.theirs, false, 2); s.theirs.piece = {1, 3, 0}; }
            if (t == 6 && turn) s.mine.addPour({2, 230, 1500, 0});
            in = t == (turn ? 110u : 60u) ? IN_SLAM : 0;
            press = in;
        }
        s.tick(in);
        if (s.phase != Phase::Countdown && !showing) game.see(s.mine);
        if (s.phase != Phase::Countdown) { cue(s.mine, false); if (!showing) score(s.mine); tank[0].tick(s.mine); sample[0].see(s.mine); }
        for (int k = 0; k < 2; k++) {              // a bucket thrown at somebody
            const Board& b = k ? s.theirs : s.mine;
            if (b.npours > pours[k]) { below->toss(k == 1, b.pours[b.npours - 1].color); snd::play(k ? SFX_BUCKET : SFX_WARN, .9f, 1, k ? .4f : -.4f); }
            pours[k] = b.npours;
        }
    }
    if (after) {                                   // both tanks run out and fill up again side by side, to one scale
        after++;
        if (after > 50 && tank[0].sunk < VISIBLE) for (Tank& q : tank) q.sunk += 1 + (after - 50) / 24;
        if (after == 170) for (int k = 0; k < 2; k++) {
            const Board& b = k ? s.theirs : s.mine;
            char p[16];
            const int v = (int)b.score;
            if (v > 999999) std::snprintf(p, sizeof p, "%d,%03d,%03d", v / 1000000, v / 1000 % 1000, v % 1000); else if (v > 999) std::snprintf(p, sizeof p, "%d,%03d", v / 1000, v % 1000); else std::snprintf(p, sizeof p, "%d", v);
            sample[k].pour(b.score, std::max({(int)s.mine.score, (int)s.theirs.score, 1}), 100, -1, b.biggest, b.bestChain, p);
        }
    }
    if (after > 170 && !takings.on() && !sorted && !news::pending()) sorted = true, takings.begin(game.by, 128, 146, 20, 28, 47);
    if (after == 62 || after == 80 || after == 150) for (int k = 0; k < 2; k++) if (s.outcome != Outcome::Draw && (s.outcome == Outcome::Win) == (k == 0) && wear[k][SHOUT] == 6) {      // SPLOSH: it makes one
        for (int q = -2; q < 3; q++) tank[k].spray(W / 2 + q * 20, 84 - 3 * std::abs(q), 3, 34, 3.f + .6f * (2 - std::abs(q)));
        snd::play(SFX_SPLAT, .8f, .9f, k ? .4f : -.4f);
    }
    takings.update(below->pump);
    for (Sample& q : sample) q.update();
    for (int k = 0; k < 2; k++) {
        const Board& b = k ? s.theirs : s.mine;
        static const Mii::Mood said4[4] = {Mii::CHEER, Mii::POINT, Mii::SMUG, Mii::BRACE};
        joy[k] = b.clearT || tank[k].loose ? joy[k] + 1 : 0;
        Mii::Mood m = joy[k] > 30 ? Mii::CHEER : live() && (b.npours || b.topRow() < RIM + 45) ? Mii::BRACE : joy[k] ? Mii::LOOK : Mii::IDLE;
        if (after) m = s.outcome == Outcome::Draw ? Mii::LOOK : (s.outcome == Outcome::Win) == (k == 0) ? Mii::CHEER : Mii::BRACE;
        // ready: on their marks until the start
        const bool set = s.phase == Phase::Countdown || (waiting() && (k ? s.theirReady && !s.cpu : s.ready));
        if (set != below->works.out(k)) { below->works.ready(k, set); snd::play(SFX_KNOCK, .8f, set ? 1.15f : .9f, k ? .4f : -.4f); if (!set && s.phase == Phase::Playing) below->mii[k].hop(2.f); }
        if (set) m = Mii::SET;
        if (live() || set) doT[k] = 0;
        if (live()) saidT[k] = 0;
        if (doT[k]) { doT[k]--; below->mii[!k].watch(k ? 38 : -38, 4); }
        below->mii[k].act(doT[k] ? doing[k] : -1);
        if (saidT[k]) { saidT[k]--; m = said4[k ? theirSaid : said]; below->mii[!k].watch(k ? 38 : -38, 4); }
        below->floats.hold(k, saidT[k] ? k ? theirSaid : said : -1);
        below->mii[k].holding = !saidT[k] ? Mii::NOTHING : below->floats.caught(k) ? Mii::GRIP : k ? Mii::ABOVE : Mii::ACROSS;
        if (const int e = k ? 0 : tank[0].emptied(); e > 20 && e < 190 && live()) { below->mii[0].watch(14, -20); m = e < 74 ? Mii::LOOK : Mii::CHEER; if (e == 74) below->mii[0].hop(2.2f); }
        below->mii[k].mood(m);
        tank[k].move(k ? nullptr : &below->pump);
    }
    below->sun = tank[0].sun();
    snd::pour((tank[0].loose + below->pump.falling() + takings.pouring()) / 1400.f);
    below->update(tank[0].loose || below->pump.falling());
}

void Versus::leave() { if (door || (s.phase == Phase::Lobby && !after)) storeSave(); if (door) door = 0; else if (!showing) bank(s.mine), settle(); showing = false; s.leave(); for (Mii& m : below->mii) m.act(-1); }
const char* Versus::reason() const {
    return s.why == Why::Left ? "THEY LEFT THE POOL." : s.why == Why::Version ? "DIFFERENT VERSIONS. UPDATE BOTH GAMES." : s.why == Why::Garbage ? "THE CONNECTION WAS GARBLED." : "THE CONNECTION WAS LOST.";
}

void Versus::drawTop(int eye) {
    tank[0].paint(s.mine);
    tank[1].paint(s.theirs);
    wall->draw(1, clock);
    tank[0].done = tank[1].done = after; if (gone) tank[0].done = gone;
    tank[1].jolt = tank[0].jolt;                                                 // your own slams shake the picture, theirs do not
    gfx::shake(tank[0].jolt);
    gfx::near(0);
    gfx::picture(frame);
    for (int k = 0; k < 2; k++) ropes::draw(1 + k, wear[k][ROPE]);
    const Board* b[2] = {&s.mine, &s.theirs};
    const bool started = s.phase == Phase::Countdown || s.phase == Phase::Playing || s.phase == Phase::Result;
    for (int k = 0; k < 2; k++) tank[k].back(*b[k], TX[k], TY, 1 + b[k]->grains / 3600.f, eye, started || (!k && (door || gone)));
    Shaft::close();
    for (int k = 0; k < 2; k++) {
        if (started || door || !dressed || gone) tank[k].draw(*b[k], TX[k], TY, k == 0 && (started || !gone));
        gfx::near(1);
        if (started || (!k && (door || gone))) {
            const float f = !started && gone ? std::max(0.f, 1 - tank[k].sunk / 90.f) : 1;
            if (f > .02f) drawPiece(b[k]->held, HX[k], 51, .5f * f);
            for (int i = 0; i < 3 && f > .02f; i++) drawPiece(tank[k].coming(*b[k], i), HX[k], 100 + i * 25, .48f * f);
        }
        gfx::near(0);
    }
    gfx::near(2);
    char t[16];
    for (int k = 0; k < 2; k++) {                                                  // matches won, on a tile each
        const float x = 179 + k * 22;
        gfx::rect(x + 1, 114, 20, 30, 0x60341E04);
        gfx::rect(x, 112, 20, 30, 0xFFEEF6F1);
        gfx::rect(x, 112, 20, 4, k ? 0xFFFF6D3D : 0xFF3A4BFF);
        gfx::rect(x, 140, 20, 2, 0xFFBEC0A8);
        std::snprintf(t, sizeof t, "%d", std::min<int>(k ? s.theirWins : s.myWins, 99));
        const bool two = t[1];
        gfx::text(two ? FONT_NUMBER : FONT_HEAD, t, x + 10, two ? 121 : 117, 0xFF4A2E08, .5f, two ? .9f : .95f);
    }
    if (!s.cpu && s.phase == Phase::Playing && s.lagMs > 1500) gfx::label(FONT_SMALL, "WAITING", 200, 170, 0xFF1FC6FF, .5f);
    if (tank[0].hanging() || tank[1].hanging() || tank[0].working() || tank[1].working()) {
        Pail::screen(eye);
        for (int k = 0; k < 2; k++) { tank[k].buckets(pail, TX[k]); tank[k].tools(gear, TX[k], TY); }
        scene::end();
        gfx::over();
    }
    if (hush > .02f) gfx::rect(TX[0], TY, W, VISIBLE, 0x1E1206 | (u32)(0x8C * hush) << 24);                // it stands still while the buttons are on the rules
    gfx::shake(0);
    wall->flags(clock);
    gfx::shake(tank[0].jolt);
    gfx::near(3);
    if (door) {                                                                    // how they get in: the word in sand, and what it is for
        const char* say = !lit ? "CONNECTING" : door == ROOM ? "ROOM CODE" : door == ANYONE ? "ANYONE CAN JOIN" : "ANYONE NEARBY";
        gfx::label(FONT_TEXT, say, TX[1] + 60, 72, gfx::WHITE, .5f, .85f);
        if (!lit) for (int i = 0; i < 3; i++) gfx::rect(TX[1] + 50 + i * 8, 92 - 5 * std::max(0.f, std::sin(clock * .12f - i * .8f)), 4, 4, kInk[i + 1]);
    }
    for (int k = 0; k < 2; k++) if (k) gfx::shake(tank[0].jolt - 34 * (1 - cloth)), cloth > .01f ? towel(TX[1] + 60, theirName, shirtColor(shirt[1]), 0xFFFF6D3D, clock / 60.f + 2.1f, tank[1].jolt, kiosk, wear[1][TOWEL]) : void(), gfx::shake(tank[0].jolt); else towel(TX[k] + 60, k ? theirName : yourName(), shirtColor(shirt[k]), k ? 0xFFFF6D3D : 0xFF3A4BFF, clock / 60.f + k * 2.1f, tank[k].jolt, kiosk, wear[k][TOWEL]);
    for (int k = 0; k < 2; k++) sample[k].draw(TX[k], TY);
    gfx::shake(0);
}
void Versus::drawBottom() {
    below->draw();
    takings.draw();
    if (door) { editing ? bar("\7CHANGE", "\1DONE") : bar(usual ? "" : "\12RULES", "\11STOP"); return; }
    if (s.phase == Phase::Hello) bar("SAYING HELLO...");
    else if (waiting()) {
        bar(s.ready ? "WAITING FOR THEM" : after ? "\1AGAIN" : "\1READY", s.ready ? "\2LEAVE" : !s.host || usual ? peek == OPEN ? "\2BACK" : "\2LEAVE" : peek == OPEN ? "\7CHANGE  \2BACK" : peek ? "\7CHANGE  \2LEAVE" : "\7RULES  \2LEAVE");
    }
}
