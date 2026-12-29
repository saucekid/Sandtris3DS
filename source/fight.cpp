#include "fight.h"
#include "audio.h"
#include "below.h"
#include "crack.h"
#include "limbs.h"
#include "pail.h"
#include "signs.h"
#include "tank.h"
#include "things.h"
#include <cstring>
using namespace scene;
using namespace sand;
using namespace limbs;
namespace {
constexpr float TX = 140, TY = 12;                // the tank's place on the top screen
constexpr u32 FOAM = 0xFFF4E4, LIGHT = 0xF0D88C, MID = 0xC08A2C, SEA = 0x5A360A;
constexpr float NECK_BEND[5] = {18, 6, -8, 14, -4};
// Of the thrown things, by the letters in core/things.h (0-9, then a-z). None of them is a colour of the sand.
constexpr u32 MATTER[] = {0x000000, 0x6A7282, 0x3C424E, 0xF4F6F0, 0x8C5CD2, 0x182C52, 0x6E8CA8, 0xF06CB0, 0xC4CAD0, 0xB23C80, 0x5E3A9C, 0x7C848E, 0x868EA0,
    0x545B6A, 0xC2C6CC, 0x7A2458, 0xFFB4DC, 0xBE96EC, 0x8A62BE, 0xE4CCFF, 0xD6DCEA, 0x98A2C2, 0xC08A9C, 0x8C566C};
// A thing turned by a (clockwise), its middle at (0, 0): lit along whatever is its top just now, grained like the sand.
template <class D> void grains(int kind, float a, D dot) {
    static char is[GRAINS][GRAINS];
    thingGrains(kind, (int)std::lround(std::cos(a) * 256), (int)std::lround(std::sin(a) * 256), is);      // at rest these are the very cells it fills on the board
    for (int y = 0; y < GRAINS; y++) for (int x = 0; x < GRAINS; x++) if (const int m = is[y][x]) {
        const float k = (!y || !is[y - 1][x] ? 1.22f : y == GRAINS - 1 || !is[y + 1][x] ? .62f : 1) * (.93f + .0044f * ((x * 13 ^ y * 29) & 31));
        const u32 ink = MATTER[m <= '9' ? m - '0' : m - 'a' + 10];
        auto c = [&](int shift) { return (u16)std::min(31.f, (ink >> shift & 255) * k / 8.23f); };
        dot(x - GRAINS / 2, y - GRAINS / 2, (u16)(c(16) << 11 | c(8) << 6 | c(0) << 1 | 1));
    }
}
// The middle of that square on the board.
V3 heart(const Thing& a) { int x, y; thingCorner(a.kind, a.rot, x, y); return {(float)a.x - x + GRAINS / 2, (float)a.y - RIM - y + GRAINS / 2, 0}; }
gfx::Canvas parcel[2];                            // the thing on the end of the rope, in the same grains it has in the tank
int parcelOn = 0;
void wrap(int k, float a) {
    parcelOn ^= 1;
    gfx::Canvas& c = parcel[parcelOn];
    if (!c.w && !c.init(128, 64, 44, 44)) return;
    c.clear();
    grains(k, a, [&](int x, int y, u16 v) { c.data()[gfx::swizX[x + 22] + gfx::swizY[0][y + 22]] = v; });
    c.flush();
}
constexpr float SIXTEENTH = (float)M_PI / 8;
}

void Fight::load() { prepare(); Bucket::prepare(); sand::crack(0, 0); }      // how paint cracks takes a while to work out: not in the middle of a fight
void Fight::start(BossKind k, Tank* a, Below* b, bool visit) {
    prepare(); Bucket::prepare();
    static const Fight blank;
    *this = blank;
    kind = k; tank = a; below = b;
    leave.x = 1;
    visiting = visit;
    for (auto& w : slantAt) w = 0;
    if (kind == COIL) air.x = .16f;
    if (kind == LANE) { carried = 5; for (int i = 0; i < 2; i++) drop[ndrop++] = {99, (u8)(i * 2), i ? 33.f : 1.f}; }      // two lie in the box already
    if (!visit) below->works.clock = false;
    below->works.fallen = 0; below->pump.wet = false;
    below->aside = true;
    below->works.plumbing = kind != PIPES;
}
float Fight::acrossOf(V3 p) const { return TX + (p.x - px(TX, 0).x) / (px(TX + 1, 0).x - px(TX, 0).x); }
float Fight::downOf(V3 p) const { return TY + (px(0, TY).y - p.y) / (px(0, 0).y - px(0, 1).y); }
void Fight::win() {
    pain = 999;
    stage = WIN; s = 0; last = 0; cheer = 400;
    snd::play(SFX_WIN);
    below->mii[0].hop(2.3f);
}
const char* Fight::move() const {
    static const char* const m[BOSSES] = {"\1PULL THE BRUSH OFF", "\1PUSH THE BUTTON", "\1PUT THE LID ON", "\1OPEN THE VALVE", "\1SHUT THE LID", "\1CLOSE THE VALVE", "\1WRING IT DRY", "\1TURN IT UP", "\1STOP THE CLOCK"};
    return m[kind];
}

void Fight::update(const Boss& q, const Board& b, bool gone) {
    const int steps = rush && stage == INTRO ? 3 : 1;                    // hurried on, never cut short
    for (int n = 0; n < steps; n++) {
        if (kind == ROLLER && stage == INTRO && s == 16 && in.x < .8f && waits < 400) waits++;      // no dip before the tray is there; an old heap may be in its way
        else s++;
        t += 1 / 60.f;
        over = gone;
        board = &b;
        hits = q.hits;
        atX = q.x; atX2 = q.x2; atY = q.y; wide = q.wide; pipe = q.pipe; pipe2 = q.pipe2;
        if (q.phase != was) {
            was = q.phase;
            static constexpr Sfx NOTICE[BOSSES] = {SFX_GULP, SFX_STRAIN, SFX_SLURP, SFX_PUMP, SFX_RATTLE, SFX_HEAVE, SFX_STEP, SFX_FROST, SFX_TICK};      // you hear which one it is before you see it
            if (q.phase == Boss::WARN) snd::play(NOTICE[kind], 1, kind == HOSE ? .8f : 1);
        }
        if (pain < 999) pain++;
        if (q.hit) {                                                      // what happens to it now is what you did to it: see each of them
            pain = 0;
            if (hits >= 1 && hits <= 3) choke[hits - 1] = std::clamp<u8>(b.clearColor, 1, 4);
            snd::play(SFX_SLAM, .8f, .8f); tank->bump(2.6f);
        }
        if (kind == TUBES ? letT == 6 && pain < 999 : pain == (kind == HOSE ? BURSTS + 4 : 34)) { snd::play(SFX_YES); below->mii[0].hop(1.8f); cheer = 80; }      // your Mii has to see it first
        last = q.phase == Boss::LAST ? last + 1 : 0;
        switch (kind) {
        case HOSE: hose(q, b); break;
        case NECKS: necks(q, b); break;
        case TUBES: tubes(q); break;
        case COIL: coil(q); break;
        case LANE: lane(q, b); break;
        case ROLLER: roller(q, b); break;
        case CHILL: chill(q, b); break;
        case CLOCK: clock(q, b); break;
        default: pipes(q, b); break;
        }
        water(b);
        // and the sound it makes for as long as it is at it, following what it does
        if (kind == HOSE) snd::drone(SFX_VACUUM, over ? 0 : stage == WIN || air.x > suck.x ? air.x : suck.x * (pain < 96 ? 1 : .8f), stage == WIN ? .78f : air.x > suck.x ? .66f + .04f * std::sin(t * 9) : 1.12f - .16f * suck.x + (pain < 96 ? .22f * smooth(4, 20, pain) : 0));
        if (kind == NECKS) { float w = 0; for (const Soft& n_ : spray) w += std::max(0.f, n_.x); snd::drone(SFX_SHOWER, over ? 0 : std::min(1.f, .3f * w + (w > .1f ? .25f : 0)), .95f + .04f * w); }
        if (kind == TUBES) snd::drone(SFX_SIP, over ? 0 : flowing, .82f + .18f * head + .06f * std::sin(t * 3));      // it rises as they fill
        if (kind == COIL) { const bool out_ = pain > 42 && pain < 100; snd::drone(SFX_LEAK, over ? 0 : stage == WIN ? .95f * (1 - smooth(170, 240, s)) : out_ ? .9f : q.gasp > 30 ? .5f : 0, stage == WIN ? 1.35f - s * .0028f + .10f * std::sin(s * .16f) : out_ ? 1.25f - (pain - 42) * .008f + .08f * std::sin(pain * .42f) : 1.5f); }
        if (kind == PIPES) snd::drone(SFX_GUSH, over ? 0 : std::clamp(std::max(blow[0].x, std::max(blow[1].x, blow[2].x)), 0.f, 1.f), 1);
        if (kind == CHILL) snd::drone(SFX_BREATH, over ? 0 : std::clamp(breath.x, 0.f, 1.f), stage == WIN ? 1.15f : .92f + .08f * std::sin(t * 2.1f));
        // what stands in the room comes in from the side or out of the wall, and goes again if this was only a visit
        if (kind == ROLLER && !over && stage != WIN) below->pump.empty = !trayOut;      // a heap from before has to make room first
        else if (kind == ROLLER) below->pump.empty = false;
        shown_ = over ? shown_ + 1 : 0;                                       // the glasses with what you drained come down where these things stand (takings.cpp)
        const bool stay = !(kind == ROLLER && !trayOut && stage != WIN && !below->pump.clear()) && !(over && (visiting || (shown_ > ROOM && kind != ROLLER))) && !(stage == WIN && visiting && s > 250);
        came = std::clamp(came + (stay ? 1 : -1), 0, 64);
        in.go(smooth(0, 64, came), .06f, .74f);                           // gently off, gently there
        fresh = false;
        for (Bit& g : bit) if (g.life) {
            g.life--;
            if (g.home == 2) { const float u = g.life / (float)BACKFALL; g.x = g.tx + (g.vx - g.tx) * u; g.y = g.ty + (g.vy - g.ty) * u * u; continue; }
            if (g.home && kind == HOSE) {                                 // sucked up: slow to come loose, then faster and faster, and round as it goes in
                const float dx = mouthX + (rnd((int)(&g - bit)) - .5f) * 30 - g.x, dy = mouthY_ + 2 - g.y, d = std::max(1.f, std::hypot(dx, dy)), k = .10f + 9 / (d + 9), turn_ = (&g - bit) & 1 ? .16f : -.16f;
                g.vx = g.vx * .90f + dx / d * k - dy / d * turn_; g.vy = g.vy * .92f + dy / d * k + dx / d * turn_ * .3f;
                const float aside = g.x - mouthX;
                if (std::fabs(aside) > 17 && g.y < mouthY_ + 24) { g.vx -= aside * .035f; if (g.vy < 0) g.vy *= .5f; if (g.y < mouthY_ + 17) g.vy = .4f; }      // round the end of it, and in from below
                if (g.y < mouthY_ + 5 && std::fabs(g.x - mouthX) < 20) g.life = 0; else if (!g.life) g.life = 1;
            } else if (g.home) {                                          // drawn into something: it disappears inside
                const float dx = g.tx - g.x, dy = g.ty - g.y, d = std::max(1.f, std::hypot(dx, dy)), k = .5f + (60 - g.life) * .05f;
                g.vx = g.vx * .86f + dx / d * k; g.vy = g.vy * .86f + dy / d * k;
                if (d < 7) g.life = 0; else if (!g.life) g.life = 1;
            } else g.vy += .15f;
            g.x += g.vx; g.y += g.vy;
            if (!g.home && kind == HOSE && g.vy > 0) {                    // what it blows out breaks on the sand it hits
                const int c = (int)g.x - TX, r = (int)g.y - TY;
                if (c >= 0 && c < W && r > 0 && r < VISIBLE && b.cell(c, RIM + r) && (r > VISIBLE - 3 || b.cell(c, RIM + r + 2))) {
                    if (g.life > 18) { g.y -= g.vy; g.vy = -(.5f + 1.5f * rnd((int)(&g - bit) + s)); g.vx = g.vx * .5f + (rnd((int)(&g - bit) * 3 + s) - .5f) * 2.6f; g.life = 18; }
                    else { g.y -= g.vy; g.vx = g.vy = 0; if (g.life > 5) g.life = 5; }
                }
            }
            if ((kind == LANE || (kind == CLOCK && stage == INTRO)) && !g.home && (g.x < TX + 1 || g.x > TX + W - 3)) { g.x = std::clamp(g.x, TX + 1.f, TX + W - 3.f); g.vx *= -.35f; }      // off the glass, and down it
            if (kind == LANE && stage == INTRO && !g.home && g.y > TY + VISIBLE + 2 && g.c && g.c < 5) below->pump.drop((int)g.x - TX, g.c, 1.6f), below->pump.drop((int)g.x - TX + 3, g.c, 1.2f);      // the sand of its name comes down into the box
            if (kind == CLOCK && stage == INTRO && !g.home && g.y > TY + VISIBLE + 2 && g.c && g.c < 5) below->pump.drop((int)g.x - TX, g.c, 1.4f), tank->grate.push((int)g.x - TX, .03f);      // through the grate, and up again when time turns
            if (!g.home && (g.y > TY + VISIBLE + 2 || g.y < -300 || g.x < TX || g.x > TX + W - 2)) g.life = 0;
        }
        if (stage == INTRO && s >= (kind == CLOCK ? 330 : 380)) { stage = FIGHT; s = 0; break; }
        if (stage == WIN) sign(q, b);
    }
    Mii& m = below->mii[0];
    if (cheer) cheer--;
    if (!over) {
        m.mood(cheer ? Mii::CHEER : q.phase == Boss::WARN || q.phase == Boss::ACT || (stage == INTRO && kind == CLOCK && turning) ? Mii::BRACE : Mii::LOOK);
        if (!cheer) m.watch(30, -36);                                     // it is the only one who can see all of it
    }
}

// ---- FIXED! ----
// The word is made by the thing that was broken, doing its job for once.
void Fight::sign(const Boss& q, const Board& b) {
    static constexpr int DONE[BOSSES] = {134, 214, 246, 246, 226, 200, 266, 236, 232};
    const int at_ = DONE[kind];
    if (s == 1) {
        int high = VISIBLE;
        for (int c = 14; c < W - 14; c++) high = std::min(high, q.surface(b, c));
        wordAt = std::clamp(high - 18.f, 62.f, VISIBLE / 2.f);
    }
    if (kind == ROLLER) { if (s == 226) tank->say("FIXED!", W / 2, signY(), 0, Tank::STAY, 22, 9999); }
    else if (s == 1) { tank->say(kind == LANE ? "FOUND!" : "FIXED!", W / 2, signY(), kind == TUBES ? 0 : 5, Tank::SIGN, 22, 9999); for (int i = 0; i < 8; i++) plump[i] = knocks[i] = {}; }
    if (s == at_) { snd::play(SFX_BEST); tank->shine(); }
    if (visiting && s == std::min(at_ + 56, 300)) tank->hush();           // the game goes on: it stands for a moment, then crumbles where it is
    if (kind == ROLLER || tank->letters() < 6) return;
    if (!visiting && s > at_ + 24) tank->raise((int)std::lround(signY() - (signY() - 30) * smooth(at_ + 24, at_ + 76, s)));      // the score needs the room
    for (int i = 0; i < 6; i++) knocks[i].go(0, .10f, .84f);
    switch (kind) {
    case HOSE:                                                            // it sneezes the letters out, one at a time
        for (int i = 0; i < 6; i++) {
            const int u = s - 44 - i * 13;
            if (u >= 0 && u < 6) tank->spit(i, mouthX - TX, mouthY_ - TY + 5, 22, 13);
            if (u == 12) knocks[i].v = .16f, snd::play(SFX_SLAP, .5f, 1 + .06f * i, (i - 2.5f) * .2f);
            tank->pose[i] = {0, 6 * knocks[i].x, 1 + knocks[i].x * .8f, 1 - knocks[i].x * .8f, 0};      // it lands flat and wobbles
        }
        break;
    case NECKS:                                                           // limescale: the last clean water takes it off, and the word was under it all the time
        if (s > 24 && s < 86) tank->cake(smooth(24, 80, s));
        if (s == 88) for (int i = 0; i < 6; i++) tank->fillIn(i, 5);
        for (int k = 0; k < NOZZLES; k++) {
            const int u = s - 124 - k * 12;
            if (u < 0 || u > 38 || !up[k].n) continue;
            const float x = acrossOf(up[k].p[5]) - TX + 6 * std::sin(u * .35f);
            if (tank->rinse(x, signY() - 18 + u, 11) && u % 9 == 0) snd::play(SFX_DRIP, .6f, .9f + .1f * k, (k - 2) * .3f);
            if (u > 12) tank->rinse(x + 8 * std::sin(u * .9f), signY() - 18 + u * .7f, 15);
        }
        if (s > 196 && s < 226) for (int i = 0; i < 6; i++) tank->rinse(12 + rnd(s * 3 + i) * 96, signY() - 18 + rnd(s * 5 + i) * 38, 10);      // what is left slides off by itself
        break;
    case TUBES:                                                           // white sand; they give back the colour they drank
        if (s < 52) for (int i = 0; i < 6; i++) if (s > 6 + i * 3) tank->spit(i, tank->letterX(i), -4, 4, 34);
        for (int k = 0; k < 12; k++) {
            const int i = k / 2 % 3 + (k & 1 ? 3 : 0), second = k / 6, u = s - (60 + k * 14);
            if (u >= 0 && u <= 26) tank->soak(i, .5f * second + .5f * smooth(0, 26, u), choke[i % 3]);
            if (u == 0) knocks[i].v = .07f;
        }
        for (int i = 0; i < 6; i++) tank->pose[i] = {0, -5 * knocks[i].x, 1 - knocks[i].x * .5f, 1 + knocks[i].x * .6f, 0};      // each tube gives it a tug as it lets go
        break;
    case COIL:                                                            // the air has to go somewhere
        if (s == 2) for (int i = 0; i < 6; i++) tank->pose[i].sy = 0, tank->fillIn(i, 5);
        for (int i = 0; i < 6; i++) {
            const int u = s - 56 - i * 26;
            const float to = u < 0 ? 0 : u < 9 ? .34f : u < 18 ? .68f : 1;
            if (u == 0 || u == 9 || u == 18) snd::play(SFX_PUMP, .7f, 1.05f + .05f * i + .012f * u, (i - 2.5f) * .2f), knock.v += .03f;
            plump[i].go(to, .10f, .83f);
            const float y = std::max(0.f, plump[i].x), over_ = y - to, bob = s > at_ ? 1.6f * std::sin((s - at_) * .07f - i * .8f) * (1 - smooth(at_ + 30, at_ + 90, s)) : 0;
            tank->pose[i] = {0, 11 * (1 - y) + bob, std::min(1.2f, .72f + .28f * y + .5f * over_), y, .10f * over_ * (i % 2 ? 1 : -1)};
        }
        break;
    case LANE: {                                                          // one letter is missing. It turns up
        if (s > 40 && s < 96) for (int i = 0; i < 6; i++) if (i != 1 && s > 40 + i * 5) tank->spit(i, tank->letterX(i), -4, 4, 32);
        if (s == 2) tank->pose[1].y = -999, tank->fillIn(1, 5);
        const int u = s - 112;
        const float gap = tank->letterX(1), from_ = tank->letterX(4) - gap, top = -21, h = signY() + top + 14;
        const float drop_ = std::sqrt(2 * h / .26f);
        if (u >= 0) {
            float x = from_, y = top - h + .13f * u * u, turn = 0;
            if (u > drop_) {
                const float a = u - drop_, roll_ = smooth(6, 56, a), edge = smooth(60, 74, a);
                y = top - (a < 14 ? 7 * std::sin(a * (float)M_PI / 14) : 0);
                x = from_ * (1 - roll_) + 5 * roll_ * (1 - edge) + 1.6f * std::sin(a * .5f) * smooth(52, 58, a) * (1 - edge);      // it stops at the edge, wavers, and drops in
                turn = (x - from_) / 11;
                const float in_ = std::max(0.f, a - 68);
                if (in_ > 0) y = std::min(0.f, top + .5f * in_ * in_ * .55f), turn *= 1 - smooth(68, 78, a);
                if ((int)a == 77) { snd::play(SFX_SLAM, .8f, 1.1f); tank->bump(1.8f); for (int i = 0; i < 6; i++) knocks[i].v = i == 1 ? .06f : .10f; }
                if (a < 1) snd::play(SFX_KNOCK, .8f, 1.2f), knocks[4].v = .06f;
                if (a > 8 && a < 56 && (int)a % 12 == 0) snd::play(SFX_KNOCK, .35f, 1.5f), knocks[std::clamp((int)(4.4f - 3 * roll_), 2, 4)].v = .04f;
            }
            tank->pose[1] = {x, y + 6 * knocks[1].x, 1, 1, turn};
        }
        for (int i = 0; i < 6; i++) if (i != 1) tank->pose[i] = {0, 9 * knocks[i].x, 1, 1, .12f * knocks[i].x * (i < 1 ? -1 : 1)};
        break;
    }
    case CHILL: {                                                         // it comes down as one block of ice, skids, and stands there shivering until the pipe breathes on it. It breathes warm air now
        if (s == 2) for (int i = 0; i < 6; i++) tank->pose[i].y = -999, tank->fillIn(i, Tank::ICE + choke[i % 3]);
        const float u = s - 34.f, land = 26, h = signY() + 30;
        const float y = u < 0 ? -999 : u < land ? -h * (1 - (u / land) * (u / land)) : 0;
        if (u == land) snd::play(SFX_CLANK, .9f, .7f), snd::play(SFX_SLAM, .7f, .9f), tank->bump(2.6f);
        const float a = std::max(0.f, u - land), skid = a <= 0 ? 0 : 20 * std::exp(-a * .035f) * std::sin(a * .11f);
        for (int i = 0; i < 6; i++) {
            const int warm = s - 116 - i * 16;
            const float cold = 1 - smooth(0, 14, (float)warm);
            if (warm >= 0 && warm <= 26) tank->soak(i, smooth(0, 26, warm), choke[i % 3]);
            if (warm == 12) knocks[i].v = .12f, snd::play(SFX_DRIP, .6f, 1 + .07f * i, (i - 2.5f) * .2f);
            const float shiver = a > 40 ? cold * smooth(40, 60, a) * 1.1f * ((s / 2 + i) & 1 ? 1 : -1) : 0;
            tank->pose[i] = {skid + shiver, y - 7 * knocks[i].x, 1 - knocks[i].x * .5f, 1 + knocks[i].x * .7f, 0};      // warm again, it stretches
        }
        break;
    }
    case CLOCK:                                                           // the hand goes round once more, and every tick turns up a letter; then the whole word keeps time, twice, and stands still
        if (s == 2) for (int i = 0; i < 6; i++) tank->pose[i].sy = 0, tank->fillIn(i, 1 + i % 4);
        for (int i = 0; i < 6; i++) {
            const int u = s - 40 - i * 20;
            plump[i].go(u < 0 ? 0 : 1, .13f, .80f);
            if (u == 0) snd::play(SFX_TICK, 1, .92f + .04f * i, (i - 2.5f) * .2f), tank->bump(.7f);
            const int beat_ = s - 172;
            if (i == 0 && (beat_ == 0 || beat_ == 20 || beat_ == 40)) snd::play(SFX_TICK, .9f, beat_ == 20 ? .84f : 1);
            knocks[i].go(beat_ < 0 || beat_ > 58 ? 0 : beat_ / 20 % 2 ? -1 : 1, .16f, .72f);
            const float open_ = std::max(0.f, plump[i].x);
            tank->pose[i] = {1.5f * knocks[i].x, 11 * (1 - std::min(1.f, open_)), 1, open_, .17f * knocks[i].x};
        }
        break;
    case PIPES:                                                           // it comes up from below, upside down as everything here was; then it turns over
        for (int i = 0; i < 6; i++) {
            if (s < 3) tank->pose[i].sy = -1;
            if (s > 10 + i * 5 && s < 74) tank->spit(i, PIPE_X[i / 2], VISIBLE - 6, 4, 38);
            const float u = std::clamp((s - 112 - i * 12) / 24.f, 0.f, 1.f), e = u * u * (3 - 2 * u);
            if (s == 112 + i * 12) snd::play(SFX_CLANK, .6f, .9f + .07f * i, (i - 2.5f) * .2f);
            if (s == 132 + i * 12) knocks[i].v = .10f, snd::play(SFX_KNOCK, .5f, 1.1f + .06f * i, (i - 2.5f) * .2f);
            if (s >= 3) tank->pose[i] = {0, -7 * std::sin(u * (float)M_PI) + 7 * knocks[i].x, 1 + .12f * std::sin(u * (float)M_PI), -std::cos(e * (float)M_PI) * (1 - .5f * knocks[i].x), 0};
        }
        break;
    default: break;
    }
}

