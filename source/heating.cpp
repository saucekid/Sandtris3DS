// HEATING OFF: the heating pipe of the pool blows cold. The rules are Boss::chill (core/boss.cpp); this is what it looks like.
// The ice in the tank is drawn grain by grain, so it is made of your own sand and you can see every colour in it.
#include "fight.h"
#include "audio.h"
#include "below.h"
#include "limbs.h"
#include "tank.h"
using namespace scene;
using namespace sand;
using namespace limbs;
namespace {
constexpr float TX = 140, TY = 12;
constexpr int NO_ICE = 8;
constexpr int ICES_AT = 116;                          // where the first icicle hangs: beside your Mii, not over it
constexpr float RX = 151, RY = 126, PART = 43, RZ = 300;      // the radiator: the middle of its first part on the lower screen, how wide a part is, how deep in the room
constexpr u32 WARM = 0xFF3A66FF, ICY = 0xFFF2CC96, NEEDLE = 0xFFFFFAEC;
// Three ribs of cast iron and the two pipes that join them.
const Mesh& ribs() {
    static const Mesh m = made([](Builder& b) {
        static const float at[10] = {-39.5f, -39, -36, -32, -25, 25, 32, 36, 39, 39.5f}, rad[10] = {.1f, 3, 5.6f, 6.3f, 4.7f, 4.7f, 6.3f, 5.6f, 3, .1f};
        for (int k = -1; k <= 1; k++) { V3 p[10]; for (int i = 0; i < 10; i++) p[i] = {k * 13.4f, at[i], 0}; b.tube(p, rad, 10, 9, 0xFFFFFFFF); }
        for (int k = -1; k <= 1; k += 2) { const V3 p[2] = {{-20.2f, k * 32.f, 0}, {20.2f, k * 32.f, 0}}; const float r[2] = {3.6f, 3.6f}; b.tube(p, r, 2, 8, 0xFFFFFFFF); }
    });
    return m;
}
// The ice one part is frozen into: you see the ribs through it. It is thick and white where it began, on top, and runs out into icicles.
const Mesh& frosted() {
    static const Mesh m = made([](Builder& b) {
        b.box({0, 1, 0}, {22.4f, 42, 11.5f}, 8, 0xFFFFFFFF);
        for (int i = 0; i < 5; i++) { const float x = -17 + i * 8.4f, l = 9 + 13 * rnd(i * 7 + 2); const V3 p[5] = {{x, -37, 1}, {x, -41, 1}, {x, -41 - l * .4f, 1}, {x + .6f, -41 - l * .8f, 1}, {x + .6f, -41 - l, 1}}; const float r[5] = {4.6f, 4.2f, 2.8f, 1.2f, .1f}; b.tube(p, r, 5, 6, 0xFFFFFFFF); }
        for (int i = 0; i < b.v; i++) {
            Vert& e = b.m.v[i];
            const float n = rnd((int)(e.p.x * 3) * 31 + (int)(e.p.y * 3) * 7 + (int)(e.p.z * 3));
            if (e.p.y > -38) e.p = e.p + V3{std::sin(e.p.y * .16f + e.p.z * .2f) * 1.6f, std::sin(e.p.x * .30f) * 2.2f, std::sin(e.p.y * .23f + e.p.x * .17f) * 1.5f};
            const float top = smooth(24, 42, e.p.y + 5 * n), tip = smooth(-40, -56, e.p.y);
            e.c = (blend(0xFFF6DEB4, 0xFFFFFCF4, std::min(1.f, std::max(top, tip * .6f) + .25f * n)) & 0xFFFFFF) | (u32)(255 * std::min(.94f, .40f + .14f * n + .48f * top + .30f * tip)) << 24;
        }
    });
    return m;
}
u16 mixed(u16 a, u16 b, int k) {                  // of 16
    auto f = [&](int at) { const int x = a >> at & 31, y = b >> at & 31; return (u16)((x * (16 - k) + y * k) / 16 << at); };
    return f(11) | f(6) | f(1) | 1;
}
constexpr u16 rgb(int r, int g, int b) { return (u16)(r << 11 | g << 6 | b << 1 | 1); }
constexpr u16 SHEEN = rgb(31, 31, 31), RIME = rgb(26, 30, 31), COLD = rgb(17, 26, 30), UNDER = rgb(5, 13, 19);
// How far a grain is from the nearest crack: they run down through it, with a kink every few rows, and each has a side branch.
bool cracked(int x, int y, int at, int seed, int top, int reach) {
    const int d = y - top;
    if (d < 0 || d >= reach) return false;
    auto line = [&](int r) { const float u = r / 4.f; const int k = (int)u; return at + (rnd(seed * 31 + k) - .5f) * 7 + ((rnd(seed * 31 + k + 1) - rnd(seed * 31 + k)) * 7) * (u - k); };
    if (std::fabs(x - line(d)) < .8f) return true;
    const int from = 3 + (int)(rnd(seed) * 4), side = rnd(seed + 5) > .5f ? 1 : -1, e = d - from;
    return e >= 0 && e < 6 && std::fabs(x - (line(from) + side * e * 1.6f)) < .9f;
}
}

void Fight::shed(int k, float vy) { Icicle& i = ice[k]; if (i.off || i.grown < .25f) return; i.off = true; i.vy = vy; i.wait = 0; i.a = 0; }
bool Fight::snap(int x, int y) {                  // on the lower screen: they come off when you touch them
    for (int k = 0; k < 3; k++) if (Block& e = block[k]; !e.off && e.grown > .6f && std::fabs(x - RX - k * PART) < PART / 2 && std::fabs(y - RY) < 44) {      // these only ring
        e.shake = 1; snd::play(SFX_CLANK, .5f, 1.5f + .15f * k, (k - 1) * .3f);
        for (int n = 0; n < 4; n++) shard[nextShard = (nextShard + 1) % SHARDS] = {(float)x, (float)y, (rnd(n * 3 + s) - .5f) * 2.6f, -1.6f * rnd(n * 7 + s), rnd(n) * 6, 40};
        return true;
    }
    for (int k = 0; k < NO_ICE; k++) if (std::abs(x - (ICES_AT + k * 24)) < 14 && y < 34 + 26 * ice[k].grown + 16 && !ice[k].off && ice[k].grown > .25f) { shed(k, .3f); snd::play(SFX_FLICK, .8f, 1.5f + .05f * k); return true; }
    return false;
}

