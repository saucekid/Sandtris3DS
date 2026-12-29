#include "play.h"
#include "ropes.h"
#include "audio.h"
#include "lanes.h"
#include "save.h"
#include "clubhouse.h"
#include "selftest.h"
#include "stick.h"
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace sand;
namespace {
constexpr int START = 216, SWIM = 17;            // how fast ENDLESS begins, in 1/256 grain a tick (4.3 s across the tank, 3.6 elsewhere), and how much faster each depth is
constexpr int TX = 140, TY = 12;                   // the tank's place on the top screen
constexpr int READY = 170, MINUTES = club::MINUTES * 60 * 60;
void commas(char* out, int v) {
    char d[16];
    int n = std::snprintf(d, sizeof d, "%d", v), o = 0;
    for (int i = 0; i < n; i++) { if (i && (n - i) % 3 == 0) out[o++] = ','; out[o++] = d[i]; }
    out[o] = 0;
}
}

// The toys, for as long as they are at work. The plug and the net have a sound as long as what they do; over it, every stretch of
// the tank where the net has caught something is a note further up, on the side where it is, as loud as the catch.
static u32 busy = 0;                               // until when one of them has the floor, in ticks
static void toys(const Board& b) {
    static const float scale[10] = {1, 1.125f, 1.25f, 1.5f, 1.6667f, 2, 2.25f, 2.5f, 3, 3.3333f};
    static int lay = 0, work = 0, left = 0, step = 0; static s32 had = 0; static u32 at = 0;
    if (b.ticks < at || b.ticks < 2) lay = b.ntoys, work = left = 0, busy = 0;
    else if (b.ticks == at) return;
    at = b.ticks;
    if (b.ntoys > lay) snd::play(SFX_BOB, 1, b.toys[b.ntoys - 1].kind == PLUG ? .9f : b.toys[b.ntoys - 1].kind == NET ? 1 : 1.12f, (b.toys[b.ntoys - 1].x - W / 2) / 160.f);
    lay = b.ntoys;
    if (b.workT && (b.work != work || b.workT > left)) {
        snd::play(b.work == PLUG ? SFX_PLUG : SFX_NET);
        snd::duck(b.work == PLUG ? 110 : 70);
        busy = b.ticks + (b.work == PLUG ? 104 : 92);
        step = 0; had = b.work == NET ? b.by[b.workColor] : 0;
    }
    if (b.work == NET && b.workT < SWEEP && b.workT % 4 == 0) {
        const int got = b.by[b.workColor] - had, x = (SWEEP - b.workT) * W / SWEEP;
        had = b.by[b.workColor];
        if (got > 0) snd::play(SFX_BEAD, std::min(1.f, .42f + got / 260.f), scale[std::min(step++, 9)], (x - W / 2) / 90.f);
    }
    work = b.workT ? b.work : 0; left = b.workT;
}

void cue(const Board& b, bool rival) {
    static const float up[7] = {1, 1.125f, 1.25f, 1.5f, 1.6667f, 2, 2.25f};       // the same five notes as the music
    if (!rival) toys(b);
    auto has = [&](Ev e) { for (int i = 0; i < b.nevents; i++) if (b.events[i].type == e) return true; return false; };
    const bool clears = has(Ev::Clear), bare = has(Ev::Bare), won = has(Ev::ToyWon);     // what comes in one moment is heard one after the other
    int prizes = 0;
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
        case Ev::Slam: snd::play(SFX_SLAM, clears ? .75f : 1, 1, side); break;
        case Ev::Hold: snd::play(SFX_HOLD); break;
        case Ev::Clear: snd::play(SFX_CLEAR, 1, up[std::min<int>(e.b - 1, 6)]); snd::duck(34); busy = std::max(busy, b.ticks + 28); break;
        case Ev::LevelUp: snd::later(SFX_DEEPER, std::max<int>(bare ? 78 : won ? 40 : 1, busy > b.ticks ? busy - b.ticks : 0), bare ? .6f : .9f); snd::duck(bare ? 150 : 70); break;
        case Ev::PourStart: snd::play(SFX_SPLAT, 1, 1, side); break;
        case Ev::PourBlocked: snd::play(SFX_BLOCK, .9f, 1, side); break;
        case Ev::ToyWon: snd::later(SFX_TOY, 1 + 9 * prizes, bare ? .7f : 1, prizes ? 1.125f : 1, side); prizes++; if (e.a == DYE) snd::play(SFX_DYE); break;
        case Ev::Bare: snd::play(SFX_BARE); snd::duck(150); break;
        case Ev::Dry: snd::play(SFX_DRY, .8f); break;
        default: break;
        }
    }
}

void score(const Board& b, int left, float pace) {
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
    snd::mood(beat, 1 - .6f * heat * heat, joy * (1 - .5f * heat), heat, (1 + .06f * heat * heat) * pace);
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
    if (which < 1 || which > 10 || alpha <= 0) return;
    for (int k = 0; k < 2; k++) gfx::patch(pic, 1 + 16 * ((which - 1) * 6 + tank * 2 + k), 0, 14, 240, kRope[tank * 2 + k], 0, alpha);
}
}

