// RUNS FAST: the hands of the pace clock. The rules are Boss::clock (core/boss.cpp). Everything moves in steps: a hand jumps, overshoots a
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
constexpr float PARK = 1.86f;                     // where a hand waits: out over the side, above the tank
}
V3 Fight::tipOf(int k, float u) const {           // along a hand: from its hub, bent the more the further out
    const float a = hand_[k].x + (k ? -spun * .7f : spun), l = (k ? .56f : 1.f) * length.x * u, d = k ? 0 : bent.x * u * (1 - u) * 4;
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

void Fight::clock(const Boss& q, const Board&) {
    float a0 = q.way_ > 0 ? -PARK : PARK, a1 = -a0, l = 120, stiff = .04f, damp = .82f, bend_ = 0;
    auto reached = [&](float col) { return std::asin(std::clamp((col - PX) / std::max(20.f, length.x), -1.f, 1.f)); };
    if (stage == INTRO) {
        if (s == 4) { tank->say("RUNS", W / 2, 84, 1, Tank::STAY, 22, 9999); tank->say("FAST", W / 2, 112, 3, Tank::STAY, 22, 9999); }
        l = 138;
        if (s == 1) for (Soft& h : hand_) h.x = &h == hand_ ? -PARK : PARK;
        const int n = s < 104 ? -1 : (s - 104) / 9;                         // tick by tick it goes through the word, and takes it along
        a0 = n < 0 ? s > 60 ? -.95f : -PARK : -.95f + n * .1f; a1 = s > 40 && s < 300 ? .98f - .05f * std::max(0, n) : PARK;
        stiff = n < 0 ? .05f : .24f; damp = n < 0 ? .82f : .66f;
        if (n >= 0 && n < 22 && (s - 104) % 9 == 0) {
            snd::play(SFX_TICK, .9f, n & 1 ? .84f : 1); beat(1); tank->bump(.7f);
            const float c = PX + std::sin(a0) * l;
            Tank::Taken got[190];
            const int k = tank->take((int)c - 18, (int)c + 6, 60, 134, 190, got);
            for (int i = 0; i < k; i += 2) puff(TX + got[i].x, TY + got[i].y, 1.2f + 2.4f * rnd(i + s), -1.6f * rnd(i * 3 + s), got[i].c, 90);
        }
        if (n >= 22) a0 = PARK, stiff = .05f, damp = .82f;
        if (s == 318) tank->hush();
    } else if (stage == FIGHT) {
        const bool sweeps = q.phase == Boss::ACT && !q.blow;
        l = q.arm;
        if (!q.blow && q.phase == Boss::WARN) { a0 = q.way_ * -(PARK - (PARK - 1.30f) * smooth(30, 80, q.t)); if (q.t > 70 && q.t % 24 == 0) hand_[0].v += .02f, snd::play(SFX_TICK, .45f, 1.2f); stiff = .05f; }
        if (q.blow && q.phase == Boss::WARN) { a0 = q.way_ * -(PARK - .72f * smooth(20, 70, q.t)); a1 = -a0; l = 72; if (q.t > 60 && q.t % 26 == 0) snd::play(SFX_TICK, .6f), beat(1); }
        if (sweeps) {                                                       // where its tip is on the board, there it is on the screen
            a0 = reached((float)q.sweepX); stiff = .26f; damp = .62f;
            const float f = q.load / (float)q.jam();
            bend_ = q.way_ * -(9 * std::max(0.f, f - .4f) + 20 * smooth(0, 48, (float)q.stall));
            if (q.stall) a0 += q.way_ * .05f * smooth(0, 48, (float)q.stall) + .008f * std::sin(q.stall * 1.9f);
            if (q.ticked && q.stall) { snd::play(SFX_STRAIN, .6f, 1.3f + q.stall * .008f); drive.v -= .012f; }
            else if (q.ticked) {
                beat(1); snd::play(SFX_TICK, .75f, q.t & 1 ? 1 : .9f);
                const V3 e = tipOf(0, .96f);
                for (int i = 0; i < 4; i++) { const int c = std::clamp(q.sweepX + q.way_ * (2 + (int)(9 * rnd(i + s))), 0, W - 1), r = q.surface(*board, c); if (r < VISIBLE - 2) puff(TX + c, TY + r - 1, q.way_ * (.4f + 1.4f * rnd(i * 3 + s)), -.5f - 1.3f * rnd(i * 5 + s), colorOf(board->cell(c, RIM + r)) & 3, 40); }
                (void)e;
            }
        }
        if (q.blow && q.phase == Boss::ACT) {                               // both of them beat, one step out and one back
            const int n = q.t / Boss::BEAT; const float w = n & 1 ? .13f : -.13f;
            a0 = q.way_ * -1.14f + w; a1 = q.way_ * 1.14f + w; l = 72; stiff = .26f; damp = .62f;
            if (q.ticked) { snd::play(SFX_TICK, 1, n & 1 ? .84f : 1); tank->bump(.9f); beat(2); }
        }
        if (pain < 120) {                                                   // the spring lets go: the hands fly round and round, and slower and slower
            if (pain == 0) { snd::play(SFX_SPROING, 1.1f); tank->bump(2.4f); loosen(hits - 1); for (int i = 0; i < 20; i++) { const V3 e = tipOf(0, .5f + .5f * rnd(i)); puff(acrossOf(e), downOf(e), (rnd(i * 3) - .5f) * 3, -2 * rnd(i * 5), 0, 40); } }
            const float u = pain / 119.f;
            spun = q.way_ * -8 * PI * (1 - (1 - u) * (1 - u) * (1 - u)) ;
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
    hand_[0].go(a0, stiff, damp); hand_[1].go(a1, stiff > .1f ? .2f : .04f, stiff > .1f ? .66f : .82f);
    length.go(l, .05f, .76f); if (fresh) length.x = l;
    bent.go(bend_, .10f, .74f);
    // the works: every beat turns them one tooth
    if (stage == FIGHT && !(q.phase == Boss::ACT) && pain > 130 && q.phase != Boss::LAST && s % 60 == 0) beat(1);
    drive.go(goesTo, .16f, .70f);
    wound_.go(0, .03f, .9f);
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
        hand(p, 6, k ? .9f : 1.1f, k ? YELLOW : RED);
    }
    put(knob, px(TX + PX, TY + Boss::HUB, -34), hand_[0].x + spun, 0, 1.15f, .5f);
}
void Fight::drawGears() {
    if (in.x < .03f) return;
    put(spring, room(cogAt(0).x, cogAt(0).y, 296), drive.x * .4f, 0, (1.02f + wound_.x) * 1.25f, .6f);
    for (int k = 0; k < 3; k++) {
        const Cog& c = cog[k];
        if (c.off && c.x > 390) continue;
        const V3 at = c.off ? V3{c.x, c.y, 0} : cogAt(k);
        put(gear[k], room(at.x, at.y, c.off ? 262 : k ? 286 : 290), -(c.off ? -c.a : cogTurn(k)), 0, .9f, .5f);      // on the screen y goes down, in the room up
    }
}