// Where the ground is. It moves a little at a time, so each column is looked for from where it was; a few are looked for from the top.
void Fight::feel(const Board& b) {
    auto solid = [&](int c, int r) { return b.cell(c, RIM + r) && (r + 1 >= VISIBLE || b.cell(c, RIM + r + 1)); };
    for (int c = 0; c < W; c++) {
        int r = (c + s) % 24 && s > 2 ? std::min<int>(soilAt[c], VISIBLE) : 0;
        while (r < VISIBLE && !solid(c, r)) r++;
        while (r > 0 && r < VISIBLE && solid(c, r - 1)) r--;
        soilAt[c] = (s16)r;
    }
}
float Fight::soil(float c) const {
    int sum = 0;
    for (int i = -4; i <= 4; i += 2) sum += soilAt[std::clamp((int)c + i, 0, W - 1)];
    return sum * .2f;
}
void Fight::chill(const Boss& q, const Board& b) {
    feel(b);
    float toX = 0, toY = 1; bool jets = false; float far_ = 0;      // the row it blows at, when that is no piece
    float x = TX + 100, y = -40, blows = 0, frost = .35f, warm = 0, k = .03f;
    if (stage == INTRO) {
        if (s == 4) { tank->say("HEATING", W / 2, 84, 3, Tank::STAY, 22, 9999); tank->say("OFF", W / 2, 114, 2, Tank::STAY, 22, 9999); }
        const float over_ = (s - 150) * 1.05f;
        if (s > 70) { x = TX + std::clamp(over_, 4.f, W - 6.f); y = TY + 42 + 3 * std::sin(s * .05f); }
        frost = .2f + .8f * smooth(96, 150, s);
        if (s == 100 || s == 118) knock.v += .25f, snd::play(SFX_CLANK, .8f, s == 100 ? .9f : 1.05f);      // it coughs twice, and then it is cold
        blows = s > 132 && s < 282 ? 1 : 0;
        if (s > 128 && s < 282) { jets = s > 136; toX = -.30f; toY = .954f; far_ = 74; if (s > 150) x += 10; }      // it leans back a little and goes over the letters
        if (s > 150 && s < 282) { const int c = (int)over_; tank->tint(c - 6, c + 2, Tank::ICE); if (s % 26 == 0) snd::play(SFX_FROST, .6f, 1 + .2f * rnd(s)); }
        if (s == 300) { snd::play(SFX_SHATTER, .8f); tank->bump(2); tank->hush(); }      // frozen through, it falls to pieces
        if (s > 300) y = -40;
    } else if (stage == FIGHT) {
        const int R = q.icing();
        if (q.phase == Boss::WARN) { x = TX + q.x + 8 * std::sin(q.t * .05f); y = TY + std::clamp(soil(x - TX) - 46, 12.f, 142.f); blows = q.t > 60 ? .35f : 0; frost = .4f + .6f * smooth(20, 110, q.t); }
        if (q.phase == Boss::ACT && !q.blow && q.t <= Boss::FROZEN) { x = TX + q.x + .85f * R * std::sin(q.t * .13f); y = TY + std::clamp(soil(x - TX) - 40, 12.f, 146.f); blows = 1; frost = 1; k = .085f; jets = q.t > 14;      // up over a peak, and down into a valley
            toX = -.30f * std::cos(q.t * .13f); toY = std::sqrt(1 - toX * toX); far_ = q.y + 1; }
        else if (q.phase == Boss::ACT) {                                   // it draws back, but it still sees to the pieces
            x = TX + W / 2.f + 34; y = q.cold ? 6.f : -30.f; frost = 1;
            if (q.mending()) {                                             // back over the crack, and it freezes shut
                x = TX + std::clamp(snapAt.x + 10 * std::sin(q.healT * .16f), 8.f, W - 8.f); y = TY + std::clamp(soil(snapAt.x) - 40, 12.f, 146.f); k = .10f; blows = 1; jets = q.healT > Boss::HEALS - Boss::MENDS + 14;
                toX = -.24f * std::cos(q.healT * .16f); toY = std::sqrt(1 - toX * toX); far_ = soil(snapAt.x) + 1;
                if (q.healT == Boss::HEALS - Boss::MENDS + 14) snd::play(SFX_FROST, .9f, 1.2f);
            } else if (q.cold && b.pieceLive && q.chilled && !q.iced()) {         // beside it, a little higher, and pointing at it
                float cx = 0, cy = 0; int n = 0;
                for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (b.piece.at(r, c)) cx += c * CELL + CELL / 2, cy += r * CELL + CELL / 2, n++;
                cx = b.px + cx / std::max(1, n); cy = b.py - RIM + cy / std::max(1, n);
                if (q.chilled == 1) aimSide = cx > W / 2 + 6 ? -1 : cx < W / 2 - 6 ? 1 : aimSide;
                const float mx = std::clamp(cx + aimSide * 40, 10.f, W - 10.f), my = std::max(10.f, cy - 26), dx = cx - mx, dy = cy - my, d = std::max(1.f, std::hypot(dx, dy)), hard = smooth(Boss::AIMS - 3, Boss::AIMS + 6, q.chilled);
                toX = dx / d; toY = dy / d; k = .10f;
                x = TX + mx - toX * 5 * hard + hard * .7f * ((s / 2 & 1) - .5f); y = TY + my - toY * 5 * hard;      // the jet pushes it back
                blows = q.chilled > Boss::AIMS - 2 ? 1 : 0; jets = blows > 0;
                if (q.chilled == 2) snd::play(SFX_CREAK, .5f, 1.6f);
                if (q.chilled == Boss::AIMS) snd::play(SFX_FROST, 1, 1.25f), snd::play(SFX_SQUIRT, .6f, .8f);
            }
        }
        if (q.phase == Boss::ACT && q.t == Boss::SPREADS) snd::play(SFX_FROST);
        if (!q.floe[0].id) for (s16& g : grew) g = 0;
        else if (q.phase == Boss::ACT && !q.blow && q.t <= Boss::FROZEN + 2) {      // the edge of the frost: the air over it freezes, too, and rolls ahead of it
            const Boss::Floe& f = q.floe[0];
            for (int c = f.x0; c <= f.x1; c++) if (!grew[c]) grew[c] = (s16)s;
            if (q.t < Boss::FROZEN) for (int e = 0; e < 2; e++) {
                const float c = e ? f.x1 : f.x0, way_ = e ? 1 : -1, high = 1 - soil(c) / VISIBLE;
                if ((s + e) % 3 == 0) fizz[nextFizz = (nextFizz + 1) % 150] = {TX + c, TY + soil(c) - 3, way_ * (.35f + .3f * rnd(s + e)), 50, 50, 4, 0};
                if ((s + e) % 7 == 0) puff(TX + c, TY + soil(c) - 2, way_ * .5f + downhill(c) * 1.4f + (rnd(s * 3) - .5f), -.7f - (.5f + 1.5f * high) * rnd(s * 7), 0, 18 + (int)(14 * high));
            }
        }
        if (q.phase == Boss::ACT && !q.blow && (q.t == 58 || q.t == 90)) snd::play(SFX_FROST, .7f, 1.15f);
        if (q.phase == Boss::HURT || pain < 130) {                         // the shock goes up the pipe: the frost jumps off it, and for a moment it is warm
            x = TX + q.brokeX + 14 * std::exp(-pain * .03f) * std::sin(pain * .5f); y = 4 - 40 * smooth(70, 120, pain);
            frost = 0; warm = smooth(4, 24, pain) * (1 - smooth(80, 130, pain)); k = .07f;
            if (pain == 4) for (int i = 0; i < 26; i++) { const V3 e = along(up[0].p, 7, .62f + .36f * rnd(i)); puff(acrossOf(e) + (rnd(i * 3) - .5f) * 12, downOf(e), (rnd(i * 5) - .5f) * 2.6f, -.8f * rnd(i * 7), 0, 60); }
            if (pain == 8) for (int i = 0; i < NO_ICE; i++) shed(i, .2f * rnd(i));
        }
        if (q.phase == Boss::LAST && pain >= 130) { x = TX + W / 2 + 6 * std::sin(t * 1.3f); y = TY + 40 + 1.2f * ((s / 2) & 1); frost = .5f; }      // it is so cold itself that it shakes
        if (q.broke || q.cracked) {
            const int n = q.broke ? 54 : 16;
            for (int i = 0; i < n; i++) puff(TX + q.brokeX + (rnd(i * 3 + s) - .5f) * (q.broke ? 2 * q.broad : 30), TY + q.brokeY + 8 * rnd(i * 5 + s) - 4, (rnd(i * 7 + s) - .5f) * 3.6f, -.6f - 3 * rnd(i * 11 + s), 0, 70);
            snd::play(q.broke ? SFX_SHATTER : SFX_CLANK, 1, q.broke ? 1 : 1.5f); if (q.cracked) snd::play(SFX_SHATTER, .5f, 1.5f);
            tank->bump(q.broke ? 3.4f : 1.8f); if (q.broke) tank->grate.rattle(.12f);
            snapAt = {(float)q.brokeX, (float)q.brokeY, 0};
        }
        if (q.froze) snd::play(SFX_CLANK, .8f, 1.5f);
        if (q.mended) snd::play(SFX_FROST, .7f, .9f), snd::play(SFX_CLANK, .5f, .9f);
        if (q.landed_ && !q.broke) snd::play(SFX_CLANK, .7f, .8f);
        if (q.groan == 1) snd::play(SFX_CREAK, .9f, 1.4f);
        if (q.groan > 1 && s % 5 == 0) tank->bump(.4f);
        ripe = q.phase == Boss::ACT && !q.blow ? 1 - smooth(q.len - 160, q.len - 10, q.t) : 1;
        if (ripe < .9f && q.floe[0].id && s % 9 == 0) { const Boss::Floe& f = q.floe[0]; const int c = f.x0 + (int)(rnd(s) * (f.x1 - f.x0)); drip(c, f.y1 - RIM + 1, 0, .3f, 1, 90); }
    } else {                                                               // the valve is open: it glows, breathes warm air over the word, and goes
        warm = smooth(20, 90, s); frost = .4f * (1 - smooth(0, 60, s));
        x = TX + tank_x(s); y = s < 226 ? TY + signY() - 44 : -60;
        blows = s > 104 && s < 222 ? .8f : 0;
        if (s == 1) snd::play(SFX_VALVE);
        if (s == 26) for (int i = 0; i < NO_ICE; i++) shed(i, .1f * rnd(i));
    }
    if (over && stage != WIN) y = -70, blows = 0;
    if (snapAt.age < 999) snapAt.age++;
    knock.go(0, .08f, .84f);
    rime.go(frost, .03f, .80f); heat.go(warm, .03f, .80f); breath.go(blows, .06f, .78f);
    const float w = std::sin(t * 1.5f) * 3 * (1 - std::min(1.f, breath.x)), top_ = y < -20 ? y - 60 : -58;
    dirX += (toX - dirX) * .16f; dirY += (toY - dirY) * .16f;
    if (const float l = std::max(.2f, std::hypot(dirX, dirY)); l > 0) dirX /= l, dirY /= l;
    const float bx = -dirX * 26, by = 6 * std::fabs(dirX);
    const V3 p[7] = {px(x + 66, top_ - 6, 12), px(x + 46, std::min(-34.f, y - 40), 4), px(x + 26 + w * .3f, mixf(-20, y, .12f) - 8, -8), px(x + 8 + w * .5f + bx * .8f, mixf(-16, y, .40f) - 8, -20), px(x - 3 + w * .7f + bx * 1.2f, mixf(-10, y, .66f) - 6 - by, -28), px(x + w - dirX * 14, y - 12 * dirY - by * .4f, -30), px(x + w, y, -30)};
    move(up[0], p, 7, k, .82f);
    // its breath: mist that sinks, and rolls along whatever it meets
    const V3 m = up[0].p[6];
    if (breath.x > .2f && !over && !jets) for (int n = 0; n < 2; n++) if (rnd(s * 7 + n) < breath.x) fizz[nextFizz = (nextFizz + 1) % 150] = {acrossOf(m) + (rnd(s * 3 + n) - .5f) * 18, downOf(m) + 7, (rnd(s * 5 + n) - .5f) * .7f, 64, 64, 4, 0};
    for (Fizz& f : fizz) if (f.life && f.kind == 5) {                      // cold that runs along the ground: faster downhill, and over an edge it falls
        f.life--;
        f.sway = std::clamp((f.sway + .16f * downhill(f.x - TX)) * .975f, -3.2f, 3.2f);
        f.x += f.sway;
        if (f.x < TX + 1 || f.x > TX + W - 2) { f.life = 0; continue; }
        const float on = TY + soilAt[std::clamp((int)f.x - (int)TX, 0, W - 1)] - 1;
        f.y = f.y < on - 3 ? std::min(on, f.y + 2.6f) : on;
    }
    for (Fizz& f : fizz) if (f.life && f.kind == 4) {
        f.life--;
        const int c = (int)f.x - TX, r = (int)f.y - TY;
        const bool sits = r >= 0 && r < VISIBLE - 4 && c >= 0 && c < W && b.cell(c, RIM + r + 4);
        if (stage == WIN) f.y += f.life > 40 ? 1.1f : -.5f, f.x += f.sway * .6f;
        else if (sits) f.sway = std::clamp(f.sway + .035f * downhill(f.x - TX), -.9f, .9f), f.x += f.sway * 2.6f, f.y -= .1f + .5f * std::max(0.f, -downhill(f.x - TX) * (f.sway < 0 ? -1 : 1)); else f.y += .5f + .02f * std::max(0.f, (r < 0 ? 0 : (float)(q.y - r))), f.x += f.sway * .5f;
        if (f.x < TX + 1 || f.x > TX + W - 2) f.sway = -f.sway;
    }
    // the piece it is after: the frost starts where the jet meets it, and closes over it
    const float done = stage == FIGHT && q.cold && b.pieceLive && !over ? smooth(Boss::AIMS + 3, Boss::AIMS + Boss::ICES, q.chilled) : 0;
    if (q.chilled < chilledAt) frostOn = {}, icedT = 0;
    chilledAt = q.chilled;
    if (done > 0 || !b.pieceLive) frostOn.x = done; else frostOn.x = std::max(0.f, frostOn.x - .08f);      // it is let go: it thaws
    icedT = done >= 1 ? icedT + 1 : 0;
    jetL = 0;
    if (jets && far_ > 0) {                                               // at the title, or at the heap it is about to freeze
        const float mx = acrossOf(m) - TX, my = downOf(m) - TY;
        jetL = std::clamp((far_ - my) / std::max(.3f, dirY), 8.f, 70.f);
        if (stage == FIGHT) for (jetL = 5; jetL < 88; jetL += 1) { const int c = (int)(mx + dirX * jetL), r = (int)(my + dirY * jetL); if (c < 0 || c >= W || r >= VISIBLE || (r >= 0 && b.cell(c, RIM + r))) break; }      // as far as the first sand
        if (s % 2 == 0) { const float side = rnd(s * 3) > .5f ? 1.f : -1.f; puff(TX + mx + dirX * jetL, TY + my + dirY * jetL, side * (.6f + 1.3f * rnd(s * 5)), -.5f - .7f * rnd(s * 7), 0, 16 + (int)(10 * rnd(s))); }
        if (s % 5 == 0) fizz[nextFizz = (nextFizz + 1) % 150] = {TX + mx + dirX * jetL, TY + my + dirY * jetL, (rnd(s * 5) - .5f) * 1.2f, 50, 50, 4, 0};
        if (stage == FIGHT && s % 2 == 0) {                               // it splashes both ways, harder from close by
            const float hard = 1.1f + 1.5f * (1 - jetL / 88), side = s % 4 ? 1 : -1;
            fizz[nextFizz = (nextFizz + 1) % 150] = {TX + mx + dirX * jetL, TY + my + dirY * jetL, side * hard * (.6f + .6f * rnd(s * 11)) + dirX, 34, 34, 5, 0};
        }
    } else if (jets && b.pieceLive) {
        const float mx = acrossOf(m) - TX, my = downOf(m) - TY;
        for (float d = 4; d < 70 && jetL == 0; d += 1) {
            const float cx = mx + dirX * d - b.px, cy = my + dirY * d - (b.py - RIM);
            if (cx >= 0 && cy >= 0 && cx < 4 * CELL && cy < 4 * CELL && b.piece.at((int)cy / CELL, (int)cx / CELL)) { jetL = d; if (q.chilled <= Boss::AIMS + 5) hitX = cx, hitY = cy; }
        }
        if (jetL == 0) jetL = 34;
        else if (q.chilled > Boss::AIMS + 2) for (int i = 0; i < 2; i++) {   // what does not stick flies off to both sides
            const float side = rnd(s * 3 + i) > .5f ? 1.f : -1.f, v = .9f + 1.5f * rnd(s * 5 + i);
            puff(TX + mx + dirX * jetL, TY + my + dirY * jetL, -dirY * side * v - dirX * .6f, dirX * side * v - dirY * .5f - .4f, 0, 16 + (int)(10 * rnd(s + i)));
        }
    }
    if (icedT == 1) {
        snd::play(SFX_CLANK, .7f, 1.8f); snd::play(SFX_SHATTER, .35f, 1.8f);
        for (int i = 0; i < 14; i++) { const int c = (int)(rnd(i * 3 + s) * 4), r = (int)(rnd(i * 5 + s) * 4); if (b.piece.at(r, c)) puff(TX + b.px + c * CELL + 6, TY + b.py - RIM + r * CELL + 6, (rnd(i * 7) - .5f) * 2.4f, -1.4f * rnd(i * 11), 0, 26); }
    }
    if (icedT > 4 && s % 7 == 0) fizz[nextFizz = (nextFizz + 1) % 150] = {TX + b.px + 12 + 24 * rnd(s), TY + (float)b.py - RIM + 8, (rnd(s * 5) - .5f) * .5f, 44, 44, 4, 0};      // it trails cold air
    // what hangs from the pipe down there grows with the cold, and comes off with a knock
    const float cold = over || stage == WIN ? 0 : stage == INTRO ? smooth(130, 300, s) : .55f + .45f * std::min(1.f, rime.x);
    for (int i = 0; i < NO_ICE; i++) {
        Icicle& e = ice[i];
        if (e.off) {
            e.vy += .16f; e.y += e.vy; e.a += .01f * (i & 1 ? 1 : -1);
            if (e.y > 176 - 24 * e.grown) {
                snd::play(SFX_SHATTER, .22f, 1.7f + .1f * (i % 3), (i - 3.5f) * .2f);
                for (int n = 0; n < 5; n++) shard[nextShard = (nextShard + 1) % SHARDS] = {ICES_AT + i * 24.f, 214, (rnd(n * 3 + s) - .5f) * 2.6f, -1.2f - 1.6f * rnd(n * 7 + s), rnd(n) * 6, 50};
                e = {}; e.wait = 120 + (int)(120 * rnd(i + s));
            }
        } else if (e.wait) e.wait--;
        else e.grown += (cold * (.6f + .4f * rnd(i + 3)) - e.grown) * (cold > e.grown ? .008f : .02f);
    }
    for (Shard& e : shard) if (e.life) { e.life--; e.vy += .14f; e.x += e.vx; e.y += e.vy; e.a += .1f; if (e.y > 216 && e.vy > 0) e.y = 216, e.vy *= -.35f, e.vx *= .6f; }
    radiator(q);
    wheel += stage == WIN ? .16f * (1 - smooth(20, 90, s)) : 0;
}
float Fight::tank_x(int at) const { return std::clamp((at - 112) * 1.05f + 14, 8.f, W - 8.f); }      // where it breathes on the word