bool Play::init(Below* q, Wall* w) {
    below = q; wall = w;
    again_.init();                                                    // without room for it there is no replay, that is all
    return tank.init() && gear.init() && gfx::load(frame, "romfs:/frame.t3x") && below->omen.init();
}

void Play::start(u32 seed, Mode m) {
    leave();
    tank.sunk = 0;                                            // (the puzzles may have been left while one heap made way for another)
    mode = m;
    if (m != LESSON && m != FIRST && m != PUZZLE) game.start(m == ENDLESS ? club::ENDLESS : m == TIMED ? club::TIMED : club::REPAIR);
    b.gives = 1; verdict = 0;                                 // (a puzzle has no toys)
    b.start(seed, false, test::value("level", 1));
    took = 0; prompt = 0; fast = false; deep = b.level; below->omen.clear();
    tank.tip = 0;
    tank.behind(m == LESSON || m == FIRST ? 0 : save.locker.worn(locker::VIEWS));
    fighting = mode == REPAIR;
    if (mode == ENDLESS) Fight::load();
    due = std::max(5, (b.level + 4) / 5 * 5);
    turns.start(seed); coming = test::value("meet", 0) ? test::value("meet", 0) - 1 : turns.next();
    if (fighting) { foe.start((BossKind)which, seed); foe.prepare(b); }
    else if (m == ENDLESS) b.base = START, b.ramp = SWIM;
    else if (m == PUZZLE) openPuzzles();
    else b.ramp = 62;                                         // a long swim gets faster gently; three minutes do not have the time
#ifdef SELFTEST
    if (fighting) foe.hits = test::value("struck", 0);                   // it has been hit so often already
    if (const int k = test::value("gift", 0)) b.next[0].toy = (u8)k;     // the first piece carries one
    if (const int n = test::value("layers", 0)) for (int x = 0; x < W; x++) for (int y = H - n; y < H; y++) b.put(x, y, (u8)(1 + ((H - 1 - y) / 16 + (x < 8 ? 2 : 0)) % 4));      // from wall to wall, not quite joined
    if (const int k = test::value("game", 0)) if (FILE* f = std::fopen("sdmc:/sandtris/boards.bin", "rb")) {      // the sand of a real game, out of a file
        std::vector<u8> q(W * H);
        std::fseek(f, (k - 1) * W * H, SEEK_SET);
        if (std::fread(q.data(), 1, q.size(), f) == q.size()) for (int i = 0; i < W * H; i++) if (q[i]) b.put(i % W, i / W, q[i]);
        std::fclose(f);
    }
    if (const int k = test::value("hill", 0)) for (int x = 0; x < W; x++) {      // uneven ground: 1 low, 2 a slope, 3 a peak beside a valley, 4 high
        const int n = k == 1 ? 46 : k == 2 ? 30 + x * 9 / 10 : k == 3 ? std::max(44, 150 - std::abs(x - 46) * 3 / 2) : 178 - x / 6;
        for (int y = H - n; y < H; y++) b.put(x, y, (u8)((1 + ((H - 1 - y) / 16 + (x < 8 ? 2 : 0)) % 4) | Board::shadeAt(x, y) << 3));
    }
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
    if (again_.on()) again_.end(tank, below->pump);
    below->mii[0].holding = Mii::NOTHING; below->turned = below->beside = below->works.slid = 0; below->byHand = false;
    again_.begin(b);
    sample.forget(); sample.clean(); tank.sample = nullptr; told = false;
    tank.reset();
    tank.nextAt(314, 50, 37);
    tank.points(-30, 100);                                                   // the score plate
    below->pump.reset();
    below->needle = b.depth() / 3600.f;
    tally.reset();
    below->sound(b.level, true);
    shownScore = dusk = joy = ended = 0; takings.clear(); sorted = false;
    record = false;
    left = test::value("left", MINUTES);
    count = m == TIMED ? READY : m == ENDLESS ? 50 : 0;
    below->guest = nullptr;
    tank.among = nullptr;
    if (mode == REPAIR) {
        fight.start((BossKind)which, &tank, below, false);
        host();
    }
    if (m == FIRST) { swim.start(b, test::value("swim", 0), test::value("swim", 0) == 0); lit = swim.at; strikes = 999; dusk = 2 - lit * .48f; for (float& l : lamps) l = 0; below->mii[0].mood(Mii::IDLE); }
    coach.reset(); coach.stick = false; aired = 0; freeze = false;
    if (m == FIRST) below->clear();                              // nothing leaves the room while you are looking for what to do
    below->aside = m == FIRST || m == LESSON || m == PUZZLE;                     // the clock and the scale make room for the button
    clock = 0;
}

