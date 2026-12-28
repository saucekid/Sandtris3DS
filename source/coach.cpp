#include "coach.h"
#include "board.h"
#include "scene.h"
#include <algorithm>
#include <cmath>

using namespace sand;

namespace {
void disc(float x, float y, float r, u32 c) {
    constexpr int N = 28;
    for (int i = 0; i < N; i++) { const float a = i * 6.28319f / N, b = (i + 1) * 6.28319f / N; gfx::tri(x, y, x + std::cos(a) * r, y + std::sin(a) * r, x + std::cos(b) * r, y + std::sin(b) * r, c); }
}
void slab(float x, float y, float w, float h, float r, u32 c) {      // a bar with round corners
    for (int i = 0; i < (int)h; i++) { const float e = std::max(r - i - .5f, i + .5f - (h - r)), in = e > 0 ? r - std::sqrt(std::max(0.f, r * r - e * e)) : 0; gfx::rect(x + in, y + i, w - 2 * in, 1, c); }
}
}

void Coach::show(u8 want, u8 pressed, bool beats) {
    next = want;
    t++;
    if (key != next) { up -= .14f; if (up <= 0) { up = 0; key = next; t = 0; push = ring = 0; } }
    else if (key) up = std::min(1.f, up + .09f);
    const u8 same = key & (IN_LEFT | IN_RIGHT) ? key : key == IN_SLAM ? (u8)(IN_SLAM | IN_DOWN) : key;
    const bool hit = pressed & same, beat = beats && t > 40 && t % 62 < 11;
    if (hit && push < .5f) ring = 1;
    push += ((hit || beat ? 1.f : 0.f) - push) * (hit || beat ? .55f : .22f);
    ring = std::max(0.f, ring - .035f);
}

void Coach::draw(float x, float y, float lamp) const {
    if (!key || up <= 0) return;
    const float u = up * up * (3 - 2 * up);
    auto a = [&](float v) { return (u32)(std::clamp(v * u, 0.f, 1.f) * 255) << 24; };
    gfx::over();
    for (int k = 0; k < 2 && lamp > 0; k++) {                                     // the light falls from the ceiling
        const float w0 = k ? 14.f : 24.f, w1 = k ? 44.f : 62.f; const u32 c = 0xC8F0FF | a((k ? .13f : .10f) * lamp);
        gfx::tri(x - w0, 0, x + w0, 0, x - w1, y + 8, c); gfx::tri(x + w0, 0, x + w1, y + 8, x - w1, y + 8, c);
    }
    const bool pad = key & (IN_LEFT | IN_RIGHT | IN_SLAM);
    const int id = pad ? SPR_BIG_PAD : key == IN_CW ? SPR_BIG_A : key == IN_CCW ? SPR_BIG_B : SPR_BIG_L;
    const Rect& r = kRects[id];
    constexpr float S = 4;
    const float dx = key & IN_LEFT ? -1.f : key & IN_RIGHT ? 1.f : 0, lean = pad ? push * 4 : 0;
    const float w = r.w * S, h = r.h * S, top = y - h - 10 + (1 - u) * 26 + (pad ? 0 : std::round(push * 7)) - (key == IN_SLAM ? lean : 0), left = x - w / 2 + dx * lean;
    for (int k = 0; k < 5; k++) gfx::rect(x - w * .42f + k * 3, y - 6 + k, w * .84f - k * 6, 5, 0x140C04 | a(.16f));      // its shadow on the floor
    if (ring > 0) for (int k = 0; k < 2; k++) { const float g = (1 - ring) * 26 + k * 7, q = w / 2 + g; const u32 c = 0xF0FCFA | a(ring * .8f); gfx::rect(x - q, y - 2 + g * .3f, q * 2, 2, c); }
    if (pad) { gfx::crisp(true); gfx::sprite(id, std::round(left), std::round(top), S, u); gfx::crisp(false); }
    else {                                                                        // the others are round: drawn at this size, not blown up
        const float cy = top + h / 2;
        const u32 edge = 0x2E2208 | a(1);
        if (key == IN_HOLD) {
            slab(x - 48, cy - 25, 96, 54, 15, edge); slab(x - 45, cy - 22, 90, 48, 13, 0x8E9690 | a(1));
            slab(x - 45, cy - 22, 90, 40, 13, 0xD2D8D4 | a(1)); slab(x - 39, cy - 19, 78, 12, 6, 0xF6FAF8 | a(1));
        } else {
            const bool red = key == IN_CW;
            disc(x, cy + 2, 36, edge); disc(x, cy + 2, 33, (red ? 0x24249A : 0x0E74A8) | a(1));
            disc(x, cy - 2, 33, (red ? 0x3A46F0 : 0x22BEFA) | a(1)); disc(x, cy - 3, 27, (red ? 0x5662FA : 0x58D4FF) | a(1));
        }
        gfx::text(FONT_BIG, key == IN_HOLD ? "L" : key == IN_CW ? "A" : "B", x, cy - 22, edge, .5f, 1);
    }
    if (key == IN_HOLD) {                                                         // it is out of sight, on the back edge: a small console with that corner lit
        const u32 body = 0xD8E0DC | a(.75f), hole = 0x3A2C10 | a(.8f);
        const float cx = x, ty = y + 12, on = .5f + .5f * std::sin(t * .13f);
        slab(cx - 30, ty, 60, 27, 4, body); gfx::rect(cx - 20, ty + 5, 40, 17, hole);
        slab(cx - 30, ty + 29, 60, 28, 4, body); gfx::rect(cx - 14, ty + 34, 28, 17, hole);
        disc(cx - 22, ty + 39, 4, hole);
        slab(cx - 33, ty + 25, 17, 8, 3, 0x38D0FF | a(.45f + .55f * on));
    }
    if (pad) for (int k = 0; k < 2; k++) {                                        // two arrows go the way it wants
        const float go = std::fmod(t / 40.f + k * .5f, 1.f), far = w / 2 + 6 + go * 20; const u32 c = 0xF0FCFA | a(std::sin(go * 3.14159f));
        const float cx = x + dx * far, cy = top + h / 2 - (key == IN_SLAM ? 0 : 0);
        if (key == IN_SLAM) { const float ty = top - 4 - go * 18; gfx::tri(x - 10, ty, x + 10, ty, x, ty - 11, c); }
        else gfx::tri(cx, cy - 10, cx, cy + 10, cx + dx * 11, cy, c);
    } else if (key != IN_HOLD) {                                                  // the way it turns
        const float s = key == IN_CW ? 1.f : -1.f;
        for (int k = 0; k < 2; k++) {
            const float base = t * .05f * s + k * 3.14159f, R = w / 2 + 11, cy = y - h / 2 - 10;
            for (int i = 0; i < 9; i++) { const float q = base + s * i * .13f, q2 = q + s * .13f; gfx::line(x + std::cos(q) * R, cy + std::sin(q) * R, x + std::cos(q2) * R, cy + std::sin(q2) * R, 3, 0xF0FCFA | a(.25f + .07f * i)); }
            const float q = base + s * 1.17f, tx = -std::sin(q) * s, ty = std::cos(q) * s, px = x + std::cos(q) * R, py = cy + std::sin(q) * R;
            gfx::tri(px - ty * 6, py + tx * 6, px + ty * 6, py - tx * 6, px + tx * 10, py + ty * 10, 0xF0FCFA | a(.9f));
        }
    }
}
