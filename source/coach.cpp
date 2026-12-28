#include "coach.h"
#include "board.h"
#include "foam.h"
#include "limbs.h"
#include "save.h"
#include "stick.h"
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

void Coach::reset() {
    key = next = 0; up = push = ring = 0; t = 0;
    for (int k = 0; k < 2; k++) rock[k] = speed[k] = 0;
    foam::cut();
}
int Coach::button() const {
    if (key & (IN_LEFT | IN_RIGHT)) return stick ? foam::STICK : keys::UP;
    if (key & IN_DOWN) return keys::UP;                                           // the pad: that one is not for choosing
    return save.keys.of(key & IN_CW ? keys::RIGHT : key & IN_CCW ? keys::LEFT : key & IN_HOLD ? keys::HOLD : keys::DROP, stick::second());
}
void Coach::show(u8 want, u8 pressed, bool beats) {
    next = want;
    t++;
    if (key != next) { up -= .14f; if (up <= 0) { up = 0; key = next; t = 0; push = ring = 0; } }
    else if (key) up = std::min(1.f, up + .09f);
    const u8 same = key & (IN_LEFT | IN_RIGHT) ? key : key == IN_SLAM ? (u8)(IN_SLAM | IN_DOWN) : key;
    const bool hit = pressed & same, longer = key & IN_DOWN || (stick && key & (IN_LEFT | IN_RIGHT)), beat = beats && t > 40 && (longer ? t % 96 < 52 : t % 62 < 11);      // these are held
    if (hit && push < .5f) ring = 1;
    push += ((hit || beat ? 1.f : 0.f) - push) * (hit || beat ? .55f : .22f);
    ring = std::max(0.f, ring - .035f);
    const float to[2] = {key & IN_LEFT ? -push : key & IN_RIGHT ? push : 0, key & (IN_LEFT | IN_RIGHT) ? 0 : key & IN_DOWN ? -push : push};
    for (int k = 0; k < 2; k++) speed[k] = (speed[k] + (to[k] - rock[k]) * .34f) * .66f, rock[k] += speed[k];
}

