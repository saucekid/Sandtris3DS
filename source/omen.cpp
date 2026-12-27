#include "omen.h"
#include "audio.h"
#include <algorithm>
#include <cmath>
void Omen::update(int who, int depth, float far, bool here) {
    t++;
    if (who != kind || depth != at) {             // the one before draws back first
        far = 0; here = false;
        if (reach < .02f && board < .02f) { kind = who; at = depth; if (who >= 0) snd::play(SFX_KNOCK, .8f, .45f); }
    }
    v = (v + (far - reach) * .012f) * .86f;
    reach = std::clamp(reach + v, 0.f, 1.f);
    w = (w + (here - board) * .014f) * .86f;
    board = std::clamp(board + w, 0.f, 1.f);
}
void Omen::draw(float x, float y, float wide, float u, float alpha) const {
    if (kind < 0 || u <= .01f || alpha <= .01f) return;
    constexpr int STEP = 6;
    const float tip = 4 + (wide - 6) * std::min(1.f, u) + 1.5f * std::sin(t * .041f);              // it never keeps quite still
    for (int c = W - STEP; c >= 0; c -= STEP) {
        float from = std::floor(tip) - (W - c), a = 0, w = STEP;
        if (from + w <= 0) break;
        if (from < 0) { a = -from; w -= a; from = 0; }
        const float lift = std::round((.4f + 1.5f * c / W) * std::sin(t * .055f - c * .045f));
        gfx::patch(art, 1 + c + a, 1 + kind * (H + 2), w, H, x + wide - from - w, y + lift, alpha, true);
    }
}