void Fight::drawChill() {
    if (up[0].p[6].y > px(0, -40).y && up[0].p[0].y > px(0, -70).y) return;
    heating(up[0].p, 7, 1, std::clamp(rime.x, 0.f, 1.f), std::clamp(heat.x, 0.f, 1.f), [&](float u) { return knock.x * 9 * bump(u, .4f, .2f) + .5f * breath.x * std::sin(u * 22 - t * 26); });
}
// What you break up there sends the heat down the pipe. It gets to the radiator from the right, and the next block of ice lets go.
void Fight::radiator(const Boss& q) {
    constexpr int GETS = 50, LETS = 66;
    const bool hurt = stage == FIGHT && q.hits && pain < LETS;
    const int free_ = over && stage != WIN ? 0 : stage == WIN ? s > 58 ? 3 : 2 : stage == FIGHT ? std::min(2, q.hits - hurt) : 0;      // the last one holds until you turn it up
    gulp = stage == FIGHT && q.hits && pain < GETS + 8 ? (pain - 6) / (float)(GETS - 6) : stage == WIN && s < 64 ? (s - 14) / 44.f : -1;
    if (hurt && (pain == GETS || pain == GETS + 8)) { block[std::clamp(3 - (int)q.hits, 0, 2)].shake = 1.6f; snd::play(SFX_CREAK, .8f, 1.5f); snd::play(SFX_CLANK, .5f, .8f); }
    if (q.cracked && stage == FIGHT) for (Block& e : block) e.shake = std::max(e.shake, .7f);      // they feel it when you hit the ice up there
    for (int k = 0; k < 3; k++) {
        Block& e = block[k];
        const int turn_ = 2 - k;                                          // the right one first
        const bool cold_ = turn_ >= free_ && (stage != INTRO || s > 168 + turn_ * 22);
        e.shake *= .93f;
        if (e.off) {
            e.vy += .17f; e.y += e.vy; e.a += e.va;
            if (e.y > 52) {                                               // on the floor: it goes to pieces
                snd::play(SFX_SHATTER, .8f, .9f + .1f * k, (k - 1) * .3f); below->mii[0].hop(1.1f);
                for (int n = 0; n < 16; n++) shard[nextShard = (nextShard + 1) % SHARDS] = {RX + k * PART + (rnd(n * 5 + s) - .5f) * 40, 186 + 26 * rnd(n * 11 + s), (rnd(n * 3 + s) - .5f) * 4.6f, -1.4f - 2.4f * rnd(n * 7 + s), rnd(n) * 6, (s16)(44 + (int)(30 * rnd(n * 13)))};
                e = {};
            }
        } else if (cold_) e.grown += (1 - e.grown) * (stage == INTRO ? .030f : .012f);
        else if (e.grown > .3f && !over) { e.off = true; e.vy = .2f; e.va = (k == 1 ? .004f : (k - 1) * .008f); snd::play(SFX_POP, .8f, .8f); }
        else e.grown *= .94f;
        const float to = stage == INTRO ? 1 - smooth(96 + turn_ * 14, 176 + turn_ * 14, s) : stage == WIN ? std::max(turn_ < 2 ? .66f : 0.f, smooth(46 + turn_ * 16, 90 + turn_ * 16, s)) : cold_ || e.off ? 0 : .66f + .06f * std::sin(t * 1.7f + k) + (turn_ == q.hits - 1 ? .5f * std::exp(-std::max(0, pain - LETS) * .02f) : 0);
        glow[k].go(over && stage != WIN ? 0 : to, .05f, .78f);
    }
}
void Fight::drawBoiler() {
    const float out = 1 - std::clamp(in.x, 0.f, 1.f), L = 90 * out;
    if (out > .97f) return;
    const float h = std::clamp(heat.x, 0.f, 1.f), r = std::clamp(rime.x, 0.f, 1.f), aside = 210 * out;
    const V3 p[8] = {room(76, -40 - L, 292), room(76, 4 - L, 292), room(84, 21 - L, 290), room(130, 23 - L, 288), room(200, 23 - L, 288), room(272 + L, 25 - L, 288), room(290 + L, 44, 286), room(290 + L, 260, 286)};
    const u32 metal = blend(0xFF4274C4, 0xFF2A3CF0, h * .7f);
    limb(p, 8, 76, 8, [&](float u) { return 6.4f + 2.6f * bump(u, gulp, .06f); }, [&](float u) {      // cold, it is copper seen through ice, with needles across it. The heat goes along it in one lump
        const float on = r * (1 - smooth(.70f, .90f, u)), n = rnd((int)(u * 75.99f) * 17 + 3);
        return blend(blend(blend(metal, ICY, .62f * on), NEEDLE, n > .66f ? .85f * on : 0), WARM, std::min(1.f, 1.2f * bump(u, gulp, .08f)));
    }, .6f);
    for (float u : {.32f, .64f, .84f}) ringOn(p, 8, u, 7.4f);
    const V3 v = along(p, 8, .93f);
    const V3 foot_[3] = {room(RX + 2 * PART + 16 + aside, RY + 34, RZ), room(RX + 2 * PART + 34 + aside, RY + 34, RZ - 4), {v.x, v.y, v.z + 3}};
    limb(foot_, 3, 6, 7, [](float) { return 4.4f; }, [&](float) { return blend(metal, WARM, .6f * std::clamp(glow[2].x, 0.f, 1.f)); }, .4f);
    put(body, v, 0, 0, .8f, .55f);
    wheelAt(valve, v + V3{0, 0, -16}, wheel);
    constexpr float K = RZ / 320 * 1.0f;
    for (int k = 0; k < 3; k++) {
        const V3 c = room(RX + k * PART + aside, RY, RZ);
        const float g = std::clamp(glow[k].x, 0.f, 1.1f);
        C3D_Mtx w;
        Mtx_Identity(&w); Mtx_Translate(&w, c.x, c.y, c.z, true); Mtx_Scale(&w, K * 1.07f, K * (1 + .012f * g * std::sin(t * 5 + k)), K);
        inked(ribs(), w, blend(blend(0xFFE4F0EE, 0xFFD8C0A4, block[k].grown * .6f), WARM, .92f * std::min(1.f, g)), .35f, true, 1 + .25f * g);
    }
    for (int i = 0; i < NO_ICE; i++) if (const Icicle& e = ice[i]; e.grown > .06f) put(icicle, room(ICES_AT + i * 24.f, 28 - L + e.y, 284), e.a, 0, (.35f + .65f * e.grown) * 1.05f, .9f);
    for (const Shard& e : shard) if (e.life) put(icicle, room(e.x, e.y, 270), e.a, e.a * .7f, .22f * std::min(1.f, e.life / 12.f), .9f);
    for (int k = 0; k < 3; k++) if (const Block& e = block[k]; e.grown > .02f) {      // last: you look through it. It grows down from the top
        const float jig = e.shake * 1.6f * std::sin(t * 61 + k * 2), g = e.grown;
        const V3 c = room(RX + k * PART + aside + jig, RY - 42 * (1 - g) + e.y, RZ - 3 - 9 * (e.off ? std::min(1.f, e.y / 12) : 0));
        C3D_Mtx w;
        Mtx_Identity(&w); Mtx_Translate(&w, c.x, c.y, c.z, true);
        Mtx_RotateZ(&w, e.a + e.shake * .02f * std::sin(t * 47), true); Mtx_Scale(&w, K * (.86f + .14f * g), K * std::max(.05f, g), K * (.8f + .2f * g + .04f * r));
        scene::Look l; l.shine = .9f; l.rim = .7f; l.tint[3] = smooth(0, .3f, g);
        scene::draw(frosted(), w, l);
    }
}