// ---- 1. BAG FULL ----
// The word is poured, the hose comes to look, eats it letter by letter, and some of it comes up again.
void Fight::swallowed(int c) {
    for (Lump& l : lump) if (l.v == 0) { l = {.965f, -.019f, (u8)std::clamp(c, 1, 4)}; up[0].v[7].y -= .5f; return; }
}
void Fight::coming(int c) {
    bag.cough(c);
    for (Lump& l : lump) if (l.v == 0) { l = {.065f, .9f / 40, (u8)std::clamp(c, 1, 4)}; return; }
}
void Fight::jet(int n, float hard, int only) {
    for (int i = 0; i < n; i++) {
        const float r = rnd(nextBit * 7 + i * 13 + s) * 2 - 1;
        puff(mouthX + r * 20, mouthY_ + 6 + rnd(nextBit + s) * 3, r * 1.1f + (rnd(nextBit * 3) - .5f) * .7f, hard * (3.2f + 2.6f * rnd(nextBit * 5 + s) - std::fabs(r)), only ? only : 1 + (nextBit * 5 + s / 3) % 4, 70);
    }
}
// Air on its way into the brush, or out of it: a few thin strokes of light that bend the way it goes.
void Fight::drawAir() const {
    const bool out = air.x > suck.x;
    const float on = std::clamp(out ? air.x : suck.x, 0.f, 1.f);
    if (on < .03f || pain < 96) return;
    for (int k = 0; k < 9; k++) {
        const float p = part(t * (out ? 1.9f : 1.35f) + k * .381f), side = (k % 2 ? 1 : -1) * (.35f + rnd(k * 5) * .65f);
        for (int i = 0; i < 5; i++) {
            const float a = p - i * .035f;
            if (a <= 0) continue;
            const float far = out ? a : 1 - a, lit = std::sin(a * (float)M_PI) * on * (1 - i * .17f);
            const float x = mouthX + side * (out ? 16 + 14 * far : 9 + 38 * std::pow(far, 1.7f)), y = mouthY_ + 9 + (out ? 62 : 40) * far * (1.15f - .4f * std::fabs(side));
            if (x < TX + 1 || x > TX + W - 2 || y > TY + VISIBLE - 2) continue;
            gfx::rect(std::floor(x), std::floor(y), 1, 3, 0xFFF4E0 | (u32)(110 * lit) << 24);
        }
    }
}
void Fight::hose(const Boss& q, const Board& b) {
    float x = TX + 84, y = -34, k = .035f;
    float out = 0, eat = 0, blows = 0;
    const float w = std::sin(t * 1.3f) * 4 + 5 * air.x * std::sin(t * 17), v = std::sin(t * .9f + 1) * 2;
    if (stage == INTRO) {
        if (s == 4) { tank->say("BAG", W / 2, 92, 3, Tank::STAY, 22, 9999); tank->say("FULL", W / 2, 124, 2, Tank::STAY, 22, 9999); }
        out = s < 66;
        if (s < 130) { x = TX + 92 - 60 * smooth(92, 124, s); y = 30 + 10 * std::sin(s * .16f); }      // has a look round
        else if (s < 196) { x = TX + 116 - 112 * smooth(134, 192, s); y = TY + 62; eat = 1; }
        else if (s < 266) { x = TX + 4 + 112 * smooth(204, 262, s); y = TY + 94; eat = 1; }
        else {                                                            // it cannot keep it down: up it all comes again
            x = TX + 70; y = 92 - 98 * smooth(346, 376, s) + 11 * (pulse(s, 284, 9) + pulse(s, 300, 9)); k = .05f;
            blows = s > 306 && s < 350;
        }
        for (int i = 0; i < 3; i++) {                                     // the letters go down the hose again, the last one eaten first, and burst out of the brush as they get there
            const int at = 312 + 15 * i, c = i < 2 ? 2 : 3;
            if (s == at - 40) coming(c);
            if (s == at) up[0].v[7].y += 2.6f, up[0].v[6].y += 1.2f, snd::play(SFX_HACK, .8f, .8f + .12f * i);
            if (s >= at && s < at + 8) jet(s < at + 5 ? 9 : 5, s < at + 5 ? 1.2f : .9f, c);
        }
        if (s == 284 || s == 300) snd::play(SFX_KNOCK, .7f, .7f);
        if (eat && s > 134) {
            Tank::Taken g[60];
            const int row = s < 200 ? 0 : 1;

            const float bx = (up[0].p[7].x - px(TX, 0).x) / (px(TX + 1, 0).x - px(TX, 0).x);
            const int n = tank->take((int)bx - 26, (int)bx + 26, row ? 110 : 76, row ? 140 : 108, 60, g);
            for (int i = 0; i < n; i++) if (i % 2 == 0) fly(TX + g[i].x, TY + g[i].y, TX + bx, TY + (row ? 104 : 72), g[i].c);
            for (int i = 0; i < n; i++) bag.taste(g[i].c);
            if (n && s % 11 == 0) swallowed(g[0].c);
            if (s % 21 == 0) snd::play(SFX_GULP, .7f, .9f + .3f * rnd(s));
        }
        if (s == 270) tank->hush();
    } else if (stage == FIGHT) {
        switch (q.phase) {
        case Boss::WARN: {
            if (q.blow) {                                                 // back again, full: it retches twice, and then it all comes out
                x = TX + q.x + 1.6f * smooth(20, 120, q.t) * std::sin(q.t * 1.3f); y = std::max(TY + 30.f, TY + std::min(q.y, 150) - 74.f) + 13 * (pulse(q.t, 50, 9) + pulse(q.t, 84, 9)) - 16 * smooth(100, 126, q.t);
                k = .03f;
                blows = .55f * smooth(16, 60, q.t);
                if (q.t == 50 || q.t == 84) {
                    snd::play(SFX_HACK, .9f, .62f);
                    for (int i = 0; i < 9; i++) puff(acrossOf(up[0].p[7]) + (rnd(i + q.t) - .5f) * 20, downOf(up[0].p[7]) + 10, (rnd(i * 3 + q.t) - .5f) * 2.4f, .5f + rnd(i * 7) * 1.4f, 1 + i % 4);
                }
                break;
            }
            const float back = 14 * smooth(100, 126, q.t);
            x = TX + q.x; y = TY + std::min(q.y, VISIBLE - 9) - 52 - back + 15 * (pulse(q.t, 52, 9) + pulse(q.t, 74, 9));
            if (q.t == 61 || q.t == 83) snd::play(SFX_KNOCK, .7f, .7f);
            k = .025f;
            break;
        }
        case Boss::ACT:
            if (q.blow) {
                x = TX + q.x + 1.3f * std::sin(q.t * 2.1f); y = std::max(TY + 24.f, TY + std::min(q.y, 170) - 50.f) + 1.2f * std::sin(q.t * 2.7f);
                k = .07f;
                blows = q.belly && q.t > 14 ? 1 : 0;
                if (blows && q.t >= 24) {                                 // each lump bursts out as it gets there, and kicks the brush up
                    const int beat = (q.t - 24) % SPURT;
                    if (beat == 0) { up[0].v[7].y += 2.6f; up[0].v[6].y += 1.2f; snd::play(SFX_HACK, .45f, 1.15f + .2f * rnd(q.t)); }
                    if (beat < SPURT / 2) jet(beat < 5 ? 9 : 5, beat < 5 ? 1.25f : 1);
                }
                break;
            }
            x = TX + q.x; y = std::min(TY + q.y - 48, TY + VISIBLE - 58.f); eat = q.spit ? 0 : 1; k = .06f; break;
        case Boss::HURT: x = TX + 104; y = -46; k = .09f; break;
        case Boss::LAST: x = TX + 62; y = TY + 74 + 5 * pulse(std::fmod(t, 1.7f), .3f, .2f); k = .012f; break;      // too much of it: it hangs there and hiccups
        default: break;
        }
        if (pain < BURSTS) {                                              // all that you drained goes up it at once. It jams in the brush, and has to be heaved up to the bag
            const int c = choke[std::clamp(hits - 1, 0, 2)];
            const float heave = pulse(pain, 27, 8) + pulse(pain, 47, 8) + pulse(pain, 67, 9), jam = smooth(10, 18, pain) * (1 - smooth(70, INTO, pain));
            if (pain < 20) for (int i = 0; i < 7; i++) {
                const int at = std::clamp(q.x + (int)((rnd(pain * 7 + i) - .5f) * 72), 1, W - 2);
                fly(TX + at, TY + std::min(q.surface(b, at) + (int)(12 * rnd(pain * 3 + i)), VISIBLE - 3), 0, 0, c);
            }
            x = TX + std::clamp((float)q.x, 34.f, W - 34.f) + 1.8f * jam * std::sin(pain * 1.9f);
            y = TY + std::min(q.y, 120) - 22 + 8 * smooth(2, 12, pain) - 24 * smooth(20, 80, pain) - 15 * heave + 14 * smooth(INTO, INTO + 16, pain);      // each heave jerks it up; then it hangs there, spent
            k = pain < INTO ? .10f : .03f;
            eat = pain < INTO;
            if (pain == 14) snd::play(SFX_KNOCK, 1, .6f), up[0].v[7].y -= 2.5f;
            if (pain == 22 || pain == 42 || pain == 62) snd::play(SFX_STRAIN, .8f, .8f + pain * .006f);
            if (pain == 34 || pain == 54 || pain == 76) snd::play(SFX_GULP, 1, .62f + pain * .002f);
        }
        if (q.blow && q.belly > 60 && (q.phase == Boss::WARN || q.phase == Boss::ACT)) {      // they start down so as to be there on the beat
            const int at = (q.phase == Boss::WARN ? q.t - q.len : q.t) + 40 - 24;
            if (at >= 0 && at % SPURT == 0) coming(1 + (int)(rnd(at + hits) * 3.99f));
        }
        for (int i = 0; i < q.took; i++) fly(TX + q.tookX[i], TY + q.tookY[i], 0, 0, q.tookColor[i]);      // every grain it eats is seen to go, from where it lay
        if (q.took) {
            if (q.t % 13 == 0) swallowed(q.tookColor[0]);
            for (int k = -1; k <= 1; k += 2) {                            // and the top of the heap creeps up the slope towards it from both sides
                const int c = q.x + k * (16 + (int)(rnd(q.t * 5 + k) * 26));
                if (c < 0 || c >= W) continue;
                for (int r = std::max(0, q.y - 2); r < std::min(q.y + 40, VISIBLE - 1); r++) if (const int g = b.cell(c, RIM + r) & 7; g && g < 5 && b.cell(c, RIM + r + 1)) { fly(TX + c, TY + r - 1, 0, 0, g); Bit& z = bit[nextBit]; z.vx = -k * .9f; z.vy = -.2f; break; }
            }
        }
        if (q.coughed) snd::play(SFX_HACK, 1, .8f);
        if (q.phase == Boss::ACT && !q.blow && !q.spit && q.t % 74 == 40) snd::play(SFX_GULP, .7f, .9f + .3f * rnd(q.t));
    } else {                                                              // the brush comes off, it sneezes everything out and slides away, empty
        if (s == 1) { loose = {up[0].p[7].x, up[0].p[7].y - 6, -1.5f, 3.4f, 0, 1}; snd::play(SFX_POP, 1.4f, .6f); }
        x = TX + 62 + (s < 60 ? std::sin(s * 1.9f) * 3 : 0); y = s < 40 ? 80 - s * .5f : s < 124 ? 88 + 7 * std::fabs(std::sin(s * .22f)) : 84;
        k = s < 130 ? .05f : .02f;
        out = s > 150;
        if (s >= 44 && s < 122 && (s - 44) % 13 == 0) snd::play(SFX_HACK, .8f, .7f + (s - 44) * .004f);
        if (s >= 4 && s < 84 && s % 16 == 4) coming(1 + s / 16 % 4);
        if (s >= 32 && s < 124 && tank->letters() == 6) { x = TX + tank->letterX(std::clamp((s - 36) / 13, 0, 5)); y = signY() - 24 - 9 * pulse(std::fmod(s - 38.f + 13, 13.f), 6, 5); k = .11f; }
        if (s > 42 && s < 122) jet((s - 44) % 13 < 6 ? 3 : 1, .7f);
    }
    if (over) out = 1;
    x = std::clamp(x, TX + 28, TX + W - 28);                              // the brush stays between the walls
    leave.go(out, .02f, .80f);
    y -= 240 * leave.x;
    const float d = std::max(0.f, y + 40);
    const float h = std::clamp(d / 150, .30f, 1.f);                       // drawn up it hangs straighter, so that it never folds into itself
    const V3 p[8] = {px(330, -56 - 60 * leave.x, 8), px(302, -42 - 60 * leave.x, 2), px(x + (50 - 16 * (x - TX) / W) * (.4f + .6f * h), std::min(-6.f, y - 12), -14), px(x + 32 * h, -40 + d * .38f, -32), px(x + (20 + w) * h, -40 + d * .62f + v, -34), px(x + (6 + w) * h, -40 + d * .80f, -32), px(x + w * .2f, y - 17 + v * .5f, -28), px(x, y, -24)};
    move(up[0], p, 8, k, k > .05f ? .74f : .80f);
    suck.go(eat, .05f, .8f);
    const bool spew = stage == WIN;
    for (Lump& l : lump) if (l.v != 0) { l.u += l.v; if (l.u < .06f && l.v < 0) bag.swallow(l.c); if (l.u < .06f || l.u > .97f || pain == 24) l.v = 0; }      // hurt: what was on its way gives room to the clump
    mouthX = acrossOf(up[0].p[7]); mouthY_ = downOf(up[0].p[7]);
    for (int i = 0; i < 3; i++) stuck[i].go(stage == WIN ? 0 : hits > i && (i < hits - 1 || pain > 58 - 15 * i), spew ? .015f : .05f, .84f);
    air.go(spew ? s > 34 && s < 122 : blows, .05f, .8f);
    // the other end of it goes to the bag. At the last it comes off, and hangs there coughing
    const bool off = (last > BURSTS + 14 || (stage == WIN && s < 60)) && !over, here = !over && !(stage == WIN && s > 150);
    away.go(off, .02f, .82f);
    for (int i = 0; i < q.took; i++) bag.taste(q.tookColor[i]);
    const bool fed = stage == FIGHT && pain < BURSTS;
    const int its = choke[std::clamp(hits - 1, 0, 2)];
    clog.go(fed && pain > 8 && pain < FULL_, .16f, .70f);
    bag.clump((pain - INTO + 4) / (float)(FULL_ - INTO + 4), stage != FIGHT ? 0 : smooth(INTO - 4, INTO + 5, pain) * (1 - smooth(FULL_ - 7, FULL_, pain)), its);
    if (fed && pain > FULL_ - 4) bag.taste(its);
    if (stage == FIGHT && pain == FULL_) snd::play(SFX_SLAM, .7f, .7f, .4f), bag.land();
    if (seams < hits && !fed) { bag.hit(seams, choke[seams]); seams++; if (stage == FIGHT) snd::play(SFX_BURST, 1, .85f + .1f * seams, .4f), snd::play(SFX_POUR, .7f, 1, .4f); }
    if (q.phase == Boss::WARN) stowed = std::max(1, q.belly);
    const bool wrung = stage == FIGHT && q.blow && (q.phase == Boss::WARN || q.phase == Boss::ACT);
    const float turns_ = !wrung ? 0 : q.phase == Boss::WARN ? 1.05f * smooth(14, 126, q.t) + .28f * (pulse(q.t, 50, 10) + pulse(q.t, 84, 10)) : 1.05f + .95f * (1 - std::min(1.f, q.belly / (float)stowed)) + .16f * pulse((q.t - 24 + SPURT) % SPURT, 4, 6);
    const int held = stage == INTRO ? (int)(330 * smooth(162, 272, s) * (1 - .66f * smooth(272, 304, s) - .34f * smooth(304, 330, s))) : stage == WIN ? (int)(760 * (1 - smooth(40, 124, s))) : pain < FULL_ ? stowed : pain < BURSTS ? Bag::FULL : last ? 520 + (int)(330 * (1 - smooth(BURSTS, 230, pain))) : std::max(q.belly, (int)(Bag::FULL * (1 - smooth(BURSTS, BURSTS + 118, pain))));
    if (q.belly > stowed) stowed = q.belly;
    if (stage == WIN && s > 40 && s < 122 && (s - 44) % 13 == 2) bag.cough(1 + s / 13 % 4);
    bag.update(held, std::max(suck.x, (stage == WIN && s < 124) || last ? .7f : 0.f), stage == INTRO && s > 268 && s < 318 ? .55f + .8f * (pulse(s, 274, 8) + pulse(s, 289, 8) + pulse(s, 304, 8)) : stage == WIN && s > 40 && s < 122 ? .9f * pulse((s - 44) % 13, 4, 6) + .5f : turns_, (wrung && q.phase == Boss::WARN && q.t > 90) || (pain > FULL_ && pain < BURSTS), !here, below->pump);
    const float j = std::sin(t * 1.1f) * 5, o = std::clamp(away.x, 0.f, 1.f), up_ = -bag.lifted();
    const V3 nk = bag.neck();
    const V3 u[7] = {mix(room(204, -60 + up_, 266), room(196, -60, 262), o), mix(room(203, -30 + up_, 266), room(200, -14, 262), o), mix(room(206, -4 + up_, 266), room(212 + j, 26, 258), o), mix(room(217, 12 + up_, 265), room(208 + j, 62, 252), o),
        mix(room(233, 12 + up_, 264), room(186 + j, 86, 250), o), mix(nk + V3{-3, 16, 0}, room(160 + j, 88, 252), o), mix(nk, room(134 + j * .4f, 92, 254), o)};
    move(low[0], u, 7, .10f, .72f);
    if (o < 1) for (int i = 4; i < 7; i++) low[0].p[i] = mix(low[0].p[i], u[i], (i == 4 ? .35f : i == 5 ? .8f : 1.f) * (1 - o));      // its end is plugged into the neck: wherever that goes, it goes
    if (loose.t) { loose.t++; loose.vy -= .17f; loose.x += loose.vx; loose.y += loose.vy; loose.a += .09f; if (loose.y < -260) loose.t = 0; }
}
float Fight::clogAt() const { return .955f - .25f * smooth(22, 34, pain) - .25f * smooth(42, 54, pain) - .25f * smooth(62, 74, pain) - .22f * smooth(76, INTO + 4, pain); }
void Fight::drawHose() {
    const V3* p = up[0].p;
    auto edge = [](float a) { return std::min(1.f, std::min(.98f - a, a - .06f) * 9); };      // each swelling grows at one end and goes down at the other
    float big[LUMPS], wide_[LUMPS];                                       // as long as they are thick, however much the hose is bent together there
    int on[LUMPS], nl = 0;
    for (int i = 0; i < LUMPS; i++) if (lump[i].v != 0) { big[nl] = std::max(0.f, edge(lump[i].u)) * (lump[i].v > 0 ? 1.2f : .95f) * (pain < 24 ? 1 - smooth(0, 22, pain) : 1); wide_[nl] = std::clamp(.42f / std::max(1.f, len(along(p, 8, lump[i].u + .02f) - along(p, 8, lump[i].u - .02f))), .035f, .075f); on[nl++] = i; }
    static constexpr float TAPE[3] = {.40f, .57f, .74f};                  // where it has been mended: that is where it was stretched too far
    const float ca = clogAt(), cs = std::max(0.f, clog.x) * smooth(.02f, .10f, ca), cw = std::clamp(.62f / std::max(1.f, len(along(p, 8, std::min(1.f, ca + .02f)) - along(p, 8, std::max(0.f, ca - .02f)))), .055f, .10f);
    auto tape = [&](float u, int i) { return std::clamp(stuck[i].x, 0.f, 1.2f) * (1 - smooth(.020f, .027f, std::fabs(u - TAPE[i]))); };
    auto thick = [&](float u) { float r = 11 + 1.5f * (1 - u) + ribs(u, 38) ; for (int i = 0; i < nl; i++) r += 6 * big[i] * bump(u, lump[on[i]].u, wide_[i]); for (int i = 0; i < 3; i++) r += 1.6f * tape(u, i); r += 12 * cs * bump(u, ca, cw); return std::max(3.f, r); };
    auto ink = [&](float u) {
        u32 c = ribs(u, 38) < -1 ? GROOVE : ENAMEL;
        for (int i = 0; i < nl; i++) c = blend(c, kInk[lump[on[i]].c], std::clamp(.8f * big[i] * bump(u, lump[on[i]].u, wide_[i] * 1.12f), 0.f, 1.f));
        for (int i = 0; i < 3; i++) c = blend(c, kInk[choke[i]], std::clamp(tape(u, i), 0.f, 1.f));
        if (hits) c = blend(c, kInk[choke[std::min(hits, 3) - 1]], std::clamp(.85f * cs * bump(u, ca, cw * 1.05f), 0.f, 1.f));
        return c;
    };
    limb(p, 8, 153, 8, thick, ink, .12f);
    ringRound(p, 8, .985f, [&](float u) { return thick(u) + .6f; }, .02f);
    const V3 end = p[7];
    if (stage != WIN) put(brush, end + V3{0, -6, -2}, .06f * std::sin(t * 1.3f) + std::clamp(up[0].v[7].x * -.10f, -.25f, .25f) * air.x + .05f * air.x * std::sin(t * 41), -.12f);
    else if (loose.t) put(brush, {loose.x, loose.y, p[7].z - 22}, loose.a, -.12f);
}

