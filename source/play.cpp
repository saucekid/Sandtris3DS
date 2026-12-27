#include "play.h"
#include "ropes.h"
#include "audio.h"
#include "lanes.h"
#include "save.h"
#include "selftest.h"
#include "stick.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace sand;
namespace {
constexpr int START = 216, SWIM = 17;            // how fast ENDLESS begins, in 1/256 grain a tick (4.3 s across the tank, 3.6 elsewhere), and how much faster each depth is
constexpr int TX = 140, TY = 12;                   // the tank's place on the top screen
constexpr int READY = 170, MINUTES = 3 * 60 * 60;
void commas(char* out, int v) {
    char d[16];
    int n = std::snprintf(d, sizeof d, "%d", v), o = 0;
    for (int i = 0; i < n; i++) { if (i && (n - i) % 3 == 0) out[o++] = ','; out[o++] = d[i]; }
    out[o] = 0;
}
}

void cue(const Board& b, bool rival) {
    static const float up[7] = {1, 1.125f, 1.25f, 1.5f, 1.6667f, 2, 2.25f};       // the same five notes as the music
    for (int i = 0; i < b.nevents; i++) {
        const Event& e = b.events[i];
        const float side = rival ? .55f : (e.x - W / 2) / 160.f;
        if (rival) {
            if (e.type == Ev::Clear) snd::play(SFX_CLEAR, .38f, up[std::min<int>(e.b - 1, 6)], side);
            if (e.type == Ev::Slam) snd::play(SFX_LAND, .35f, .9f, side);
            if (e.type == Ev::PourStart) snd::play(SFX_SPLAT, .55f, 1, side);
            if (e.type == Ev::Bare) snd::play(SFX_BARE, .4f, 1, side);
            continue;
        }
        switch (e.type) {
        case Ev::Move: snd::play(SFX_MOVE, .9f, 1, side); break;
        case Ev::Rotate: snd::play(SFX_TURN, .9f, e.a > 0 ? 1.06f : .94f, side); break;
        case Ev::Land: snd::play(SFX_LAND, 1, 1, side); break;
        case Ev::Slam: snd::play(SFX_SLAM, 1, 1, side); break;
        case Ev::Hold: snd::play(SFX_HOLD); break;
        case Ev::Clear: snd::play(SFX_CLEAR, 1, up[std::min<int>(e.b - 1, 6)]); snd::duck(34); break;
        case Ev::LevelUp: snd::play(SFX_DEEPER, .9f); snd::duck(70); break;
        case Ev::PourStart: snd::play(SFX_SPLAT, 1, 1, side); break;
        case Ev::PourBlocked: snd::play(SFX_BLOCK, .9f, 1, side); break;
        case Ev::ToyWon: snd::play(SFX_TOY, 1, 1, side); if (e.a == PLUG) snd::play(SFX_POUR, .7f, .8f); if (e.a == NET) snd::play(SFX_SPLAT, .5f, 1.3f); break;
        case Ev::Bare: snd::play(SFX_BARE); snd::duck(150); break;
        case Ev::Dry: snd::play(SFX_DRY, .8f); break;
        default: break;
        }
    }
}

void score(const Board& b, int left) {
    static float joy = 0;
    static int glad = 0;
    if (b.ticks < 2) joy = glad = 0;
    for (int i = 0; i < b.nevents; i++) if (b.events[i].type == Ev::Clear) {
        const int chain = b.events[i].b;
        joy = std::min(1.f, .5f + .2f * chain);
        glad = 200 + 130 * std::min(chain, 5);
    }
    if (glad) glad--; else joy *= .99f;
    const float high = std::clamp((H - b.topRow()) / (float)VISIBLE, 0.f, 1.f);
    float heat = std::clamp((high - .52f) / .30f, 0.f, 1.f);
    for (int i = 0; i < b.npours; i++) heat = std::max(heat, .35f + .55f * (1 - std::min<int>(b.pours[i].wait, POUR_WAIT) / (float)POUR_WAIT));
    if (left >= 0 && left < 30 * 60) heat = std::max(heat, .45f + .55f * (1 - left / 1800.f));
    const float beat = b.clears || b.pieces > 8 || b.level > 1 ? 1 : b.pieces > 4 ? .55f : 0;      // the drums come in once you are going
    snd::mood(beat, 1 - .6f * heat * heat, joy * (1 - .5f * heat), heat, 1 + .06f * heat * heat);
}