// The ice: your grains, pale and glassy, with light lying across it, a white rim on top and a dark edge below.
// How ice looks, wherever it is: the grain under it keeps its colour, seen through blue glass, with needles of frost grown across it.
// Nothing here goes white all over: which colour lies where has to stay readable.
constexpr u16 GLASS[5] = {rgb(16, 26, 31), rgb(31, 15, 19), rgb(27, 30, 16), rgb(13, 21, 31), rgb(14, 30, 24)};      // red, yellow, blue and green as ice: one blue over all of them made mud of the red
int grainy(int x, int y) { u32 h = (u32)x * 374761393u + (u32)y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return (int)(h >> 16 & 15); }      // 0 to 15, scattered: no rows or columns in it
bool needle(int c, int r) {
    const int a = c + r + 400, b = c * 2 - r + 800, d = c - r * 2 + 800;
    return (a % 11 == 0 && rnd(a / 11 * 31 + (b >> 4) * 7) > .42f) || (b % 23 == 0 && rnd(b / 23 * 57 + (a >> 3)) > .50f) || (d % 29 < 2 && (d + r) % 2 == 0 && rnd(d / 29 * 13 + (a >> 4) * 3) > .60f);
}
u16 iceInk(int color, int n) { const u16 v = mixed(kGrain[color | std::min(n, 2) << 3], GLASS[color], 12); return n == 3 ? mixed(v, RIME, 9) : v; }
static u16 icing_(u16 v, int color, int c, int r, bool top_, bool foot, bool side, float k) {      // k: 1 hard frozen, 0 thawed
    v = mixed(v, GLASS[color < 5 ? color : 0], (int)(11 * k) + 1);
    if (needle(c, r)) v = mixed(v, RIME, (int)(8 * k));
    if (top_) v = mixed(v, RIME, (int)(3 + 8 * k)); else if (foot) v = mixed(v, UNDER, (int)(9 * k)); else if (side) v = mixed(v, RIME, (int)(6 * k));
    return v;
}
void Fight::frozen(const Boss& q, const std::function<void(int, int, u16)>& dot) const {
    for (const Boss::Floe& f : q.floe) if (f.id) {
        const bool sheet = f.sheet, falls = q.groan > 0 || f.vy;
        const float soft_ = sheet ? ripe : 1 - smooth(visiting ? 150 : 95, visiting ? 205 : 146, f.age);
        const int jig = sheet && q.groan ? (q.groan / 3 & 1) : 0, low_ = sheet ? (int)std::min(6.f, (100 - q.held_) / 11.f) : 0;
        const int mid = (f.x0 + f.x1) / 2, R = sheet && q.phase == Boss::ACT && q.t <= Boss::FROZEN ? q.icing() : 999;
        for (int r = std::max<int>(RIM, f.y0); r <= f.y1; r++) for (int c = f.x0; c <= f.x1; c++) {
            if (Boss::whose(c, r) != f.id) continue;
            const u8 g = board ? board->cell(c, r) : 0;
            if (!Boss::icy(g)) continue;
            const int y = r - RIM;
            u16 v = kGrain[Boss::inIce(g) | (g >> 5 & 3) << 3];
            const bool top_ = r == 0 || Boss::whose(c, r - 1) != f.id, foot = r + 1 >= H || Boss::whose(c, r + 1) != f.id, side = c == 0 || c == W - 1 || Boss::whose(c - 1, r) != f.id || Boss::whose(c + 1, r) != f.id;
            if (const int d = R - std::abs(c - mid); R < 900 && d < 9 && !(needle(c, r) && d > -1) && rnd(c * 7 + r / 2 * 31) * 9 > d) { dot(c, y, needle(c + 3, r) && d > 2 ? mixed(v, RIME, 6) : v); continue; }      // it grows in needles, each a little ahead of the rest
            const int band = (c + (r - f.y0) * 2 + 200) % (sheet ? 34 : 19);
            if (sheet) {                                                  // the one you have to break is thick and pale, so nobody takes it for a frozen piece: light lying across it, a white rim on top
                v = mixed(v, COLD, (int)(9 * soft_) + 1);
                if (band < 5) v = mixed(v, SHEEN, (int)((band == 1 || band == 2 ? 9 : 4) * soft_));
                if (top_) v = mixed(v, SHEEN, 6 + (int)(8 * soft_)); else if (foot) v = mixed(v, UNDER, (int)(10 * soft_)); else if (side) v = mixed(v, RIME, (int)(8 * soft_));
            } else {
                v = icing_(v, Boss::inIce(g), c, r, top_, foot, side, soft_);
                if (band == 1 || band == 2) v = mixed(v, RIME, (int)(4 * soft_));
            }
            if (sheet) {
                bool in_ = false;
                for (int k = 0; k < low_ && !in_; k++) in_ = cracked(c, r, f.x0 + 8 + (int)((f.x1 - f.x0 - 16) * (k * .618f - (int)(k * .618f))), k + 11, f.y0 + (k & 1 ? 0 : 2), 22);
                for (int k = 0; k < q.cracks * 3 && !in_; k++) in_ = cracked(c, r, (int)snapAt.x + (k - 1) * 9, k + 41, f.y0, (int)(std::min(24, snapAt.age * 2) * (1 - smooth(Boss::HEALS - 46, Boss::HEALS - 2, q.healT))));
                if (in_) v = falls && jig ? RIME : mixed(UNDER, v, 3);
            }
            dot(c, y, v);
        }
        if (sheet) for (int k = 0; k < 17; k++) {                             // crystals stand on it: they shoot up where the frost arrives, higher on a peak, and lean out from a slope
            const int c = 2 + k * 7 + (int)(5 * rnd(k * 29 + 5));
            if (c < f.x0 || c > f.x1 || !grew[c]) continue;
            int r = f.y0; while (r <= f.y1 && Boss::whose(c, r) != f.id) r++;
            if (r > f.y1) continue;
            const float age = s - grew[c], down_ = downhill(c), crown = std::clamp((soil(c - 11) + soil(c + 11)) * .5f - soil(c), -2.f, 5.f), high = 1 - (r - RIM) / (float)VISIBLE;
            const float pop = age < 7 ? age / 5.6f : 1 + .25f * std::exp(-(age - 7) * .16f) * std::cos((age - 7) * .5f);
            const float l = (3 + 5 * rnd(k * 13 + 1) * (.6f + .8f * high) + crown) * pop * (1 - .45f * smooth(60, 140, age)) * std::min(1.f, .25f + ripe);
            for (int i = 0; i < l; i++) {
                const float half = 2.3f * (1 - i / l), mid_ = c + std::clamp(down_, -1.1f, 1.1f) * .8f * i;
                for (int x = (int)std::ceil(mid_ - half); x <= (int)std::floor(mid_ + half); x++) {
                    const int y = r - RIM - 1 - i;
                    if (x < 0 || x >= W || y < 0 || !board || board->cell(x, RIM + y)) continue;
                    dot(x, y, x < mid_ - .3f || i > l - 2 ? SHEEN : x > mid_ + .6f ? COLD : RIME);
                }
            }
        }
        if (sheet && ripe > .3f) for (int k = 0; k < 9; k++) {                // now and then a crystal catches the light
            const int c = f.x0 + (int)(rnd(k * 7 + 1) * (f.x1 - f.x0)), a = (s + k * 53) % 170, l = a < 14 ? 2 - std::abs(a - 7) / 3 : -1;
            if (l < 0 || c >= W) continue;
            int r = f.y0; while (r < f.y1 && Boss::whose(c, r) != f.id) r++;
            for (int e = -l; e <= l; e++) { if (c + e >= 0 && c + e < W && r - RIM + 3 < VISIBLE) dot(c + e, r - RIM + 3, SHEEN); if (r - RIM + 3 + e >= 0 && r - RIM + 3 + e < VISIBLE) dot(c, r - RIM + 3 + e, SHEEN); }
        }
    }
    if (stage == INTRO && s > 156 && s < 300) for (int c = 1; c < W; c++) for (int r = 60; r < 134; r++) if (tank->frozen(c, r)) {      // the letters grow icicles, and when all of it is ice light runs over it once
        if (const int at_ = c + r - (s - 282) * 14 - 60; s > 282 && at_ >= 0 && at_ < 7) dot(c, r, at_ > 1 && at_ < 5 ? SHEEN : RIME);
        if (c % 3 || rnd(c * 7 + r / 20) < .35f || tank->frozen(c, r + 1) || tank->frozen(c, r + 2)) continue;
        const int l = std::min((int)(2 + 4 * rnd(c * 11)), (int)(((s - 150) * 1.05f - c) / 7));
        for (int e = 1; e <= l && !tank->frozen(c, r + e); e++) dot(c, r + e, e < l ? RIME : COLD);
    }
    if (jetL > 0 && breath.x > .1f) {                                        // the jet: hard and white in the middle, ragged at the edges, and all of it on its way
        const V3 m = up[0].p[6];
        const float mx = acrossOf(m) - TX + dirX * 3, my = downOf(m) - TY + dirY * 3, on = std::min(1.f, breath.x);
        for (float d = 0; d < jetL - 2; d += .7f) {
            const float w = 2.2f + 5.2f * d / 40;
            for (float e = -w; e <= w; e += .7f) {
                const float a = std::fabs(e) / w;
                const int run = (int)std::floor((d - s * 4.2f) / (4 + 3 * a)), row = (int)std::floor(e);
                if (rnd(run * 37 + row * 101 + 7000) > (1.15f - .85f * a) * on) continue;
                const int x = (int)std::floor(mx + dirX * d - dirY * e), y = (int)std::floor(my + dirY * d + dirX * e);
                if (x >= 0 && x < W && y >= 0 && y < VISIBLE) dot(x, y, a < .38f ? SHEEN : a < .72f ? RIME : COLD);
            }
        }
    }
    for (const Fizz& f : fizz) if (f.life && f.kind == 5) {                   // a streak that lies on the ground, as long as it is fast
        const int x = (int)f.x - (int)TX, n = 2 + (int)(2.4f * std::fabs(f.sway)), way_ = f.sway > 0 ? 1 : -1, y = (int)f.y - (int)TY;
        const bool airy = x >= 0 && x < W && y < soilAt[x] - 3;
        for (int i = 0; i < n; i++) {
            const int c = airy ? x : x - i * way_; if (c < 0 || c >= W) break;
            const int r = airy ? y - i : soilAt[c] - 1;
            if (airy && i > 2) break;
            if (r >= 0 && r < VISIBLE && std::abs(r - y) < 12 && (f.life > 8 || (i + s) % 2)) dot(c, r, airy ? COLD : i < n / 2 ? SHEEN : i < n - 1 ? RIME : COLD);
        }
    }
    for (const Fizz& f : fizz) if (f.life && f.kind == 4) {                   // mist: a loose ball of dots that thins as it spreads
        const float u = 1 - f.life / (float)f.whole;
        const int x = (int)f.x - TX, y = (int)f.y - TY, R = 2 + (int)(3 * u), n = (int)(13 * (1 - u) * std::min(1.f, u * 8));
        for (int j = -R; j <= R; j++) for (int i = -R; i <= R; i++) if (i * i + j * j <= R * R + 1 && grainy(x + i, y + j) < n - (i * i + j * j) * 6 / (R * R + 1) && x + i >= 0 && x + i < W && y + j >= 0 && y + j < VISIBLE) dot(x + i, y + j, u < .2f ? SHEEN : u < .55f ? RIME : COLD);
    }
}