// ---- water in the tank ----
// A grain turns white: it flashes, it fizzes, and what was its colour goes up in a thread.
void Fight::bleach(float x, float y, int c, int n) {
    auto add = [&](int kind_, float dx, float dy, int life) { fizz[nextFizz = (nextFizz + 1) % 150] = {x + dx, y + dy, rnd(n * 7 + kind_) * 6.28f, (s16)life, (s16)life, (u8)kind_, (u8)c}; };
    add(0, 0, 0, 16);
    if (n % 2 == 0) add(1, 0, -1, 26 + (int)(22 * rnd(n)));
    if (n % 3 == 0) add(2, 0, -2, 54 + (int)(34 * rnd(n * 3)));
}
void Fight::drip(float x, float y, float vx, float vy, int how, int life) {
    for (int i = 0, tries = how == 2 ? 3 : 60; i < tries; i++) {             // a free one, or none: a drop in the air is never taken away
        nextDrop = (nextDrop + 1) % DROPS;
        if (!drops[nextDrop].how) { drops[nextDrop] = {std::clamp(x, .5f, W - .5f), y, vx, vy, (s16)life, (u8)how}; return; }
    }
}
void Fight::water(const Board& b) {
    const Piece& p = b.piece;
    auto solid = [&](int x, int y) {                                      // glass, sand or the piece in play
        if (x < 0 || x >= wide || y >= VISIBLE) return true;
        if (y < 0) return false;
        if (b.cell(x, RIM + y)) return true;
        const int c = x - b.px, r_ = RIM + y - b.py;
        return b.pieceLive && c >= 0 && r_ >= 0 && c < 4 * CELL && r_ < 4 * CELL && p.at(r_ / CELL, c / CELL);
    };
    for (int i = 0; i < DROPS; i++) {
        Drop& d = drops[i];
        if (!d.how) continue;
        if (--d.life <= 0) { d.how = 0; continue; }
        if (d.how == 3) {                                                 // running: down the steeper side, slower on the level, over the edge if there is one
            const int x = (int)d.x, y = (int)d.y;
            if (solid(x, y)) { if (!solid(x, y - 1)) d.y -= 1; else { d.how = 0; continue; } }      // under sand has come over it
            int fall = 0;
            while (fall < 4 && !solid(x, (int)d.y + 1 + fall)) fall++;
            if (fall > 2) { d.how = 1; d.vy = .3f; d.vx *= .8f; d.life = 160; continue; }
            d.y += fall;
            int l = 0, r_ = 0;
            const int yy = (int)d.y;
            for (int k = 0; k < 4 && !solid(x - 2, yy + 1 + k); k++) l++;
            for (int k = 0; k < 4 && !solid(x + 2, yy + 1 + k); k++) r_++;
            if (solid(x - 2, yy)) l = -1;
            if (solid(x + 2, yy)) r_ = -1;
            d.vx = std::clamp((d.vx + (r_ - l) * .10f) * .93f, -1.7f, 1.7f);
            const int nx = (int)std::floor(d.x + d.vx);
            if (nx != x && solid(nx, yy)) { if (!solid(nx, yy - 1)) d.y -= 1; else { d.vx *= -.2f; continue; } }
            d.x += d.vx;
            if (std::fabs(d.vx) < .12f) d.life -= 3;                      // it lies in a hollow, and soaks in
            continue;
        }
        if (d.y >= 0 && solid((int)d.x, (int)d.y)) {                      // sand or the piece has come over it: out at the top if that is near, else it is soaked up
            int up_ = 1;
            while (up_ < 4 && solid((int)d.x, (int)d.y - up_)) up_++;
            if (up_ == 4 || d.how == 2) { d.how = 0; continue; }
            d.y -= up_; d.how = 3; d.vx *= .3f; d.life = 12;
            continue;
        }
        d.vy = std::min(d.vy + .15f, 5.2f);
        d.vx *= .995f;
        const int n = 1 + (int)(std::max(std::fabs(d.vx), std::fabs(d.vy)) * .5f);      // in steps of two grains, so it passes through nothing
        for (int k = 0; k < n; k++) {
            const float ox = d.x, oy = d.y;
            d.x += d.vx / n; d.y += d.vy / n;
            const int x = (int)std::floor(d.x), y = (int)std::floor(d.y);
            if (!solid(x, y)) continue;
            if (solid(x, (int)std::floor(oy))) {                          // a side: it slaps against it and slides down
                d.x = ox; d.y = oy; d.vx *= -.22f;
                break;
            }
            d.x = ox; d.y = oy;
            const int cx_ = (int)ox, cy_ = (int)oy;                       // the slope it lands on, over five grains
            int l = 0, r_ = 0;
            for (int j = -4; j < 5 && !solid(cx_ - 2, cy_ + j); j++) l = j + 5;
            for (int j = -4; j < 5 && !solid(cx_ + 2, cy_ + j); j++) r_ = j + 5;
            const float nx = (r_ - l) * .25f, len = std::sqrt(nx * nx + 1), ux = nx / len, uy = -1 / len, hit = d.vx * ux + d.vy * uy, speed = std::hypot(d.vx, d.vy);
            if (d.how == 1 && speed > 1.6f) for (int j = 0; j < 2; j++) if (rnd(i * 7 + s * 3 + j) < .34f) {      // it breaks: some of it is thrown off, about the way a ball would go
                const float e = .06f + .15f * rnd(i + s + j * 5), side = (rnd(i * 3 + s * 5 + j) - .5f) * speed * .34f;
                drip(ox, oy, d.vx - (1 + e) * hit * ux - uy * side, d.vy - (1 + e) * hit * uy + ux * side - .1f, 2, 12 + (int)(8 * rnd(i + j)));
            }
            if (d.how == 2 && speed < 1.2f) { d.how = 0; break; }
            const float along_ = -d.vx * uy + d.vy * ux;                  // the rest keeps what it had along the slope, and runs
            d.how = 3; d.vx = std::clamp(along_ * .32f * -uy, -1.1f, 1.1f); d.vy = 0; d.life = 12 + (int)(12 * rnd(i * 5 + s));
            break;
        }
    }
    if (kind == PIPES && level.x > .004f) {                               // the skin of standing water: pushed by what rises through it, the push travels, and comes back off the glass
        if (s % 7 == 0) skinV[2 + (int)(rnd(s * 3) * (SKIN - 4))] -= .5f + .6f * rnd(s);
        for (int k = 0; k < 3; k++) if (s > 90 && s < 200) skinV[std::clamp(PIPE_X[k] / 2 + (s / 6 % 3) - 1, 1, SKIN - 2)] -= .16f * std::fabs(std::sin(s * .13f + k));
        for (int pass = 0; pass < 2; pass++) {
            for (int i = 0; i < SKIN; i++) { const float a = skin[i ? i - 1 : 1], c = skin[i < SKIN - 1 ? i + 1 : SKIN - 2]; skinV[i] = (skinV[i] + (a + c - 2 * skin[i]) * .16f - skin[i] * .006f) * .992f; }
            for (int i = 0; i < SKIN; i++) skin[i] = std::clamp(skin[i] + skinV[i] * .5f, -7.f, 7.f);
        }
    }
}
void Fight::drawWater() const {
    const bool strong = kind == TUBES;                                    // chlorine is a pale yellow green
    const u32 LIGHT = strong ? 0x8CF8D6 : ::LIGHT, FOAM = strong ? 0xDCFFF6 : ::FOAM;
    for (int i = 0; i < DROPS; i++) {
        const Drop& d = drops[i];
        if (!d.how || d.y < 0) continue;
        const float x = TX + d.x, y = TY + d.y;
        if (d.how == 3) {                                                 // a bead with a wet tail behind it
            const float a = std::min(1.f, d.life / 12.f), tail = std::clamp(d.vx * -3.4f, -5.f, 5.f);
            gfx::tri(x, y - 1, x, y + 1, std::clamp(x + tail, (float)TX, TX + W - 1.f), y, clear(LIGHT, .75f * a));
            gfx::rect(std::floor(x), std::floor(y) - 1, 1, 1, clear(FOAM, .95f * a));
        } else {                                                          // stretched along its flight, thin at the back
            const float v = std::max(.4f, std::hypot(d.vx, d.vy)), L = d.how == 1 ? 2 + v * 2.1f : 1.5f + v, a = d.how == 1 ? 1 : std::min(1.f, d.life / 12.f), ux = d.vx / v, uy = d.vy / v, w = d.how == 1 ? 1.1f : .9f;
            gfx::tri(x - uy * w, y + ux * w, x + uy * w, y - ux * w, x - ux * L, std::max((float)TY - 4, y - uy * L), clear(LIGHT, .85f * a));
            if (i % 2 == 0 || d.how == 2) gfx::rect(std::floor(x), std::floor(y) - 1, 1, d.how == 1 ? 2 : 1, clear(FOAM, a));
        }
    }
    if (kind != PIPES || level.x < .004f) return;
    const float top = TY + VISIBLE * (1 - .62f * level.x), low = TY + VISIBLE, rise = std::min(1.f, (low - top) * .15f), deep = std::min(low, top + 34);
    for (int i = 0; i < SKIN - 1; i += 2) {
        const float x = TX + i * 2, a = top + rise * skin[i], c = top + rise * skin[i + 2], tilt = std::clamp((skin[i] - skin[i + 2]) * .35f, -.5f, .5f);
        gfx::pane(x, a - 3 * rise, x + 4, c - 3 * rise, a, c, clear(LIGHT, .30f), clear(LIGHT, .45f));      // seen from a little above
        gfx::pane(x, a, x + 4, c, deep, deep, clear(MID, .42f), clear(SEA, .44f));
        if (deep < low) gfx::rect(x, deep, 4, low - deep, clear(SEA, .44f));
        gfx::pane(x, a - .4f, x + 4, c - .4f, a + 1.2f, c + 1.2f, clear(FOAM, .55f + tilt), clear(FOAM, .25f));      // bright where it leans to the lamps
    }
    float under[W / 8];
    for (int i = 0; i < W / 8; i++) under[i] = std::min(low, top + 2 + rise * skin[i * 4 + 2]);
    if (low - top > 3) for (int k = 0; k < 2; k++) gfx::dapple(glint, TX, 8, W / 8, under, low, 22, k ? .4f - t * .021f : t * .017f, k ? .2f + t * .013f : t * .009f, clear(0xFFFFFF, .035f));
    for (int i = 0; i < 9 && low - top > 14; i++) {
        const float f = part(t * (.22f + .10f * rnd(i)) + rnd(i + 20)), y = low - (low - top - 5) * f, x = TX + 5 + rnd(i + 7) * (W - 12) + 2 * std::sin(t * 3 + i * 2), d = 1 + (i % 3 == 0);
        gfx::rect(std::floor(x), std::floor(y), d, d, clear(FOAM, .5f * std::min(1.f, f * 5)));
    }
}

// ---- 2. PUSH ----
// Somebody pushes the button. Five necks unfold, one after the other, and each sprays one letter.
void Fight::necks(const Boss& q, const Board& b) {
    const bool pushed_ = (stage == INTRO && s > 30 && s < 60) || (stage == WIN && s < 40);
    press.go(pushed_, .16f, .7f);
    if ((stage == INTRO && s == 24) || (stage == WIN && s == 1)) below->mii[0].hop(1.7f);
    if ((stage == INTRO && s == 32) || (stage == WIN && s == 3)) snd::play(SFX_PRESS);
    // the flap is open for whoever pushes the button first; then it falls shut and stays locked until the last move
    const bool open = (stage == INTRO && s < 74) || (stage == FIGHT && q.phase == Boss::LAST) || (stage == WIN && s < 200);
    if (stage == INTRO && s <= 1) lid.x = 1;
    lid.go(open && !over, open ? .05f : .035f, open ? .80f : .86f);
    if (lid.x < 0) { if (lid.v < -.02f) snd::play(SFX_LATCH, std::min(1.f, .4f - lid.v * 6)); lid.x = 0; lid.v *= -.35f; }
    if (stage == FIGHT && q.phase == Boss::LAST && last == 1) snd::play(SFX_LATCH, .8f, 1.3f);
    bool water = false;
    int open_ = 1;
    for (const Soft& n_ : spray) open_ += n_.x > .1f;
    if (q.hit) for (int k = 0; k < NOZZLES; k++) if (q.nozzle[k] == 3) {
        sore = k;
        if (const int c = b.cell(std::clamp((int)q.swayX(k), 0, W - 1), H - 12) & 7; c && c < 5 && hits >= 1 && hits <= 3) choke[hits - 1] = (u8)c;
    }
    const bool burst = stage == FIGHT && pain < 116;
    for (int k = 0; k < NOZZLES; k++) {
        float x = q.swayX(k), y = 2, on = 0, out = 0, bow = 0, fat = 0;
        const float idle = std::sin(t * 1.2f - k * .7f);
        const int from = 52 + k * 24;
        if (stage == INTRO) {
            static const char* const letter[5] = {"P", "U", "S", "H", "!"};
            out = s < from;
            y = s < from + 60 ? 46 : s < 290 ? 40 : 2;
            on = s > from + 22 && s < from + 62;
            if (s == from + 26) { tank->say(letter[k], 12 + k * 24, 110, k == 4 ? 1 : 3, Tank::STAY, 22, 9999); snd::play(SFX_SQUIRT, 1, .9f + k * .07f, (k - 2) * .3f); }
            if (s == 262) tank->hush();
            bow = pulse(s, 284 + k * 5, 26);
        } else if (stage == FIGHT) {
            const u8 n = q.nozzle[k];
            const float held = q.plugged == k ? q.plug / (float)q.hold() : 0;      // buried: it swells, shakes and presses back
            y = n == 2 ? q.mouth() - 6 - 8 * held + 2.5f * held * std::sin(t * 34) : n == 1 ? 40 + 6 * std::sin(q.t * .5f + k) * smooth(90, 128, q.t) : n == 3 ? q.mouth() - 8 : 2 + 3 * idle;
            on = n == 2 ? 1 - .7f * held : 0; fat = n == 3 ? 1 : 1.25f * held;
            if (held && q.plug % 45 == 1) snd::play(SFX_STRAIN, .6f + .4f * held, .85f + held * .6f, (k - 2) * .3f);
            if (n == 2 && q.phase == Boss::ACT && q.t == 1) snd::play(SFX_SQUIRT, .9f, .9f + k * .05f, (k - 2) * .3f);
            if (q.phase == Boss::LAST) y = 34 + 20 * std::fabs(std::sin(t * 3 + k)), on = .35f;      // all of them at once, coughing
            if (burst && k == sore) {                                     // nowhere to go but back: the swelling climbs, a joint gives, and it hangs there
                const float slack = smooth(36, 52, pain);
                y = q.mouth() - 8 - 14 * smooth(0, 30, pain) + 3 * std::sin(pain * 1.9f) * (1 - slack) + 20 * slack * (1 - smooth(84, 112, pain));
                x += slack * 7 * std::sin(pain * .22f) * (1 - smooth(50, 100, pain));
                on = 0; fat = pain < 36 ? 1.7f : 0;
                at[k] += ((pain < 4 ? .90f : .66f) - at[k]) * (pain < 4 ? .5f : .08f);
                if (pain == 36) { snd::play(SFX_BURST, 1, 1, (k - 2) * .3f); tank->bump(1.4f); }
                if (pain >= 36 && pain < 78) { const V3 j = along(up[k].p, 6, .66f); for (int i = 0; i < 5; i++) {      // two jets out of the crack, weaker as the pressure goes
                    const float side = i & 1 ? 1.f : -1.f, push = (1 - (pain - 36) / 46.f) * (.75f + .5f * rnd(pain * 3 + i));
                    drip(acrossOf(j) - TX + side * 4, std::max(1.f, downOf(j) - TY), side * 2.9f * push, -1.5f * push + .4f * rnd(pain + i * 7), 1, 200);
                } }
                if (pain > 50 && pain < 84 && pain % 2) puff(acrossOf(up[k].p[5]) + (rnd(pain) - .5f) * 8, downOf(up[k].p[5]) + 5, 0, .5f, choke[std::clamp(hits - 1, 0, 2)]);      // and the sand that stopped it runs out
            } else if (burst) {                                           // the ones beside it shy away from it
                const float shy = smooth(28 + 3 * std::abs(k - sore), 42 + 3 * std::abs(k - sore), pain) * (1 - smooth(76, 112, pain));
                x += (k < sore ? -1 : 1) * 7 * shy; y -= std::max(0.f, y - 4) * shy; on *= 1 - shy;
            } else at[k] += (.62f - at[k]) * .1f;
        } else {                                                          // they tie themselves up, run dry one by one, bow and go in
            const float knot = smooth(8, 50, s) * (1 - smooth(108 + k * 8, 142 + k * 8, s));
            x += (60 + (k - 2) * 5 + 16 * std::sin(s * .07f + k * 1.26f) - x) * knot;
            y = 40 + 14 * knot * std::cos(s * .07f + k * 1.26f);
            on = s > 118 + k * 12 && s < 160 + k * 12 ? .9f : 0;          // one clean rinse, one after the other
            bow = pulse(s, 222 + k * 5, 24);
            out = s > 240 + k * 5;
            if (s == 120 + k * 12) snd::play(SFX_SQUIRT, .7f, 1 + k * .05f, (k - 2) * .3f);
            if (s == 160 + k * 12) snd::play(SFX_CLANK, .7f, .9f + k * .06f, (k - 2) * .3f);
        }
        if (over) out = 1;
        spray[k].go(over ? 0 : on, .06f, .78f);
        swell[k].go(fat, .07f, .82f);
        box[0].x = 0;
        water |= spray[k].x > .3f;
        const float ex = TX + x + 2 * idle, ey = TY + y + 26 * bow - 150 * out, root = 146 + k * 27.f, bend = NECK_BEND[k];
        const V3 p[6] = {px(root, -40 - 130 * out, 14), px(root + bend * .3f, -14 - 130 * out, -6), px(root + bend, std::min(4.f, ey - 30), -34), px((root + ex) / 2 + bend, (ey + 4) * .5f - 12, -44), px(ex, ey - 13, -34), px(ex, ey - 1, -26)};
        move(up[k], p, 6, fat ? .02f : .035f, .82f);
        if (on > .02f) {                            // five holes in the plate; what comes out is as much as the tap is open
            const float mx = acrossOf(up[k].p[5]) - TX, my = downOf(up[k].p[5]) - TY + 6, sway_ = up[k].v[5].x * .25f;
            for (int i = 0; i < 5; i++) if (rnd(s * 5 + i + k * 13) < std::min(.62f, 1.15f / open_) * spray[k].x) drip(mx + (i - 2) * 3, my + rnd(s + i) * 2, sway_ + (i - 2) * .09f + (rnd(s * 3 + i) - .5f) * .10f, 1.5f + .5f * rnd(s * 7 + i), 1, 200);
        }
        mouthY[k] = 0;
        for (int r = 0; r < VISIBLE && !mouthY[k]; r++) if (b.cell(std::clamp((int)q.swayX(k), 0, W - 1), RIM + r) && r > y) mouthY[k] = r;
        if (!mouthY[k]) mouthY[k] = VISIBLE;
        if (stage == INTRO) mouthY[k] = 100;
        noz[k] = q.nozzle[k];
        if (stage == FIGHT && q.nozzle[k] == 1 && q.t % 26 == k * 5) drip(x, y + 4, 0, .1f, 1, 200);
    }
    bool landing = false;
    for (int k = 0; k < 5; k++) {                                         // it has to fall through the tank and soak down before any comes out below
        Stream& r = run_[k];
        const bool open = spray[k].x > .3f && stage == FIGHT;
        r.wait = std::clamp(r.wait + (open ? 1 : -2), 0, 80);
        if (r.wait >= 80 && r.head <= 0) r.head = .02f, r.tail = 0, r.x = 100 + std::clamp(acrossOf(up[k].p[5]) - TX, 14.f, W - 8.f);
        if (r.head > 0) r.head = std::min(1.f, r.head + .012f + r.head * .055f);
        if (r.head > 0 && r.wait == 0) r.tail += .012f + r.tail * .055f;      // the end of the stream falls too
        if (r.tail >= 1) r.head = r.tail = 0;
        landing |= r.head >= 1;
    }
    level.go(over ? 0 : stage == FIGHT && q.phase == Boss::LAST ? .8f : landing && stage != INTRO ? 1 : stage == FIGHT ? .25f : 0, .002f, .92f);
}
void Fight::drawNecks() {
    for (int k = 0; k < 5; k++) {
        const V3* p = up[k].p;
        const float f = swell[k].x;
        auto thick = [&](float u) { return 3.9f + 5.5f * f * bump(u, at[k], .16f) + .5f * f * std::sin(u * 60 + t * 30) * (u > .35f && u < .9f); };
        limb(p, 6, 26, 7, thick, [](float) { return CHROME; }, 1.3f);
        ringRound(p, 6, .30f, [&](float u) { return thick(u) + .5f; }, .03f);
        put(plate, p[5] + V3{0, -5, 0}, -up[k].v[5].x * .06f, -.35f, 1, .8f);
    }
}

// ---- 3. KEEP DRY ----
// Thin tubes creep in from both sides and bleach the words, letter by letter.
void Fight::tubes(const Boss& q) {
    if (stage == INTRO) {
        if (s == 4) { tank->say("KEEP", W / 2, 88, 3, Tank::STAY, 22, 9999); tank->say("DRY", W / 2, 118, 1, Tank::STAY, 22, 9999); }
        if (s > 140 && s < 290) { const int c = (int)((s - 151) * .85f); tank->tint(c - 8, c + 2, 0); if (s % 16 == 0) snd::play(SFX_DRY, .5f, 1.2f + rnd(s) * .3f); }
        if (s == 312) tank->hush();
    }
    if (q.paintT && q.painted) { painted = (u8)q.painted; if (front.x < .03f && pain > 150) dye = painted; }
    if (q.hit) dye = choke[std::clamp(hits - 1, 0, 2)];
    if (q.hit) bucket.stain(hits - 1, dye);
    // One column of liquid from the bucket to the ends in the tank: up the lower tubes (0 to .5), down the upper ones (.5 to 1). It is bleach
    // from `tail` to `head`, and dye as far as `front` has come. Everything the tubes do waits for it.
    const bool hurting = pain < 170 || last, paint_ = q.painted && q.paintT, lost = over && stage != WIN;
    const bool need = !lost && (stage == INTRO ? s > 42 && s < 292 : stage == FIGHT && (q.phase == Boss::WARN || q.phase == Boss::ACT || paint_ || hurting));
    bool wetEnd = false, inside = false;                                  // is there an end in the bleach; is there one still below the rim
    for (int j = 0; j < 7; j++) if (low[j].n) { wetEnd |= low[j].p[4].y < bucket.top(); inside |= low[j].p[4].y < Bucket::EDGE + 5; }
    dip.go(need && bucket.open() > .72f ? 1 : 0, need ? .04f : .06f, .80f);
    const bool sucks = need && wetEnd && tail <= 0 && ((stage == INTRO && s < 288) || (stage == FIGHT && (q.phase == Boss::WARN || q.phase == Boss::ACT || (pain < 170 && !last))));
    const float before = head, pull = stage == INTRO ? 1 / 38.f : 1 / 62.f;
    if (sucks) head = std::min(1.f, head + pull);
    if (head > 0 && (tail > 0 || (!wetEnd && !need))) {                   // out of the bleach: air follows it up. The word on the glass drinks the last of it
        const float to = stage != WIN ? 1 : s < 60 ? .5f : .5f + .5f * smooth(60, 232, s);
        tail = std::min(to, tail + 1 / 44.f);
    }
    if (tail >= 1) head = tail = front.x = 0;
    const bool colour = pain < 250 || last || stage == WIN;
    if (colour && wetEnd && bucket.stew() > .35f && pain < 999) front.x = std::min(head, front.x + 1 / 50.f);
    if (q.hit) letT = -1;
    if (letT >= 0) letT++; else if (pain < 999 && (front.x > .97f || pain > 160)) letT = 0;      // the colour has come out at the far end
    const bool drinks = sucks && (before < 1 || q.phase == Boss::ACT || stage == INTRO || pain < 120);
    flow += before < 1 && head > before ? head - before : tail > 0 && stage != WIN ? 1 / 44.f : drinks ? .5f / 62 : 0;      // bubbles run along with it, no faster than it does
    flowing += ((drinks ? 1.f : 0.f) - flowing) * .12f;
    bucket.update(below->pump, in.x, need || inside, drinks, hits, dye, colour, t);      // the lid waits for the last of them
    for (int k = 0; k < 12; k++) {
        const bool right = k & 1;
        const float side = right ? 1.f : -1.f, y0 = 24 + (k / 2) * 27.f + rnd(k) * 12, a = 5 + 13 * rnd(k + 5), w = std::sin(t * (1 + rnd(k) * .6f) + k) * 3;
        const float rx = right ? TX + W + 6 : TX - 6;
        float ex = rx - side * (7 + 5 * rnd(k + 1)), ey = y0 + 12, out = 0;
        auto over_ = [&](float x, float y, float off) { ex = TX + std::clamp(x + side * (3 + a * .95f) + w * .3f, 5.f, W - 5.f); ey = TY + y - off - (6 - k / 2) * (off < 9 ? .8f : 4.f) - rnd(k + 3) * (off < 9 ? 2 : 5); };      // close together where they dig
        const bool second = hits && k % 4 > 1;
        if (stage == INTRO) {
            out = s < 40 + k * 6;
            if (s > 128 && s < 300) over_(((s - 140) * .85f), 84, 12);
            if (s > 300) out = 0;
        } else if (stage == FIGHT) {
            if (q.phase == Boss::WARN) over_(second ? q.x2 : q.x, q.y, 34 + 12 * smooth(104, 134, q.t));
            if (q.phase == Boss::ACT) over_(second ? q.x2 : q.x, q.y, hits == 2 && k % 3 == 0 ? -7 : 15);
            if (q.phase == Boss::LAST && letT > k * 4) over_(60, 74, 10 + 6 * std::sin(t * 9 + k));                     // tangled up
            if (pain < 999 && letT <= k * 4) over_(second ? q.x2 : q.x, q.y, 9 - 6 * (letT < 0 ? 0 : pulse(letT, k * 4 - 6, 7)));      // the colour comes up to them, they cannot stand it, and let go one by one
            if (letT == k * 4 + 1 && pain < 999) {
                snd::play(SFX_POP, .6f, 1.7f - k * .04f, side * .5f); snd::play(SFX_DRIP, .8f, 1, side * .5f);
                const V3 e = up[k].p[5];
                for (int i = 0; i < 6; i++) puff(acrossOf(e), downOf(e), side * (.4f + rnd(i + k * 9) * 1.8f), -1.6f * rnd(i * 3 + k), dye);
            }
        } else {
            const int off = 60 + k * 14;                                  // they let go one after another
            if (s < off && tank->letters() == 6) { ex = TX + tank->letterX(k / 2 % 3 + (right ? 3 : 0)) + (k / 6 ? 3.f : -3.f); ey = TY + signY() - (s < 46 ? 30 : 30 - 17 * smooth(46, 60, s)); } else { out = 1; if (s == off) snd::play(SFX_POP, .8f, 1.2f + k * .05f, side * .5f); }
        }
        if (over) out = 1;
        const float lift = out * (y0 + 90), reach = std::clamp(std::fabs(ex - rx) / 34 - .4f, 0.f, 1.f);
        const float hx = rx - side * (k / 2 % 3) * 3.4f, turnY = std::min(y0, ey - 6);      // where it leaves the edge of the tank
        const V3 p[6] = {px(hx + side * 3, -34 - lift, 10), px(hx, std::min(-4.f, turnY * .4f - 20) - lift, -8 - k), px(hx - side * 2 * reach, turnY * .55f - 6 + w * .4f - lift, -20 - k), px(hx + (ex - hx) * .28f * reach + w * .5f, turnY - 16 * reach - 10 * (1 - reach) - lift, -32 - k), px(hx + (ex - hx) * (.9f * reach + .4f * (1 - reach)), ey - 15 - 5 * rnd(k + 2) - lift, -36 - k), px(ex, ey - lift, -26 - k)};
        move(up[k], p, 6, .018f + .012f * rnd(k + 8), .84f);
        const bool busy = head >= 1 && tail < .5f && ((stage == FIGHT && q.phase == Boss::ACT) || (stage == INTRO && s > 136 && s < 296));      // nothing drips before it has got there
        blow[0].x = 0;
        if (busy && stage == FIGHT && (s + k * 5) % 11 == 0) { const V3 e = up[k].p[5]; drip(acrossOf(e) - TX, downOf(e) - TY + 6, (rnd(s + k) - .5f) * .3f, .5f, 1, 120); }
        if (busy && stage == INTRO && (s + k * 7) % 22 == 0) puff(TX + (up[k].p[5].x - px(TX, 0).x) / (px(TX + 1, 0).x - px(TX, 0).x), TY + (px(0, TY).y - up[k].p[5].y) / (px(0, 0).y - px(0, 1).y) + 6, 0, .3f, 0, 34);
    }
    for (int i = 0; i < q.took; i++) if (i % 4 == 0) bleach(TX + q.tookX[i], TY + q.tookY[i], q.tookColor[i], s * 3 + i);
    if (stage == INTRO && s > 158 && s < 282 && s % 2) bleach(TX + (s - 151) * .85f, TY + (s % 4 > 1 ? 80 : 108) + 14 * rnd(s), s % 4 > 1 ? 3 : 1, s);
    for (Fizz& f : fizz) if (f.life) { f.life--; if (f.kind == 1 && f.life > 6) f.y -= .5f; if (f.kind == 2) f.y -= .62f; }
    const float in_ = over || (stage == INTRO && s < 20) || (stage == WIN && s > 70) ? 0.f : last ? 1.35f : 1.f;
    camedown = std::clamp(camedown + (in_ > 0 ? 1 : -1), 0, 80);
    away.go(in_ > 1 ? in_ : smooth(0, 80, camedown), .05f, .76f);
    static constexpr u8 TURN[7] = {2, 5, 0, 3, 6, 1, 4};                  // they come down one after another
    for (int j = 0; j < 7; j++) {
        const float mine = away.x < 1 ? smooth(.07f * TURN[j], .07f * TURN[j] + .56f, away.x) : away.x;
        const float x = 128 + j * 25.f + rnd(j) * 10, y = (44 + rnd(j + 3) * 60) * std::min(1.2f, mine) - 60 * (1 - std::min(1.f, mine)), w = std::sin(t * 1.4f + j) * 5;
        V3 p[5] = {room(x, -60, 270), room(x + 6, std::min(6.f, y - 40), 268), room(x - 7 + w * .5f, y * .55f - 6, 266), room(x + 7 + w, y * .85f - 3, 264), room(x + w, y, 262)};
        if (const float d = std::clamp(dip.x, 0.f, 1.05f) * smooth(.3f, .8f, away.x); d > .01f) {      // bent over the rim and down into it, and it tugs while it drinks
            const float to = Bucket::X + (j - 3) * 9.5f + rnd(j + 2) * 4 + w * .3f, z = 262 + (j % 3) * 8, gulp = 2 * flowing * std::sin(t * 9 + j * 1.9f);
            const V3 e = {(to - 160) * z / 320, bucket.top() - 5 + gulp * .5f, z};
            const V3 r[5] = {p[0], room(mixf(x, to, .25f) + 5, 20, 268), room(mixf(x, to, .6f) - 6 + w, 74 + gulp, 266), room(to + (j < 3 ? -5 : 5), 128 + gulp, z), e};
            for (int i = 1; i < 5; i++) p[i] = mix(p[i], r[i], std::min(1.f, d));
        }
        move(low[j], p, 5, .03f, .84f);
    }
}
// What is in the tubes that far along, or 0 where they are empty. Its two ends are ragged from tube to tube.
u32 Fight::juice(float at_, float odd) const {
    const float e = .03f * odd * (head < 1);
    if (at_ > head - e || at_ < tail + .03f * odd * (tail > 0) || head <= 0) return 0;
    if (at_ < front.x) return kInk[dye];
    return part((at_ - flow) * 11 + 900 + odd) < .40f ? 0xFFFFFFF4 : 0xFF8CF4DA;
}
void Fight::drawTubes() {
    for (int k = 0; k < 12; k++) {
        const int stain = k % 3 < hits && (pain > 150 || k % 3 < hits - 1) ? choke[k % 3] : 0;      // a third of them never get clean again
        const V3* p = up[k].p;
        limb(p, 6, 20, 3, [](float) { return 1.5f; }, [&](float u) { const u32 c = juice(.5f + .5f * u, rnd(k)); return c ? c : stain && u > .30f ? kInk[stain] : 0xFFD6D8C4; }, .2f, 1, false);
        limb(p, 6, 20, 5, [](float u) { return u > .93f ? 3.6f : 2.9f; }, [](float) { return 0xFFFFFCF0; }, 1.2f, .42f);
        capOn(p, 6, .88f);
    }
}