bool Wall::init() {
    const char* names[3] = {"romfs:/day.t3x", "romfs:/evening.t3x", "romfs:/night.t3x"};
    for (int i = 0; i < 3; i++) if (!gfx::load(wall[i], names[i])) return false;
    return gfx::load(ripple, "romfs:/ripple.t3x");
}
void Wall::draw(float hour, u32 clock) {
    gfx::near(-4);
    const int from = std::min((int)hour, 2);
    gfx::picture(wall[from]);
    if (hour > from) gfx::picture(wall[from + 1], 0, 0, hour - from);
    const float t = clock / 60.f, cloud = .5f + .5f * std::sin(t * .21f) * std::sin(t * .13f + 1);
    static const u32 tint[3] = {0xD8FFF0, 0xA0D0FF, 0xFFD890};        // BGR
    const u32 c = tint[(int)(hour + .5f)] | (u32)(7 + 13 * cloud) << 24;
    const float px = 1 / 128.f, a = std::floor(t * 7) * px, d = std::floor(t * 5) * px, s = std::floor(6 * std::sin(t * .5f)) * px;
    gfx::drift(ripple, 0, 0, 400, 240, a, s, c);
    gfx::drift(ripple, 0, 0, 400, 240, .37f - d, .5f + s + d * .5f, c);
}
void Wall::flags(u32 clock, float up) {                                   // up: 1 when down is up
    const float t = clock / 60.f;
    gfx::over();
    gfx::near(3);
    static const u32 cloth[6] = {0xFF3A4BFF, 0xFFF2FCFC, 0xFFFF6D3D, 0xFF1FC6FF, 0xFFF2FCFC, 0xFF5AD63C};
    float lx = -8, ly = 1;
    for (int i = 0; i <= 31; i++) {
        const float x = -6 + i * 13.3f, gust = .6f + .4f * std::sin(t * .7f - i * .2f);
        const float y = 1 + 12 * up + (4 - 8 * up) * std::fabs(std::sin(i / 31.f * 2 * (float)M_PI)) + .8f * std::sin(t * 1.3f + i * .5f);
        const float lean = 3.2f * gust * std::sin(t * 2.3f + i * .7f);
        gfx::tri(x - 5, y, x + 5, y, x + lean, y + (10 - std::fabs(lean) * .3f) * (1 - 2 * up), cloth[i % 6]);
        gfx::line(lx, ly, x, y, 1.2f, 0xFFF0F6EE);
        lx = x; ly = y;
    }
}

namespace ropes {
gfx::Picture pic;
bool init() { return gfx::load(pic, "romfs:/ropes.t3x"); }
void draw(int tank, int which, float alpha) {
    if (which < 1 || which > 5 || alpha <= 0) return;
    for (int k = 0; k < 2; k++) gfx::patch(pic, 1 + 16 * ((which - 1) * 6 + tank * 2 + k), 0, 14, 240, kRope[tank * 2 + k], 0, alpha);
}
}

bool Play::init(Below* q, Wall* w) {
    below = q; wall = w;
    return tank.init() && gear.init() && gfx::load(frame, "romfs:/frame.t3x") && below->omen.init();
}