void Play::leave() { if (mode != LESSON && mode != FIRST && mode != PUZZLE) deepest(), bank(b), settle(); }               // before the board is wiped: what was drained counts, finished or not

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
    foe.visit = true; foe.usual = START + (b.level - 1) * SWIM;
    foe.prepare(b);
    b.guard(true);
    fight.start((BossKind)which, &tank, below, true);
    host();
}
void Play::part() {
    foe.release(b);
    if (mode == ENDLESS) {                                               // on from the speed it had, and bit by bit back to the usual one
        const int v = foe.pace();
        b.base = std::min(v, START); b.ramp = std::clamp((v - START) / std::max(1, b.level - 1), 0, SWIM);
    }
    b.guard(false);
    fighting = false;
    tank.among = nullptr;
    tank.upside = false;
    below->guest = nullptr;
    below->works.plumbing = true;
    tank.hush();
}

void Play::deepest() { if (mode == ENDLESS && b.ticks) save.deepest = std::max<s32>(save.deepest, b.level); }

// From the results: they make room, and somebody goes to the valve.
void Play::replay() {
    if (!canReplay()) return;
    sample.leave(true);
    again_.start(tank, below->pump);
}
void Play::rewind(u32 down, u32 held) {
    Mii& mii = below->mii[0];
    sample.update();
    for (int i = 0; i < 5 && takings.on() && !takings.full(); i++) takings.update(below->pump);      // no time to lose
    if (!takings.on()) sorted = true;
    const bool away = again_.over();
    if (takings.full()) takings.up += ((away ? 0.f : 1.02f) - takings.up) * .09f;
    float lean = held & KEY_DRIGHT ? 1.f : held & KEY_DLEFT ? -1.f : 0;
    if (circlePosition p; !lean) { hidCircleRead(&p); if (std::abs(p.dx) > 40) lean = std::clamp(p.dx / 140.f, -1.f, 1.f); }
    touchPosition at{}; const bool held_ = test::touch(at);
    again_.touch(down & KEY_TOUCH, held_, at.px, at.py);
    again_.update(down, lean, tank, below->pump, takings.full() && !sample.showing() && below->pump.clear() && !below->pump.falling());
    if (again_.shows()) tank.sample = nullptr;
    mii.holding = again_.leaving() || again_.cheers() ? Mii::NOTHING : Mii::TURN; below->turned = again_.wheel; below->byHand = true; below->nearer(!again_.leaving());
    // Over to the edge of the block, a small hop, and back again after. It watches its hands while it winds, and the tank when that runs.
    const float there = again_.leaving() || again_.cheers() ? 0 : 1;
    if ((there > .5f) == (below->beside < .02f || (there < .5f && below->beside > .98f))) mii.hop(1.1f);
    below->beside += std::clamp(there - below->beside, -.07f, .07f);
    const float round = 40 * below->beside;                             // (its body is turned to the wheel by then)
    if (again_.cheers() || again_.dragged() || again_.pace() > .02f || !again_.shows()) mii.gaze(8 + round, -16); else mii.gaze(-6, 12);
    if (down & (KEY_L | KEY_R)) again_.pick(down & KEY_L);
    mii.mood(again_.cheers() ? Mii::CHEER : Mii::LOOK);                 // that was the big one
    if (!again_.over()) return;
    again_.end(tank, below->pump);
    mii.holding = Mii::NOTHING; mii.gaze(0, 0); below->byHand = false; below->works.slid = 0; below->pump.bounds(113, 306);
    ended = 171; told = false;                                          // and it says once more how it went
}