// ---- 4. DO NOT SQUEEZE ----
// A flat skin flops over the rim, and is pumped up bit by bit. It squeezes from the side and fills the room it makes.
void Fight::coil(const Boss& q) {
    float grip = 0, out = 0, hang = 0, k = .03f;
    float full = 1 - .20f * hits;
    if (q.hit) burst = q.blow;                                            // hit where it was blown up, or where it held on
    if (stage == INTRO) {
        if (s == 4) tank->say("DO NOT", W / 2, 84, 4, Tank::STAY, 22, 9999);
        if (s == 14) tank->say("SQUEEZE", W / 2, 110, 1, Tank::STAY, 22, 9999);
        out = s < 60;
        hang = 1;
        k = s < 96 ? .05f : .03f;
        full = s < 110 ? .16f : std::min(1.f, .16f + .84f * smooth(110, 250, s));
        if (s > 110 && s < 250 && s % 24 == 0) { snd::play(SFX_PUMP, 1, .85f + (s - 110) * .0025f); knock.v += .10f; }
        if (s == 88) { snd::play(SFX_SLAP); tank->bump(1.5f); tank->hush(); }
        if (s > 290) hang = 1 - smooth(290, 330, s);
    } else if (stage == FIGHT) {
        grip = q.phase == Boss::ACT && !q.blow ? 1 : 0;
        hang = q.phase == Boss::WARN && !q.blow ? .8f : 0;
        if (q.phase == Boss::WARN && !q.blow && q.t % 34 == 0) { knock.v += .06f; snd::play(SFX_PUMP, .9f, .9f + q.t * .0025f); }
        if (grip && (q.t == 29 || q.heave == 2 || q.heave == 42)) snd::play(SFX_SQUEAK, 1, .9f + .3f * rnd(q.t), .3f);
        if (grip) full += .10f - (q.gasp > 40 ? .20f : 0);
        if (q.blow) {                                                     // its end comes up under the grate, below the heap, and it blows itself up there
            if (q.phase == Boss::WARN && q.t > 40 && q.t % 9 == 0) { tank->grate.push(q.blobX - 7, .08f); tank->grate.push(q.blobX + 7, .08f); if (q.t % 27 == 0) snd::play(SFX_SLAP, .5f, .7f + .1f * rnd(q.t)); }
            if (q.phase == Boss::ACT && q.pokes() && q.pokeT < Boss::TELL && q.pokeT % 5 == 1) { tank->grate.push(q.blobX - 7, .09f); tank->grate.push(q.blobX + 7, .09f); if (q.pokeT == 6) snd::play(SFX_SLAP, .5f, .9f + .2f * rnd(q.t)); }
            if (q.pumped) { snd::play(SFX_PUMP, 1.1f, .8f + q.blobH * .009f); knock.v += .06f; swallow = 0; tank->bump(-.8f); }
            if (q.squeezed) {
                snd::play(SFX_SQUEAK, 1.1f, 1.25f - q.blobH * .008f); snd::play(SFX_POP, .8f, .6f);
                tank->bump(2.2f);
                tank->grate.rattle(.10f);
                for (int i = 0; i < 14; i++) puff(TX + q.blobX + (i - 6.5f) * 3.5f, TY + VISIBLE - 4 - rnd(i + s) * q.blobH, (i - 6.5f) * .28f, -.6f - rnd(i * 3 + s) * 1.6f, 0, 34);
            }
        }
        if (swallow < 1.3f) swallow += .055f;
        if (q.eased) {
            snd::play(SFX_SQUEAK, 1, 1.2f);
            knock.v -= .10f;
        }
        if (pain < 110) {                                                 // its suckers let go one by one, from the hand up, and the air goes out of it
            k = .06f; hang = 0;
            full -= .34f * smooth(40, 60, pain) * (1 - smooth(84, 110, pain));
            if (pain < 48 && pain % 6 == 3 && !burst) {
                snd::play(SFX_POP, 1.2f, .75f + pain * .016f, .3f);
                const V3 e = along(up[0].p, 8, .93f - pain * .0125f);
                for (int i = 0; i < 6; i++) puff(acrossOf(e) - 9, downOf(e), -.6f - 1.6f * rnd(i + pain), (rnd(i * 5 + pain) - .6f) * 2, 0, 26);
            }
        }
        else if (q.phase == Boss::LAST) { hang = 1; full = .42f + .05f * std::sin(t * 5); k = .014f; }
    } else {
        full = std::max(.12f, .42f * (1 - s / 190.f));
        if (s == 1) snd::play(SFX_POP, 1.4f, .7f);
    }
    if (over && stage != WIN) out = 1;
    knock.go(0, .06f, .84f);
    air.go(full, .02f, .84f);
    leave.go(out, .025f, .80f);
    const float sway = std::sin(t * 1.4f) * 3, L = 290 * leave.x, gx = TX + wide + (W - wide) * .5f + 1;
    // resting over the corner of the rim, hanging in front of the glass, or pushing the wall
    const V3 rest[8] = {px(352, -70, 10), px(326, -58, 6), px(300, -44, 0), px(280, -32, -8), px(264, -22, -18), px(250, -12, -26), px(238, -4 + sway * .5f, -30), px(228, 6 + sway, -30)};
    const V3 down[8] = {px(340, -66, 10), px(306, -48, 6), px(276, -26, -6), px(250, 4, -26), px(222 + sway, 36, -36), px(196 + sway * 1.5f, 72, -38), px(186 + sway * 2, 108, -36), px(206 + sway * 2, 128, -32)};
    const V3 push[8] = {px(330, -70, 10), px(300, -46, 4), px(gx + 10, -14, -8), px(gx + 1, 34, -22), px(gx + sway * .3f, 88, -24), px(gx + 1, 142, -24), px(gx - 1, 190, -26), px(gx - 16, 214 + sway, -34)};
    V3 p[8];
    for (int i = 0; i < 8; i++) {
        p[i] = mix(rest[i], down[i], hang);
        if (grip) p[i] = push[i];
        if (stage == FIGHT && pain < 110) {
            const float off = smooth(3 + (7 - i) * 6, 17 + (7 - i) * 6, pain), flail = smooth(44, 56, pain) * (1 - smooth(82, 108, pain)) * i * i * .8f;
            p[i] = mix(burst ? rest[i] : push[i], mix(rest[i], down[i], .8f * (1 - smooth(82, 110, pain))), off);      // it hangs in front of the glass until the air is out
            p[i].x += flail * std::sin(pain * .42f - i * .5f); p[i].y += flail * .7f * std::cos(pain * .35f - i * .4f);
        }
        if (stage == WIN) {                                               // let go: it shoots about like a balloon, end first, and out over the top
            const float a = std::max(0.f, s - (7 - i) * 3.f) * .085f, big = 1 - smooth(150, 230, s), up_ = smooth(170, 260, s) * 420;
            p[i] = px(200 + 95 * big * std::sin(a * 1.7f + .6f), 96 + 70 * std::sin(a * 2.6f) * big - up_, -40 + 12 * std::cos(a));
        }
        p[i].y += L;
    }
    if (stage == WIN) k = .06f;
    move(up[0], p, 8, k, .80f);
    const bool under = stage == FIGHT && ((q.blow && (q.phase == Boss::WARN || q.phase == Boss::ACT)) || q.blobH > 3);
    const float in = !over && (under || last > 10 || (stage == WIN && s < 24)) ? 1 : 0;
    away.go(in, .02f, .82f);
    const float r = -230 * (1 - away.x), j = std::sin(t * 1.1f) * 4;
    const V3 u[7] = {room(290, -60 + r, 268), room(276, -8 + r, 264), room(246 + j, 42 + r, 256), room(222 + j, 92 + r, 250), room(190 + j, 124 + r, 248), room(158 + j, 118 + r, 248), room(138 + j, 96 + r, 248)};
    const float bx = 100 + q.blobX, push_ = under ? 5 * std::sin(q.t * .7f) * (q.phase == Boss::WARN ? smooth(40, 60, q.t) : 0) : 0;
    const V3 v[7] = {room(332, 214, 262), room(300 + j, 172, 258), room(250 + j, 142, 256), room(mixf(bx, 215, .55f), 112, 256), room(mixf(bx, 200, .1f) + j, 74, 260), room(bx + j * .4f, 34, 272), room(bx, -8 + push_ + 60 * (1 - away.x), 284)};
    blobHigh += (q.blobH - blobHigh) * .35f; atBlob += (q.blobX - atBlob) * (q.blobH ? .6f : .22f);
    blobW_ += ((q.blobH ? Boss::blobW(q.blobH) - 1 : 0) - blobW_) * .3f;
    beneath.go(under, .02f, .84f);
    V3 at[7];
    for (int i = 0; i < 7; i++) at[i] = mix(u[i], v[i], std::clamp(beneath.x, 0.f, 1.f));
    move(low[0], at, 7);
    wheel += stage == WIN ? .22f : 0;
}
void Fight::drawCoil() {
    if (wide < W) wideBy(slab, px(TX + wide + (W - wide) * .5f, TY + VISIBLE / 2, 18), (W - wide) / 36.f, .1f);      // the wall has come in
    const V3* p = up[0].p;
    const float full = std::max(.08f, air.x + knock.x), run = stage == INTRO ? (air.x - .16f) / .84f * 1.5f : 2;      // pumped up from the top down
    auto thick = [&](float u) {
        const float w = part(u * 22), flat = stage == INTRO ? .16f + (full - .16f) * std::clamp((run - u) * 3, 0.f, 1.f) : full;
        return (21 - 12 * u) * flat * (1 - .13f * bump(std::min(w, 1 - w), 0, .10f)) * (u > .96f ? std::sqrt(std::max(.02f, (1 - u) * 25)) : 1);
    };
    limb(p, 8, 111, 10, thick, [](float u) { return part(u * 11 + .2f) < .36f ? RED : ENAMEL; }, .45f);
    cups(p, 8, 19, .20f, .93f, thick);
}