void Play::start(u32 seed, Mode m) {
    leave();
    mode = m;
    if (m != LESSON) game.start(m == ENDLESS ? club::ENDLESS : m == TIMED ? club::TIMED : club::REPAIR);
    b.start(seed, false, test::value("level", 1));
    took = 0; prompt = 0; deep = b.level; below->omen.clear();
    tank.tip = 0;
    tank.behind(m == LESSON ? 0 : save.locker.worn(locker::VIEWS));
    fighting = mode == REPAIR;
    if (mode == ENDLESS) Fight::load();
    due = std::max(5, (b.level + 4) / 5 * 5);
    turns.start(seed); coming = test::value("meet", 0) ? test::value("meet", 0) - 1 : turns.next();
    if (fighting) { foe.start((BossKind)which, seed); foe.prepare(b); }
    else if (m == ENDLESS) b.base = START, b.ramp = SWIM;
    else b.ramp = 62;                                         // a long swim gets faster gently; three minutes do not have the time
#ifdef SELFTEST
    if (const int k = test::value("gift", 0)) b.next[0].toy = (u8)k;     // the first piece carries one
    if (const int n = test::value("layers", 0)) for (int x = 0; x < W; x++) for (int y = H - n; y < H; y++) b.put(x, y, (u8)(1 + ((H - 1 - y) / 16 + (x < 8 ? 2 : 0)) % 4));      // from wall to wall, not quite joined
    if (test::value("bare", 0)) for (int x = 0; x < W; x++) for (int y = H - 40; y < H; y++) b.put(x, y, y == H - 40 && x > 8 ? 2 + x / 40 : 1);       // about to be emptied to the last grain
    b.score = test::value("score", 0);
    b.grains = test::value("gone", 0);                                 // this much has already been drained
    if (const int k = m == LESSON ? 0 : test::value("toy", 0)) {       // 1-3: two lie in a heap; 4: a net and a plug about to be won together; 11-13: one alone
        const int low = k > 3 ? 20 : 0;
        for (int x = 0; x < W; x++) for (int y = H - 64 - x / 6 % 5; y < H; y++) b.put(x, y, y >= H - low ? 1 : 1 + (x / 12 + y / 12) % 4);
        if (k > 10) b.addToy(k - 10, 1, 34, H - 7);
        else { b.addToy(k > 3 ? NET : k, 1, 30, H - (low ? 7 : 75)); b.addToy(PLUG, low ? 1 : 3, 80, H - (low ? 7 : 75)); }
    }
#endif
    sample.forget(); sample.clean(); tank.sample = nullptr; told = false;
    tank.reset();
    tank.nextAt(314, 50, 37);
    tank.points(-30, 100);                                                   // the score plate
    below->pump.reset();
    below->needle = 0;
    tally.reset();
    below->sound(b.level, true);
    shownScore = dusk = joy = ended = 0;
    record = false;
    left = test::value("left", MINUTES);
    count = m == TIMED ? READY : m == ENDLESS ? 50 : 0;
    below->guest = nullptr;
    tank.among = nullptr;
    if (mode == REPAIR) {
        fight.start((BossKind)which, &tank, below, false);
        host();
    }
    clock = 0;
}

void Play::leave() { if (mode != LESSON) deepest(), bank(b), settle(); }               // before the board is wiped: what was drained counts, finished or not

void Play::host() {
    below->guest = &fight;
    tank.among = [this](const std::function<void(int, int, u16)>& dot) { fight.things(foe, dot); };
}
// Every fifth depth of an endless swim a boss turns up. It leaves at the next depth, or sooner if it is repaired.
void Play::meet() {
    met = b.level;
    due = (b.level / 5 + 1) * 5;
    which = coming;
    coming = turns.next();
    fighting = true;
    for (int i = 0; i < b.ntoys; i++) tank.carryOff(b.toys[i].kind, b.toys[i].color, b.toys[i].x, b.toys[i].y - RIM);      // it takes the toys with it
    for (int i = 0; i < 3; i++) if (b.next[i].toy) tank.carryOff(b.next[i].toy, b.next[i].color, 174, 38 + i * 37);
    if (b.held.toy) tank.carryOff(b.held.toy, b.held.color, -54, 38);
    foe.start((BossKind)which, b.ticks + 1);
    foe.visit = true;
    foe.prepare(b);
    b.guard(true);
    fight.start((BossKind)which, &tank, below, true);
    host();
}
void Play::part() {
    foe.release(b);
    b.guard(false);
    fighting = false;
    tank.among = nullptr;
    tank.upside = false;
    below->guest = nullptr;
    below->works.plumbing = true;
    tank.hush();
}

void Play::deepest() { if (mode == ENDLESS && b.ticks) save.deepest = std::max<s32>(save.deepest, b.level); }

void Play::end() {
    ended = 1;
    deepest();
    if (!fixed()) snd::play(mode == TIMED && !b.over ? SFX_WHISTLE : SFX_OVER);
    snd::song(SONG_NONE);
    if (fighting) { foe.upright(b); tank.upside = false; }
    if (mode == REPAIR) {
        if (fixed()) { record = !(save.fixed & 1 << which); save.fixed |= (u16)(1 << which); }
    } else {
        s32& best = save.best[mode == TIMED];
        if (const int k = test::value("best", 0)) best = k - 1;       // (only in the self-test)
        oldBest = best;
        record = b.score > best;
        if (record) best = b.score;
    }
    save.chain = std::max<s32>(save.chain, b.bestChain);
    save.biggest = std::max<s32>(save.biggest, b.biggest);
    game.ended = true; game.won = fixed();
    bank(b);
    settle();
    storeSave();
}

