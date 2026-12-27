#include "grate.h"
#include "gfx.h"
#include <algorithm>
#include <cmath>

void Grate::push(int x, float how) { auto& f = flap[std::clamp(x / SLAT, 0, N - 1)]; f.v = std::min(.30f, f.v + how); }
void Grate::rattle(float how) { for (int k = 0; k < N; k++) flap[k].v = std::min(.2f, flap[k].v + how * (.6f + .2f * (k * 7 % 5))); }
void Grate::weigh(const sand::Board& b) {
    if (++t & 3) return;
    const u8* c = b.cells();
    for (int k = 0; k < N; k++) {
        int n = 0;
        for (int y = sand::H - 2; y >= sand::RIM; y -= 6) n += (c[y * sand::W + k * SLAT + 3] != 0) + (c[y * sand::W + k * SLAT + 7] != 0);
        flap[k].load = std::min(2.f, n / 18.f);
    }
}
void Grate::step() {
    for (auto& f : flap) {
        const float out = std::fabs((float)(&f - flap) - (N - 1) / 2.f) / N, to = 1.3f * std::clamp(wide * 1.5f - out, 0.f, 1.f);      // the middle pair first
        if (f.a < to) f.v += (to - f.a) * .04f + .008f;
        f.v = (f.v - f.a * .040f - (f.a > 0 ? .004f : 0)) * .90f;
        f.a += f.v;
        if (f.a > 1.42f) { f.a = 1.42f; f.v = std::min(0.f, f.v); }
        if (f.a < 0) { f.a = 0; f.v = f.v < -.02f ? f.v * -.35f : 0; }            // claps shut, and bounces once or twice
        f.sag += (f.load - f.sag) * .12f;
    }
}
void Grate::draw(float x, float y, bool below) const {
    constexpr u32 SHAFT = 0xFF2C1C06, FACE = 0xFFF2F6F4, EDGE = 0xFFB4AA94, UNDER = 0xFF8C7450, PIN = 0xFF3A3AE0, PINLIT = 0xFF8C8CFF;
    gfx::rect(x - 5, y - 2, sand::W + 10, 10, SHAFT);
    if (below) for (int k = 0; k < N; k += 2) {                                  // daylight comes down with the sand
        const float open = (flap[k].a + flap[k + 1].a) / 2.84f, m = x + (k + 1) * SLAT;
        if (open < .04f) continue;
        const float w = 9 * open;
        gfx::rect(m - w, y - 2, 2 * w, 10, 0xE8D090 | (u32)(150 * open) << 24);
        for (int j = 0; j < 4; j++) {
            const float a = y + 8 + j * 17, s = w + j * 3.f;
            gfx::rect(m - s, a, 2 * s, 17, 0xFFF4D0 | (u32)((34 - j * 8) * open) << 24);
        }
    }
    for (int k = 0; k < N; k++) {
        const auto& f = flap[k];
        const float d = k & 1 ? -1.f : 1.f, px = x + (k + (k & 1)) * SLAT, py = y + f.sag * .5f;        // hinged at the outer end of its pair
        const float c = std::cos(f.a) * d, s = std::sin(f.a) + f.sag * .06f, L = SLAT - .6f;
        const float ex = px + c * L, ey = py + s * L, nx = s * d, ny = -c * d;                                      // the normal of its upper face
        gfx::line(px + 1.5f, py + 2, ex + 1.5f, ey + 2, 3, 0x60140C02);
        gfx::line(px, py, ex, ey, 3, below ? UNDER : EDGE);
        gfx::line(px + nx, py + ny, ex + nx, ey + ny, 1.4f, FACE);
        if (below) gfx::line(px - nx, py - ny, ex - nx, ey - ny, 1, EDGE);
    }
    for (int k = 0; k <= N; k += 2) { gfx::rect(x + k * SLAT - 2, y - 2, 4, 4, PIN); gfx::rect(x + k * SLAT - 1, y - 2, 2, 1, PINLIT); }
}