// ---- 5. LOST PROPERTY ----
// The rope fishes something out of the box down there, brings it up here, and knocks the word over with it.
void Fight::lane(const Boss& q, const Board& b) {
    float x = TX + 40, y = -46, out = 0, k = .035f, wind = 0;
    const float sx = std::sin(t * 1.5f) * 3, sy = std::sin(t * 1.1f + 1) * 2;
    if (stage == INTRO) {
        if (s == 4) { tank->say("LOST", W / 2, 92, 1, Tank::STAY, 22, 9999); gapX = tank->lose("LOST", 1); tank->say("PROPERTY", W / 2, 118, 3, Tank::STAY, 18, 9999); }
        out = s < 164;
        // Its own name has lost its O. What it has fished out of the box fits: it hangs it in the gap, and thinks it over.
        // Then it draws back, and swings it right through the words: the long one first, the other on the way back. All of it goes down into the box
        const float put_ = 1 - smooth(244, 264, s), one = smooth(270, 288, s), two = smooth(306, 322, s), swing = one - two;
        x = mixf(TX + 118 * (1 - smooth(328, 344, s)) + 60 * smooth(328, 344, s) - 116 * swing, TX + gapX, put_);
        y = mixf(84 + 34 * std::sin(one * (float)M_PI) + 6 * std::sin(two * (float)M_PI) - 6 * one, TY + 92 - 30 * (1 - smooth(196, 222, s)), put_);
        if (s > 340) y = -90;
        k = s > 264 && s < 330 ? .30f : s > 340 ? .06f : .07f;
        if (s == 230) { snd::play(SFX_KNOCK, .9f, 1.3f); snd::play(SFX_YES, .5f); tank->bump(1.1f); below->mii[0].hop(1.4f); cheer = std::max(cheer, 34); }
        const float at_ = cx - TX, by = at_ - beaten;
        if (((s > 268 && s < 300) || (s > 306 && s < 332)) && std::fabs(by) > 1.2f) {
            Tank::Taken g[60];
            const bool lower = s < 303;
            int n = 0;
            for (int part_ = 0; part_ < 6; part_++) {                     // everything between where it was and where it is
                const int m = tank->take((int)std::min(beaten, at_) - 9, (int)std::max(beaten, at_) + 10, lower ? 106 : 72, lower ? 132 : 106, 60, g);
                for (int i = part_ % 2; i < m; i += 2) {
                    const float r = rnd(nextBit * 7 + i), v = rnd(nextBit * 3 + i * 5);
                    puff(TX + g[i].x, TY + g[i].y, std::clamp(by, -9.f, 9.f) * (.18f + .62f * r) + (v - .5f), -.4f - 2.9f * v * (1 - .4f * r), g[i].c, 110);
                }
                n += m;
                if (m < 60) break;
            }
            if (n > 20 && !struck) { struck = true; snd::play(SFX_SLAP); snd::play(SFX_SPLAT, .9f, lower ? .9f : 1.1f); snd::play(SFX_RATTLE, .8f); tank->bump(2.4f); below->mii[0].hop(.7f); }
        }
        if (s == 303) struck = false;
        beaten = at_;
        if (s == 334) tank->hush();
    } else if (stage == FIGHT) {
        const int hold = q.holding;
        if (hold && hold != carried && cy < -20) { carried = (u8)hold; from = q.x < W / 2 ? 1 : -1; hang.x = hang.v = 0; }      // picked while it is out of sight
        if (q.phase == Boss::WARN) {                                      // it is let down, swings, and hangs still over the spot
            const float u = q.t / (float)std::max(1, q.len), swing = q.plant ? 0 : smooth(.20f, .34f, u) * (1 - smooth(.62f, .84f, u));      // or it winds itself up until it kinks
            if (q.plant) { wind = smooth(.26f, .90f, u); if (q.t == 36) snd::play(SFX_CREAK); }
            x = TX + std::clamp(q.x + 24 * swing * std::sin((u - .20f) * 22), 20.f, W - 20.f); y = u < .12f && hold != carried ? -70 : TY + HANG_Y - 5 * swing;
            k = u > .8f ? .09f : .05f;
        }
        if (q.phase == Boss::ACT) { x = TX + q.x + 8 * from; y = q.t < 30 ? TY + HANG_Y - 26 : -60; k = q.t < 30 ? .07f : .04f; }      // light again, its end springs up
        const float tug = pulse(pain, 54, 6) + pulse(pain, 70, 6) + pulse(pain, 86, 7);
        if (pain < 104) { x = TX + W / 2 + 6 * std::sin(pain * .2f); y = 40 - 26 * smooth(0, 12, pain) + 26 * smooth(12, 34, pain) - 44 * tug - 130 * smooth(92, 104, pain); k = .10f; }      // its other end is caught, down there
        else if (q.phase == Boss::HURT) { y = -90; k = .08f; }
        else if (q.phase == Boss::LAST) { x = TX + 60 + 26 * std::sin(t * 2.1f); y = 44; k = .02f; }          // feels about for something to throw
        if (q.thrown && q.nthings) {
            const Thing& a = q.things[q.nthings - 1];
            look[a.id] = {a.rot * SIXTEENTH + hang.x, std::round(cx) - TX - heart(a).x, std::round(cy) - TY - heart(a).y, a.rot};
            if (a.led) { drives = true; pulls = false; grip = thingH(a.kind, a.rot) * .5f - 1; bored = 0; }
            else snd::play(SFX_TOSS);
            carried = 0;
            snd::play(SFX_RATTLE, .6f, 1.1f);
        }
        for (int i = 0; i < q.nthings; i++) {
            Look& l = look[q.things[i].id];
            float d = q.things[i].rot * SIXTEENTH - l.a;
            while (d > (float)M_PI) d -= 2 * (float)M_PI;
            while (d < -(float)M_PI) d += 2 * (float)M_PI;
            if (l.rot != q.things[i].rot) {                               // the board turned it about the middle of its box, the picture turns about the middle of the thing
                Thing was_ = q.things[i];
                was_.rot = l.rot; l.rot = q.things[i].rot;
                was_.x += (s16)((thingW(was_.kind, l.rot) - thingW(was_.kind, was_.rot)) / 2); was_.y += (s16)((thingH(was_.kind, l.rot) - thingH(was_.kind, was_.rot)) / 2);
                l.x += heart(was_).x - heart(q.things[i]).x; l.y += heart(was_).y - heart(q.things[i]).y;
            }
            l.a += std::fabs(d) < .02f ? d : d * .16f; l.x *= .86f; l.y *= .86f;
        }
        if (quiet) quiet--;
        if (q.thud && !quiet) {                                           // it comes down: the sand it lands in goes up on both sides of it, as high as it is heavy
            quiet = 14;
            const float hard = std::clamp(q.thud / 70.f, .15f, 1.f);
            tank->bump(.4f + 1.5f * hard); snd::play(SFX_LAND, .45f + .5f * hard, 1.25f - .5f * hard);
            for (int i = 0, all = 8 + (int)(16 * hard); i < all; i++) {
                const int side = i & 1 ? 1 : -1, c = std::clamp(q.thudX + side * (9 + (int)(rnd(s + i) * 8)), 0, W - 1);
                int r = std::clamp(q.thudY - 12, 0, H - 1);
                while (r < H - 1 && (!(b.cell(c, r) & COLOR) || fixed(b.cell(c, r)))) r++;
                const u8 g = b.cell(c, r);
                if (!g || fixed(g)) continue;
                puff(TX + c, TY + r - RIM - 1, side * (.35f + rnd(s * 3 + i) * (.5f + hard)), -(.9f + rnd(s * 7 + i) * (1 + 2.2f * hard)), g & COLOR, 40);
            }
        }
        const int col = std::clamp(q.x, 2, W - 3);
        auto sandAt = [&](int r) { const u8 c = b.cell(col, std::min(H - 1, r)); return fixed(c) ? 0 : c & COLOR; };
        int top = 0;                                                      // where the sand begins there, whatever is still falling
        for (int deep = 0; top < VISIBLE && deep < 5; top++) deep = sandAt(RIM + top) ? deep + 1 : 0;
        if (top < VISIBLE) top -= 5;
        surf = drives || pulls ? surf + std::clamp(top - surf, -2.f, 2.f) : (float)top;
        if (drives) {
            const Thing* a = nullptr;
            for (int i = 0; i < q.nthings; i++) if (q.things[i].led) a = &q.things[i];
            if (a) {
                grip += (3 - grip) * .05f;
                tip = heart(*a).y + look[a->id].y - grip;
                const int from_ = RIM + HANG_Y - 14;
                wind = std::clamp((q.deep - a->y) / (float)std::max(20, q.deep - from_), 0.f, 1.f);
                if (tip + grip + 6 > surf) {                              // in the sand: it is flung out to both sides in turn as the thing goes round
                    if (bored++ == 0) tank->bump(.8f), snd::play(SFX_LAND, .8f, .8f);
                    if ((int)bored % 22 == 1) snd::play(SFX_BORE, .9f, .86f + .1f * (1 - wind) + bored * .001f);
                    const int c = sandAt(RIM + (int)surf + 2 + (int)(rnd(s) * 12));
                    if (s % 2 == 0 && c) { const float side = std::sin(twirl); puff(TX + col + 9 * side, TY + surf - 1, side * (.6f + rnd(s * 3) * .9f), -.7f - rnd(s * 5) * 1.3f, c, 40); }
                }
            } else {                                                      // it lets go, and is pulled out with a jerk
                drives = false; pulls = true; grip = 0;
                snd::play(SFX_POP, .9f, .7f); snd::play(SFX_RATTLE, .7f, 1.2f);
            }
        } else if (pulls) {
            const float was_ = tip;
            grip = std::min(grip + .5f, 8.f); tip -= grip;
            if (was_ > surf && tip <= surf) {                             // out of the sand, and some of it comes along
                tank->bump(-1.2f);
                for (int i = 0; i < 16; i++) { const int c = b.cell(std::clamp(col - 8 + i, 0, W - 1), std::min(H - 1, RIM + (int)surf + 3)); if (c && !fixed(c)) puff(TX + col - 8 + i, TY + surf - 1, (i - 7.5f) * .11f, -1.2f - rnd(i + s) * 1.8f, c & COLOR, 50); }
            }
            if (tip < -90) pulls = false;
        }
        if (drives || pulls) { x = TX + q.x; y = TY + std::min(tip, surf + 2) + 7; }
        if (q.thrown && q.nthings) sent &= (u8)~(1 << q.things[q.nthings - 1].id);
        if (q.fell && !over) { if (ndrop < 8) drop[ndrop++] = {0, q.fellKind, into(q)}; else drop[7] = {0, q.fellKind, into(q)}; cheer = std::max(cheer, 40); if (!q.hit && q.phase < Boss::HURT) { char w[8] = "1 MORE"; w[0] = (char)('0' + std::max(1, q.wants() - q.back)); tank->say(w, W / 2, 60, 1, Tank::QUICK, 20, 90); } }
    } else {
        x = TX + 60; y = (s < 90 ? 44 : 44 - (s - 90)) - 20 * (pulse(s, 34, 6) + pulse(s, 54, 6) + pulse(s, 74, 6));      // it shakes out all it still has
        out = s > 130;
        if (s == 1) shutting = false;
    }
    if (over) out = drives || pulls ? 0 : 1;                              // first out of the sand, then away
    leave.go(out, .022f, .81f);
    y -= 220 * leave.x;
    const bool held_ = stage == FIGHT && (drives || pulls);
    wound.go(wind, .05f, .74f);
    twirl += .02f + (drives ? .34f : .10f * wind);
    plumb.go((stage == FIGHT && (held_ || (q.phase == Boss::WARN && q.plant))) || (stage == INTRO && s > 176 && s < 246) ? 1 : 0, .05f, .72f);
    // down over the rim on one side, across, and a crook at the end that the thing hangs from
    const float arm = carried ? thingH(carried - 1, HANGS[carried - 1]) * .5f : 8, ey = y - arm + 1, up_ = 60 * leave.x, f_ = from;
    auto in_ = [](float v) { return std::clamp(v, TX + 3.f, TX + W - 3.f); };      // it never lies over the plates beside the tank
        V3 p[8] = {px(x + 56 * f_, std::min(-60.f, ey - 60) - up_, 8), px(x + 54 * f_, std::min(-30.f, ey - 40) - up_, -4), px(in_(x + 47 * f_), std::min(0.f, ey - 26), -22), px(in_(x + 36 * f_ + sx), ey - 6, -32), px(in_(x + 22 * f_ + sx), ey + 2 + sy, -38), px(in_(x + 11 * f_ + sx), ey - 6 + sy, -42), seen(x + 3 * f_, ey - 9, -44), seen(x, ey, -46)};
    if (plumb.x > .001f) for (int i = 0; i < 7; i++) p[i] = mix(p[i], seen(x + 2 * std::sin(t * 2 + i), std::min(-50.f, ey - 70) - up_ + (ey + up_ - std::min(-50.f, ey - 70)) * i / 7.f, -40), std::min(1.f, plumb.x));      // straight down through the hatch
    move(up[0], p, 8, k, .80f);
    if (held_) for (int i = 5; i < 8; i++) up[0].p[i] = mix(up[0].p[i], p[i], i == 5 ? .5f : 1), up[0].v[i] = {};      // its end is where the thing is
    const float ux = px(1, 0).x - px(0, 0).x, uy = px(0, 0).y - px(0, 1).y, far = px(0, 0).z;
    if (carried) {
        const V3 h = up[0].p[7];
        float nx = 200 + h.x * far / h.z / ux, ny = 120 - h.y * far / h.z / uy;
        const float settle = stage == FIGHT && q.phase == Boss::WARN ? smooth(.84f, .99f, q.t / (float)std::max(1, q.len)) : 0;
        hang.v += std::clamp((nx - hx) - (hang.x * 0), -6.f, 6.f) * .016f;      // the end of the rope moves on, the thing lags behind and swings
        hang.go(0, .022f, .955f - .12f * settle);
        hang.x = std::clamp(hang.x, -1.f, 1.f);
        hx = nx; hy = ny;
        cx = nx - std::sin(hang.x) * (arm - 1); cy = ny + std::cos(hang.x) * (arm - 1) + (stage == INTRO && s < 164 ? -300 : 0);
        cx += (TX + q.x - cx) * settle; cy += (TY + HANG_Y - cy) * settle;
        if (cy > -30) wrap(carried - 1, HANGS[carried - 1] * SIXTEENTH + hang.x + .07f * std::sin(t * 44) * wound.x * (1 - settle));      // it trembles with the strain
    } else cy = 120 - up[0].p[7].y * far / up[0].p[7].z / uy;                                  // empty: it can take the next thing once its own end is out of sight
    for (int i = 0; i < ndrop; i++) { const float was_ = drop[i].t; drop[i].t += 1 / 60.f; if (was_ < 1 / 1.7f && drop[i].t >= 1 / 1.7f) snd::play(SFX_TUMBLE); }      // as it lands among the rest
    // It is over, won or lost: everything still in the tank goes on through the grate, and what the rope had on it up there falls past the tank
    overT = over && stage != WIN ? overT + 1 : 0;
    if (stage == WIN || over) {
        for (int i = 0; i < q.nthings; i++) {
            const Thing& a = q.things[i];
            if (sent >> a.id & 1 || a.y + thingH(a.kind, a.rot) * .6f < H) continue;
            sent |= (u8)(1 << a.id);
            let(100 + a.x + thingW(a.kind, a.rot) * .5f, -4, a.kind, false, (rnd(a.id + s) - .5f) * 1.6f, 1.6f);
        }
        const int at_ = stage == WIN ? s - 40 : overT - 64, most = stage == WIN ? 3 : 2;
        if (at_ >= 0 && at_ % 20 == 0 && at_ / 20 < most) { const int i = at_ / 20; let(i == 0 ? TX - 34 : i == 1 ? TX + W + 38 : TX - 62, -30, (q.fellKind + 1 + i * 2) % sand::SHAPES_THROWN, true, i == 1 ? -.3f : .3f, 1); snd::play(SFX_RATTLE, .5f, 1.1f + .1f * i); }
    }
    tumble(visiting && (q.going || stage == WIN) && (stage == WIN ? s > 236 : overT > 170));
    // what came back lands in the box, the rope is after it at once, and the lid falls on it
    const bool caught = stage == FIGHT && pain >= 38 && pain < 92;
    const float pull = stage == FIGHT ? pulse(pain, 54, 6) + pulse(pain, 70, 6) + pulse(pain, 86, 7) : 0;
    // Its lid is in three leaves. Each hit brings one down on the rope, and it stays shut: what still stands open is what is left to do.
    // The next one sags a little further with everything that comes back. In an endless swim there is nothing to count: there they open again.
    const int mine = std::clamp((int)q.hits - 1, 0, 2);
    // The rope brings its box: lets it down, and lets go of it a hand above the floor
    const float was = sways;
    hung = sways = 0;
    float leans = 0;
    bool loosely = false;
    if (stage == INTRO) {
        constexpr int GO = 56, LANDS = 68;
        if (s <= 1) { in.x = 1; in.v = 0; came = 64; for (auto& l : leafs) l.x = 1, l.v = 0; }
        const float f = s - GO, a = s - LANDS;
        hung = s < GO ? 26 + 214 * (1 - smooth(2, 48, s)) + 1.5f * std::sin(s * .3f) * smooth(40, 50, s) : s < LANDS ? 26 - 26 * f * f / 144.f : std::max(0.f, 5 * std::sin(a * (float)M_PI / 11)) * (a < 11);
        sways = 7 * std::sin(s * .115f) * (1 - smooth(30, GO, s));
        leans = s < GO ? (sways - was) * .11f + sways * .006f : 0; loosely = s < LANDS;      // it swings about the rope, comes down on one edge, and rocks until it stands
        if (s == LANDS) tiltV += .022f;
        if (s == LANDS + 11) tiltV -= .008f;
        if (s == LANDS) { snd::play(SFX_SLAM, .9f, .75f); snd::play(SFX_BOX, .8f, .8f); below->mii[0].hop(1.5f); for (auto& l : leafs) l.v = -.035f; }
        if (s == LANDS + 11) snd::play(SFX_KNOCK, .5f, .7f);
        if (s == 6) snd::play(SFX_CREAK, .6f);
    }
    if (stage != INTRO) tilt = tiltV = 0;
    tiltV = (tiltV + (leans - tilt) * (loosely ? .05f : .14f)) * (loosely ? .90f : .86f); tilt += tiltV;
    for (int k = 0; k < 3; k++) {
        const bool held = caught && k == mine, down = stage == INTRO ? s < 76 + 9 * k : stage == WIN ? s > 12 + 9 * k || (!visiting && k < 2) : !visiting && k < std::min<int>(q.hits, 2) && !(k == mine && stage == FIGHT && pain < 126);
        const bool flung = stage == FIGHT && k == mine && q.hits && pain >= 90 && pain < 126;      // the rope tears itself out: the leaf flies up, and falls shut once it is gone
        const float sag = !visiting && stage == FIGHT && k == q.hits && q.back ? .12f + .26f * q.back / (float)q.wants() + .012f * std::sin(t * .09f) : 0;
        leafs[k].go(flung ? .12f : held ? .81f - .10f * pull : down ? 1 : sag, flung ? .10f : held ? .16f : down ? .05f : .03f, held ? .72f : .84f);
        if (leafs[k].x > 1) { leafs[k].x = 1; leafs[k].v *= -.3f; }          // on the rim
        if (down && !clicked[k] && leafs[k].x > .96f) { clicked[k] = true; if (stage == FIGHT) snd::play(SFX_BOX, .8f, 1.25f), below->mii[0].hop(.6f); }
        if (!down) clicked[k] = false;
        if (stage == INTRO && s < 70) clicked[k] = true;                    // it comes shut
        if (stage == INTRO && s == 76 + 9 * k) { leafs[k].v = -.09f; snd::play(SFX_BOX, .7f, 1.1f + .12f * k); }      // flicked open, one after the other: what stands open is what you have to shut
        latch[k].go(clicked[k] ? 1 : 0, .10f, .70f);
        if (leafs[k].x > .55f) below->pump.shutLids |= (u8)(1 << k); else below->pump.shutLids &= (u8)~(1 << k);
    }
    lid.x = stage == WIN ? std::min({leafs[0].x, leafs[1].x, leafs[2].x}) : leafs[mine].x;
    below->pump.bin(in.x > .97f && !(stage == INTRO && s < 72) && !(visiting && over), BOX - Pump::BINW / 2);
    if (caught && pain < 54 && !shutting && lid.x > .76f) { shutting = true; snd::play(SFX_BOX, .9f, 1.1f); below->mii[0].hop(.8f); }
    if (stage == WIN && !shutting && lid.x > .95f) { shutting = true; snd::play(SFX_BOX); below->mii[0].hop(1.4f); }      // heard when it is down, whenever that is
    if (!caught && stage != WIN) shutting = false;
    if (stage == FIGHT && (pain == 57 || pain == 73 || pain == 89)) snd::play(SFX_RATTLE, 1, .8f + pain * .004f), snd::play(SFX_BOX, .35f, 1.5f);
    // and the other end of it, down here
    const bool nose = stage == FIGHT && pain > 8 && pain < 92, digs = stage == INTRO && ((s > 96 && s < 114) || (s > 130 && s < 148)), dip = digs || nose, gone = (over && stage != WIN) || (stage == INTRO && s > 158);      // once it is rolled up on the lid it stays there
    peel.go(stage == WIN && s > 60 ? 1 : 0, .02f, .84f);
    away.go(gone ? 0 : stage == INTRO ? s > 26 : stage == WIN || last > 1 || nose ? 1 : .55f, nose ? .05f : stage == INTRO ? .018f : .025f, .82f);
    const float r = -240 * (1 - away.x), j = std::sin(t * 1.2f) * 4, d = dip ? 34.f + (digs ? 5 * std::sin(s * .55f) : 0) : stage == INTRO ? -20.f : stage == FIGHT && !last ? 0 : 8;
    const float at_ = nose ? (mine - 1) * 35.f : stage == INTRO ? (s < 96 ? -35.f + 35 * std::clamp((s - 72) / 9, 0, 2) : s < 128 ? 24.f : -2.f) + 9 * (digs ? std::sin(s * .30f) : 0) + 5 * std::sin(s * 1.1f) * pulse(s, 121, 7) : last || stage == WIN ? 35.f : 20.f;      // into the third that shuts on it
    V3 u[7] = {room(330, -60 + r, 268), room(308, -4 + r, 264), room(268 + j, 38 + r, 258), room(256 + j, 78 + r, 254), room(226 + j + at_ * .6f, 106 + r, 256), room(BOX + 8 + j + at_, 116 + r + d * .5f, 260), room(BOX + j + at_, 144 + r + d, 266)};
    // It comes down in front of the box and hooks in over the rim: the lids swing behind it, and the one that falls comes to lie on it
    if (nose) {
        const float X = (BOX + at_ - 160) * .8375f + .3f * j;
        u[2] = room(276, 34 + r, 244); u[3] = room(262, 74 + r, 232);
        u[4] = {X + 14 + 5 * pull, -22 + 5 * pull - r * .7f, 222}; u[5] = {X + 3, (pain < 26 ? -14 : -50) - r * .7f, 236}; u[6] = {X, (pain < 26 ? -34 : pain < 84 ? -78 : -58) - r * .7f, 257};      // over the opening first, then down into it
        for (int i = 1; i < 4; i++) u[i] = u[i] + V3{9.f * pull * (i & 1 ? 1 : -1), 0, 0};
    } else if (stage == WIN || last > 1) for (int i = 2; i < 7; i++) u[i] = u[i] * ((i == 2 ? 244.f : i == 3 ? 232.f : 226.f) / u[i].z);      // the same place on the screen, nearer to us
    if (peel.x > .001f) for (int i = 0; i < 7; i++) {                     // rolled up on the lid
        const float a = i * .98f + .3f, R = 37 - i * 1.2f;
        u[i] = mix(u[i], room(BOX + R * std::cos(a), 168 - 1.6f * i + R * .24f * std::sin(a), 266 - R * .5f * std::sin(a)), std::min(1.f, peel.x));
    }
    if (stage == INTRO && s < 100) {                                      // the weight of the box pulls it straight. When it lets go, it slackens bit by bit
        const float slack = smooth(58, 98, s);
        away.x = 1; away.v = 0;
        for (int i = 0; i < 7; i++) {
            const V3 taut = room(BOX + (sways - 48 * tilt * (s < 56)) * (i / 6.f) + 1.5f * std::sin(i * 1.4f + s * .1f) * (i % 6 != 0), -70 + (171 - (s < 56 ? hung : 26) + 70) * i / 6.f, 250 + 2.f * i);
            u[i] = mix(taut, u[i], i == 6 ? smooth(58, 78, s) : slack);
            const float up1 = s < 56 ? 0 : 22 * std::exp(-(s - 56) * .10f) * std::sin((s - 56) * .28f), jab = 15 * (pulse(s, 77, 5) + pulse(s, 86, 5) + pulse(s, 95, 5));      // the weight is off: it springs up. And a jab for each leaf
            u[i].y += (up1 - jab) * i / 6.f;
            if (s < 56) low[0].p[i] = u[i], low[0].v[i] = {};
        }
    }
    move(low[0], u, 7, nose ? .09f : stage == INTRO ? (s < 100 ? .16f : .075f) : .035f, nose ? .76f : .78f);
    if (digs && s % 12 == 6) { snd::play(SFX_TUMBLE, .45f, .9f + .3f * rnd(s)); leafs[(s / 12) % 3].v += .035f; }      // it rummages: the lids shake
}
void Fight::let(float x, float y, int k, bool high, float vx, float vy) {
    for (Spill& e : spill) if (!e.on) { e = {x, y, vx, vy, rnd((int)x + s) * 6, (rnd((int)x * 3 + s) - .5f) * .22f + (vx < 0 ? -.05f : .05f), .9f, (u8)k, true, high, false}; return; }
}
// One fall across both screens. Down here every other one comes down in front of the box, the rest on its lid or beside it.
void Fight::tumble(bool sweep) {
    const float slide = 235 * (1 - std::min(1.f, in.x)), box_ = BOX + slide;
    auto floor_ = [&](float x, bool front) { return front ? 213.f : std::min(210.f, below->pump.height(std::clamp((int)x, 2, 317)) - 3.f); };
    for (int i = 0; i < 12; i++) {
        Spill& e = spill[i];
        if (!e.on) continue;
        e.vy = std::min(e.vy + .17f, 7.f);
        e.x += e.vx; e.y += e.vy; e.a += e.va;
        if (e.high) { if (e.y > 264) e.high = false, e.x = std::clamp(e.x - 40, 118.f, 304.f), e.y = -24; continue; }
        const bool front = i & 1, lid_ = !front && slide < 180 && std::fabs(e.x - box_) < 58 && e.y < 186;
        const float ground = lid_ ? 167 : floor_(e.x, front), lean = lid_ ? (e.x < box_ + 20 ? -14.f : 14.f) : front ? 0 : std::clamp(floor_(e.x + 9, false) - floor_(e.x - 9, false), -20.f, 20.f);
        if (e.y >= ground) {
            if (e.vy > 1.3f) {
                snd::play(SFX_TUMBLE, std::min(1.f, e.vy * .16f), .9f + .25f * rnd(i * 5), (e.x - 160) / 200);
                if (e.vy > 4) below->mii[0].watch(std::clamp((e.x - 82) * .28f, -42.f, 42.f), 8);
                e.y = ground; e.vy *= -.40f; e.vx = e.vx * .7f + lean * .05f; e.va = e.va * -.5f + e.vx * .05f;
            } else { e.y += (ground - e.y) * .35f; e.vy = 0; e.low = true; }
            e.vx = (e.vx + lean * .006f) * .90f;
            if (sweep) e.vx += .42f;                                      // the visit is over: it all rolls out after the box
            if (std::fabs(e.vx) > .25f) e.va += (e.vx / 11 - e.va) * .2f;
            else { e.va *= .8f; const float flat = std::round(e.a / (float)M_PI) * (float)M_PI + (rnd(i * 7) - .5f) * .5f; e.a += std::clamp((flat - e.a) * .10f, -.07f, .07f); }
            e.b += (.35f - e.b) * .08f;
            if (!sweep) for (int j = 0; j < 12; j++) if (const Spill& o = spill[j]; j != i && o.on && !o.high && o.low) { const float d = e.x - o.x; if (std::fabs(d) < 30) e.vx += (d > 0 || (d == 0 && i > j) ? 1 : -1) * (30 - std::fabs(d)) * .010f; }      // they make room for each other
        }
        if (sweep) { if (e.x > 350) e.on = false; }
        else { if (e.x < 120) e.x = 120, e.vx = std::fabs(e.vx) * .5f; if (e.x > 304) e.x = 304, e.vx = -std::fabs(e.vx) * .5f; }
        if (!front && !lid_ && slide < 180 && e.y > 186 && std::fabs(e.x - box_) < 62) { e.x += (box_ + 72 - e.x) * .25f; }      // beside it, not in it
    }
}
float Fight::into(const Boss& q) const { const int k = visiting ? (int)(rnd(ndrop * 5) * 3) : std::clamp((int)q.hits + (int)(rnd(ndrop * 5) * (3 - std::min<int>(q.hits, 2))), 0, 2); return (k - 1) * 33.f + (rnd(ndrop * 9 + 2) - .5f) * 5; }      // where there is no lid yet
// The sand in the box: a heap from side to side, highest halfway to the back. Its grains are the ones that fell in, the last on top.
void Fight::inBox(V3 c) {
    const Pump& u = below->pump;
    constexpr int STEP = 4, COLS = (Pump::BINW - 1) / STEP + 2, ROWS = 7;
    float most = 0;
    for (int x = 0; x < Pump::BINW; x += 5) most = std::max(most, u.binHeight(u.binL + x));
    if (most < 1) return;
    Mesh* m = room_for(COLS * ROWS, (COLS - 1) * (ROWS - 1) * 6);
    if (m) {
        for (int i = 0; i < COLS; i++) {
            const int x = std::min(i * STEP, Pump::BINW - 1);
            float h = 0, dh = u.binHeight(u.binL + std::min(x + 4, Pump::BINW - 1)) - u.binHeight(u.binL + std::max(0, x - 4));
            for (int k = -2; k <= 2; k++) h += u.binHeight(u.binL + std::clamp(x + k * 2, 0, Pump::BINW - 1)) / 5;
            const float under_ = std::clamp(leafs[std::clamp(x * 3 / Pump::BINW, 0, 2)].x * 1.6f - .4f, 0.f, 1.f);
            const float tall = std::min(room(0, Pump::BINY - h, 268).y, c.y + 28 - 10 * under_);
            for (int r = 0; r < ROWS; r++) {
                const float z = (r / (ROWS - 1.f) * 2 - 1) * 20.6f, off = std::fabs(z) / 20.6f;
                const V3 n = norm({-dh * .14f, 1, z * .035f});
                m->v[i * ROWS + r] = {{c.x + (x - Pump::BINW / 2 + .5f) * .87f, tall - 8 * off * off * std::min(1.f, h / 8), c.z + z}, n, (Pump::BINAT + x + .5f) / 512, 1 - (.6f + off * (Pump::BINROWS - 3)) / 256, 0xFFFFFFFF};
            }
        }
        u16* e = m->i;
        for (int i = 0; i < COLS - 1; i++) for (int r = 0; r < ROWS - 1; r++) { const u16 a = (u16)(i * ROWS + r), b = (u16)(a + ROWS); for (u16 v : {a, b, (u16)(a + 1), b, (u16)(b + 1), (u16)(a + 1)}) *e++ = v; }
    }
    shown(0, 1, false, u.picture());
}
void Fight::drawLane() {
    for (const Spill& e : spill) if (e.on && e.high) put(model(e.kind), seen(e.x, e.y, -50), e.a, e.b, .9f, .3f);
    const V3* p = up[0].p;
    if (wound.x < .01f) return floats(p, 8, 34, 6.4f);
    V3 q[36];                                                             // overwound: it lays itself in coils
    for (int i = 0; i < 36; i++) {
        const float u = i / 35.f, r = 12 * wound.x * smooth(.16f, .40f, u) * (1 - smooth(.80f, .97f, u)), a = u * 5.5f * 2 * (float)M_PI + twirl;
        q[i] = along(p, 8, u) + V3{r * std::cos(a), 0, r * std::sin(a)};
    }
    floats(q, 36, 34, 6.4f);
}
// One grain of the arm where it is among sand: x from its middle, y up from the grate, below it as well. Lit like the heap: from above, a little from the left.
u16 Fight::rubber(const Boss& q, int x, int y) const {
    static u16 skin[2][8];
    if (!skin[0][0]) for (int k = 0; k < 2; k++) for (int l = 0; l < 8; l++) {
        const float v = .60f + .066f * l;
        auto f = [&](int at) { return (u16)std::min(31.f, ((k ? 0xFF3A48E2 : 0xFFDCEEF2) >> at & 255) / 255.f * v * 31 + .5f); };
        skin[k][l] = (u16)(f(0) << 11 | f(8) << 6 | f(16) << 1 | 1);
    }
    const float w = std::max(9.f, (float)Boss::blobW(q.blobH)), a = x / w, o = std::max(0.f, y / std::max(9.f, (float)q.blobH));
    const float light = 3.1f - 2.2f * a + 3.2f * o - 3.4f * a * a * a * a + (o * o + a * a > .80f && o > .1f ? -1.f : 0) + (float)(((u32)(x + 64) * 57 ^ (u32)(y + 64) * 131) % 5) * .42f - .8f;
    return skin[part((y - 4 * a * a - q.blobH * .55f) / 13.f + 8) < .42f][std::clamp((int)light, 0, 7)];
}
void Fight::things(const Boss& q, const std::function<void(int, int, u16)>& dot) const {
    if (kind == ROLLER) return marks(q, dot);
    if (kind == CHILL) return frozen(q, dot);
    if (kind == CLOCK) return studs(q, dot);
    if (kind == PIPES) {                                                  // loose grains that go ahead of the rest
        for (const Fizz& f : fizz) if (f.life) { const int x = (int)f.x - TX, y = (int)f.y - TY; if (x >= 0 && x < W && y >= 0 && y < sand::VISIBLE) dot(x, y, kGrain[f.c | (f.whole + (int)(f.sway * 3)) % 3 << 3]); }
        const int stay = q.hits ? 560 - 120 * q.hits : 9999, open_ = (q.t - 160) % stay;
        if (q.upside && q.mark && !q.loaded && !q.tilt && (open_ < stay - 130 || q.t / 6 % 2)) {                 // how low the pile has to hang: a dashed line as wide as the mouth below it
            const int half = std::min(11, open_ / 2);
            const u16 c = q.bears ? kGrain[5] : kGrain[2 | 1 << 3];
            for (int x = -half; x <= half; x++) if ((x + 22) % 6 < 4) for (int y = 0; y < 2; y++) dot(PIPE_X[q.pipe] + x, q.mark + y, c);
        }
        return;
    }
    if (kind == COIL && q.blobH) {                                        // the end of the arm, pumped up under the sand: the same stripes, in grains
        for (int y = 0; y < q.blobH; y++) for (int x = -Boss::blobW(q.blobH); x <= Boss::blobW(q.blobH); x++)
            if (q.blob(q.blobX + x, sand::H - 1 - y, q.blobH)) dot(q.blobX + x, sand::VISIBLE - 1 - y, rubber(q, x, y));
        return;
    }
    if (kind == TUBES) {                                                  // bleach at work: a pixel to a grain, straight into the tank's picture, which costs next to nothing
        auto ink = [](u32 c, float w) { auto f = [&](int at) { const float v = (c >> at & 255) / 255.f; return (u16)((v + (1 - v) * w) * 31 + .5f); }; return (u16)(f(0) << 11 | f(8) << 6 | f(16) << 1 | 1); };
        static u16 gas[5][2];
        if (!gas[1][0]) for (int c = 1; c < 5; c++) for (int k = 0; k < 2; k++) gas[c][k] = ink(kInk[c], k ? .7f : .35f);
        const u16 pale = ink(0xDCFFF6, 0), chlorine = ink(0x8CF8D6, 0);
        auto put_ = [&](int x, int y, u16 v) { if (x >= 0 && x < W && y >= 0 && y < sand::VISIBLE) dot(x, y, v); };
        for (const Fizz& f : fizz) if (f.life) {
            const float u = 1 - f.life / (float)f.whole;                  // 0 .. 1 through its life
            const int x = (int)f.x - TX, y = (int)f.y - TY;
            if (f.kind == 0) {                                            // a cross of light that closes to a point
                const int r = (int)(2.6f * (1 - u));
                for (int k = -r; k <= r; k++) { put_(x + k, y, pale); put_(x, y + k, pale); }
            } else if (f.kind == 1) {                                     // up through the sand, and gone with a ring
                const int bx = x + (f.life + f.whole) / 5 % 3 - 1;
                if (f.life > 6) { put_(bx, y, pale); put_(bx + 1, y, chlorine); put_(bx, y + 1, chlorine); put_(bx + 1, y + 1, chlorine); }
                else { const int r = 1 + (7 - f.life) / 2; put_(bx - r, y, pale); put_(bx + 1 + r, y, pale); put_(bx, y - r, pale); }
            } else {                                                      // a thread of its old colour, bending as it climbs, and thinning out
                const int left = (int)(16 * std::min(1.f, u * 8) * (1 - u));
                float s = std::sin(f.sway + f.y * .11f), c = std::cos(f.sway + f.y * .11f);
                for (int k = 0; k < 12 && k < 40 * u; k++) {
                    const int tx = x + (int)std::floor((1 + 5 * u) * s);
                    if (((tx * 5 + (y + k) * 11 + f.whole) & 15) < left) { put_(tx, y + k, gas[f.c][u > .45f]); if (k < 7 && u < .6f) put_(tx + 1, y + k, gas[f.c][1]); }
                    const float n = s + c * .11f; c -= s * .11f; s = n;
                }
            }
        }
        return;
    }
    if (kind != LANE) return;
    if ((drives || pulls) && tip > surf) {                                // the rope in the sand: the same floats, in grains. The light runs round them as they turn
        static const s8 half[7] = {2, 5, 7, 7, 7, 5, 2};
        auto ink = [](u32 c, float w) { auto f = [&](int at) { return (u16)std::min(31.f, (c >> at & 255) / 255.f * w * 31 + .5f); }; return (u16)(f(0) << 11 | f(8) << 6 | f(16) << 1 | 1); };
        const float shine = 3 * std::sin(twirl);
        for (int y = std::max(0, (int)surf); y < (int)tip && y < VISIBLE; y++) {
            const int up_ = (int)tip - y, j = up_ / 7, r = half[up_ % 7];
            for (int x = -r; x <= r; x++) if (q.x + x >= 0 && q.x + x < W) dot(q.x + x, y, ink(r == 2 ? DARK : j % 5 < 2 ? ROPE : ENAMEL, 1.12f - .07f * std::fabs(x - shine)));
        }
    }
    for (int i = 0; i < q.nthings; i++) {
        const Thing& a = q.things[i];
        const Look& l = look[a.id];
        const V3 h = heart(a);
        const int x = (int)std::lround(h.x + l.x), y = (int)std::lround(h.y + l.y);
        grains(a.kind, l.a, [&](int c, int j, u16 v) { if (y + j >= 0 && y + j < VISIBLE && x + c >= 0 && x + c < W) dot(x + c, y + j, v); });
    }
}