// The lessons play themselves: a board is set up, and the buttons are pressed by hand here.
u8 Play::teach() {
    const u32 t = b.ticks;
    if (lesson == 0) {                                                 // moving, turning, dropping
        static const struct { u16 at; u8 in; } script[] = {{40, IN_LEFT}, {60, IN_LEFT}, {80, IN_LEFT}, {110, IN_RIGHT}, {130, IN_RIGHT}, {150, IN_RIGHT}, {170, IN_RIGHT}, {205, IN_CW}, {235, IN_CW}, {265, IN_CCW}, {310, IN_SLAM}, {390, IN_HOLD}, {450, IN_SLAM}};
        if (t > 560) { start(3, LESSON); return 0; }
        for (auto& s : script) if (s.at == t) return s.in;
        return 0;
    }
    if (t == 1) {
        auto lay = [&](int x0, int x1, int y0, int y1, int c) { for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) b.put(x, y, (u8)(c | Board::shadeAt(x, y) << 3)); };
        lay(0, W, H - 24, H, 4);
        for (int x = 48; x < 60; x++) for (int y = H - 24; y < H; y++) b.put(x, y, 3 | 16);          // a different colour in the way below
        lay(0, 48, H - 48, H - 24, 1); lay(72, W, H - 48, H - 24, 1);
        if (lesson == 2) { lay(0, 48, H - 72, H - 48, 2); lay(72, W, H - 72, H - 48, 2); lay(48, 72, H - 84, H - 72, 2); }
        b.piece = {3, 1, 0};
        b.py = RIM + 24; b.px = 36;
    }
#ifdef SELFTEST
    if (test::value("roll", 0)) {                                      // toys on a slope, and a stream of sand on one that lies still
        if (t == 1) { for (int x = 0; x < W; x++) for (int y = H - 84 + x * 3 / 4; y < H; y++) b.put(x, y, 1 + (x / 12 + y / 12) % 4); b.addToy(PLUG, 1, 10, H - 100); b.addToy(DYE, 4, 104, H - 30); }
        if (t > 50 && t < 90) for (int x = 94; x < 112; x += 2) b.put(x, H - 90, 3);
        if (t == 110) return IN_SLAM;
        return 0;
    }
#endif
    if (t == 1 && lesson == 3) { b.addToy(test::value("toy", DYE), 1, 24, H - 36); }
    if (t == 70) return IN_SLAM;
    if (t > 420) start(3, LESSON);
    return 0;
}

