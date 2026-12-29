// RUNS FAST: the hands of the pace clock. The rules are Boss::clock and Boss::looping (core/boss.cpp). Everything moves in steps: a hand jumps, overshoots a
// little and settles, and the works down there turn a tooth with it.
#include "fight.h"
#include "audio.h"
#include "below.h"
#include "limbs.h"
#include "tank.h"
using namespace scene;
using namespace sand;
using namespace limbs;
namespace {
constexpr float TX = 140, TY = 12, PX = W / 2.f, PI = (float)M_PI, FLOOR = 214;
constexpr u32 YELLOW = 0xFF22B4F6;
constexpr float FROM = .68f, LONG = 70;             // where the hand stands when a loop begins; it goes as far to the other side, over a stud for each piece
float atNotch(const Boss& q, float k) { return FROM - 2 * FROM * k / std::max(1, q.notches); }
int kept(const Boss& q) { return q.loop < Boss::WIND ? q.provoked ? std::min(q.down, q.notches) : q.notch : std::clamp(q.down - q.out, 0, q.notches); }      // studs that are lit
constexpr float PARK = 1.86f;                     // where a hand waits: out over the side, above the tank
}
V3 Fight::tipOf(int k, float u) const {           // along a hand: from its hub, bent the more the further out
    const float a = hand_[k].x + (k ? -spun * .7f : spun + turned), l = (k ? .56f : 1.f) * length.x * u, d = k ? 0 : bent.x * u * (1 - u) * 4;
    return px(TX + PX + std::sin(a) * l + std::cos(a) * d, TY + Boss::HUB + std::cos(a) * l - std::sin(a) * d, k ? -20 : -28);
}
V3 Fight::cogAt(int k) const {                     // they mesh: each stands as far from the next as both are wide
    static constexpr float DIR[3] = {0, -2.5f, -.95f};
    const float far = 150 * (1 - std::clamp(in.x, 0.f, 1.f));
    if (!k) return {206 + far, 128, 0};
    const float d = (TEETH[0] + TEETH[k]) * COG - 1.4f;
    return {206 + far + std::cos(DIR[k]) * d, 128 + std::sin(DIR[k]) * d, DIR[k]};
}
void Fight::beat(float hard) { goesTo += hard * 2 * PI / TEETH[0]; wound_.v += .06f; }
bool Fight::flick(int x, int y) {                  // on the lower screen: a wheel can be pushed on
    for (int k = 0; k < 3; k++) { const V3 c = cogAt(k); if (!cog[k].off && std::hypot(x - c.x, y - c.y) < TEETH[k] * COG) { drive.v += (k ? -.05f : .05f) * (y > c.y ? -1 : 1); snd::play(SFX_FLICK, .7f, .7f + .15f * k); return true; } }
    return false;
}