// ---- 6. BACKWASH ----
// The mouth of a pipe on the screen. They stand in front of the tank, so they are a little larger than a place on the glass.
static float unit() { static const float u = px(1, 0).x - px(0, 0).x; return u; }
float Fight::rimX(int k) const { const V3 v = along(up[k].p, 6, .985f); return 200 + v.x * 380 / v.z / unit(); }
float Fight::rimY(int k) const { const V3 v = along(up[k].p, 6, .985f); return 120 - v.y * 380 / v.z / unit() - 3; }
float Fight::rimW(int k) const { return 10.5f * 380 / up[k].p[5].z / unit(); }
// The valve beside your Mii turns by itself, the pipes come off the wall, and the words are blown up through the grate.
void Fight::pipes(const Boss& q, const Board& b) {
    // Gravity changes over, and the lightest things notice first: the flags, then loose grains off the top of the heap, then
    // your Mii. The heap goes last, crumbling from its surface down to its base.
    if (q.tilt && !turnT) { turnT = 1; turnUp = !q.upside; snd::play(SFX_HEAVE, .8f, .6f); }
    if (q.turned && turnT < Boss::TILT) turnT = Boss::TILT, turnUp = q.upside;      // at the end it goes without a warning
    const float to = turnUp ? -1.f : 1.f;                                 // which way down will be
    if (turnT) {
        constexpr int AT = Boss::TILT;
        if (turnT == 26) snd::play(SFX_EBB, .8f, 1.5f);
        if (turnT > 18 && turnT < AT) for (int i = 0; i < 1 + turnT / 24; i++) {      // from wherever the heap is highest just there
            const int x = 2 + (int)(rnd(turnT * 5 + i * 31) * (W - 4));
            int y = turnUp ? RIM : H - 1;
            while (y >= RIM && y < H && !b.cell(x, turnUp == q.upside ? H - 1 - (y - RIM) : y)) y += turnUp ? 1 : -1;
            if (y < RIM || y >= H) continue;
            const int c = colorOf(b.cell(x, turnUp == q.upside ? H - 1 - (y - RIM) : y));
            if (c > 0 && c < 5) fizz[nextFizz = (nextFizz + 1) % 150] = {(float)TX + x, (float)TY + y - RIM + to, rnd(turnT + i) * 6.28f, 150, 150, 3, (u8)c};
        }
        if (turnT == AT - 18) below->mii[0].buoy(turnUp ? 96 : 60);
        if (turnT == AT + 6 || turnT == AT + 30 || turnT == AT + 54) snd::play(SFX_POUR, .8f, turnUp ? 1.25f : .85f);
        if (!turnUp && turnT > AT + 40 && turnT < AT + 150 && turnT % 5 == 0) tank->grate.push(10 + rnd(turnT) * (W - 20), .08f);      // it comes back down on the grate
        if (turnT == AT + 150) { tank->bump(3 * to); snd::play(SFX_LAND, 1, .6f); }
        tank->sway = 1.3f * smooth(AT - 30, AT, turnT) * (1 - smooth(AT + 4, AT + 30, turnT));      // it works itself loose
        if (++turnT > AT + 160) turnT = 0;
    }
    for (Fizz& f : fizz) if (f.life && f.kind == 3) {
        f.life--;
        const float age = 150.f - f.life;
        f.y += to * std::min(2.6f, .10f + age * age * .0011f);
        f.x += .25f * std::sin(f.sway + age * .07f);
        if (f.y < TY - 2 || f.y > TY + VISIBLE + 2) f.life = 0;
    }
    grav.go((turnT > 4 ? turnUp : q.upside) && !over ? 1 : 0, .018f, .93f);
    if (q.heavy) { tank->bump(2.5f); snd::play(SFX_HEAVE, 1, .5f); snd::play(SFX_YES, .7f, 1.2f); }
    if (stage == INTRO) {
        if (s == 150) tank->say("BACK", W / 2, 80, 3, Tank::STAY, 22, 9999);
        if (s == 166) tank->say("WASH", W / 2, 110, 4, Tank::STAY, 22, 9999);
        if (s == 20 || s == 60 || s == 90) snd::play(SFX_CLANK, 1, .8f + s * .003f);
        if (s == 120) snd::play(SFX_HEAVE);
        if (s == 300) tank->hush();
    }
    const bool calm = stage == WIN || over;
    wheel += stage == WIN ? -.16f * (1 - smooth(20, 90, s)) : .012f + .10f * smooth(10, 90, stage == INTRO ? s : 100) * (over ? 0 : 1);
    knock.go(stage == INTRO && s > 30 && s < 96 ? std::sin(s * 1.9f) * 2.5f : 0, .3f, .6f);
    peel.go(calm ? 0 : stage == INTRO && s < 92 ? 0 : 1, stage == INTRO ? .006f : .012f, .86f);
    for (int k = 0; k < 3; k++) {
        float y = 276, on = 0, fat = 0;
        const bool mine = k == q.pipe || k == q.pipe2;
        const float x = TX + PIPE_X[k], idle = std::sin(t * 1.6f + k * 2) * 3;
        if (stage == INTRO) { if (s > 100 + k * 8 && s < 290) y = 196 - 12 * k; on = s > 124 && s < 200; }
        else if (stage == FIGHT) {
            if (mine && q.phase == Boss::WARN) y = 236 - 24 * smooth(q.len - 86, q.len - 62, q.t) + 5 * std::sin(q.t * .7f) * smooth(10, 40, q.t);      // knocks at the flaps from below, then has its head out
            if (q.upside && q.phase == Boss::AWAY && k == q.pipe) y = (q.mark || q.t < 160 ? 203 : 262) + 2 * std::sin(t * 2.2f), fat = q.mark ? .25f + .2f * std::sin(t * 2.2f) + (q.loaded ? .5f : 0) : 0;      // it gapes up at the pile overhead
            else if (q.upside && !q.tilt && q.t > 130 && k == q.pipe2) y = 205, on = q.t % 240 > 14 && q.t % 240 < 170 && q.t > 160;
            if (q.loaded && !q.upside && k == q.pipe) {                   // and gets all of it
                y = 197; fat = .15f;
                if (q.gulped) {                                           // first it all runs through; then it gets thick and slow, goes on in jerks, and stands still
                    const float f = std::min(1.f, ++gulpT / 88.f);
                    fat = .2f + .9f * f * f;
                    jolt[k] *= .82f;
                    if (f < .5f) { lumpAt[k] -= .034f * (1 - f * .8f); if (lumpAt[k] < .34f) lumpAt[k] = .90f, snd::play(SFX_GULP, .8f, 1.25f - f); }      // lump after lump goes down
                    else if (lumpAt[k] > .72f) lumpAt[k] -= .012f;        // and this one sticks
                    if (f > .5f && f < 1 && gulpT % (7 + (int)((f - .5f) * 24)) == 0) { jolt[k] = 1; snd::play(SFX_HEAVE, .8f, 1.15f - .5f * f); tank->bump(1.1f); }
                    // grains of the pile itself, from round about and above, over the rim and in
                    const float rx = rimX(k), ry = rimY(k);
                    for (feed += gulpT < 105 ? 8.f - 5.f * f : 0; feed >= 1; feed--) for (int tries = 0; tries < 9; tries++) {
                        const int n = s * 17 + tries * 5 + (int)(feed * 31), c = PIPE_X[k] - 25 + (int)(rnd(n) * 51), row = (int)(ry - TY) + 12 - (int)(rnd(n + 7) * 64);
                        if (c < 0 || c >= W || row < 0 || row >= VISIBLE) continue;
                        const int col = colorOf(b.cell(c, RIM + row));
                        if (col < 1 || col > 4) continue;
                        const float x0 = TX + c, y0 = TY + row, v0 = y0 > ry - 5 ? -std::sqrt(.32f * (y0 - ry + 7 + rnd(n + 3) * 5)) : .4f + rnd(n + 3) * .5f, fall = ry - y0, T = (-v0 + std::sqrt(std::max(0.f, v0 * v0 + .32f * fall))) / .16f;
                        pour[nextPour = (nextPour + 1) % POUR] = {x0, y0, (rx + (rnd(n + 9) - .5f) * 13 - x0) / T, v0, (u8)col, (u8)k, (s16)T};
                        break;
                    }
                    y += 4 * jolt[k] + (f > .55f ? 1.3f * std::sin(t * 41) * f : 0);
                }
            }
            if (mine && q.phase == Boss::ACT) y = 203, on = q.t > 14;
            const bool stopped = pain < 96 && (k == q.pipe || hits == HITS);
            if (stopped) {                                                // stopped up: it heaves three times, then the pressure goes back the way it came
                const float heave = pulse(pain, 10, 7) + pulse(pain, 26, 7) + pulse(pain, 42, 8);
                y = (mine || k == q.pipe ? 197 : 206) - 8 * heave + 1.4f * std::sin(pain * 2.3f) * (1 - smooth(44, 56, pain)) + 100 * smooth(62, 96, pain); fat = pain < 50 ? .9f + .7f * heave : .5f; on = 0;
                packed[k] = true;
                if (k != q.pipe && pain == 1) for (u8& c : crown[k]) c = (u8)(1 + (int)(rnd((int)(&c - crown[k]) + k * 9) * 4) % 4);      // at the last hit the others back up as well
                jolt[k] = -heave;
                if (pain == 12 || pain == 28 || pain == 44) for (int i = 0; i < 9; i++) puff(rimX(k) + rnd(i * 5 + pain) * 14 - 7, rimY(k) - 4, (rnd(i * 3 + pain) - .5f) * 1.5f, -.7f - rnd(i * 7 + pain) * (.5f + pain * .02f), std::max<int>(1, crown[k][i % CROWN]), 90);      // all it gets out is a few grains

                if (pain == 16 || pain == 32 || pain == 48) { tank->grate.push(PIPE_X[k] - 5, .12f); tank->grate.push(PIPE_X[k] + 6, .12f); if (mine) snd::play(SFX_HEAVE, .9f, .85f + pain * .006f); }
            }
            if (q.phase == Boss::LAST && !stopped) y = 218 + 6 * std::sin(t * 7 + k * 2), on = .3f;
            if (mine && q.phase == Boss::WARN && q.t % 7 == 0) { tank->grate.push(PIPE_X[k] - 5, .09f); tank->grate.push(PIPE_X[k] + 6, .09f); if (q.t % 28 == 0) snd::play(SFX_CLANK, .8f, .8f + .2f * rnd(q.t)); }
        } else y = s < 60 + k * 26 ? 210 + s * .3f : 290;
        if (over) y = 300, on = 0;
        blow[k].go(on, .06f, .8f);
        swell[k].go(fat, .06f, .82f);
        const float mouthAt = downOf(up[k].p[5]);
        const bool out_ = blow[k].x > .4f || (q.upside && stage == FIGHT && mouthAt < 214);
        if (packed[k] && out_ && pain > 100) {                            // out with it, before anything else comes
            packed[k] = false;
            for (int i = 0; i < 46; i++) puff(rimX(k) + rnd(i * 3 + s) * 16 - 8, rimY(k) - rnd(i * 5) * 6, (rnd(i * 9 + s) - .5f) * 2.4f, -(1.4f + rnd(i * 7 + s) * 3.8f), std::max<int>(1, crown[k][i % CROWN]), 110);
            mound[k] = 0;
            snd::play(SFX_HACK, .8f, .8f, (k - 1) * .4f);
        }
        const float full = packed[k] ? 9.f : gulpT && k == q.pipe ? 9 * smooth(30, 92, gulpT) : 0.f;      // it comes up the pipe, reaches the rim, and stands over it
        mound[k] += (full - mound[k]) * (full > mound[k] ? .16f : .07f);
        if (!packed[k] && !(gulpT && k == q.pipe)) lumpAt[k] += (.6f - lumpAt[k]) * .1f;
        if (!q.loaded) { if (k == 2) gulpT = 0; if (pain > 100) jolt[k] = 0; }
        const float b = k == 1 ? 7 : k ? 5 : -9;
        const V3 p[6] = {px(x - b, y + 96, 0), px(x - b, y + 68, -4), px(x + b * 1.2f, y + 48, -22), px(x - b + idle * .5f, y + 30, -30), px(x + idle * .6f, y + 13, -30), px(x + idle, y, -26)};
        move(up[k], p, 6, .03f, .82f);
        for (Pour& g : pour) if (g.wait > 0 && g.k == k) {
            g.x += g.vx; g.vy += .16f; g.y += g.vy;
            if (--g.wait > 0) continue;
            const int n = (int)(&g - pour) * 3 + s;
            if (rnd(n) < smooth(3.5f, 9, mound[k])) { const float side = g.x > rimX(k) ? 1.f : -1.f; puff(g.x, rimY(k) - 3, side * (.5f + rnd(n + 1) * .9f), -.6f - rnd(n + 2) * .9f, g.c, 70); }      // no room: off it goes again, over the edge
            else crown[k][std::clamp((int)((g.x - rimX(k)) / 2 + CROWN / 2.f), 0, CROWN - 1)] = g.c;
        }
        if (blow[k].x > .4f) for (int i = 0; i < 2; i++) puff(x + rnd(s * 5 + i + k * 31) * 12 - 6, y - 4, (rnd(s * 3 + i * 7 + k) - .5f) * 1.6f, -(4.6f + rnd(s * 11 + i) * 2.4f), 1 + (s + i + k) % 4, 120);
    }
    // the others look in from above at the end, but never over sand that hangs up there
    const float look = stage == INTRO ? (s > 210 && s < 320) : stage == FIGHT && q.phase == Boss::LAST && !q.upside ? 1 : 0;
    leave.go(over || !look, .02f, .82f);
    const float L = -190 * leave.x, w = std::sin(t * 1.2f) * 4;
    const V3 h[5] = {px(306, -60 + L, 6), px(284, -30 + L, -10), px(262, -4 + L, -24), px(247 + w * .5f, 18 + L, -26), px(242 + w, 36 + L, -24)};
    move(up[3], h, 5);
    for (int k = 0; k < 2; k++) {
        const float x = 158 + k * 26.f;
        const V3 p[5] = {px(x - 8, -40 + L, 14), px(x - 4, -14 + L, -10), px(x + 4, 4 + L, -30), px(x + 5 + w, 18 + k * 9 + L, -30), px(x + w, 32 + k * 9 + L, -26)};
        move(up[4 + k], p, 5);
    }
    level.go(stage == WIN && s > 90 ? over ? 0 : 1 : 0, .0022f, .93f);      // clean water comes up, and goes down again with the sand
    below->works.fallen = std::clamp(peel.x * 1.6f, 0.f, 1.f);
    const float o = std::min(1.f, peel.x), j = std::sin(t * 1.1f) * 3;
    const float S = 302;                                                  // their depth on the wall: they start exactly where the painted room has them
    const V3 a[8] = {mix(room(27 + knock.x, 260, S), room(27, 260, S), o), mix(room(27 + knock.x, 214, S), room(27, 214, 300), o), mix(room(27 + knock.x, 176, S), room(20 + j, 162, 276), o), mix(room(27 + knock.x, 132, S), room(40 + j, 116, 262), o), mix(room(27 + knock.x, 88, S), room(30, 74, 262), o), mix(room(27 + knock.x, 50, S), room(48, 36, 264), o), mix(room(27 + knock.x, 12, S), room(74, 2, 268), o), mix(room(27 + knock.x, -36, S), room(110, -40, 276), o)};
    move(low[0], a, 8, .08f, .70f);
    const V3 c[6] = {mix(room(30, 88, S), room(38, 84, 266), o), mix(room(44, 86, S), room(48 + j * .4f, 80, 262), o), mix(room(48, 70, S), room(56 + j * .5f, 54, 264), o), mix(room(48, 40, S), room(55, 28, 268), o), mix(room(48, 10, S), room(54, 2, 276), o), mix(room(48, -30, S), room(52, -36, 288), o)};
    move(low[1], c, 6, .08f, .70f);
    for (int k = 0; k < 2; k++) {                                         // two more come up behind your Mii
        const float x = k ? 272 : 196, m = k ? 1.f : -1.f, L2 = 280 * (1 - smooth(k ? .30f : .12f, k ? 1 : .86f, o)), i = std::sin(t * 1.1f + k) * 3;
        const V3 p[7] = {room(x - 4 * m, 262 + L2, 290), room(x - 4 * m, 216 + L2, 280), room(x + 14 * m + i, 178 + L2, 262), room(x - 10 * m, 134 + L2, 256), room(x + 10 * m + i, 92 + L2, 258), room(x + 2 * m, 62 + L2, 262), room(x - 12 * m + i, 46 + L2, 264)};
        move(low[2 + k], p, 7, .03f, .82f);
    }
    march = part(march + .005f);
    surge = stage == FIGHT && pain > 48 && pain < 108 ? 1.12f - (pain - 48) / 60.f * 1.24f : -1;      // it comes down behind your Mii, and turns the wheel back
    if (pain == 50) snd::play(SFX_EBB);
    if (stage == WIN && s == 1) snd::play(SFX_VALVE);
    if (stage == FIGHT && pain < 130) wheel -= .42f * pulse(pain, 88, 26);
}
void Fight::drawPipes() {
    for (int k = 0; k < 3; k++) {
        const V3* p = up[k].p;
        const float f = swell[k].x, on = blow[k].x;
        auto thick = [&](float u) { return (u > .97f ? 8.f : 9.5f) + 5 * f * bump(u, lumpAt[k], .13f) + .7f * on * std::sin(u * 26 + t * 34); };
        limb(p, 6, 30, 8, thick, [](float u) { return u > .985f ? INK : ENAMEL; }, .55f);
        ringRound(p, 6, .93f, thick, .05f);
        ringRound(p, 6, .45f, thick, .05f);
    }
    if (leave.x > .97f) return;                                           // all of them well past the edge
    limb(up[3].p, 5, 97, 8, [](float u) { return 10.5f + ribs(u, 24); }, [](float u) { return ribs(u, 24) < -1 ? GROOVE : ENAMEL; }, .12f);
    ringOn(up[3].p, 5, .97f, 11);
    for (int k = 0; k < 2; k++) {
        limb(up[4 + k].p, 5, 22, 7, [](float) { return 3.9f; }, [](float) { return CHROME; }, 1.3f);
        put(plate, up[4 + k].p[4] + V3{0, -5, 0}, 0, -.35f, 1, .8f);
    }
}

// The open mouths: dark inside, with whatever is falling in going down behind the front of the rim, and the heap when it is full.
void Fight::drawMouths() {
    for (int k = 0; k < 3; k++) {
        const float cx = std::floor(rimX(k)), cy = std::floor(rimY(k)), w = rimW(k);
        if (cy > 244) continue;
        constexpr int TALL = 5;
        auto half = [&](float y, float in) { const float v = y / (TALL - in * .5f); return v * v < 1 ? std::floor((w - in) * std::sqrt(1 - v * v)) : 0.f; };
        for (int y = -TALL + 1; y < TALL; y++) if (const float h = half(y, 0); h > 0) gfx::rect(cx - h, cy + y, 2 * h, 1, y < 0 ? 0xFFC4CCC2 : 0xFFF6FAF4);
        for (int y = -TALL + 2; y < TALL - 1; y++) if (const float h = half(y, 2); h > 0) gfx::rect(cx - h, cy + y, 2 * h, 1, y < -1 ? 0xFF2A1C06 : 0xFF3C2A0E);
        const float lift = mound[k] + 2 * std::max(0.f, -jolt[k]) - 1.5f * std::max(0.f, jolt[k]);
        if (lift > .5f) for (int c = 0; c < CROWN; c++) {                 // seen from a little above: first its surface down in the pipe, then over the rim
            const float at = (c - (CROWN - 1) / 2.f) * 2, side = 1 - at * at / ((w - 1) * (w - 1));
            if (side <= 0) continue;
            const float front = 3 * std::sqrt(side), top_ = std::round(front - lift * (.35f + .9f * side) + (rnd(c * 5 + k) - .5f) * 1.6f);
            for (float y = front; y >= std::min(front, top_); y -= 2) {
                const int g = std::max<int>(1, crown[k][(c + ((int)(front - y) / 2) * 3) % CROWN]), sh = (c * 3 ^ (int)y * 5) & 3;
                gfx::rect(cx + at - 1, cy + std::floor(y), 2, 2, blend(kInk[g], sh == 3 ? 0xFFFFFFFF : 0xFF281400, sh == 3 ? .14f : sh * .09f));
            }
        }
        for (const Pour& g : pour) if (g.wait > 0 && g.k == k && g.y < cy + half(0, 2) * .3f) gfx::rect(std::floor(g.x), std::floor(g.y), 2, 2, kInk[g.c]);
    }
}