// It lies on a slant, tips or goes down where it is pressed, and an arrow that is to be pressed is red.
void Coach::solid(int button, float x, float y, float u) const {
    foam::begin();
    const bool pad = button == keys::UP, right = button == keys::R || button == keys::ZR, back = !pad && button >= keys::L && button != foam::STICK;
    const V3 at = limbs::room(x, y, pad ? 268 + 6 * std::fabs(rock[0]) + 6 * std::fabs(rock[1]) : 266 + (button == foam::STICK ? 0 : 13 * push));
    C3D_Mtx w;
    Mtx_Identity(&w);
    Mtx_Translate(&w, at.x, at.y, at.z, true);
    Mtx_RotateX(&w, .45f + .03f * std::sin(t * .031f) + (pad ? rock[1] * .40f : button == foam::STICK ? 0 : -.10f * push), true);
    Mtx_RotateY(&w, (back && !right ? -.14f : .16f) + .05f * std::sin(t * .023f) + (pad ? -rock[0] * .50f : back ? (right ? -.22f : .22f) * push : 0), true);
    const float s = .86f + .14f * u;
    Mtx_Scale(&w, s, s, s);
    foam::draw(button, w, u, key & IN_LEFT ? foam::WEST : key & IN_RIGHT ? foam::EAST : key & IN_DOWN ? foam::SOUTH : foam::NORTH, t * .13f, rock[0] * 10);
    foam::end();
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
    const int b = button();
    const bool pad = b == keys::UP, round = b == foam::STICK, back = !pad && !round && b >= keys::L, turns = key & (IN_CW | IN_CCW);
    const int id = pad || round ? SPR_BIG_PAD : back ? SPR_BIG_L : SPR_BIG_A;
    const Rect& r = kRects[id];
    constexpr float S = 4;
    const float dx = key & IN_LEFT ? -1.f : key & IN_RIGHT ? 1.f : 0;
    const float w = r.w * S, h = r.h * S, top = y - h - 10 + (1 - u) * 26;
    for (int k = 0; k < 5; k++) gfx::rect(x - w * .42f + k * 3, y - 6 + k, w * .84f - k * 6, 5, 0x140C04 | a(.16f));      // its shadow on the floor
    if (ring > 0) for (int k = 0; k < 2; k++) { const float g = (1 - ring) * 26 + k * 7, q = w / 2 + g; const u32 c = 0xF0FCFA | a(ring * .8f); gfx::rect(x - q, y - 2 + g * .3f, q * 2, 2, c); }
    solid(b, x, top + h / 2, u);
    if (back || round) {                                                          // where it is: a small console with that place lit. L and R are out of sight, and there are two pads
        const u32 body = 0xD8E0DC | a(.75f), hole = 0x3A2C10 | a(.8f);
        const float cx = x, ty = y + 12, on = .5f + .5f * std::sin(t * .13f);
        slab(cx - 30, ty, 60, 27, 4, body); gfx::rect(cx - 20, ty + 5, 40, 17, hole);
        slab(cx - 30, ty + 29, 60, 28, 4, body); gfx::rect(cx - 14, ty + 34, 28, 17, hole);
        disc(cx - 22, ty + 39, 4, hole);
        if (round) disc(cx - 22, ty + 39, 5.5f, 0x38D0FF | a(.45f + .55f * on));
        else slab(b == keys::L ? cx - 33 : b == keys::R ? cx + 16 : b == keys::ZL ? cx - 15 : cx + 4, ty + 25, b < keys::UP ? 17 : 11, 8, 3, 0x38D0FF | a(.45f + .55f * on));
    }
    if (key & (IN_LEFT | IN_RIGHT | IN_DOWN) || (pad && key == IN_SLAM)) for (int k = 0; k < 2; k++) {      // two arrows go the way it wants
        const float go = std::fmod(t / 40.f + k * .5f, 1.f), far = w / 2 + 6 + go * 20; const u32 c = 0xF0FCFA | a(std::sin(go * 3.14159f));
        const float cx = x + dx * far, cy = top + h / 2;
        if (key == IN_SLAM) { const float ty = top - 4 - go * 18; gfx::tri(x - 10, ty, x + 10, ty, x, ty - 11, c); }
        else if (key == IN_DOWN) { const float ty = y + 4 + go * 18; gfx::tri(x - 10, ty, x + 10, ty, x, ty + 11, c); }
        else gfx::tri(cx, cy - 10, cx, cy + 10, cx + dx * 11, cy, c);
    } else if (key == IN_SLAM) {                                                  // on another button: what it does, beside it
        for (int k = 0; k < 2; k++) { const float go = std::fmod(t / 26.f + k * .5f, 1.f), ax = x + w / 2 + 16, ay = top - 6 + go * (h + 4); gfx::tri(ax - 9, ay, ax + 9, ay, ax, ay + 10, 0xF0FCFA | a(std::sin(go * 3.14159f))); }
    } else if (turns) {                                                           // the way it turns
        const float s = key == IN_CW ? 1.f : -1.f;
        for (int k = 0; k < 2; k++) {
            const float base = t * .05f * s + k * 3.14159f, R = w / 2 + 11, cy = y - h / 2 - 10;
            for (int i = 0; i < 9; i++) { const float q = base + s * i * .13f, q2 = q + s * .13f; gfx::line(x + std::cos(q) * R, cy + std::sin(q) * R, x + std::cos(q2) * R, cy + std::sin(q2) * R, 3, 0xF0FCFA | a(.25f + .07f * i)); }
            const float q = base + s * 1.17f, tx = -std::sin(q) * s, ty = std::cos(q) * s, px = x + std::cos(q) * R, py = cy + std::sin(q) * R;
            gfx::tri(px - ty * 6, py + tx * 6, px + ty * 6, py - tx * 6, px + tx * 10, py + ty * 10, 0xF0FCFA | a(.9f));
        }
    }
}