void Fight::clock(const Boss& q, const Board& b) {
    float a0 = PARK, a1 = -PARK, l = 120, stiff = .04f, damp = .82f, bend_ = 0;
    if (stage == INTRO) {
        if (s == 4) { tank->say("RUNS", W / 2, 84, 1, Tank::STAY, 22, 9999); tank->say("FAST", W / 2, 112, 3, Tank::STAY, 22, 9999); }
        l = 138;
        if (s == 1) for (Soft& h : hand_) h.x = &h == hand_ ? PARK : -PARK;
        // Tick by tick it takes the words along, down through the grate. Then time goes back, and every grain with it. The second time the clock runs away with them.
        constexpr int STEPS = 11, ONE = 74, BACK = ONE + STEPS * 7 + 36, TWO = BACK + 58;
        static constexpr s16 RUN[STEPS + 1] = {0, 9, 17, 24, 30, 35, 39, 42, 45, 47, 49, 51};
        const bool again = s >= TWO, back = s >= BACK && !again;
        auto swing = [&](int at) { return -.95f + 1.9f * smooth(BACK, BACK + 40, at); };
        int n = -1; bool step = false;
        if (again) { while (n < STEPS && s - TWO >= RUN[n + 1]) if (++n == STEPS) break; step = n < STEPS && s - TWO == RUN[n]; }
        else if (s >= ONE) n = (s - ONE) / 7, step = n < STEPS && (s - ONE) % 7 == 0;
        a0 = n < 0 ? s > 30 ? .95f : PARK : back ? swing(s) : .95f - .19f * std::min(n, STEPS - 1);
        if (n < 0) a0 += .05f * smooth(ONE - 14, ONE - 2, s);              // it draws back before the first
        if (!back && !again && n >= STEPS) a0 += (.012f + .02f * smooth(BACK - 34, BACK, s)) * std::sin(s * 1.7f) - .05f * smooth(BACK - 16, BACK - 2, s);
        stiff = n < 0 ? .05f : back ? .5f : again ? .36f : .28f; damp = n < 0 ? .82f : back ? .5f : .64f;
        turning = back && s < BACK + 44;
        const float c = PX + std::sin(a0) * l;
        if (s == 1) wound_.x = -.62f, wound_.v = 0;
        if (s == 80) snd::play(SFX_SPROING, .5f, 1.3f);
        for (int k = 1; k < 3; k++) if (s == (k == 1 ? 58 : 70)) { snd::play(SFX_CLANK, .6f, 1 + .25f * k); drive.v += k == 1 ? .05f : -.04f; tank->bump(.5f); below->mii[0].hop(.7f); }
        if (s == BACK) snd::play(SFX_REWIND, .9f, 1.8f);
        if (s > BACK - 34 && s < BACK + 10) for (int i = 0; i < 14; i++) { const int x = (int)(44 * rnd(i * 7 + s * 3)); below->pump.rise(x, (u8)(rnd(i * 5 + s) < .5f ? 1 : 3)); if (i % 3 == 0) tank->grate.push(x, .03f), below->pump.grate.push(x, .03f); }
        Tank::Taken got[190];
        if (s >= BACK - BACKFALL && s < BACK + 40 - BACKFALL) {             // each leaves the grate in time to be there when the hand comes by
            const int from = s == BACK - BACKFALL ? 0 : (int)(PX + std::sin(swing(s + BACKFALL - 1)) * l), to = (int)(PX + std::sin(swing(s + BACKFALL)) * l);
            for (int i = 0, k = tank->missing(from, to, 190, got); i < k; i++) unfall(TX + 3 + (got[i].x * .45f) * rnd(i * 3 + s), TY + VISIBLE, TX + got[i].x, TY + got[i].y, got[i].c);
        }
        if (back) {
            goesTo -= STEPS * 2 * PI / TEETH[0] * (smooth(BACK, BACK + 40, s) - smooth(BACK, BACK + 40, s - 1));
            tank->untake((int)(PX + std::sin(hand_[0].x) * l) - 200, (int)(PX + std::sin(hand_[0].x) * l) + 2);
            if (s >= BACK + 46) tank->untake(0, W);
        } else if (step) {
            snd::play(SFX_TICK, .9f, again ? 1 + .05f * n : n & 1 ? .84f : 1); beat(1); tank->bump(.7f);
            for (int sweep = 0; sweep < 8; sweep++) for (int k = tank->take(n == STEPS - 1 ? -9 : (int)c - 10, n ? (int)c + 34 : W, 60, 134, 190, got), i = sweep & 1; i < k; i += 3) puff(TX + got[i].x, TY + got[i].y, (again ? -1.8f : -1.2f) - 2.4f * rnd(i + s + sweep), -1.6f * rnd(i * 3 + s), got[i].c, 90);
        }
        if (again && n >= STEPS) { a0 = PARK - 2 * PI; stiff = .035f; damp = .84f; goesTo += .035f * (1 - smooth(TWO + 51, 330, s)); }      // it cannot stop, and goes out of the top on the other side
        if (s == 310) tank->hush();
    } else if (stage == FIGHT) {
        const bool loops = q.phase == Boss::ACT && !q.blow;
        turning = q.turnsBack();
        l = LONG;
        if (!q.blow && q.phase == Boss::WARN) { a0 = PARK - (PARK - FROM) * smooth(10, 56, q.t); stiff = .07f; if (q.t >= 40 && (q.t - 40) % 12 == 0 && (q.t - 40) / 12 < q.notches) snd::play(SFX_FLICK, .5f, .8f + .08f * (float)((q.t - 40) / 12)); }
        if (q.blow && q.phase == Boss::WARN) { a0 = PARK - .72f * smooth(20, 70, q.t); a1 = -a0; if (q.t > 60 && q.t % 26 == 0) snd::play(SFX_TICK, .6f), beat(1); }
        if (loops) {
            const int k = kept(q), to_go = q.left();
            a0 = atNotch(q, q.loop < Boss::WIND ? q.notch : q.notches * k / (float)std::max(1, q.down));      // all the way back, however few came down
            stiff = .28f; damp = .60f;
            if (q.loop == Boss::COUNT && q.fails) a0 += .014f * std::sin(s * .9f) * std::sin(s * .13f);      // it has been wound too far: from now on it is loose
            if (q.loop == Boss::COUNT && to_go == 1) a0 += .010f * std::sin(s * 1.3f);      // one more: it cannot keep still
            if (q.loop == Boss::HOLDS) { const float u = smooth(16, 44, (float)q.loopT); a0 -= .07f * u + (.008f + .014f * u) * std::sin(s * 1.9f); bend_ = -7 * u; if (q.loopT == 16) snd::play(SFX_STRAIN, .5f, 1.4f); }
            if (q.ticked) { beat(1); snd::play(SFX_TICK, .85f, (.84f + .05f * q.notch) * (1 + .1f * q.fails)); if (to_go == 1) snd::later(SFX_TICK, 9, .4f); }
            if (q.snapped) { snd::play(SFX_LATCH, 1, .8f); snd::play(SFX_STRAIN, .8f, 1.2f); tank->bump(2.2f); hand_[0].v -= .14f; goesTo += 2 * PI / TEETH[0] * q.left(); drive.v += .12f; }      // you drained: straight to the last notch
            if (q.shrugs) { wag = 0; snd::play(SFX_FLICK, .8f, .6f); snd::later(SFX_FLICK, 12, .5f); for (int i = 0; i < 10; i++) { const V3 e = tipOf(0, .7f + .3f * rnd(i)); puff(acrossOf(e), downOf(e), (rnd(i * 3) - .5f) * 2, -rnd(i * 5), q.knows, 30); } }
            if (wag < 66) a0 += (a0 < 0 ? .30f : -.30f) * std::sin(std::min(1.f, wag / 6.f) * PI / 2) * (1 - smooth(50, 66, (float)wag)) + .24f * std::sin(wag * PI / 8) * (1 - smooth(44, 66, (float)wag)), stiff = .5f;      // no, no: that one it knows
            if (q.loop == Boss::WIND && q.loopT == 1) snd::play(SFX_REWIND), tank->bump(1.2f), hand_[0].v += .05f;
            if (q.lifted && q.out <= q.down) {                                                       // a piece comes out whole, and off to the others
                const Boss::Drop& d = q.drop[q.down - q.out];
                int r0 = 4, r1 = 0, c0 = 4, c1 = 0;
                for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (d.p.at(r, c)) { r0 = std::min(r0, r); r1 = std::max(r1, r); c0 = std::min(c0, c); c1 = std::max(c1, c); }
                flight[nextFlight++ & 7] = {d.p, TX + d.px + (c0 + c1 + 1) * CELL * .5f, TY + d.py - RIM + (r0 + r1 + 1) * CELL * .5f, 0};
                shoved = lastOne; slid = 0; gap = 0; trades = false;
                snd::play(SFX_FLICK, .8f, 1.5f - .1f * q.out); beat(-1);
            }
            if (q.gives) {                                                                           // you had put one aside: that goes back too
                const bool had = q.heldWas.color, has = board->held.color;
                gap = 0; while (gap < 2 && wasNext[gap].shape == board->next[gap].shape && wasNext[gap].color == board->next[gap].color) gap++;
                trades = has; shoved = lastOne; slid = 0;
                if (had) flight[nextFlight++ & 7] = {q.heldWas, 86, 50, 0, 314, 50 + gap * 37.f};
                if (has) flight[nextFlight++ & 7] = {board->held, 314, 50 + gap * 37.f, 0, 86, 50};
                snd::play(SFX_FLICK, .8f, .9f);
            }
            // and the whole way round once more: what it winds up now had been drained before the loop began
            const int up_ = q.loop == Boss::WIND && q.undid ? std::min(64, q.gone / std::max(1, q.down * Boss::BACKFOR) + 1) : (q.loop == Boss::FLIES && !q.undid) || (q.loop == Boss::RISE && q.owed > 8) ? 44 : 0;
            for (int i = 0; i < up_; i++) { const int x = (int)(W * rnd(i * 7 + s * 3)); below->pump.rise(x, (u8)(1 + (int)(3.99f * rnd(i * 5 + s)))); if (i % 6 == 0) tank->grate.push(x, .03f), below->pump.grate.push(x, .03f); }
            if (q.rose) { goesTo -= .09f; tank->bump(.35f); if (q.risen % 4 == 1) snd::play(SFX_TICK, .35f, 1.3f); if (q.risen == 1) snd::play(SFX_HEAVE, .6f, .8f); }
        }
        const int all = q.owed + q.risen;
        if (loops && q.loop == Boss::RISE && all) turned += (2 * PI * q.risen / all - turned) * .2f;
        else if (turned > 0 && (turned += (2 * PI - turned) * .2f) > 2 * PI - .02f) turned = 0;
        if (q.blow && q.phase == Boss::ACT) {                               // both of them beat, one step out and one back
            const int n = q.t / q.beat(); const float w = n & 1 ? .13f : -.13f;
            a0 = 1.14f + w; a1 = -1.14f + w; stiff = .26f; damp = .62f;
            if (q.ticked) { snd::play(SFX_TICK, 1, n & 1 ? .84f : 1); tank->bump(.9f); beat(2); }
        }
        if (pain < 120) {                                                   // the spring lets go: the hands fly round and round, and slower and slower
            if (pain == 0) { snd::play(SFX_SPROING, 1.1f); tank->bump(2.4f); loosen(hits - 1); for (int i = 0; i < 20; i++) { const V3 e = tipOf(0, .5f + .5f * rnd(i)); puff(acrossOf(e), downOf(e), (rnd(i * 3) - .5f) * 3, -2 * rnd(i * 5), 0, 40); } }
            const float u = pain / 119.f;
            spun = -8 * PI * (1 - (1 - u) * (1 - u) * (1 - u)) ;
            l = 92; stiff = .05f; drive.v -= .02f * (1 - u);
        } else spun = 0;
        if (q.phase == Boss::LAST && pain >= 120) { a0 = .12f * std::sin(t * 2.1f); a1 = -.16f * std::sin(t * 1.7f + 1); l = 84; stiff = .02f; }      // nothing drives them any more
    } else {
        l = 88;
        const int n = std::clamp((s - 40) / 20, -1, 6);
        a0 = n < 0 ? -1.2f : n > 5 ? PARK : -.95f + n * .38f; a1 = -PARK; stiff = n > 5 ? .04f : .24f; damp = n > 5 ? .82f : .64f;
        if (s == 1) snd::play(SFX_LATCH), spun = 0;
        if (n >= 0 && n < 6 && (s - 40) % 20 == 0) beat(1);
    }
    if (over && stage != WIN) a0 = -PARK, a1 = PARK, stiff = .04f, damp = .82f;
    if (stage != INTRO && hand_[0].x < -PI) hand_[0].x += 2 * PI;          // it went out over the top; there it waits
    hand_[0].go(a0, stiff, damp); hand_[1].go(a1, stiff > .1f ? .2f : .04f, stiff > .1f ? .66f : .82f);
    const bool soaked = stage == FIGHT && q.knows && pain > 1 && q.phase == Boss::ACT && !q.blow;      // it takes on the colour it has learned, from its tip up, and loses it the moment it is hurt or gives up
    if (soaked) learnt[0] = kInk[q.knows], learnt[1] = kInk[q.also ? q.also : q.knows], dull_ = (u8)(1 << q.knows | (q.also ? 1 << q.also : 0));
    if (wag < 99) wag++;
    dyed = std::clamp(dyed + (soaked ? .03f : -.09f), 0.f, 1.f);
    if (fresh) dyed = 0, wag = 99;
    if (dyed <= 0) dull_ = 0;
    length.go(l, .05f, .76f); if (fresh) length.x = l;
    bent.go(bend_, .10f, .74f);
    // the works: every beat turns them one tooth
    if (stage == FIGHT && !(q.phase == Boss::ACT) && pain > 130 && q.phase != Boss::LAST && s % 60 == 0) beat(1);
    drive.go(goesTo, .16f, .70f);
    wound_.go(stage == INTRO ? s < 80 ? -.62f : turning ? -.2f : 0 : stage == FIGHT && q.phase == Boss::ACT && !q.blow && pain > 120 ? -.17f * kept(q) / std::max(1, q.notches) : 0, .03f, .88f);      // drawn tighter with every piece
    if (stage != FIGHT) turned = 0;
    if (over) turning = false;
    for (Flight& f : flight) if (f.t < 99) f.t++;
    if (slid < 99) slid++;
    lastOne = b.next[2];
    for (int i = 0; i < 3; i++) wasNext[i] = b.next[i];
    for (int k = 0; k < 3; k++) if (Cog& c = cog[k]; c.off) {
        const float r = TEETH[k] * COG;
        c.vy += .20f; c.x += c.vx; c.y += c.vy; c.a += c.va;
        if (c.y > FLOOR - r && c.vy > 0) {                                    // it bounces, and rolls away on its teeth
            if (c.vy > 1) snd::play(SFX_CLANK, std::min(1.f, .3f + c.vy * .12f), 1.3f - .2f * k), below->mii[0].hop(.7f);
            c.y = FLOOR - r; c.vy *= -.42f; if (c.vy > -.5f) c.vy = 0;
            c.vx = std::max(1.1f, c.vx * .96f); c.va = c.vx / r;
        }
    }
}
void Fight::loosen(int n) {                        // one wheel for each time it is hurt, the small ones first
    const int k = 2 - std::clamp(n, 0, 2);
    if (k < 1 || cog[k].off) return;
    const V3 c = cogAt(k);
    cog[k] = {c.x, c.y, 1.2f, -3.4f, cogTurn(k), .16f, true};
}
float Fight::cogTurn(int k) const {
    const float a = drive.x;
    if (!k) return a;
    const float d = cogAt(k).z;
    return d + PI + PI / TEETH[k] - (a - d) * TEETH[0] / TEETH[k];
}
void Fight::drawClock() {
    for (int k = 1; k >= 0; k--) {
        V3 p[6];
        for (int i = 0; i < 6; i++) p[i] = tipOf(k, i / 5.f);
        if (std::fabs(hand_[k].x) > PARK - .05f && !spun) continue;           // out of sight
        hand(p, 6, k ? .9f : 1.1f, k ? YELLOW : ENAMEL, learnt[0], learnt[1], k ? 0 : dyed);
    }
    put(knob, px(TX + PX, TY + Boss::HUB, -34), hand_[0].x + spun + turned, 0, 1.15f, .5f);
}
float Fight::falls(int k) const {                  // as it comes, the big wheel rolls in along the wall, and the small ones drop into its teeth
    if (stage != INTRO || !k) return 0;
    const int u = s - (k == 1 ? 40 : 52);
    return u < 0 ? -240 : u < 18 ? -240 * (1 - u * u / 324.f) : -9 * std::exp(-(u - 18) * .16f) * std::fabs(std::sin((u - 18) * .42f));
}
void Fight::drawGears() {
    if (in.x < .03f) return;
    put(spring, room(cogAt(0).x, cogAt(0).y, 296), drive.x * .4f, 0, (1.02f + wound_.x) * 1.25f, .6f);
    for (int k = 0; k < 3; k++) {
        const Cog& c = cog[k];
        if (c.off && c.x > 390) continue;
        V3 at = c.off ? V3{c.x, c.y, 0} : cogAt(k);
        const float high = falls(k), rolls = c.off || stage != INTRO ? 0 : k ? high * .012f : (at.x - 206) / (TEETH[0] * COG);
        if (high < -230) continue;
        at.y += high;
        put(gear[k], room(at.x, at.y, c.off ? 262 : k ? 286 : 290), -(c.off ? -c.a : cogTurn(k) + rolls), 0, .9f, .5f);      // on the screen y goes down, in the room up
    }
}
// A stud for every piece it will wait for. Each takes the colour of the piece that came down for it, and loses it when that one is taken out again.
void Fight::studs(const Boss& q, const std::function<void(int, int, u16)>& dot) const {
    if (stage != FIGHT || q.blow || (q.phase != Boss::WARN && q.phase != Boss::ACT)) return;
    const int lit = q.phase == Boss::ACT ? kept(q) : 0, shown = q.phase == Boss::WARN ? std::clamp((q.t - 28) / 12, 0, q.notches) : q.notches;
    auto spot = [&](int x, int y, u16 c) { if (x >= 0 && x < W && y >= 0 && y < VISIBLE) dot(x, y, c); };
    for (int k = 0; k < shown; k++) {
        const float a = atNotch(q, k + 1);
        const int x = (int)std::lround(PX + std::sin(a) * (LONG + 12)), y = (int)std::lround(Boss::HUB + std::cos(a) * (LONG + 12)), i = q.down - (q.loop < Boss::WIND && !q.provoked ? q.notch : q.down) + k;
        const bool on = k < lit;
        const int color = std::clamp<int>(q.drop[std::clamp(i, 0, Boss::LOOPMOST - 1)].p.color, 1, 5);
        const bool spent = on && dull_ >> color & 1 && dyed > .5f;         // a colour it knows is struck out here as well
        const u16 c = spent ? 0x9CE5 : on ? kGrain[color | 1 << 3] : kGrain[5], edge = 0x0843;
        const int r = on ? 4 : 3;
        for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++) { const int d = dx * dx + dy * dy; if (d <= r * r + 1) if (on || d > (r - 1) * (r - 1)) spot(x + dx, y + dy, !on ? c : d > (r - 1) * (r - 1) + 1 || (spent && (dx + dy == 0 || dx + dy == 1)) ? edge : c); }
        if (on && !spent) spot(x - 1, y - 2, kGrain[5]), spot(x - 2, y - 1, kGrain[5]);
    }
}
void Fight::drawFlights() const {
    for (const Flight& f : flight) if (f.t <= FLIGHT) {
        const float u = std::min(1.f, f.t / (float)FLIGHT), k = u * u * (3 - 2 * u);
        Piece p = f.p;
        if (u > .5f) p.rot = 0;                                          // among the others it stands as it is dealt
        drawPiece(p, f.x + (f.tx - f.x) * k, f.y + (f.ty - f.y) * k - 34 * std::sin(k * PI), f.x == 86 || f.tx == 86 ? .77f : 1 - .22f * k);
    }
}