// ---- 7. WET PAINT ----
// A paint roller on a pole with joints. It dips into the tray down there, comes in from above, and lays one coat over the sand.
constexpr float NAP = 12;                         // the roller's radius, in pixels
void Fight::roller(const Boss& q, const Board& b) {
    if (q.coat) coated = q.coat;
    if (q.phase == Boss::ACT) down_ = q.blow;
    float quarter = 0;
    paints = &q;
    bool ride = false;
    chips(q);
    auto surface = [&](int c) { c = std::clamp(c, 0, W - 1); int r = 0, deep = 0; for (; r < VISIBLE && deep < 4; r++) { const u8 g = b.cell(c, RIM + r); deep = g & COLOR && !fixed(g) ? deep + 1 : 0; } return deep == 4 ? r - 4 : r; };
    auto rest = [&](float x) { int y = 0; for (int k = -8; k <= 8; k += 4) y += surface((int)x + k); return y / 5.f; };
    float x = W / 2, y = -96, k = .05f, lean = 0, full = soak.x, bend = 0, up_ = 0;
    const float stood = q.blow ? (q.cut < W / 2 ? W - 15 : 15) : q.open == 0 || (q.open > 1 && !q.back_) ? 15 : W - 15;      // where it waits: over the end that has no gap
    bool on = false;                                                      // it is rolling on something
    V3 dip = {250, -76, 0};                                               // the same roller in the pump room, in that screen's pixels
    float dk = .04f; bool low_ = false;
    auto dipping = [&](float u) {                                         // 0 .. 1: down into the paint, once along the tray and back, wiped on the ribs, and up again
        const float roll = smooth(.34f, .52f, u) - .8f * smooth(.54f, .72f, u);
        dip = {142 + 44 * roll, 213 - 172 * (1 - smooth(.06f, .30f, u)) - 1.5f * smooth(.6f, .8f, roll) + 3 * pulse(u, .32f, .05f), 0};
        low_ = u > .28f && u < .76f;
        if (u > .78f) dip = {190, -84, 0};
        dk = u > .3f && u < .78f ? .10f : .05f;
    };
    if (stage == INTRO) {
        if (s == 4) { tank->say("WET", W / 2, 84, 0, Tank::STAY, 22, 9999); tank->say("PAINT", W / 2, 118, 0, Tank::STAY, 22, 9999); }
        paintOf = 1;
        if (s > 16) dipping((s - 16) / 118.f);
        if (s == 58) snd::play(SFX_DIP);
        if (s > 56) full = 1;
        if (s > 122 && s < 330) {                                         // the first line from the left, the second one on its way back; by then there is not much paint left
            const float a = smooth(150, 212, s), c = smooth(232, 296, s);
            x = -2 + 124 * a - 124 * c;
            y = s < 144 ? 40 : 84 + 34 * smooth(210, 232, s);
            k = .12f; on = s > 150;
            up_ = 1;
            full = 1 - .75f * smooth(150, 290, s);
            const float gone_ = acrossOf(up[0].p[1]) - TX;
            if (s > 152 && s < 214) for (int i = 0; i < 4; i++) tank->tint((int)gone_ - 14, (int)gone_ + 1, 1, 0, 101);
            if (s > 234 && s < 300) for (int i = 0; i < (gone_ > 44 ? 4 : 1); i++) tank->tint((int)gone_ - 1, (int)gone_ + 14, 1, 101);      // dry at the end of the line: the first letters are only half done
            if (s > 160 && s < 316 && s % 9 == 0) { const float at_ = 16 + rnd(s) * 88; if (s > 234 || at_ < gone_) puff(TX + at_, TY + (s > 234 ? 130 : 96), 0, .1f, 1, 70); }      // it runs
        }
        if (s == 336) tank->hush();
    } else if (stage == FIGHT) {
        if (q.phase == Boss::WARN) {
            dipping(q.t / 140.f);
            if (q.t == 47) snd::play(SFX_DIP);
            if (q.coat && q.t >= 60) { paintOf = (u8)q.coat; full = 1; }
            x = q.hits & 1 ? W - 14 : 14;
            quarter = q.blow;
        }
        if (q.phase == Boss::ACT) {
            up_ = 1;
            const bool laid = q.laid();
            if (q.blow && q.t <= q.dries()) {                             // over the place, a push against the glass, and one long pull down to the floor
                const int c_ = q.comes(), after = q.laidFor();
                x = q.cut; quarter = 1;
                wetAt = q.t < c_ ? 999 : q.brow + (laid ? q.way() + after * 2 : q.rolled());
                if (q.t < c_) {
                    floored = snapped = false;
                    const float in_ = smooth(0, 26, q.t), back = smooth(48, 62, q.t), hit_ = std::clamp((q.t - c_ + 7) / 7.f, 0.f, 1.f);
                    quarter = q.t >= 34;                                  // end on, it feels for the place; then it snaps round, draws back, and
                    x += 13 * std::sin(q.t * .30f) * (1 - smooth(18, 34, q.t));
                    y = mixf(-50, q.brow - 34.f, in_) - 13 * back;
                    k = .13f;
                    if (q.t == c_ - 7) setY = downOf(up[0].p[1]) - TY;
                    if (q.t >= c_ - 7) y = mixf(setY, q.brow - 2.f, hit_ * hit_), ride = true;      // faster and faster, and it stops dead on the sand
                    if (q.t == 34) snd::play(SFX_CREAK, .7f, 1.5f), snd::play(SFX_CLANK, .4f, 1.4f);
                } else if (!laid || after < 13) {
                    y = std::min(q.y - 2.f, VISIBLE - NAP + 1); k = .30f; on = !laid; ride = true;
                    if (q.t == c_) {
                        squeeze.v += .30f; tank->bump(1.6f); snd::play(SFX_PRESS, .9f, .9f); snd::play(SFX_SPLAT, .7f, .8f);
                        for (int i = 0; i < 22; i++) { const float s_ = i & 1 ? 1 : -1; puff(TX + x + s_ * (9 + 4 * rnd(i)), TY + q.brow + 2, s_ * (.5f + 1.5f * rnd(i * 3 + s)), -.5f - 1.7f * rnd(i * 5 + s), i % 3 ? q.coat : (b.cell(q.cut + (int)s_ * 15, RIM + q.brow + 8) & COLOR) ? b.cell(q.cut + (int)s_ * 15, RIM + q.brow + 8) & COLOR : q.coat, 34); }
                    }
                    const bool low = q.y - 2 >= VISIBLE - NAP + 1;      // it touches the floor a moment before its paint gets there

                    lean = .035f * std::sin(q.t * .8f) * (1 - after / 13.f);
                    full = 1 - .65f * q.rolled() / (float)std::max(1, q.way());
                    if (on && q.t % 2) { const float s_ = q.t & 2 ? 1 : -1, v = std::min(1.f, (q.t - c_) / 45.f); puff(TX + x + s_ * 12, TY + y + 2, s_ * (.3f + rnd(q.t) * (.5f + v)), -.3f - rnd(q.t * 3) * (.5f + v), q.coat, 18); }
                    if (low && !floored) {                               // the floor stops it
                        floored = true;
                        squeeze.v += .34f; tank->bump(2.1f); snd::play(SFX_KNOCK, 1, .7f); snd::play(SFX_SPLAT, .5f, 1.1f);
                        for (int i = 0; i < 18; i++) { const float s_ = i & 1 ? 1 : -1; puff(TX + x + s_ * 10, TY + VISIBLE - 4, s_ * (.6f + 1.8f * rnd(i * 3 + s)), -.2f - 1.3f * rnd(i * 7 + s), q.coat, 26); }
                    }
                } else if (after < 38) {                                  // it wants off, and its own paint holds on to it
                    const float u = (after - 13) / 25.f;
                    ride = true; y = VISIBLE - NAP + 1 - 30 * u * u - 1.6f * std::sin(after * 1.4f) * u; k = .24f; lean = .09f * std::sin(after * 1.1f) * u; full = .3f;
                } else {
                    if (!snapped) { snapped = true; whirl = -.75f; snd::play(SFX_PEEL, .8f, 1.25f); tank->bump(-1); for (int i = 0; i < 12; i++) puff(TX + x + (rnd(i) - .5f) * 20, TY + VISIBLE - 24 - 12 * rnd(i * 3), (rnd(i * 5) - .5f) * 1.6f, -1.f - 1.5f * rnd(i * 7), q.coat, 30); }
                    const float u = smooth(38, 74, after);
                    quarter = 1 - smooth(50, 60, after);
                    x = mixf(q.cut, stood, u); y = 13 + 1.5f * std::sin(t * 1.7f); k = mixf(.05f, .022f, u);
                    full = .25f - .2f * std::clamp(q.drying(), 0, 100) / 100.f; lean = .07f * std::sin(t * 1.3f);
                }
            } else if (q.t < sand::COMES) {                                      // down to where it starts, and a moment to see it coming
                x = q.back_ ? W - 11 : 11; y = rest(x) - NAP - 26 * (1 - smooth(26, sand::COMES - 4, q.t)); k = .07f;
                if (q.bare((int)x)) y -= 24;
            } else if (!laid) {
                x = std::clamp((float)q.x, 9.f, W - 9.f);
                const bool skip = q.bare(q.x);
                y = q.y - NAP + 1 - (skip ? 22 : 0);                      // over what it leaves out it is lifted clear, so you see where that is
                k = .16f; on = !skip;
                full = 1 - .5f * (q.t - sand::COMES) / 180.f;
                lean = (q.back_ ? -1 : 1) * .16f;
                if (on && q.t % 5 == 0) puff(TX + x + (q.back_ ? 9 : -9), TY + q.y - 6, (q.back_ ? 1 : -1) * (.3f + rnd(q.t) * .7f), -.7f - rnd(q.t * 3) * .9f, q.coat, 22);
            } else if (q.second && q.t < q.touchAt() + 44) {              // off for another colour, and back: a place to aim at, and one short pull through the coat
                const int u = q.t - q.touchAt();
                const float top_ = surface(q.touchX);
                x = stood; y = 13; k = .05f; full = .3f;
                if (u < -72) { up_ = 0; k = .035f; }
                else if (u < 0) {
                    paintOf = (u8)q.second; full = 1; quarter = 1;
                    x = q.touchX + 9 * std::sin(u * .3f) * (1 - smooth(-50, -26, u)); y = top_ - 32 - 9 * smooth(-22, -9, u); k = .10f;
                    if (u > -6) y = top_ - 4, k = .24f;
                    if (u == -60) snd::play(SFX_CREAK, .7f, 1.5f);
                } else if (u < 20) {
                    paintOf = (u8)q.second; quarter = 1; x = q.touchX; y = std::min(top_ + u, VISIBLE - NAP); k = .28f; full = 1 - u / 34.f; on = true;
                    if (u == 0) {
                        squeeze.v += .30f; tank->bump(1.4f); snd::play(SFX_PRESS, .8f, 1.05f); snd::play(SFX_SPLAT, .7f, 1.1f);
                        for (int i = 0; i < 16; i++) { const float s_ = i & 1 ? 1 : -1; puff(TX + x + s_ * (6 + 4 * rnd(i)), TY + top_ + 2, s_ * (.4f + 1.4f * rnd(i * 3 + s)), -.5f - 1.6f * rnd(i * 5 + s), q.second, 26); }
                    }
                } else { quarter = 1 - smooth(20, 34, u); if (u == 20) snd::play(SFX_PEEL, .6f, 1.35f); }
            } else if (q.t <= q.dries()) {                                // it hangs under the hatch, out of the way, and waits for its coat to dry
                x = stood; y = 13 + 1.5f * std::sin(t * 1.7f); k = .022f;
                full = .5f - .4f * std::clamp(q.drying(), 0, 100) / 100.f;
                lean = .07f * std::sin(t * 1.3f);
            } else {                                                      // dry: off it goes, and the coat cracks up behind it
                up_ = 0; full = .08f;
                if (q.t - q.dries() == 2) snd::play(SFX_FLAKE);
            }
        }
        if (down_ && (q.phase == Boss::HURT || q.phase == Boss::LAST) && q.t < 118) {      // beaten over its stripe: it is dragged down along it and has to wind it all up again
            const int p = q.t;
            up_ = 1; quarter = p < 58; x = q.cut; paintOf = coated;
            const float part_ = q.peeled() / (float)std::max(1, q.way());
            wetAt = 999;
            if (p <= 1) setX = acrossOf(up[0].p[1]) - TX, setY = downOf(up[0].p[1]) - TY;
            ride = p < 46;
            if (p < 10) { const float u = smooth(0, 10, p); x = mixf(setX, q.cut, u); y = mixf(setY, q.brow, u); k = .26f; full = .4f; lean = .2f * std::sin(p * 1.6f); }
            else if (p < 46) {
                y = std::min((float)q.brow + q.peeled(), VISIBLE - NAP); k = .34f; on = true; full = .4f + .6f * part_;
                lean = .07f * std::sin(p * 1.3f);
                if (p == 10) squeeze.v += .2f, snd::play(SFX_SPLAT, .55f, 1.2f);
                if (p % 2) for (int s_ = -1; s_ <= 1; s_ += 2) { const int g_ = b.cell(q.cut + s_ * 8, std::clamp(RIM + (int)y - 12, 0, H - 1)); if (g_ && !fixed((u8)g_)) puff(TX + x + s_ * 11, TY + y - 8, s_ * (.4f + rnd(p + s_) * .8f), -.6f - rnd(p * 3 + s_), g_ & COLOR, 22); }
            } else {
                x = W / 2; y = 62; k = .11f; full = 1 - smooth(56, 96, p);
                if (p == 46) { squeeze.v += .3f; tank->bump(2); snd::play(SFX_PEEL); whirl = -.8f; }
                if (p > 50 && p < 96) for (int i = 0; i < 3; i++) { const float a = turns + i * 2.1f + rnd(p * 3 + i), v = 1.5f + 1.8f * rnd(p * 7 + i); puff(acrossOf(up[0].p[1]) + std::cos(a) * NAP, downOf(up[0].p[1]) + std::sin(a) * NAP, std::cos(a + 1.1f) * v, std::sin(a + 1.1f) * v - .4f, coated, 34); }
                if (p > 106 && q.phase == Boss::HURT) { up_ = 0; y = -96; }
            }
            fat.go(p < 10 ? 0 : p < 46 ? part_ : 1 - smooth(52, 92, p), .2f, .6f);
        } else if (!down_ && pain < 130) {                                // threads of wet paint still tie it to its coat: that goes down, and so does the roller, until they snap and it spins itself dry
            up_ = 1; on = false;
            const float hold = smooth(26, 32, pain);
            if (pain == 1) blotY = downOf(up[0].p[1]) - TY;
            x = mixf(stood, W / 2, hold); y = mixf(blotY + (std::min(150.f, (float)q.y - 14) - blotY) * smooth(3, 22, pain), 62, hold); k = pain < 26 ? .16f : .09f;
            lean = pain < 26 ? .22f * std::sin(pain * 1.5f) : .12f * std::sin(pain * .5f) * (1 - smooth(60, 110, pain));
            full = 1 - smooth(34, 92, pain);
            if (pain == 27) { snd::play(SFX_PEEL); whirl = q.back_ ? .62f : -.62f; }
            if (pain > 28 && pain < 88) {
                const float cx_ = acrossOf(up[0].p[1]), cy_ = downOf(up[0].p[1]);
                for (int i = 0; i < 3; i++) { const float a = turns + i * 2.1f + rnd(pain * 3 + i), v = 1.5f + 1.8f * rnd(pain * 7 + i); puff(cx_ + std::cos(a) * NAP, cy_ + std::sin(a) * NAP, std::cos(a + 1.1f) * v, std::sin(a + 1.1f) * v - .6f, choke[std::clamp(hits - 1, 0, 2)], 60); }
            }
            if (pain > 112) { up_ = 0; y = -96; }
        } else if (q.phase == Boss::LAST) {                               // soaked: it hangs there and drips
            up_ = 1; full = .9f; x = W / 2 + 5 * std::sin(t * .9f); y = 74; k = .02f; lean = .10f * std::sin(t * .9f + .6f);
            paintOf = choke[2];
            if (s % 26 == 0) puff(acrossOf(up[0].p[1]) + (rnd(s) - .5f) * 14, downOf(up[0].p[1]) + NAP, 0, 0, choke[2], 80);
        } else if (q.phase == Boss::HURT) full = 0;
    } else {                                                              // wrung out; the last of it goes on the wall as one clean stripe, and then the pole folds up
        up_ = s < 262;
        k = .09f;
        const float a = smooth(104, 176, s);
        if (s < 84) { x = W / 2; y = 74; lean = .12f * std::sin(s * .7f) * (1 - s / 84.f); }
        else { x = mixf(mixf(W / 2, 12, smooth(80, 102, s)), W - 12, a); y = signY(); on = s > 104 && s < 178; }
        if (s == 4) { snd::play(SFX_PEEL, .9f, 1.15f); whirl = -.8f; }
        if (s > 4 && s < 70) for (int i = 0; i < 4; i++) { const float an = turns + i * 1.57f, v = 1.6f + 2.2f * rnd(s * 7 + i); puff(acrossOf(up[0].p[1]) + std::cos(an) * NAP, downOf(up[0].p[1]) + std::sin(an) * NAP, std::cos(an + 1.1f) * v, std::sin(an + 1.1f) * v - .8f, choke[(i + s / 9) % 3], 70); }
        full = s < 70 ? .9f - .5f * s / 70.f : .4f * (1 - smooth(110, 176, s));
        if (s > 104) stripe = std::max(stripe, std::min((float)W, acrossOf(up[0].p[1]) - TX + 2));
        if (s > 184) { bend = smooth(184, 226, s); x = W / 2 + 34; y = signY() * (1 - bend) - 4 * bend; }
        if (s == 196 || s == 212 || s == 232) snd::play(SFX_CLANK, .5f, 1.2f + (s - 196) * .006f);
        if (s >= 262) y = -170;
        if (visiting && s > 296) stripeGone += 1 / 46.f;
    }
    elbow.go(stage == WIN && bend > 0 ? -1 : std::clamp((x - W / 2) / 42, -1.f, 1.f), .05f, .74f);      // it bends away from the side it is on, so it stays over the tank
    if (over && stage != WIN) up_ = 0, y = -96;
    if (!up_ && stage != WIN) y = -96;
    const float near_ = std::clamp(1 - (y + 96) / 60, 0.f, 1.f);         // out of the way, the whole pole is above the screen
    V3 to[2] = {px(TX + W / 2 - 30 * elbow.x * (1 - bend), -34 - 120 * near_ - (stage == WIN ? 170 * smooth(262, 300, s) : 0), -6), px(TX + x, TY + y, -14)};
    if (ride && !fresh) {                                                 // on the sand it is where the paint is, to the pixel: what the spring would leave behind is added
        const V3 p = up[0].p[1], v = up[0].v[1];
        to[1].x = p.x + ((to[1].x - p.x) / .74f - v.x) / k; to[1].y = p.y + ((to[1].y - p.y) / .74f - v.y) / k;
    }
    move(up[0], to, 2, k, .74f);
#ifdef SELFTEST
    if (test::value("trace", 0) && down_ && (q.phase == Boss::ACT ? q.t < q.comes() + 130 : q.t < 60)) test::log("roll %d %d want %.1f at %.1f paint %d across %.2f", q.phase, q.t, y, downOf(up[0].p[1]) - TY, q.phase == Boss::ACT ? q.t < q.comes() ? -1 : q.brow + q.rolled() : q.brow + q.peeled(), across.x);
#endif
    across.go(quarter, .14f, .68f); squeeze.go(0, .16f, .78f); if (!down_ || q.phase == Boss::ACT) fat.go(0, .1f, .7f);
    slope.go(lean, .08f, .80f); fold.go(bend, .10f, .74f);
    soak.go(full, .06f, .70f);
    const float cx_ = acrossOf(up[0].p[1]), cy_ = downOf(up[0].p[1]), dx = fresh ? 0 : quarter > .5f ? beforeY - cy_ : cx_ - beforeX;
    beforeX = cx_; beforeY = cy_;
    if (on) whirl = -dx / NAP; else whirl *= .972f;
    turns += whirl;
    snd::drone(SFX_ROLL, over ? 0 : std::clamp(on ? std::fabs(dx) * 1.5f : low_ ? .55f * std::fabs(dipX) : std::fabs(whirl) * .5f, 0.f, 1.f), .86f + std::clamp(std::fabs(whirl) * 1.2f, 0.f, .5f));

    const V3 lo[2] = {room(204, -80 - (dip.y < -40 ? 90 : 0), 296), room(dip.x, dip.y, 285)};
    const float wasX = low[0].n ? low[0].p[1].x : lo[1].x;
    move(low[0], lo, 2, dip.y < -40 ? .020f : dk, .76f);
    dipX = low[0].p[1].x - wasX;
    if (low_) dipTurn -= dipX / NAP;
    // the tray: what comes through the grate falls into it, and it is that colour from then on
    const int ink = stage == INTRO ? 1 : q.tint ? q.tint : q.coat ? q.coat : 1;
    for (int c = 0; c < 3; c++) tray[c] += (((kInk[ink] >> (8 * c) & 255) / 255.f) - tray[c]) * (stage == INTRO && s < 20 ? 1 : .035f);
    const bool stands = !over && !(stage == WIN && s > 250);
    Pump& pump = below->pump;
    if (stands && in.x > .97f && !trayOut) { trayOut = true; pump.tray(108, 240); }
    if (!stands && trayOut) { trayOut = false; pump.tray(); }
    poured += (pump.caught - poured) > 0 ? std::max(1, (pump.caught - poured) / 16) : 0;
    fill.go(stage == WIN ? .35f : std::clamp(.62f + (pump.caught > poured + 20 ? .30f : 0) - (low_ ? .12f : 0) - .05f * (q.phase == Boss::ACT), 0.f, 1.f), .02f, .82f);
}
void Fight::drawRoller() {
    if (!up[0].n || up[0].p[1].y > px(0, -70).y) return;
    // the tank is drawn from straight ahead: what lies further back in it is nearer to its middle
    const float mx = acrossOf(up[0].p[1]) - TX, my = downOf(up[0].p[1]) - TY;
    brushed(napIn, up[0].p[1], up[0].p[0], slope.x, turns, blend(0xFFE6EEF0, kInk[paintOf], std::clamp(soak.x, 0.f, 1.f)), elbow.x, std::clamp(fold.x, 0.f, 1.f), 1 - .10f * squeeze.x + .20f * fat.x, true, std::clamp((W / 2 - mx) * .11f / 22, -.6f, .6f), std::clamp((my - 104) * .085f / 22, -.9f, .9f), std::clamp(across.x, -.15f, 1.15f));
}
void Fight::drawTray() {
    const float slide = 210 * (1 - in.x);
    if (slide < 205) {
        C3D_Mtx w;
        Mtx_Identity(&w);
        Mtx_Translate(&w, (167 + slide - 160) * 297 / 320.f, -120.4f, 297, true);
        Mtx_Scale(&w, .92f, 1, 1);
        inked(pan, w, 0xFFFFFFFF, .5f, false);
        u32 ink = 0xFF000000;
        for (int k = 0; k < 3; k++) ink |= (u32)(std::clamp(tray[k], 0.f, 1.f) * 255) << (8 * k);
        Mtx_Translate(&w, -44.6f, 9.2f + .8f * fill.x, 0, true);
        Mtx_Scale(&w, 14 + 22 * std::clamp(fill.x, 0.f, 1.1f), 1, 1);
        inked(pool, w, ink, .06f, false, .45f);
    }
    if (low[0].n && low[0].p[1].y < room(0, -60, 285).y) brushed(nap, low[0].p[1], low[0].p[0], 0, dipTurn, blend(0xFFE6EEF0, kInk[paintOf], std::clamp(soak.x, 0.f, 1.f)), 1, 0, .92f, false);
}
// Among the grains: where the gap is, how far the coat has dried, and the stripe that stays.
void Fight::marks(const Boss& q, const std::function<void(int, int, u16)>& dot) const {
    if (stage == WIN && stripe > 1) {
        const int c = choke[2];
        const int up_ = (int)signY() - 30;
        for (int y = 17; y < 44; y++) for (int x = 0; x < (int)stripe - (int)(3 * rnd(y / 2)); x++) {
            const float dry = rnd(x / 9 * 5 + y * 131);                    // a dry nap: thin at the edges, and thinner the further it went
            if ((y < 19 || y > 41) && dry < .55f) continue;
            if (x > 66 && dry < (x - 66) * .006f) continue;
            if (stripeGone > 0 && rnd(x * 7 + y * 311) < stripeGone * 1.05f) continue;
            dot(x, y + up_, kGrain[c | (1 + (rnd(y * 17) > .5f)) << 3]);
        }
    }
    if (!board || !coated) return;
    const bool act = stage == FIGHT && !over && q.phase == Boss::ACT;
    if (act && q.t >= sand::COMES) for (int c = 0; c < W; c++) if (q.bare(c) || q.touched(c)) {      // a dashed line in the paint's colour: it belongs here
        const int dry = q.drying();
        if (q.shut > 85 || (dry > 20 && q.t / (dry > 60 ? 6 : 12) % 2) || (c + q.t / 6) % 6 > 3) continue;
        const int r = q.surface(*board, c);
        for (int k = 0; k < 2; k++) if (r - 5 + k >= 0) dot(c, r - 5 + k, k ? kGrain[coated | 2 << 3] : kCrust[coated | 2 << 3]);
    }
    if (act && q.blow && q.laid() && q.shut < 90) {                       // over the cut: a dashed line from one half to the other, in no colour, because any will do
        const int dry = q.drying();
        if (dry <= 20 || q.t / (dry > 60 ? 6 : 12) % 2 == 0) for (int c = -22; c <= 22; c++) if (((c + 22 + q.t / 6) % 8) < 5) {
            const int x = q.cut + c, r = q.brow - 8 + c * c / 50;
            if (r >= 1 && r < VISIBLE && !(board->cell(x, RIM + r) & COLOR)) for (int k = 0; k < 3 && r - k >= 0; k++) dot(x, r - k, kGrain[WHITE | (k ? 3 : 1) << 3]);
        }
    }
    enamel(act ? q.drying() : -1, dot);
    if (act && q.blow && q.laidFor() > 8 && q.laidFor() < 52) {           // strings of paint from the roller to the floor: they get thin, and one after another they snap
        const int after = q.laidFor(), up_ = (int)(downOf(up[0].p[1]) - TY + NAP * .6f), low_ = VISIBLE - 3;
        static constexpr int ORDER[5] = {3, 0, 4, 1, 2};
        for (int i = 0; i < 5; i++) {
            const int gone = after - 24 - ORDER[i] * 3, c0 = q.cut + (i - 2) * 4;
            const float left = gone < 0 ? 1 : 1 - gone / 9.f;
            if (left <= 0) continue;
            for (int r = std::max(0, up_); r < low_; r++) {
                const float v = (r - up_) / (float)std::max(1, low_ - up_);
                if (gone >= 0 && std::min(v, 1 - v) > .5f * left) continue;
                const int c = c0 + (int)std::lround((q.cut - c0) * .45f * std::sin(v * (float)M_PI));
                if (c < 0 || c >= W) continue;
                dot(c, r, kGrain[coated | 3 << 3]);
                if (up_ > VISIBLE - 40 || v < .12f || v > .88f) dot(std::min(W - 1, c + 1), r, kGrain[coated | 1 << 3]);
            }
        }
    }
}
// The coat, painted over the grains that are in it. Wet it is one smooth skin, thick at its lower edge; then plate after plate of it
// goes dull, comes apart along its borders, curls up, and falls off (rules: core/crack.h).
void Fight::enamel(int dry, const std::function<void(int, int, u16)>& dot) const {
    static u16 inks[2][5][16];                                            // the coat and what it was touched up with; how dull, how light: 8 is the paint as it is
    static int mixed[2] = {};
    const int other = paints && paints->kind == ROLLER && paints->second ? paints->second : coated;
    const auto& ink = inks[0];
    for (int w = 0; w < 2; w++) if (const int c_ = w ? other : coated; mixed[w] != c_) {
        mixed[w] = c_;
        const u16 own = kGrain[c_ | 2 << 3];
        for (int d = 0; d < 5; d++) for (int l = 0; l < 16; l++) {
            u16 o = 1;
            for (int at : {1, 6, 11}) {
                float v = own >> at & 31;
                v += ((at == 1 ? 22.f : 25.f) - v) * .105f * d;           // chalk
                v = l < 8 ? v * (.22f + .78f * l / 8) : v + (31 - v) * (l - 8) / 8.2f;
                o |= (u16)std::clamp((int)(v + .5f), 0, 31) << at;
            }
            inks[w][d][l] = o;
        }
    }
    // The nap of the roller: every column has a stroke of its own, long and uneven. 0 to 1.
    auto nap = [](int c, int r) {
        auto at = [&](int k) { u32 h = (u32)(c * 374761393 + k * 668265263); h = (h ^ h >> 13) * 1274126177u; return (h >> 16 & 255) / 255.f; };
        const float v = (r + c * 13 % 29) / 26.f; const int k = (int)v; const float f = v - k;
        return at(k) + (at(k + 1) - at(k)) * f * f * (3 - 2 * f);
    };
    struct Run { int c, r, most; };                                       // paint that is too thick to stay where it is
    static constexpr Run RUN[6] = {{-9, 6, 74}, {8, 14, 96}, {1, 4, 40}, {-4, 34, 58}, {11, 62, 44}, {-11, 58, 50}};
    const int cut = paints ? paints->cut : 0, brow = paints ? paints->brow : 0, way = paints ? std::max(1, paints->way()) : 1;
    int run[6] = {};
    if (down_ && paints) for (int i = 0; i < 6; i++) if (const int age = paints->phase == Boss::ACT ? paints->laidFor() - i * 9 : 999; age > 0) run[i] = 3 + (int)((RUN[i].most - 3) * (1 - std::exp(-age / 120.f)));      // quick at first, and slower as it sets
    static s16 from_[W], to_[W];
    auto mine = [&](int c, int r) { const u8 g = board->cell(c, RIM + r); return g & WET && ((g & COLOR) == coated || (g & COLOR) == other); };
    for (int c = 0; c < W; c++) { int r = 0; while (r < VISIBLE && !mine(c, r)) r++; from_[c] = r; int e = r; for (int k = r; k < VISIBLE && k < e + 40; k++) if (mine(c, k)) e = k + 1; to_[c] = e; }
    const int glint = (int)(t * 46) % 210 - 40;
    for (int c = 0; c < W; c++) {
        if (from_[c] >= VISIBLE) continue;
        const int a = std::max(0, c - 2), b = std::min(W - 1, c + 2), slope = std::clamp(from_[a] - from_[b], -3, 3);
        const bool under = from_[c] && board->cell(c, RIM + from_[c] - 1) & COLOR;      // something has landed on it
        for (int r = from_[c], k = 0; r < to_[c]; r++) {
            if (!mine(c, r)) { k = 0; continue; }
            int left = 0;                                                 // rows of it below this one
            while (left < 3 && r + left + 1 < VISIBLE && mine(c, r + left + 1)) left++;
            const Crack& q = crack(c, r);
            const int late = q.plate * 53 % 40, d = dry < 0 ? 0 : std::clamp((dry - late) / 7, 0, 4), wet = 4 - d;      // each plate goes dull in its own time
            int l = 8;
            if (!under) l += (k == 0 ? 6 : k == 1 ? 4 : k == 2 ? 2 : 0) * (wet + 1) / 5;
            if (k > 1 && !down_) l += slope > 1 ? 1 : slope < -1 ? -1 : 0;
            if (down_) {                                                  // a stripe: its sides are its edges, and the nap ran down
                const bool a_ = c && mine(c - 1, r), b_ = c < W - 1 && mine(c + 1, r), c_ = c > 1 && mine(c - 2, r), d_ = c < W - 2 && mine(c + 2, r);
                l += (!a_ ? 5 : !c_ ? 2 : 0) * (wet + 1) / 5 - (!b_ ? 4 : !d_ ? 2 : 0);
                if (const int by = wetAt - r; by >= 0 && by < 26) l += 4 * (26 - by) / 26;      // still running where it has just been
                if (a_ && b_) {
                    const int u = c - cut;
                    const float far = std::clamp((r - brow) / (float)way, 0.f, 1.f), n = nap(c, r);
                    l += (int)std::lround((n - nap(c + 1, r)) * 2.3f * (1 - .4f * far));        // each stroke of it stands up a little
                    if (c_ && d_ && (!(c > 2 && mine(c - 3, r)) || !(c < W - 3 && mine(c + 3, r)))) l--;      // inside the ridges it left along both sides
                    if (wet > 1 && (u == -6 || u == -5 || u == 4) && n < .72f - .5f * far) {            // it shines along its length, and a light goes down it
                        const int s = (r - (int)(t * 40)) % 260, by = std::abs(s < 0 ? s + 260 : s);
                        l += (u == -5 ? 3 : 2) + (by < 26 ? 2 : 0);
                    }
                    for (int i = 0; i < 6; i++) if (run[i]) {
                        const int d = u - RUN[i].c, y = r - brow - RUN[i].r, low = run[i] - y;
                        if (y < 0 || low < 0 || std::abs(d) > (low < 5 ? 2 : 1)) continue;
                        if (low < 5) l += low == 0 ? -4 : d == 2 || (low == 1 && d > 0) ? -3 : d == -1 && low > 1 ? wet > 1 ? 6 : 3 : 1;      // the drop at the end of it
                        else if (y > 3) l += d < 0 ? 2 : d > 0 ? -2 : 1;
                    }
                    if (n > 1.24f - .66f * far) {                             // the roller runs dry: here it only touched the tops of the grains, and the layer looks through
                        const int x_ = u + Boss::STRIPE;
                        const u8 g = board->cell(c, RIM + r), was = x_ >= 0 && x_ <= 2 * Boss::STRIPE ? paints->under[x_][r] : 0;
                        const u16 a = ink[std::max(d, 1)][std::clamp(l - 2 + (int)((g & 0x18) >> 3) / 2, 0, 15)], o = was ? kGrain[was | (g & 0x18)] : a;
                        u16 m = 1;
                        for (int at : {1, 6, 11}) m |= (u16)(((a >> at & 31) * 9 + (o >> at & 31) * 7) / 16) << at;
                        if (dry < q.when) { dot(c, r, m); k++; continue; }
                    }
                }
            } else if (k > 2 && (k + (c + q.plate) / 40) % 4 == 0) l--;                                    // the nap has left its lines in it
            if (left == 0) l -= 4; else if (left == 1) l -= 2;
            if (!down_ && wet > 1 && k > 1 && left > 1) { const int s = (c + k * 2 - glint) % 210; if (s >= 0 && s < 9) l += s == 0 || s == 8 ? 1 : 3; }      // a window goes by in it
            if (d > 1) {
                l += (int)((u32)(c * 73 ^ r * 151) % 3) - 1;              // dull: the sand shows through
                if (dry > 45 && q.edge < 14) l += q.up ? 2 : -1;          // and its rims stand up
            }
            const int gape = dry - q.when;
            if (gape > 0 && q.edge <= 1 + gape / 16) l = q.edge <= gape / 20 ? 2 : 4;
            dot(c, r, inks[(board->cell(c, RIM + r) & COLOR) != coated][d][std::clamp(l, 0, 15)]);
            k++;
        }
    }
    for (const Chip& p : chip) if (p.n) {
        const float tip = std::cos(p.a);
        const int shade = 9 - (int)(4 * std::fabs(std::sin(p.a)));
        for (int i = 0; i < p.n; i++) {
            const int c = p.c[i], r = p.r[i], x = (int)std::floor(c + p.x), y = (int)std::floor(p.my + (r - p.my) * tip + p.y);
            if (x >= 0 && x < W && y >= 0 && y < VISIBLE) dot(x, y, ink[4][std::clamp(shade + (crack(c, r).edge < 6 ? (crack(c, r).up ? 3 : -3) : 0), 0, 15)]);
        }
    }
}
// A plate comes off: it tips towards us and falls in front of the sand.
void Fight::chips(const Boss& q) {
    for (Chip& p : chip) if (p.n) {
        p.age++;
        p.a += .012f + .0022f * p.age;
        if (p.age > 7) p.v += .13f;
        p.y += p.v; p.x += p.vx;
        if (p.my + p.y > VISIBLE + 10) p.n = 0;
    }
    if (q.phase != Boss::ACT || q.t < q.dries() || !board) return;
    const int now = q.t - q.dries() + 1;                                  // those that go with the next tick are taken down now, while they are still there
    for (int k = 0; k < PLATES; k++) if (lets(k, sand::FLAKES - 10) == now) {
        Chip* p = nullptr;
        for (Chip& e : chip) if (!e.n) { p = &e; break; }
        if (!p) return;
        int n = 0, sum = 0, mid = 0;
        for (int r = k / PLATES_X * PLATE_H - PLATE_H; r < k / PLATES_X * PLATE_H + 2 * PLATE_H; r++) for (int c = k % PLATES_X * PLATE_W - PLATE_W; c < k % PLATES_X * PLATE_W + 2 * PLATE_W; c++) {
            if (r < 0 || r >= VISIBLE || c < 0 || c >= W || n >= Chip::MOST || crack(c, r).plate != k) continue;
            const u8 g = board->cell(c, RIM + r);
            if (g & WET && (g & COLOR) == coated) { p->c[n] = (u8)c; p->r[n] = (u8)r; n++; sum += r; mid += c; }
        }
        if (n < 5) continue;                                              // crumbs
        p->n = (s16)n; p->my = sum / (float)n; p->x = p->y = p->v = p->a = 0; p->age = 0; p->vx = (rnd(k) - .5f) * .5f;
        if (k % 3 == 0) snd::play(SFX_FLAKE, .35f, .8f + .5f * rnd(k + 9));
        for (int i = 0; i < 4; i++) puff(TX + mid / (float)n + (rnd(k * 5 + i) - .5f) * 12, TY + p->my, (rnd(k + i * 3) - .5f) * 1.4f, -.3f - rnd(k * 7 + i) * .8f, coated, 34);
    }
}

