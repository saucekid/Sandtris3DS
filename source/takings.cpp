#include "takings.h"
#include "audio.h"
#include "tank.h"
#include "selftest.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

void Takings::begin(const s32 by[5], float x_, float y_, float w_, float p_, float h_) {
    s32 top = 0;
    for (int c = 1; c < 5; c++) sum[c] = by[c], shown[c] = 0, drop[c] = 0, fall[c] = 0, hop[c] = 0, top = std::max(top, by[c]);
#ifdef SELFTEST
    if (const int k = test::value("takes", 0)) for (int c = 1; c < 5; c++) sum[c] = (const s32[4][5]){{}, {0, 12345, 8420, 21876, 3105}, {0, 900, 0, 1450, 0}, {0, 234567, 189040, 98765, 301222}}[k][c], top = std::max(top, sum[c]);
#endif
    n = going = 0;
    t = top > 0;                                                     // nothing drained: nothing to show
    most = std::max<float>(top, 2500);                                // a single small drain does not fill a glass
    x = x_; y = y_; w = w_; pitch = p_; h = h_;
}
void Takings::update(Pump& p) {
    if (!t) return;
    t++;
    for (int c = 1; c < 5; c++) if (t > c * 6) {                         // down the wall one after the other, and a little too far
        fall[c] = (fall[c] + (1 - drop[c]) * .06f) * .80f;
        drop[c] += fall[c];
        if (t == c * 6 + 9) snd::play(SFX_CLANK, .3f, 1.3f + c * .08f, (at(c) - 160) / 200);
    }
    if (t == START) p.empty = true;
    going = 0;
    const float rate = most / LONG;
    for (int c = 1; c < 5; c++) {
        hop[c] *= .90f;
        if (t < START || shown[c] >= sum[c]) continue;
        if (sum[c] - shown[c] > rate * AIR * .8f && n < 72 && (t + c) % 2 == 0) {
            const int from = 118 + std::rand() % 106;
            g[n++] = {(float)from, (float)p.height(from) - 2, at(c) + std::rand() % 7 - 3, 14.f + std::rand() % 26, 0, (u8)c, (u8)(std::rand() & 3)};
        }
        if (t < START + AIR) continue;
        going++;
        shown[c] += rate;
        if (shown[c] >= sum[c]) { shown[c] = sum[c]; hop[c] = 1; snd::play(SFX_LATCH, .55f, .9f + .09f * c, (at(c) - 160) / 200); }
    }
    int m = 0;
    for (int i = 0; i < n; i++) if (Grain q = g[i]; ++q.t <= AIR) g[m++] = q;
    n = m;
}
void Takings::draw() const {
    if (!t || up >= 1) return;
    const bool many = most > 99999;                                     // one size for all four: that of the longest there will be
    const float size = std::min(1.f, (pitch - 4) / gfx::width(FONT_TEXT, pitch < 40 ? many ? "888K" : "88.8" : many ? "+888,888" : "+88,888"));
    for (int c = 1; c < 5; c++) {
        const float X = std::round(at(c) - w / 2), Y = std::round(y - (y + h + 30) * (1 - drop[c] + std::clamp(up * 1.45f - .15f * (4 - c), 0.f, 1.f))), low = Y + h, in = w - 2;
        gfx::rect(X + 3, Y + 5, w, h, 0x38281400);
        gfx::rect(X, Y, w, h, 0xB0503418);
        const float level = low - (h - 9) * shown[c] / most;
        const bool runs = t > START + AIR && shown[c] < sum[c];
        if (runs) for (int q = 0; q < 7; q++) {
            const float f = Y + std::fmod(q * 13.7f + t * 4.5f, h);
            if (f < level - 4) gfx::rect(at(c) - 3 + (q * 7 + t / 3) % 6, f, 2, 4, kInk[c]);
        }
        if (low - level >= 1) for (int q = 0; q * 4 < in; q++) {               // it lies in a cone under the stream, and evens out when that stops
            const float mid = std::fabs(q * 4 + 2 - in / 2) / (in / 2), cone = (runs ? 4.f : 4 * hop[c]) * (1 - mid) + (q * 5 + c) % 2;
            gfx::pile(c, X + 1 + q * 4, std::round(std::max(Y + 3, std::min(low - 1, level - cone))), low, 0);
        }
        for (int k = 1; k < 4; k++) gfx::rect(X + w - 5, std::round(low - k * h / 4), 4, 1, 0x80FFFFFF);
        gfx::rect(X + 2, Y + 4, 2, h - 9, 0x58FFFFFF);
        gfx::rect(X, Y, 1, h, 0x90FFFFFF); gfx::rect(X + w - 1, Y, 1, h, 0x60FFFFFF);
        gfx::rect(X - 2, Y - 3, w + 4, 4, 0xFFF2FCFC); gfx::rect(X - 2, Y + 1, w + 4, 1, 0xFFCECCB0);
        gfx::rect(X - 1, low, w + 2, 3, 0xFFF2FCFC); gfx::rect(X - 1, low + 3, w + 2, 1, 0xFFCECCB0);
        char s[16];
        const int v = (int)shown[c];
        if (pitch < 40 && v > 9999) std::snprintf(s, sizeof s, "%dK", v / 1000);                    // narrow ones: in thousands
        else if (pitch < 40 && v > 999) std::snprintf(s, sizeof s, "%d.%dK", v / 1000, v / 100 % 10);
        else if (v > 999) std::snprintf(s, sizeof s, "+%d,%03d", v / 1000, v % 1000); else std::snprintf(s, sizeof s, v ? "+%d" : "%d", v);
        const float k = size * (1 + .25f * hop[c]);
        gfx::label(FONT_TEXT, s, at(c), low + 13 - 7 * k, sum[c] ? gfx::WHITE : 0xFFB0A890, .5f, k);
    }
    for (int i = 0; i < n; i++) {
        const Grain& q = g[i];
        const float u = q.t / (float)AIR, e = u * u * (3 - 2 * u);
        gfx::rect(q.x0 + (q.x1 - q.x0) * e, q.y0 + (y - 2 - q.y0) * u - q.lift * 4 * u * (1 - u), 2 + (q.shade & 1), 2 + (q.shade > 1), kInk[q.c]);
    }
}