void Play::end() {
    again_.stop();
    ended = 1;
    deepest();
    if (!fixed()) snd::play(mode == TIMED && !b.over ? SFX_WHISTLE : SFX_OVER);
    snd::song(SONG_NONE);
    if (fighting) { if (!fixed()) foe.lose(b); else foe.upright(b); tank.upside = false; }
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
    const int t = aired++;
    if (lesson == 0) {                                                 // moving, turning, dropping
        static const struct { int at; u8 in; } script[] = {{40, IN_LEFT}, {60, IN_LEFT}, {80, IN_LEFT}, {110, IN_RIGHT}, {130, IN_RIGHT}, {150, IN_RIGHT}, {170, IN_RIGHT}, {205, IN_CW}, {235, IN_CW}, {265, IN_CCW}, {310, IN_SLAM}, {390, IN_HOLD}, {450, IN_SLAM}};
        if (t > airs()) { round++; start(3, LESSON); return 0; }
        u8 now = 0, soon = 0;
        for (auto& s : script) { if (s.at == t) now = s.in; if (s.at >= t && s.at < t + 26 && !soon) soon = s.in; }
        coach.show(soon ? soon : coach.shown(), now);
        return now;
    }
    if (lesson == 2) {                                                 // a moment of a real game, with the buttons that were pressed in it
        static u8 file[16384]; static sand::shows::Moment real;
        if (!real.m) if (FILE* f = std::fopen("romfs:/chain.bin", "rb")) { const size_t n = std::fread(file, 1, sizeof file, f); std::fclose(f); real.open(file, n); }
        constexpr int LOOK = 50;                                       // first there is time to see what lies there
        if (t == 0 && (!real.m || !b.load(real.snap, real.n))) { real.m = 0; b.start(3, false); b.tick(0); sand::shows::gap(b, false); }
        if (t == 0) deep = b.level, shownScore = b.score;
        if (t > airs()) { round++; start(3, LESSON); return 0; }
        freeze = t < LOOK;
        if (!real.m) { coach.show(t < 100 ? IN_SLAM : 0, t == 70 ? IN_SLAM : 0); return t == 70 ? IN_SLAM : 0; }
        const u8 now = real.at(t - LOOK), key = now & (IN_LEFT | IN_RIGHT);
        u8 soon = 0;
        for (int k = t; k < t + 22 && !soon; k++) soon = real.at(k - LOOK);
        coach.show(b.clears && t > LOOK + 70 ? 0 : soon ? soon & (IN_LEFT | IN_RIGHT) ? soon & (IN_LEFT | IN_RIGHT) : soon : coach.shown(), key ? key : now);
        return now;
    }
    if (t == 1) { if (lesson == 3) sand::shows::toy(b, PLUG + round % 3); else sand::shows::gap(b, false); }      // plug, net and dye take turns
#ifdef SELFTEST
    if (test::value("roll", 0)) {                                      // toys on a slope, and a stream of sand on one that lies still
        if (t == 1) { for (int x = 0; x < W; x++) for (int y = H - 84 + x * 3 / 4; y < H; y++) b.put(x, y, 1 + (x / 12 + y / 12) % 4); b.addToy(PLUG, 1, 10, H - 100); b.addToy(DYE, 4, 104, H - 30); }
        if (t > 50 && t < 90) for (int x = 94; x < 112; x += 2) b.put(x, H - 90, 3);
        if (t == 110) return IN_SLAM;
        return 0;
    }
#endif
    coach.show(t < 100 ? IN_SLAM : 0, t == 70 ? IN_SLAM : 0);
    if (t == 70) return IN_SLAM;
    if (t > airs()) { round++; start(3, LESSON); }
    return 0;
}
float Play::veil(int t, int length) { return std::max(0.f, std::max(1 - t / 16.f, 1 - (length - t) / 16.f)); }

