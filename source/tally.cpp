#include "tally.h"
#include "audio.h"
#include "gfx.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace sand;
namespace {
constexpr float LEFT = 134, RIGHT = 266, TALL = 14, TOP = 5, FLOOR = VISIBLE - 3 - TALL, OUT = -44;      // rows of the glass
constexpr float BIG = 18;                        // the one with a number on it
constexpr int WIDE = 15;
struct Paint { u32 light, body, dark; };
constexpr Paint RED = {0xFF8A8CFF, 0xFF3A3AE0, 0xFF241C9C}, GREEN = {0xFF9CF0A0, 0xFF4CBC3C, 0xFF2A7420}, BLUE = {0xFFFFB890, 0xFFE07434, 0xFF943E14}, WHITE_ = {0xFFFFFFFF, 0xFFEEF2EA, 0xFFB4B8A0};
u32 blend(u32 a, u32 b, float k) {
    u32 o = 0xFF000000;
    for (int s = 0; s < 24; s += 8) o |= (u32)((a >> s & 255) + ((int)(b >> s & 255) - (int)(a >> s & 255)) * k) << s;
    return o;
}
// A float as the lane ropes have them, but fatter: a band of three colours, lit from the left. Whole pixels only.
void body(float cx, float y, const Paint& p, int band, float tall = TALL) {
    const float x = cx - 7;
    y = std::floor(y + .5f);
    gfx::rect(x + 2, y + 2, WIDE, tall - 1, 0x50281400);
    auto rows = [&](int r, int n, int in, const Paint& q) {
        gfx::rect(x + in, y + r, WIDE - 2 * in, n, q.body);
        gfx::rect(x + in + 1, y + r, 2, n, q.light);
        gfx::rect(x + WIDE - in - 3, y + r, 3, n, q.dark);
    };
    const int a = (int)(tall - band) / 2;
    rows(0, 1, 3, p); rows(1, 1, 1, p);
    rows(2, a - 2, 0, p);
    rows(a, band, 0, WHITE_);
    rows(a + band, a - 2, 0, p);
    rows((int)tall - 2, 1, 1, p); rows((int)tall - 1, 1, 3, p);
}
}

void Tally::reset() { *this = {}; }
void Tally::update(const Boss& foe, bool here, bool endless, int level, float way) {
    t++;
    if (said) said--;
    if (here && !shown) { const float was = plain; *this = {}; plain = was; for (int k = 0; k < 3; k++) f[k].y = OUT - k * 26; }
    shown = here;
    const bool count = here && !endless;                                  // in an endless swim nothing has to be repaired, so nothing is counted
    both = !endless;
    plain = std::clamp(plain + (here ? .04f : -.02f), 0.f, 1.f);
    if (count && foe.hits > hits) said = 130;
    if (here) hits = foe.hits; else said = 0;
    for (int k = 0; k < 3; k++) {                                         // the first to go is the lowest
        Float& q = f[k];
        if (!count) { q.v -= .10f; q.y = std::max(q.y + q.v, OUT); continue; }       // drawn up and away
        const float seat = TOP + (2 - k) * TALL, land = FLOOR - k * TALL;
        if (k < hits) {
            if (!q.down) { q.down = true; q.v = std::max(q.v, .5f); }
            q.v += .22f; q.y += q.v;
            if (q.y >= land) {
                if (q.v > 1) { snd::play(SFX_KNOCK, std::min(1.f, .3f + q.v * .1f), 1.2f + k * .15f, .4f); if (q.green <= 0) q.green = .01f; }
                q.y = land;
                q.v = q.v > 1 ? q.v * -.34f : 0;
            }
            if (q.green > 0) q.green = std::min(1.f, q.green + .05f);
        } else {
            // the next in line answers to what the player is doing right now
            const float near = k == hits && foe.phase < Boss::HURT ? foe.near() / 100.f : 0, bob = near > 0 ? 1.2f * std::sin(t * .16f) : 0;
            const float to = seat + (land - TALL - seat) * .8f * near + bob;
            q.v = q.v * .78f + (to - q.y) * .022f;
            q.y += q.v;
        }
    }
    if (here && endless) {
        if (!number) number = level + 1;
        const float to = TOP + (FLOOR + TALL - BIG - TOP) * (level >= number ? 1 : std::clamp(way, 0.f, 1.f));
        depthV = depthV * .78f + (to - depthY) * .022f;
        depthY += depthV;
    } else { depthV -= .10f; depthY = std::max(depthY + depthV, OUT); }
}
void Tally::ropes(const gfx::Picture& frame) const {
    if (plain <= 0) return;
    static constexpr int at[4][3] = {{128, 60, 33}, {128, 168, 141}, {260, 59, 32}, {260, 167, 140}};      // three plain ones, copied over three with red
    for (const auto& q : at) {
        // No two of them hang quite alike, so what shows of the red at the edges goes first. On the right only from the float itself:
        // the shadow beside it would lie there twice.
        const bool left = q[0] < 200;
        if (!left && !both) continue;
        for (int d : {1, -1}) left ? gfx::patch(frame, q[0], q[1], 13, 27, q[0] - 1, q[2] + d, plain) : gfx::patch(frame, q[0] + 7, q[1], 3, 27, q[0] + 9, q[2] + d, plain);
        if (!left) gfx::patch(frame, q[0], q[1], 10, 27, q[0], q[2] - 1, plain);
        gfx::patch(frame, q[0], q[1], left ? 13 : 10, 27, q[0], q[2], plain);
    }
}
void Tally::draw(float ty) const {
    for (const Float& q : f) if (q.y > -TALL - ty) {
        // red flashes white where it lands, and is green after that: straight from one to the other would be mud
        const bool late = q.green > .5f;
        const Paint& from = late ? GREEN : RED;
        const float k = 1 - std::fabs(q.green * 2 - 1);
        const Paint p = {blend(from.light, WHITE_.light, k), blend(from.body, WHITE_.body, k), blend(from.dark, WHITE_.dark, k)};
        body(RIGHT, ty + q.y, p, 4);
    }
    if (number && depthY > -BIG - ty) {
        body(LEFT, ty + depthY, BLUE, 10, BIG);
        char s[8];
        std::snprintf(s, sizeof s, "%d", number);
        const float k = number > 9 ? .66f : .72f;
        gfx::text(FONT_NUMBER, s, LEFT + .5f, std::floor(ty + depthY + .5f) + 9 - std::floor(6.5f * k), 0xFF4A2E08, .5f, k);
    }
}