void Play::update(u32 down, u32 held) {
    clock++;
    const float hour = mode == REPAIR ? (which < 2 ? 0 : which < 5 ? 1 : 2) : b.level < 4 ? 0 : b.level < 8 ? 1 : 2;
    dusk += std::clamp(hour - dusk, -.004f, .004f);                   // the light changes over four seconds
    Pump& pump = below->pump;
    Mii& mii = below->mii[0];
    touchPosition at;
    if (test::touch(at) && !below->finger(down & KEY_TOUCH, true, at.px, at.py) && down & KEY_TOUCH && fighting) fight.poke(at.px, at.py);
    if (count) {
        if (mode == TIMED && count % 50 == 20 && count > 20) { snd::play(SFX_COUNT); const int n = count / 50; const char d[2] = {(char)('0' + n), 0}; tank.say(d, W / 2, 92, n == 3 ? 3 : n == 2 ? 2 : 1, Tank::QUICK, 66, 60); }
        if (--count == 0 && mode == TIMED) { snd::play(SFX_GO); tank.say("GO!", W / 2, 92, 4, Tank::QUICK, 40, 74); }
        if (count == 0) snd::song(SONG_DAY);
    } else if (fighting && !fight.ready()) {                    // it introduces itself first
        if (down & (KEY_A | KEY_B | KEY_START | KEY_TOUCH)) fight.hurry();
        if (mode == REPAIR) snd::song(hour < 2 ? SONG_EVENING : SONG_NIGHT);
        fight.update(foe, b, false);
        if (fight.ready()) foe.begin();
    } else if (!ended) {
        if (mode != LESSON) score(b, mode == TIMED ? std::max(left, 0) : -1);
        if (mode != LESSON) snd::song(hour == 0 ? SONG_DAY : hour == 1 ? SONG_EVENING : SONG_NIGHT);
        u8 in = stick::steer(held);
        if (down & (KEY_A | KEY_X)) in |= IN_CW;
        if (down & (KEY_B | KEY_Y)) in |= IN_CCW;
        if (down & KEY_UP) in |= IN_SLAM;
        if (down & (KEY_L | KEY_R)) in |= IN_HOLD;
        if (test::bot() != botSkill) { botSkill = test::bot(); if (botSkill >= 0) bot.start(botSkill, 5); }
        if (mode == LESSON) in = teach();
        else if (botSkill >= 0) in = bot.think(b);
        if (fighting && tank.upside && botSkill < 0) in = (u8)((in & ~(IN_CW | IN_CCW)) | (in & IN_CW ? IN_CCW : 0) | (in & IN_CCW ? IN_CW : 0));      // it still turns the way the button says
        if (fighting && foe.phase == Boss::LAST && !b.pieceLive) {
            if (mode == REPAIR) prompt = std::min(1.f, prompt + .04f);         // in ENDLESS nobody has to fix anything: three hits and it gives up by itself
            if ((mode != REPAIR && foe.t > 80) || (prompt >= 1 && down & (KEY_A | KEY_TOUCH)) || (foe.t > 60 * 9)) { foe.finish(); fight.win(); }
            in = 0;
        } else prompt = std::max(0.f, prompt - .05f);
        if (fighting && foe.phase == Boss::BEATEN && !foe.going) in = 0;
        const bool had = b.pieceLive;
        const int lx = b.px + 18, lc = b.piece.color;
        b.tick(in);
        game.see(b);
        cue(b, false);
        if (mode == ENDLESS && !fighting) {
            if (b.base < START) b.base++;                               // back to the usual speed, bit by bit
            if (b.ramp < SWIM && b.ticks % 8 == 0) b.ramp++;
            if (b.level >= due && !b.over && !b.pieceLive && !b.clearT && !b.workT && !tank.working()) meet();
        } else if (fighting) {
#ifdef SELFTEST
            static int did = 0;                                       // straight to an attack, a hit or the end
            bool struck = false;
            if (const int k = test::value("foe", 0); k != did && fight.ready()) {
                did = k;
                if (test::value("plant", 0)) foe.dig = true;
                if (k % 10 == 7) foe.turnB = false;
                if (k % 10 == 7 && foe.kind == HOSE) foe.belly = 700, foe.blow = false;
                if (k % 10 == 1 && foe.kind == HOSE) foe.belly = 0;
                if (k % 10 == 1 || k % 10 == 7) foe.phase = Boss::AWAY, foe.t = 1, foe.len = 1;
                if (k % 10 == 2) {
                    struck = true; foe.hits++; foe.phase = Boss::HURT; foe.t = 0; foe.len = 120;
                    int open = 0;
                    for (int i = 0; i < NOZZLES; i++) if (foe.nozzle[i]) open = i, foe.nozzle[i] = 0;
                    foe.nozzle[open] = 3;
                }
                if (k % 10 == 5) foe.primed = true, foe.phase = Boss::AWAY, foe.t = 1, foe.len = 1;
                if (k % 10 == 6) foe.mark = 1;
                if (k % 10 == 3) foe.hits = 3, foe.phase = Boss::LAST, foe.t = 0;
            }
#endif
            const int hits = foe.hits;
            foe.tick(b);
            game.hits += std::max(0, foe.hits - hits);
#ifdef SELFTEST
            foe.hit |= struck;
#endif
            if (mode == ENDLESS) b.wait(foe.stays(b));                  // who is at it may finish the job: until then the next depth is only just not reached
            tank.upside = foe.upside;
            if (foe.phase < Boss::LAST) took++;
            if (mode == ENDLESS && b.level > met && foe.phase < Boss::LAST && !b.over) {      // you got past it
                foe.dismiss();
                b.guard(false);
                below->aside = false;
                snd::play(SFX_YES);
            }
            fight.update(foe, b, (b.over && foe.phase < Boss::LAST) || foe.going);
            if (mode == ENDLESS && foe.phase == Boss::BEATEN && !b.over) {
                if (!foe.going && !paid) {                            // repaired: that is worth something, too
                    paid = true; game.fixed |= 1 << which;
                    b.score += 5000;
                    if (!(save.fixed & 1 << which)) { save.fixed |= (u16)(1 << which); storeSave(); }
                }
                if (!foe.going && fight.done()) below->aside = false;
                if (foe.settled(b) && (foe.going ? fight.gone() : fight.done())) part();
            } else paid = false;
        }
        tank.tick(b);
        sample.see(b);
#ifdef SELFTEST
        if (const int k = b.ticks == 3 ? test::value("past", 0) : 0) sample.pretend(b, k);
        if (test::value("stop", 0) && !ended && !b.clearT) b.over = true;
#endif
        if (had && !b.pieceLive && lc) {                              // a landing shakes a little through the grate
            for (int i = 0; i < 26; i++) pump.drop(std::clamp(lx - 14 + std::rand() % 28, 0, W - 1), lc, .2f + (std::rand() % 30) / 16.f);
            mii.gaze(16, -14);
            glanced = 40;
        } else if (glanced && --glanced == 0) mii.gaze(0, 0);
        const bool deep = b.topRow() < RIM + 40;
        if (deep && b.ticks % 54 == 0) snd::play(SFX_NEAR);
        if (mode == TIMED) {
            left--;
            if (left > 0 && left <= 600 && left % 60 == 0) snd::play(SFX_COUNT, .9f, left <= 180 ? 1.25f : 1);
        }
        // a clear that is running when the time is up still counts, and so does what a toy won by it does
        if (mode == REPAIR ? (b.over && foe.phase < Boss::LAST) || (fixed() && fight.done()) : b.over || (mode == TIMED && left <= 0 && !b.clearT && !b.workT)) { if (mode == LESSON) start(3, LESSON); else end(); }
        joy = b.clearT || tank.loose || pump.falling() > 60 ? joy + 1 : 0;
        mii.mood(joy > 45 ? Mii::CHEER : deep ? Mii::BRACE : joy ? Mii::LOOK : Mii::IDLE);
        if (fighting && !foe.going) mii.mood(joy > 45 ? Mii::CHEER : foe.phase == Boss::WARN || foe.phase == Boss::ACT ? Mii::BRACE : fight.unseen() ? Mii::BRACE : foe.phase >= Boss::HURT || fight.glad() ? Mii::CHEER : Mii::LOOK);
    } else {
        // the plug is pulled: the whole board sinks through the grate, and the empty tank shows how it went
        ended++;
        if (fighting) fight.update(foe, b, true);
        if (ended == 20) { b.pieceLive = false; if (!b.over) b.over = true; }
        if (ended > 50 && ended < 170) {
            const int rows = 1 + (ended - 50) / 24;
            for (int i = 0; i < 46; i++) {
                const int x = std::rand() % W, y = H - 1 - std::rand() % rows;
                if (const u8 c = colorOf(b.cell(x, y)); c && c < 6) pump.drop(x, c, .8f + (std::rand() % 40) / 16.f);
            }
            b.drain(rows);
            for (int i = 0; i < foe.nthings && fighting; i++) foe.things[i].y = (s16)(foe.things[i].y + rows);
        }
        if (ended == 1 + 1 && !fixed()) tank.hush();
        const bool best = record && b.score && mode != REPAIR;
        if (ended == 172) results();
        if (ended == 172 && !fixed() && !best) tank.say(mode == TIMED ? "TIME!" : "FULL!", W / 2, 30, 2, Tank::STAY, 22, 9999), snd::play(SFX_YES);
        if (best && !told && sample.beaten()) told = true, tank.say("RECORD!", W / 2, 30, 5, Tank::STAY, 22, 9999), snd::play(SFX_BEST), mii.hop(2.2f);      // the moment the sand lifts the rope
        sample.update();
        mii.mood(fixed() ? Mii::CHEER : ended < 172 || (best && !told) ? Mii::LOOK : best ? Mii::CHEER : Mii::SMUG);
    }
    tank.grate.weigh(b);
    tank.move(&pump);
    if (const int k = tank.emptied(); k > 20) {                          // it looks up into the light, and then it knows
        if (k < 190) { mii.watch(14, -20); mii.mood(k < 74 ? Mii::LOOK : Mii::CHEER); }
        if (k == 74) mii.hop(2.2f);
    }
    below->sun = tank.sun();
    snd::pour((tank.loose + pump.falling() + sample.falling() / 2) / 1400.f);
    deep = b.level + (b.depth() % 3600) / 3600.f;
    tank.tip = fighting ? fight.gravity() : 0;
    tank.busy = fighting;
    tally.update(foe, fighting && !foe.going && !b.over && (fight.ready() || foe.hits), mode == ENDLESS, b.level, b.brim ? .93f + .02f * std::sin(clock * .12f) : (b.depth() % 3600) / 3600.f);
    {
        const bool here = fighting && mode == ENDLESS && !foe.going, near_ = mode == ENDLESS && !fighting && b.level >= due - 1;
        const int who = b.over || ended || !(here || near_) ? -1 : here ? which : coming;
        below->omen.update(who, who < 0 ? 0 : here ? met : due, here || b.level >= due ? 1 : .56f + .40f * (b.depth() % 3600) / 3600.f, here);
    }
    below->needle += ((b.depth() % 3600) / 3600.f - below->needle) * .12f;
    below->sound(b.level + (b.depth() % 3600) / 3600.f);
    below->update(tank.loose || pump.falling());
    if (!tank.carrying()) shownScore += (b.score - shownScore) * .18f;         // counts up when the points arrive
    if (b.score - shownScore < 1) shownScore = b.score;
}