// The first swim. The pool is shut and dark; each lesson wakes a part of it, and one more voice of the music.
void Play::wake(u8 in) {
    if (swim.stage == Lessons::ASK && swim.t == 1) snd::play(SFX_JOIN, .5f);
    if (swim.no == 20) snd::play(SFX_KNOCK, .6f), tank.bump(.5f);
    if (swim.stage == Lessons::DONE && swim.t == 60 && lit == Lessons::COUNT) below->mii[0].hop(1.8f);
    coach.stick = swim.at == Lessons::HILL;                            // it has to be the very middle: that is what the Circle Pad is good at
    coach.show(swim.stage == Lessons::ASK ? swim.wants(b) : 0, in, true);
    if (swim.stage == Lessons::DONE && swim.t == 1) {
        lit = swim.at + 1; strikes = 0;
        snd::play(SFX_LATCH); below->mii[0].hop(1.4f);
        if (lit == Lessons::COUNT && !tank.emptied()) b.nevents = 1, b.events[0] = {Ev::Bare, 0, 0, 0, 0}, cue(b, false), tank.tick(b);
    }
    if (swim.stage == Lessons::DONE && swim.t > 70 && swim.at < Lessons::COUNT - 1) swim.start(b, swim.at + 1);
    static constexpr float ON[Lessons::COUNT + 1][3] = {{0, 0, 0}, {.10f, 1, 0}, {.40f, 1, 0}, {.75f, 1, 0}, {1, 1, .45f}, {1, 1, 1}};
    static constexpr float SOUND[Lessons::COUNT + 1][3] = {{0, .4f, 0}, {0, 1, 0}, {.28f, 1, 0}, {.55f, 1, 0}, {1, 1, .35f}, {1, 1, 1}};
    strikes++;
    for (int i = 0; i < 3; i++) {
        const float to = ON[lit][i];
        const bool gap = strikes < 34 && to - (lit ? ON[lit - 1][i] : 0) > .2f && ((strikes > 5 && strikes < 11) || (strikes > 16 && strikes < 26));      // a tube tries twice before it burns
        lamps[i] += ((gap ? to * .25f : to) - lamps[i]) * (gap ? .5f : .22f);
    }
    snd::mood(SOUND[lit][0], SOUND[lit][1], SOUND[lit][2], 0);
}
void Play::dark() const {
    const float all = .62f * (1 - lamps[2]), side = std::clamp(all + .30f * (1 - lamps[0]), 0.f, 1.f);
    constexpr u32 NIGHT = 0x1E1206;                                    // BGR
    auto a = [](float v) { return NIGHT | (u32)(std::clamp(v, 0.f, 1.f) * 255) << 24; };
    gfx::over(); gfx::near(0);
    constexpr float L = TX - 6, R = TX + W + 6;
    gfx::rect(0, 0, L - 12, 240, a(side)); gfx::rect(R + 12, 0, 400 - R - 12, 240, a(side));
    for (int i = 0; i < 6; i++) { const float v = side * (1 - (i + .5f) / 7); gfx::rect(L - 12 + i * 3, 0, 3, 240, a(v)); gfx::rect(R + 9 - i * 3, 0, 3, 240, a(v)); }      // the tank has a light of its own
}
// While it rains: grains jump where the curtain meets what lies there already, and it can be heard. On the hill a slam throws sand down both sides.
void Play::splash() {
    if (swim.stage == Lessons::RAIN) {
        int hits = 0;
        for (int k = 0; k < 14; k++) {
            const int x = (clock * 37 + k * 71) % W;
            int y = H - 1; while (y > RIM + 8 && b.cell(x, y)) y--;
            int up = y; while (up > y - 7 && !b.cell(x, up)) up--;
            if (up <= y - 7) continue;                                 // nothing on its way down here
            hits++;
            if (k % 3 == 0) tank.spray(x, y - RIM, b.cell(x, up) & COLOR, 1, .5f);
        }
        pouring += (std::min(1.f, hits / 5.f) - pouring) * .15f;
        if (pouring > .05f) { snd::pour(.75f * pouring); if (clock % 3 == 0) tank.bump(.10f * pouring); }
        return;
    }
    pouring = 0;
    for (int i = 0; i < b.nevents; i++) if (swim.at == Lessons::HILL && (b.events[i].type == Ev::Slam || b.events[i].type == Ev::Land)) tank.spray(b.events[i].x, b.events[i].y - RIM - 6, b.events[i].a, 40, 1.6f), tank.bump(.8f);
}
// Where the piece belongs: its outline, drawn in short strokes that walk round it, and full of light once you are over it.
void Play::place() const {
    if (swim.stage != Lessons::ASK || !b.pieceLive) return;
    const u8 want = swim.wants(b);
    const float in = std::min(1.f, swim.t / 14.f), beat = .5f + .5f * std::sin(clock * .13f);
    gfx::near(0);
    if (want == IN_HOLD) {                                             // the two shelves instead
        for (float x : {49.f, 280.f}) if (x < 100 || swim.at == Lessons::HOLD) for (int k = 0; k < 2; k++) { const float beat = .5f + .5f * std::sin(clock * .10f - (x < 100 ? 0 : 1.8f)), w = x < 100 ? 73 : 67, y = 34, h = x < 100 ? 38 : 37; gfx::rect(x + k * w, y, 2, h, gfx::WHITE & 0xFFFFFF | (u32)((90 + 150 * beat) * in) << 24); gfx::rect(x, y + k * (h - 2), w + 2, 2, gfx::WHITE & 0xFFFFFF | (u32)((90 + 150 * beat) * in) << 24); }
        return;
    }
    const Piece p = swim.goal(b);
    const float x0 = TX + swim.goalX(b), y0 = TY + swim.goalY(b) - RIM;
    const bool there = want & (IN_SLAM | IN_DOWN);
    const u32 line = 0xF0FCFA | (u32)((there ? 255 : 200 + 55 * beat) * in) << 24, inside = (kInk[p.color] & 0xFFFFFF) | (u32)((there ? 90 + 90 * beat : 95) * in) << 24;
    auto has = [&](int r, int c) { return r >= 0 && r < 4 && c >= 0 && c < 4 && p.at(r, c); };
    if (swim.at == Lessons::HILL) {                                    // and where it goes from there: down on both sides, along the hill
        const int mid = swim.middle();
        auto ground = [&](int x) { int y = RIM; while (y < H && !b.cell(std::clamp(x, 0, W - 1), y)) y++; return y - RIM; };
        for (int side = -1; side <= 1; side += 2) for (int k = 0; k < 3; k++) {
            const float u = std::fmod(clock / 52.f + k / 3.f, 1.f), far = 13 + u * 30, a = std::sin(u * 3.14159f) * in * (there ? 1.f : .6f);
            const int x = mid + (int)(side * far), y = ground(x), y2 = ground(x - side * 5);
            const float q = TX + x, w = TY + y - 6, back = TY + y2 - 6, len = std::max(1.f, std::hypot(5.f, w - back)), dx = side * 5 / len, dy = (w - back) / len;
            gfx::tri(q + dx * 5, w + dy * 5, q - dx * 3 - dy * 5, w - dy * 3 + dx * 5, q - dx * 3 + dy * 5, w - dy * 3 - dx * 5, 0xF0FCFA | (u32)(std::clamp(a, 0.f, 1.f) * 255) << 24);
        }
    }
    const int walk = there ? 0 : clock / 6 % 6;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (has(r, c)) {
        const float x = x0 + c * CELL, y = y0 + r * CELL;
        gfx::rect(x, y, CELL, CELL, inside);
        for (int i = 0; i < CELL; i++) {
            if (!there && (i + walk) % 6 > 2) continue;
            if (!has(r - 1, c)) gfx::rect(x + i, y, 1, 1, line);
            if (!has(r + 1, c)) gfx::rect(x + CELL - 1 - i, y + CELL - 1, 1, 1, line);
            if (!has(r, c + 1)) gfx::rect(x + CELL - 1, y + i, 1, 1, line);
            if (!has(r, c - 1)) gfx::rect(x, y + CELL - 1 - i, 1, 1, line);
        }
    }
}