// The frost on a falling piece. When it has closed, it looks like the ice it will be when it lies in the heap.
void Fight::drawIced() const {
    if (!board || !board->pieceLive || frostOn.x <= 0 || over) return;
    const Board& b = *board;
    const Piece& p = b.piece;
    int top_ = 4 * CELL;
    float far = 1;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (p.at(r, c)) {
        top_ = std::min(top_, r * CELL);
        far = std::max(far, std::hypot(std::max(std::fabs(c * CELL - hitX), std::fabs((c + 1) * CELL - hitX)), std::max(std::fabs(r * CELL - hitY), std::fabs((r + 1) * CELL - hitY))));
    }
    const float front = frostOn.x * (far + 7) - 2;
    const int y0 = b.py - RIM;
    auto in_ = [&](int r, int c) { return r >= 0 && c >= 0 && r < 4 * CELL && c < 4 * CELL && p.at(r / CELL, c / CELL); };
    auto look = [&](int r, int c) -> u32 {                                // 0: no frost there yet
        if (!in_(r, c)) return 0;
        const float d = std::hypot(c + .5f - hitX, r + .5f - hitY) + 7 * rnd((r / 3) * 57 + (c / 2) * 13) - 3.5f;      // it creeps on in needles
        if (d > front) return 0;
        u16 v = icing_(kGrain[p.color | Board::shadeAt(c % CELL, r % CELL) << 3], p.color, b.px + c, r + 40, !in_(r - 1, c), !in_(r + 1, c), !in_(r, c - 1) || !in_(r, c + 1), 1);
        const int band = (b.px + c + (r - top_) * 2 + 200) % 19;
        if (band == 1 || band == 2) v = mixed(v, RIME, 4);
        if (d > front - 3 && !icedT) v = mixed(v, RIME, 9);
        if (icedT && icedT < 22) { const int at_ = c + r - (icedT * 5 - 14); if (at_ >= 0 && at_ < 5) v = mixed(v, SHEEN, at_ == 2 || at_ == 3 ? 12 : 6); }      // it has closed: one glint runs across
        return 0xFF000000 | (u32)((v >> 1 & 31) * 255 / 31) << 16 | (u32)((v >> 6 & 31) * 255 / 31) << 8 | (u32)((v >> 11) * 255 / 31);
    };
    for (int r = 0; r < 4 * CELL; r++) {
        if (y0 + r < 0 || y0 + r >= VISIBLE) continue;
        u32 was = 0; int from = 0;
        for (int c = 0; c <= 4 * CELL; c++) {
            const u32 v = c < 4 * CELL ? look(r, c) : 0;
            if (v == was) continue;
            if (was) gfx::rect(TX + b.px + from, TY + y0 + r, c - from, 1, was);
            was = v; from = c;
        }
    }
    if (icedT) for (int c = 3; c < 4 * CELL; c += 5) {                      // small icicles under it
        int r = 4 * CELL - 1; while (r >= 0 && !in_(r, c)) r--;
        const int l = std::min((int)(2 + 4 * rnd(c * 7)), icedT / 5);
        if (r < 0 || y0 + r + 1 + l >= VISIBLE || y0 + r < 0 || l < 1) continue;
        if (b.cell(b.px + c, b.py + r + 1 + l)) continue;
        gfx::rect(TX + b.px + c, TY + y0 + r + 1, 1, l, 0xFFFFF6E4);
        if (l > 2) gfx::rect(TX + b.px + c + 1, TY + y0 + r + 1, 1, l / 2, 0xFFE8CFA0);
    }
}