// The empty tank fills up once more with all that was drained. What the plates beside it say is not said again.
void Play::results() {
    char s[24];
    std::snprintf(s, sizeof s, "TIME %d:%02d", took / 3600, took / 60 % 60);
    if (mode == REPAIR) sample.pour(b.grains, std::max<int>(b.grains, 14000), 130, -1, b.biggest, b.bestChain, s);
    else sample.pour(b.score, std::max({(int)b.score, (int)oldBest, 1}), 142, oldBest, b.biggest, b.bestChain);
    tank.sample = &sample;
}

void Play::drawBottom() {
    below->draw();
    if (prompt <= 0) return;
    const float u = prompt * prompt * (3 - 2 * prompt);
    gfx::shake(30 * (1 - u));                                         // the water comes up with what to press in it
    bar(fight.move(), nullptr, 0, 1 - fight.flooded());      // where a fight has flooded the room, the words float in that water
    gfx::shake(0);
}

void Play::drawTop(int eye, bool paused) {
    tank.paint(b);
    wall->draw(dusk, clock);
    gfx::near(0);
    gfx::shake(tank.jolt);                                                  // tank, plates, numbers and pieces move as one
    gfx::picture(frame);
    ropes::draw(0, save.locker.worn(locker::LINES), 1 - tally.dull());
    tally.ropes(frame);
    tank.back(b, TX, TY, deep, eye, true);
    Shaft::close();
    tank.draw(b, TX, TY);
    tank.through(TX, 232);
    gfx::near(1);
    drawPiece(b.held, 86, 50, .76f);
    for (int i = 0; i < 3; i++) drawPiece(tank.coming(b, i), 314, 50 + i * 37, i ? .58f : .78f);
    char s[24];
    gfx::rect(281, 73, 66, 67, 0x50281400);                    // only the next one is in the light
    constexpr u32 NAVY = 0xFF4A2E08;
    commas(s, (int)shownScore);
    // Every digit has a place of its own, and how long the score is decides the size, so nothing jumps while it counts.
    const bool big = b.score < 10000;
    static char last[8];
    static u8 hop[8];
    float need = 0;                                                         // a million and more: smaller, so that it stays on its plate
    for (const char* q = s; *q; q++) need += *q == ',' ? 3 : 9.5f;
    const float small = big ? 1 : std::min(1.f, 67 / need);
    float dx = small < 1 ? 120 : 119;
    for (int i = (int)std::strlen(s) - 1, k = 0; i >= 0; i--) {
        const char one[2] = {s[i], 0};
        if (s[i] == ',') { dx -= big ? 4 : 3 * small; if (!big) gfx::text(FONT_NUMBER, one, dx, 104 + 6 * (1 - small), NAVY, 0, small); continue; }
        const float cell = big ? 15 : 9.5f * small;
        if (k < 8) { if (last[k] != s[i]) { last[k] = s[i]; if (!hop[k]) hop[k] = 7; } if (hop[k] && !eye) hop[k]--; }
        dx -= cell;
        gfx::text(big ? FONT_HEAD : FONT_NUMBER, one, std::floor(dx + (cell - gfx::width(big ? FONT_HEAD : FONT_NUMBER, one, small)) / 2 + .5f), (big ? 99 : 104 + 6 * (1 - small)) - (k < 8 ? hop[k] / 3 : 0), NAVY, 0, small);
        k++;
    }
    char* n = s;
    if (mode == TIMED) {
        const int sec = std::max(0, (left + 59) / 60);
        std::snprintf(s, sizeof s, "%d:%02d", sec / 60, sec % 60);
        gfx::text(FONT_SMALL, "TIME", 86, 136, gfx::WHITE, .5f);
        const bool late = left <= 600 && !ended;
        if (late) gfx::rect(49, 147, 74, 26, 0xFF1FC6FF);
        gfx::text(FONT_HEAD, n, 86, 150 - (late ? 5 * std::fabs(std::sin((left % 60) / 60.f * (float)M_PI)) * (left % 60 > 40) : 0), NAVY, .5f);
    } else if (mode == REPAIR) {
        const int hop = std::max(0, tally.news() - 100);
        std::snprintf(s, sizeof s, "%d/3", foe.hits);
        gfx::text(FONT_SMALL, "REPAIRED", 86, 136, gfx::WHITE, .5f);
        if (hop) gfx::rect(49, 147, 74, 26, 0x1FC6FF | (u32)(hop * 8) << 24);
        gfx::text(FONT_HEAD, n, 86, 150 - 5 * std::fabs(std::sin(hop / 30.f * 2 * (float)M_PI)), NAVY, .5f);
    } else {
        // the depth plate drops and swings back when it changes
        static int shown = 1, turn = 0;
        if (shown != b.level) { if (b.level > shown) turn = 40; shown = b.level; }
        if (turn && !eye) turn--;                                         // once a frame, however many eyes look
        const float u = turn / 40.f, k = turn ? std::fabs(std::cos(u * u * (float)M_PI * 2.5f)) : 1;
        const Omen& o = below->omen;                                      // a skull while somebody is here
        const float room = 1 - std::clamp(o.board * 3, 0.f, 1.f);
        std::snprintf(s, sizeof s, "%d", turn > 32 ? b.level - 1 : b.level);
        gfx::text(FONT_SMALL, "DEPTH", 86, 136, gfx::WHITE, .5f);
        if (turn) gfx::rect(49, 147, 74, 26, 0x00FFFFFF | (u32)(200 * u) << 24);
        if (room > .02f) gfx::text(FONT_HEAD, n, 86, 161 - 11 * std::max(.15f, k * room), NAVY, .5f, std::max(.15f, k * room));
        o.skull(74, 149);
    }
    commas(s, b.grains);
    { const float k = std::min(1.f, 66 / gfx::width(FONT_NUMBER, s)); gfx::text(FONT_NUMBER, s, 347, 171 + 6 * (1 - k), NAVY, 1, k); }
    gfx::shake(0);
    wall->flags(clock, fighting ? fight.gravity() : 0);                                                     // strung between the walls: a slam does not shake them
    gfx::shake(tank.jolt);
    gfx::near(2);
    if (fighting) {
        gfx::shake(0);
        fight.top(eye);
        gfx::shake(tank.jolt);
        tank.pieceOver(b, TX, TY);
        fight.frosting();
    }
    gfx::near(1);
    tally.draw(TY);
    gfx::near(2);
    sample.draw(TX, TY);
    gfx::shake(0);
    if (tank.working()) {
        Pail::screen(eye);
        tank.tools(gear, TX, TY);
        scene::end();
        gfx::over();
    }
    static float dim = 0;                                                   // it is still, and a little darker: the game waits
    if (!eye) dim += ((paused ? 1.f : 0.f) - dim) * .18f;
    if (dim > .02f) { gfx::over(); gfx::near(0); gfx::rect(0, 0, 400, 240, 0x2A1804 | (u32)(dim * 0x70) << 24); }
}