// It is beaten, and there is nothing to do but watch until the game goes on or the results are up.
bool Play::mending() const {
    if (!fighting || !fight.ready() || foe.phase != Boss::BEATEN || foe.going || b.over && !ended) return false;
    return mode == REPAIR ? ended <= 171 : !ended;
}
void Play::update(u32 down, u32 held) {
    if (!mending()) fast = false;
    else if (foe.t > 30 && down & (KEY_A | KEY_B | KEY_START | KEY_TOUCH)) fast = true, down = 0;      // as in its intro; not from a press that was still meant for the game
    step(down, held);
    for (int i = 0; i < 2 && fast && mending(); i++) step(0, held);
}
void Play::step(u32 down, u32 held) {
    clock++;
    const float hour = mode == FIRST ? 2 - .48f * lit - (lit == Lessons::COUNT ? 1 : 0) : mode == REPAIR ? (which < 2 ? 0 : which < 5 ? 1 : 2) : b.level < 4 ? 0 : b.level < 8 ? 1 : 2;
    dusk += std::clamp(hour - dusk, -.004f, .004f);                   // the light changes over four seconds
    Pump& pump = below->pump;
    Mii& mii = below->mii[0];
    if (mode == ENDLESS && !ended) mii.under(b.level);
    for (int i = 0; i < b.nevents; i++) if (b.events[i].type == Ev::Clear && b.orderN > 0) mii.lit(colorOf(b.cells()[b.order[0]]));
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
        if (mode != LESSON && mode != FIRST) score(b, mode == TIMED ? std::max(left, 0) : -1, fighting ? fight.pace() : 1);
        if (mode == FIRST) snd::song(SONG_DAY); else if (mode != LESSON) snd::song(hour == 0 ? SONG_DAY : hour == 1 ? SONG_EVENING : SONG_NIGHT);
        u8 in = stick::steer(held);
        in |= save.keys.play(save.keys.menu(down));                    // (what comes in is as the menus see it)
        if (test::bot() != botSkill) { botSkill = test::bot(); if (botSkill >= 0) bot.start(botSkill, 5); }
        freeze = false;
        if (mode == LESSON) in = teach();
#ifdef SELFTEST
        else if (mode == FIRST && botSkill >= 0 && swim.stage == Lessons::ASK && b.pieceLive) { const u8 w = swim.wants(b), raw = w & IN_DOWN || clock % 10 == 0 ? w : 0; in = swim.step(b, raw); wake(raw); }      // does what the button under it says
#endif
        else if (mode == FIRST) { const u8 raw = in; in = swim.step(b, in); wake(raw); }
        else if (mode == PUZZLE) in = puzzle(down, in);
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
        if (mode == FIRST && swim.stage == Lessons::RAIN) b.tick(in), tank.tick(b), in = swim.step(b, 0);      // it pours twice as fast as sand falls
        if (freeze) b.nevents = 0; else b.tick(in);
        if (mode == FIRST) splash();
        if (mode == FIRST && swim.at < Lessons::COUNT - 1) for (int i = 0; i < b.nevents; i++) if (b.events[i].type == Ev::Bare) b.events[i] = b.events[--b.nevents], i--;      // the sun is kept for the end
        if (mode != FIRST && mode != LESSON && mode != PUZZLE) game.see(b);
        cue(b, false);
        if (mode == ENDLESS && !fighting) {
            if (b.base < START) b.base++;                               // back to the usual speed, bit by bit
            if (b.ramp < SWIM && b.ticks % 8 == 0) b.ramp++;
            if (b.level >= due && !b.over && !b.pieceLive && !b.clearT && !b.workT && !tank.working()) meet();
        } else if (fighting) {
#ifdef SELFTEST
            static int did = 0;                                       // straight to an attack, a hit or the end
            bool struck = false, split = false;
            if (const int k = test::value("foe", 0); k != did && fight.ready()) {
                did = k;
                if (test::value("plant", 0)) foe.dig = true;
                if (k % 10 == 7) foe.turnB = false;
                if (k % 10 == 1 && foe.kind == CLOCK) foe.turnB = true;
                if (k % 10 == 4 && foe.kind == CLOCK) foe.knows = 2, foe.also = 0;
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
                if (k % 10 == 8) split = true;
                if (k % 10 == 9) {                                    // KEEP DRY: the lowest rows are painted sand, and they drain
                    foe.brew(b, k / 10 % 4 + 1);
                    if (foe.kind == TUBES) foe.phase = Boss::ACT, foe.t = 150, foe.len = 210;
                }
                if (k % 10 == 3) foe.hits = 3, foe.phase = Boss::LAST, foe.t = 0;
            }
#endif
            const int hits = foe.hits;
            foe.tick(b);
            game.hits += std::max(0, foe.hits - hits);
#ifdef SELFTEST
            foe.hit |= struck;
            if (split) foe.cracks = 1, foe.cracked = true, foe.brokeX = W / 2, foe.brokeY = foe.floe[0].y0 - RIM;
#endif
            if (mode == ENDLESS) b.wait(foe.stays(b));                  // who is at it may finish the job: until then the next depth is only just not reached
            tank.upside = foe.upside;
            if (foe.phase < Boss::LAST) took++;
            if (mode == ENDLESS && b.level > met && foe.phase < Boss::LAST && !b.over && !foe.turnsBack()) {      // you got past it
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
        if (replays()) again_.see(b, tank.upside);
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
        if (mode == PUZZLE) {}
        else if (mode == REPAIR ? (b.over && foe.phase < Boss::LAST) || (fixed() && fight.done()) : b.over || (mode == TIMED && left <= 0 && !b.clearT && !b.workT)) { if (mode == LESSON) round++, start(3, LESSON); else end(); }
        joy = fighting && foe.turnsBack() ? 0 : b.clearT || tank.loose || pump.falling() > 60 ? joy + 1 : 0;
        mii.mood(joy > 45 || (mode == PUZZLE && verdict > 24 && solved()) ? Mii::CHEER : deep || verdict > 24 ? Mii::BRACE : joy ? Mii::LOOK : Mii::IDLE);
        if (fighting && !foe.going) mii.mood(joy > 45 ? Mii::CHEER : foe.phase == Boss::WARN || foe.phase == Boss::ACT ? Mii::BRACE : fight.unseen() ? Mii::BRACE : foe.phase >= Boss::HURT || fight.glad() ? Mii::CHEER : Mii::LOOK);
    } else if (again_.on()) rewind(down, held);
    else {
        // the plug is pulled: the whole board sinks through the grate, and the empty tank shows how it went
        ended++;
        if (fighting && !fixed()) { if (ended <= 50) foe.ebb(b); else b.sift(); }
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
        if (ended > 200 && !takings.on() && !sorted && !news::pending()) {      // a card is read first
            const bool any = game.by[1] || game.by[2] || game.by[3] || game.by[4] || test::value("takes", 0);
            if (any) below->aside = true;
            if (!any || below->roomy()) sorted = true, takings.begin(game.by, 142, 58, 30, 45, 96);      // the glasses hang where the clock and the scale were
        }
        takings.update(below->pump);
        mii.mood(fixed() ? Mii::CHEER : ended < 172 || (best && !told) ? Mii::LOOK : best ? Mii::CHEER : Mii::SMUG);
    }
    tank.grate.weigh(again_.shows() ? again_.pic : b);
    if (!again_.on() && takings.up > .001f) takings.up *= .88f;
    tank.move(&pump);
    if (const int k = tank.emptied(); k > 20) {                          // it looks up into the light, and then it knows
        if (k < 190) { mii.watch(14, -20); mii.mood(k < 74 ? Mii::LOOK : Mii::CHEER); }
        if (k == 74) mii.hop(2.2f);
    }
    below->sun = tank.sun();
    snd::pour((tank.loose + pump.falling() + sample.falling() / 2 + takings.pouring()) / 1400.f);
    deep = b.level + (b.depth() % 3600) / 3600.f;
    tank.tip = fighting ? fight.gravity() : 0;
    tank.busy = fighting;
    tally.update(foe, fighting && !foe.going && !b.over && (fight.ready() || foe.hits), mode == ENDLESS, b.level, b.brim ? .93f + .02f * std::sin(clock * .12f) : (b.depth() % 3600) / 3600.f);
    {
        const bool here = fighting && mode == ENDLESS && !foe.going, near_ = mode == ENDLESS && !fighting && b.level >= due - 1;
        const int who = b.over || ended || !(here || near_) ? -1 : here ? which : coming;
        below->omen.update(who, who < 0 ? 0 : here ? met : due, here || b.level >= due ? 1 : .56f + .40f * (b.depth() % 3600) / 3600.f, here);
    }
    below->needle += (b.depth() / 3600.f - below->needle) * .12f;      // whole turns and all: past the top it goes on, not back
    below->sound(b.level + (b.depth() % 3600) / 3600.f);
    below->update(tank.loose || pump.falling());
    const s32 total = again_.shows() ? again_.pic.score : b.score;
    if (!tank.carrying()) shownScore += (total - shownScore) * .18f;         // counts up when the points arrive
    if (std::fabs(total - shownScore) < 1) shownScore = total;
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
    below->wall = again_.on() ? std::function<void()>([this] { again_.line(); }) : nullptr;
    below->draw();
    takings.draw();
    if (mode == FIRST) {                                              // asleep: only the button has a lamp over it
        const float n = .80f * (1 - lamps[1]);
        if (n > .01f) gfx::rect(0, 0, 320, 240, 0x1E1206 | (u32)(n * 255) << 24);
        coach.draw(216, 150, 1);
        const float k = std::min(1.f, clock / 60.f) * (lit < Lessons::COUNT ? 1 : std::max(0.f, 1 - swim.t / 20.f));
        if (k > 0) {
            const char* const word = again ? "BACK" : "SKIP";
            gfx::over();
            gfx::text(FONT_SMALL, word, 312, 226, gfx::SOFT & 0xFFFFFF | (u32)(200 * k) << 24, 1);
            gfx::sprite(SPR_SMALL_START, std::round(308 - gfx::width(FONT_SMALL, word)) - kRects[SPR_SMALL_START].w, 225, 1, .8f * k);
        }
    } else if (mode == LESSON) coach.draw(228, 158, .35f);
    if (mode == PUZZLE) { drawPuzzle(); return; }
    if (prompt <= 0) return;
    const float u = prompt * prompt * (3 - 2 * prompt);
    gfx::shake(30 * (1 - u));                                         // the water comes up with what to press in it
    bar(fight.move(), nullptr, 0, 1 - fight.flooded());      // where a fight has flooded the room, the words float in that water
    gfx::shake(0);
}

void Play::drawTop(int eye, bool paused) {
    const Board& b = again_.shows() ? again_.pic : this->b;
    tank.dulls = fighting ? fight.dulls() : 0; tank.dull = fight.dulled(); strike(tank.dulls, tank.dull);
    tank.paint(b);
    wall->draw(dusk, clock);
    gfx::near(0);
    gfx::shake(tank.jolt);                                                  // tank, plates, numbers and pieces move as one
    // The puzzles have nothing to put aside and nothing to count: only their number hangs on the left, up where NEXT hangs on the right
    const float up = mode == PUZZLE ? 106 : 0;
    if (up) gfx::patch(frame, 0, 0, 40, 240, 0, 0, 1), gfx::patch(frame, 128, 0, 272, 240, 128, 0, 1), gfx::patch(frame, 40, 184, 88, 56, 40, 184, 1), gfx::patch(frame, 42, 132, 86, 52, 42, 132 - up, 1);
    else gfx::picture(frame);
    ropes::draw(0, save.locker.worn(locker::LINES), 1 - tally.dull());
    tally.ropes(frame);
    tank.back(b, TX, TY, deep, eye, true);
    Shaft::close();
    tank.draw(b, TX, TY, !again_.shows() && !(mode == PUZZLE && (choosing || quest.state == Solving::BACK)));      // (where a piece will land is no news in a replay, nor when it is on its way out)
    tank.through(TX, 232);
    if (mode == PUZZLE) drawFlood();
    gfx::near(1);
    const bool trade = fighting && fight.slides() < 1 && fight.trades;           // what was put aside and what came for it change places again
    if (mode != PUZZLE && !trade) drawPiece(b.held, 86, 50, .76f);
    const float moved = fighting ? fight.slides() : 1;                        // a piece on its way back to them pushes the others down
    const int gap = moved < 1 ? fight.gap : 3;
    for (int i = 0; i < 3; i++) if (i != gap) { const float at = i > gap && !trade ? i - 1 + moved : i; drawPiece(tank.coming(b, i), 314, 50 + at * 37, .78f - .20f * std::min(1.f, at)); }
    if (moved < 1 && !trade) drawPiece(fight.shoved, 314, 50 + (2 + moved) * 37, .58f * (1 - moved));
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
    for (int i = mode == PUZZLE ? -1 : (int)std::strlen(s) - 1, k = 0; i >= 0; i--) {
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
    } else if (mode == PUZZLE) {
        std::snprintf(s, sizeof s, "%d", no + 1);
        gfx::text(FONT_SMALL, "PUZZLE", 86, 136 - up, gfx::WHITE, .5f);
        gfx::text(FONT_HEAD, n, 86, 150 - up, NAVY, .5f);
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
    commas(s, mode == PUZZLE ? quest.grains(b) : b.grains);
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
    if (again_.on()) {                                                       // the light goes down round the tank
        const float v = again_.night();
        gfx::over(); gfx::near(0);
        auto shut = [&](float x, float w, float a) { gfx::rect(x, 0, w, 240, 0x1E1206 | (u32)(a * 255) << 24); };
        constexpr float L = TX - 6, R = TX + W + 6;
        shut(0, L - 12, .56f * v); shut(R + 12, 400 - R - 12, .56f * v);
        for (int i = 0; i < 6; i++) shut(L - 12 + i * 3, 3, .56f * v * (1 - (i + .5f) / 7)), shut(R + 9 - i * 3, 3, .56f * v * (1 - (i + .5f) / 7));
        gfx::near(2);
        again_.draw(TX, TY);
    }
    if (tank.working()) {
        Pail::screen(eye);
        tank.tools(gear, TX, TY);
        scene::end();
        gfx::over();
    }
    if (mode == FIRST) dark(), place();
    if (mode == LESSON) if (const float v = veil(aired, airs()); v > 0) gfx::over(), gfx::rect(TX, TY, W, VISIBLE, 0x1E1206 | (u32)(v * 255) << 24);
    strike(0, 0);
    static float dim = 0;                                                   // it is still, and a little darker: the game waits
    if (!eye) dim += ((paused ? 1.f : 0.f) - dim) * .18f;
    if (dim > .02f) { gfx::over(); gfx::near(0); gfx::rect(0, 0, 400, 240, 0x2A1804 | (u32)(dim * 0x70) << 24); }
}