void Fight::top(int eye) {
    auto grains_ = [&] {
        for (const Bit& g : bit) if (g.life && g.y > -2) {
            const u32 fade = g.home || g.life > 12 ? 255 : g.life * 21;
            const u32 c = g.c && g.c < 5 ? kInk[g.c] : 0xFFFFF6E4;
            if (const float v = std::fabs(g.vx) + std::fabs(g.vy); kind == HOSE && v > 2.2f) {      // fast ones leave a tail
                gfx::rect(std::floor(g.x - g.vx * 1.3f), std::floor(g.y - g.vy * 1.3f), 1, 2, (c & 0xFFFFFF) | fade * 80 / 255 << 24);
                gfx::rect(std::floor(g.x - g.vx * .65f), std::floor(g.y - g.vy * .65f), 2, 2, (c & 0xFFFFFF) | fade * 150 / 255 << 24);
            }
            gfx::rect(std::floor(g.x), std::floor(g.y), 2, g.c ? 2 : 3, (c & 0xFFFFFF) | fade << 24);
        }
    };
    if (kind == HOSE) gfx::under(), drawAir(), grains_();                                          // they go in under its head
    begin(eye > 0);
    Pail::screen(eye);
    switch (kind) { case HOSE: drawHose(); break; case NECKS: drawNecks(); break; case TUBES: drawTubes(); break; case COIL: drawCoil(); break; case LANE: drawLane(); break; case ROLLER: drawRoller(); break; case CHILL: drawChill(); break; case CLOCK: drawClock(); break; default: drawPipes(); break; }
    scene::end();
    gfx::over();
    if (kind == PIPES) drawMouths();
    if (kind == LANE && carried && cy > -30) gfx::canvas(parcel[parcelOn], std::floor(cx + .5f) - 22, std::floor(cy + .5f) - 22);
    if (kind == COIL && blobW_ > 1) {                                     // through the grate: the same rubber, down to the edge of the screen
        const float w = blobW_;
        for (int y = 0; y < 12; y++) for (int k = 0; k < 6; k++) {
            const float x0 = -w + 2 * w * k / 6, x1 = -w + 2 * w * (k + 1) / 6;
            static constexpr u8 LIT[6] = {150, 178, 200, 192, 168, 134};
            const float a = (x0 + x1) / 2 / w;
            const bool red = part((-y - 4 * a * a - blobHigh * .55f) / 13.f + 8) < .42f;
            const u32 c = red ? 0x3A48E2 : 0xDCEEF2;
            auto f = [&](int at) { return (c >> at & 255) * LIT[k] / 200; };
            gfx::rect(std::floor(TX + atBlob + x0), TY + VISIBLE + y, std::ceil(x1 - x0), 1, 0xFF000000 | f(16) << 16 | f(8) << 8 | f(0));
        }
    }
    drawWater();
    if (kind != HOSE) grains_();
}

void Fight::bottom() {
    begin(false);
    if (kind == HOSE) {
        const V3* p = low[0].p;
        if (!low[0].n || bag.gone()) return;
        const float off = std::clamp(away.x * 4, 0.f, 1.f);
        limb(p, 7, 70, 8, [&](float u) { return 7.6f + 2.6f * off + .8f * ribs(u, 23) + bag.swell(u); }, [&](float u) { return u > .985f ? INK : bag.ink(u, ribs(u, 23) < -1 ? GROOVE : ENAMEL); }, .12f);
        bag.draw();
        if (off > .02f) ringOn(p, 7, .965f, 11 * off);
    } else if (kind == NECKS) {
        const float slide = 190 * (1 - std::min(1.f, in.x)), out = 1, down = std::clamp(press.x, 0.f, 1.1f), g = 1 - .05f * down;      // it comes along the wall, like everything else that stands in here
        if (slide > 180) return;
        const V3 c = room(214 + slide, 92, 316);
        put(button, c + V3{0, 0, 3.4f * down}, 0, 0, g, .5f);
        put(pushed, c + V3{0, 0, (-14 + 3.4f * down) * g}, 0, 0, g, 0, true);
        put(flap, c + V3{0, 33, -3} * out, 0, 2.45f * lid.x, out, .3f);
    } else if (kind == TUBES) {
        bucket.draw(t);
        for (int j = 0; j < 7; j++) {
            const V3* p = low[j].p;
            if (away.x < .02f) break;
            limb(p, 5, 22, 4, [](float) { return 1.6f; }, [&](float u) { const u32 c = juice(.5f - .5f * u, rnd(j)); return c ? c : 0xFFD6D8C4; }, .2f, 1, false);
            limb(p, 5, 22, 5, [](float) { return 3.1f; }, [](float) { return 0xFFFFFCF0; }, 1.2f, .42f);
            capOn(p, 5);
        }
        bucket.front(t);
    } else if (kind == COIL) {
        if (away.x < .02f) return;
        const V3* p = low[0].p;
        const float f = std::max(.3f, air.x + .3f);
        const float neck = std::max(0.f, blobW_ - 9 * f) * std::clamp(beneath.x, 0.f, 1.f);
        auto thick = [&](float u) { return ((22 - 13 * u) * f * (1 + .5f * bump(u, swallow, .16f)) + neck * smooth(.70f, 1, u)) * (1 - .13f * bump(std::min(part(u * 13), 1 - part(u * 13)), 0, .1f)); };
        limb(p, 7, 79, 10, thick, [](float u) { return part(u * 6.5f) < .36f ? RED : ENAMEL; }, .45f);
        cups(p, 7, 17, .12f, .90f, thick);
        put(valve, p[6] + V3{0, 0, -8}, wheel * 2, .1f, .8f, .5f);
    } else if (kind == LANE) {
        for (int i = 0; i < 12; i++) if (const Spill& e = spill[i]; e.on && !e.high) put(model(e.kind), room(e.x, e.y, i & 1 ? 214 + i : 240 + i), e.a, e.b, i & 1 ? .85f : .95f, .3f);
        const float slide = 235 * (1 - std::min(1.f, in.x));
        if (slide > 230) return;
        const V3 c = room(BOX + slide + sways, 203 - hung, 268);
        for (int i = 0; i < ndrop; i++) {                                 // what has been brought back falls in, turning
            const auto& d = drop[i];
            const float fall = std::min(1.f, d.t * 1.7f), lies = below->pump.boxed ? std::min(205.f - i % 3 * 3, Pump::BINY + 5 - below->pump.binHeight((int)(BOX + d.x))) : 205.f - i % 3 * 3, shut = leafs[std::clamp((int)((d.x + 52) / 35), 0, 2)].x, y = -70 + (lies + (203 - std::min(203.f, lies)) * std::clamp(shut * 1.4f, 0.f, 1.f) + 70) * fall * fall, rest = smooth(.5f, .7f, d.t);
            put(model(d.kind), room(BOX + slide + sways + d.x, y - hung, 264 + (i % 3) * 5), (1 - fall) * 7 + (rnd(i) - .5f) * 1.4f * (.4f + .6f * rest), .3f, 1, .3f);
        }
        const float ta = std::cos(tilt), tb = std::sin(tilt);
        auto at_ = [&](V3 o) { return c + V3{o.x * ta - (o.y + 18) * tb, o.x * tb + (o.y + 18) * ta - 18 + 31 * std::fabs(tb) * std::clamp(1 - hung / 26, 0.f, 1.f), o.z}; };      // it rocks on its edges
        put(crate, at_({0, 0, 0}), tilt, 0, 1, .2f);
        put(lostSign, at_({0, -3, -25}), tilt, 0, 1.5f, .2f);
        put(lostA, at_({0, 2.6f, -27.5f}), tilt, 0, 1.5f, 0, true); put(lostB, at_({0, -8.6f, -27.5f}), tilt, 0, 1.5f, 0, true);
        inBox(c);
        for (int k = 0; k < 3; k++) {
            const V3 h = at_({(k - 1) * 31.2f, 23, 24}), f = at_({(k - 1) * 31.2f, 16.5f, -26.5f});
            put(leaf, h, tilt, 1.66f * (1 - leafs[k].x) - (float)M_PI, 1, .2f);
            C3D_Mtx w;                                                    // what holds it shut: red, and green once it does
            Mtx_Identity(&w);
            Mtx_Translate(&w, f.x, f.y, f.z, true);
            Mtx_RotateZ(&w, tilt, true);
            const float g = std::clamp(latch[k].x, 0.f, 1.f), big = 1 + .5f * std::sin(g * (float)M_PI);
            Mtx_Scale(&w, big, big, 1);
            inked(clasp, w, g < .5f ? blend(0xFF3A3AE0, 0xFFFFFFFF, g * 2) : blend(0xFFFFFFFF, 0xFF4CBC3C, g * 2 - 1), .4f, false);
        }
        if (away.x > .02f) {
            V3 p[7];
            for (int i = 0; i < 7; i++) p[i] = low[0].p[i] + V3{slide * peel.x * low[0].p[i].z / 320, 0, 0};      // it goes where the box goes
            floats(p, 7, 30, 7.4f);
        }
        if (stage == INTRO) {                                             // first it has got hold of the wrong thing
            const V3 at = low[0].p[6];
            const float fell = std::max(0, s - 126);
            if (s > 106 && fell < 34) put(flop, at + V3{0, -9 - .13f * fell * fell, -3}, .35f * std::sin(t * 4) + .07f * fell, .3f, 1, .6f);
            if (s > 140 && s < 230) put(armband, at + V3{0, -8, -4}, .3f * std::sin(t * 3), .3f, 1, .6f);
        }
    } else if (kind == ROLLER) drawTray();
    else if (kind == CHILL) drawBoiler();
    else if (kind == CLOCK) drawGears();
    else {
        const V3* a = low[0].p;
        limb(a, 8, 44, 10, [](float) { return 8.97f; }, [](float) { return ENAMEL; }, .55f);
        cuffOn(wallBig, a, 8, 2 / 7.f - .008f); cuffOn(wallBig, a, 8, 4 / 7.f);
        put(wallFloor, {(27 - 160) * 302 / 320.f, -120.5f + 5.6f, 302}, 0, 0, 1, .55f);
        const V3* c = low[1].p;
        limb(c, 6, 30, 8, [](float) { return 4.34f; }, [](float) { return ENAMEL; }, .55f);
        cuffOn(wallSmall, c, 6, .627f);
        const V3 v = along(a, 8, 3 / 7.f);
        put(body, v, 0, 0, 1, .55f);
        wheelAt(valve, v + V3{0, 0, -19}, wheel);
        for (int k = 0; k < 2; k++) {
            const V3* p = low[2 + k].p;
            if (peel.x < .2f && p[6].y < -100) continue;
            const float f = part(march + k * .4f), on = std::min(1.f, std::min(f, 1 - f) * 8);
            auto thick = [&](float u) { return 9.5f + 5 * on * bump(u, f, .06f) + (surge > -1 ? 5 * bump(u, surge, .075f) : 0); };
            limb(p, 7, 46, 8, thick, [&](float u) { return u > .985f ? INK : blend(ENAMEL, kInk[1 + k * 2], .7f * on * bump(u, f, .06f)); }, .55f);
            for (float u : {.2f, .5f, .8f, .96f}) ringRound(p, 7, u, thick, .035f);
        }
    }
}
// Standing water below: a far edge, the body, moving light in it, and bubbles.
float swell_(float x, float t) { return 1.9f * std::sin(x * .047f + t * 1.9f) + 1.1f * std::sin(x * .121f - t * 2.7f) + .5f * std::sin(x * .29f + t * 4.1f); }
void pond(float top, float t, float stir) {
    constexpr float STEP = 8, LOW = 240;
    const float deep = std::min(LOW, top + 40), rise = std::min(1.f, (LOW - top) * .2f);
    static constexpr float POST[4] = {14, 34, 48, 110};                   // the pipe and the stand
    for (float x = 0; x < 320; x += STEP) {
        const float n = x + STEP, a = top + rise * swell_(x, t), b = top + rise * swell_(n, t), fa = top - 5 * rise + rise * .7f * swell_(x * 1.3f + 40, t * .8f), fb = top - 5 * rise + rise * .7f * swell_(n * 1.3f + 40, t * .8f);
        gfx::pane(x, std::min(fa, a), n, std::min(fb, b), a, b, clear(LIGHT, .34f), clear(LIGHT, .50f));      // the surface, seen from a little above
        gfx::pane(x, a, n, b, deep, deep, clear(MID, .55f), clear(SEA, .74f));
        if (deep < LOW) gfx::rect(x, deep, STEP, LOW - deep, clear(SEA, .74f));
        float foam = 1.2f + .8f * std::sin(x * .19f + t * 1.3f);
        for (float p : POST) foam += 2.6f * std::max(0.f, 1 - std::fabs(x + 4 - p) / 11);      // it laps against what stands in it
        gfx::pane(x, a - .5f, n, b - .5f, a + foam, b + foam, clear(FOAM, .85f), clear(FOAM, .35f));
    }
    const float h = LOW - top - 5;
    float under[40];
    for (int i = 0; i < 40; i++) under[i] = std::min(LOW, top + 2 + rise * swell_(i * STEP + 4, t));
    for (int k = 0; k < 2; k++) gfx::dapple(glint, 0, STEP, 40, under, LOW, 26, k ? 4 - t * .021f : t * .017f, k ? 2 + t * .013f : t * .009f, clear(0xFFFFFF, .045f));
    for (int i = 0; i < 12 && h > 9; i++) {
        const float f = part(t * (.22f + .10f * rnd(i)) + rnd(i + 20)), x = 5 + rnd(i + 7) * 308 + 2 * std::sin(t * 3 + i * 2), d = 1 + (i % 3 == 0);
        gfx::rect(std::floor(x), std::floor(LOW - h * f), d, d, clear(FOAM, (.35f + .25f * stir) * std::min(1.f, f * 5) * std::min(1.f, (1 - f) * 8)));
    }
}
// Water out of the grate, from y0 to y1 and still going at both ends.
void fall(float x, float y0, float y1, float foot, bool lands, float t, int seed) {
    const float len = y1 - y0;
    if (len < 2) return;
    gfx::pane(x - 4, y0, x + 4, y0, y1, y1, clear(LIGHT, .16f), clear(LIGHT, .10f));
    for (int k = 0; k < 4; k++) {
        const float u = k / 3.f - .5f, a = x + u * 7, b = x + u * foot + .8f * std::sin(t * 9 + k * 2.3f + seed);
        gfx::line(a, y0, b, y1, 1.6f, clear(LIGHT, .42f));
        for (int i = 0; i < 2; i++) {
            const float f = part(t * 150 / (len + 40) + rnd(k * 7 + seed * 31) + i * .5f), g = std::min(1.f, f + 11 / len);
            gfx::line(a + (b - a) * f, y0 + len * f, a + (b - a) * g, y0 + len * g, 1.4f, clear(FOAM, .9f));
        }
    }
    if (!lands) return;
    for (int i = 0; i < 8; i++) {                                         // thrown up a little where it goes in
        const float f = part(t * (2.1f + rnd(i + seed)) + rnd(i * 5 + seed)), d = (rnd(i * 3 + seed) - .5f) * 2;
        gfx::rect(std::floor(x + d * (foot * .5f + 7 * f)), std::floor(y1 - (4 + 4 * rnd(i + seed * 3)) * 4 * f * (1 - f)), 1 + (i % 3 == 0), 1, clear(FOAM, .8f * (1 - f * f)));
    }
    for (int i = 0; i < 2; i++) {                                         // rings going out from it
        const float f = part(t * .9f + i * .5f + rnd(seed)), r = foot * .5f + 16 * f;
        gfx::rect(x - r, y1 - 1 + f, 2 * r, 1, clear(FOAM, .45f * (1 - f)));
    }
}
void Fight::flat() {
    if (kind == TUBES) bucket.drops();
    if (kind != NECKS) return;
    const float top = 240 - 66 * level.x;
    float stir = 0;
    for (int k = 0; k < 5; k++) if (const Stream& r = run_[k]; r.head > 0) {
        const float len = top + swell_(r.x, t) - 10;
        fall(r.x, 10 + len * r.tail, 10 + len * r.head, 7 + 5 * r.head, r.head >= 1, t, k + 9);
        stir = 1;
    }
    if (level.x > .004f) pond(top, t, stir);                              // the water is up to its feet
}
