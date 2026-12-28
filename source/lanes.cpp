#include "lanes.h"
#include "audio.h"
#include "selftest.h"
#include "tank.h"
#include "pump.h"
#include <algorithm>
#include <cmath>
#include <cstring>

void LaneSand::show(int i) {
    const u8 c = cell[i];
    pic.data()[gfx::swizX[i % W] + gfx::swizY[1][i / W]] = !c ? 0 : i >= W && !cell[i - W] ? kCrust[c] : kGrain[c];
}
void LaneSand::dump() {
    for (int i = 0; i < H * W; i++) if (cell[i]) {
        if (n < 7000) g[n++] = {(s16)(i % W), (s16)(i / W * 16), (s16)rng.below(20), cell[i]};
        cell[i] = 0;
        show(i);
    }
    head = 0;
}
void LaneSand::pass() {
    for (int y = y1 - 2; y >= y0; y--) {
        if (!awake[y]) continue;
        awake[y] = false;
        const bool right = rng.below(2);
        for (int k = 0; k < W; k++) {
            const int x = right ? k : W - 1 - k, i = y * W + x;
            const u8 c = cell[i];
            if (!c) continue;
            int to = 0;
            if (!cell[i + W]) to = y + 2 < y1 && !cell[i + 2 * W] ? i + 2 * W : i + W;
            else {
                const int s = rng.below(2) ? 1 : -1;
                auto open = [&](int d) { return x + d >= 0 && x + d < W && !cell[i + d] && !cell[i + W + d]; };
                if (open(s)) to = i + W + s; else if (open(-s)) to = i + W - s;
            }
            if (!to) continue;
            cell[to] = c; cell[i] = 0;
            show(i); show(to); show(i + W); show(to + W);
            wake(y); wake(to / W);
        }
    }
}
void LaneSand::step(int top, int bottom, int color, int reach) {
    top = std::clamp(top, 0, H - 4); bottom = std::clamp(bottom, top + 4, H);
    for (int i = 0; i < n; i++) if (g[i].y >= 0 && g[i].y / 16 < H) show(g[i].y / 16 * W + g[i].x);       // lift what is falling off the picture
    // the ropes move: sand above or below them goes with them
    for (int y = bottom; y < std::min(y1, H); y++) for (int x = 0; x < W; x++) if (const u8 c = cell[y * W + x]) {
        cell[y * W + x] = 0; show(y * W + x);
        int q = bottom - 1;
        while (q > top && cell[q * W + x]) q--;
        if (!cell[q * W + x]) { cell[q * W + x] = c; show(q * W + x); show((q + 1) * W + x); wake(q); }
    }
    for (int y = y0; y < top; y++) for (int x = 0; x < W; x++) if (const u8 c = cell[y * W + x]) {
        cell[y * W + x] = 0; show(y * W + x);
        if (n < 7000) g[n++] = {(s16)x, (s16)(y * 16), 0, c};
    }
    if (bottom != y1 || top != y0) for (auto& a : awake) a = true;
    y0 = top; y1 = bottom;
    head = std::min(head + (reach > W ? 11 : 6), reach);
    for (int k = 0; k < 3; k++) {
        for (int x = 0; x < std::min(head, W); x++) {
            const int i = y0 * W + x;
            const int full = y1 - 1 - (reach - x);                    // the slope it will come to rest at
            if (full > y0 && cell[full * W + x]) continue;
            if (cell[i] || rng.below(100) > (x > head - 26 ? 78 : 40)) continue;                            // thickest under the spout
            cell[i] = (u8)(color | "\1\1\2\1\2\2\1\2\1\2\2\1\3\2\1\0"[rng.below(16)] << 3);
            show(i); show(i + W); wake(y0);
        }
        pass();
    }
    if (head == reach && reach < W && rng.below(7) == 0) {             // never quite still: a grain runs down the face, one slips out under the rope
        const int x = reach - 6 - rng.below(24), i = y0 * W + x, out = (y1 - 1) * W + reach - 2 - rng.below(8);
        if (!cell[i]) { cell[i] = (u8)(color | 2 << 3); show(i); wake(y0); }
        if (cell[out] && n < 7000) { g[n++] = {(s16)(out % W), (s16)((y1 - 1) * 16), 0, cell[out]}; cell[out] = 0; show(out); wake(y1 - 2); }
    }
    int m = 0;
    for (int i = 0; i < n; i++) {
        Grain q = g[i];
        q.vy += 5;
        q.y += q.vy;
        if (q.y / 16 >= H) continue;
        pic.data()[gfx::swizX[q.x] + gfx::swizY[1][q.y / 16]] = kGrain[q.c];
        g[m++] = q;
    }
    n = m;
    pic.flush();
}

void Lanes::show(const Lane* l, int count, int at) {
    refresh(l, count);
    pick = at; going = 0; fill = -1;
    for (int i = 0; i < n; i++) high[i] = 240.f / n;
    sand.dump();
}
void Lanes::refresh(const Lane* l, int count) { n = std::min(count, 7); for (int i = 0; i < n; i++) lane[i] = l[i]; pick = std::min(pick, n - 1); }

int Lanes::update(u32 down) {
    t++;
    turned = 0;
    const float small = std::min(52.f, (240.f - 60) / std::max(1, n - 1)), big = 240 - small * (n - 1);
    for (int i = 0; i < n; i++) high[i] += ((i == pick ? big : small) - high[i]) * .28f;
    float y0 = 0;
    for (int i = 0; i < pick; i++) y0 += high[i];
    sand.step((int)(y0 / 2 + .5f), (int)((y0 + high[pick]) / 2 + .5f), lane[pick].color, going ? 400 : fill >= 0 ? 6 + (int)(fill * 280) : 142);
    if (going) return --going == 0 ? pick : NONE;
    const int was = pick;
    if (down & KEY_UP) pick = (pick + n - 1) % n;
    if (down & KEY_DOWN) pick = (pick + 1) % n;
    bool yes = down & (KEY_A | KEY_START);
    touchPosition p;
    if (down & KEY_TOUCH && test::touch(p)) {
        float y = 0;
        for (int i = 0; i < n; i++) {
            if (p.py >= y && p.py < y + high[i]) {
                if (i != pick) pick = i;
                else if (lane[i].beads < 0) yes = true;
                if (lane[i].beads >= 0 && p.px > 170) turned = p.px > 244 ? 1 : -1;
            }
            y += high[i];
        }
    }
    if (pick != was) sand.dump(), snd::play(SFX_STEP, 1, 1 + .06f * (n - pick));
    if (lane[pick].beads >= 0) {
        if (down & KEY_LEFT) turned = -1;
        if (down & (KEY_RIGHT | KEY_A)) turned = 1;
        if (turned) snd::play(SFX_FLICK, 1, turned > 0 ? 1.1f : .9f);
        yes = false;
    }
    if (yes) { going = 18; snd::play(SFX_YES); }
    if (down & KEY_B) { snd::play(SFX_BACK); return BACK; }
    return NONE;
}

void Lanes::draw() const {
    gfx::picture(floor);
    sand.draw();
    float y = 0;
    for (int i = 0; i < n; i++) {
        const Lane& l = lane[i];
        const float h = high[i], mid = y + h / 2;
        const bool on = i == pick;
        const float grow = std::clamp((h - 40) / 40, 0.f, 1.f);
        if (on) {
            const float fit = std::min(1.f, (l.beads >= 0 ? 178 : 256 - (l.note ? gfx::width(FONT_TEXT, l.note) + 16 : 0)) / gfx::width(FONT_BIG, l.name)), k = fit * (.62f + .38f * grow);
            // white is lost on yellow and on green sand: there the letters are dark, with a lit edge as if pressed into it
            const bool pale = l.color == 2 || l.color == 4;
            if (pale) { gfx::text(FONT_BIG, l.name, 19.5f, mid - 20 * k + 1.5f, 0x90FFFFFF, 0, k); gfx::text(FONT_BIG, l.name, 18, mid - 20 * k, gfx::INK, 0, k); }
            else gfx::label(FONT_BIG, l.name, 18, mid - 20 * k, gfx::WHITE, 0, k);
            if (l.beads < 0) gfx::sprite(SPR_BIG_A + gfx::face(1), 293, mid - 9 + (going ? 4 : 1.5f * std::sin(t * .08f)));
        } else gfx::text(FONT_HEAD, l.name, 18 + (i * 7) % 5, mid - (high[i] < 40 ? 8.5f : 11), gfx::INK, 0, high[i] < 34 ? .68f : high[i] < 40 ? .74f : .82f);
        if (l.note) {                                                     // an enamel tag, readable on tiles and on sand
            const float w = gfx::width(FONT_TEXT, l.note) + 12, x = (on ? 286 : 310) - w;
            gfx::rect(x + 1, mid - 6, w, 17, 0x50281400); gfx::rect(x, mid - 8, w, 17, 0xFFF0FAFA); gfx::rect(x, mid + 7, w, 2, 0xFFC8D4D2);
            gfx::text(FONT_TEXT, l.note, x + w / 2, mid - 6, gfx::INK, .5f);
        }
        if (l.beads >= 0) for (int b = 0; b < 5; b++) {                 // floats strung on a line, as many as it is loud
            const float x = 206 + b * 20, by = mid + (b < l.beads ? 1.6f * std::sin(t * .06f + b) : 0);
            if (!b) gfx::rect(200, mid - 1, 104, 2, 0xFF38302A);
            if (b < l.beads) gfx::sprite(SPR_BEAD_RED, x, by - 8, 1.7f);
            else gfx::rect(x + 5, mid - 3, 4, 6, 0xFF38302A);
        }
        y += h;
        if (i < n - 1) gfx::rope(0, 320, y, t / 60.f, i * 1.9f, n > 6 ? .7f : n > 5 ? .8f : 1);
    }
}

// The strip with what to press: the pool has risen over the edge of the screen, and the buttons float in it.
void bar(const char* s, const char* right, float sink, float own) {
    static float dunk[33];
    static u32 t = 0;
    t++;
    constexpr float LEVEL = 217;
    auto wave = [](float x) { return 1.7f * std::sin(x * .045f + t * .045f) + .9f * std::sin(x * .11f - t * .07f + 1); };
    auto part = [&](u32 c) { return (c & 0xFFFFFF) | (u32)((c >> 24) * own) << 24; };
    if (own > .01f) for (int x = 0; x < 320; x += 4) {
        const float y = LEVEL + wave(x);
        gfx::rect(x, y, 4, 240 - y, part(0xD8644A0C));
        gfx::rect(x, y + 9 + 1.5f * std::sin(x * .06f - t * .03f), 4, 14, part(0x60402A04));       // darker further down
        gfx::rect(x, y - 1, 4, 2, part(0xFFF4F0C8));
        if ((x / 4 * 7 + t / 9) % 23 < 2) gfx::rect(x, y + 4 + x % 5, 4, 1, part(0x70F4E8B0));
    }
    const u32 held = test::held();
    // Several in a row are all drawn alike: a button, its word, a gap, the next button.
    auto cut = [](const char*& p, char* o, int cap) { int n = 0; while (*p && !(*p > 0 && *p < 32)) { if (n < cap - 1) o[n++] = *p; p++; } if (*p) while (n && o[n - 1] == ' ') n--; o[n] = 0; };
    constexpr float GAP = 11;
    auto put = [&](const char* p, float x) { for (char o[48]; *p; x += GAP) {
        for (; *p > 0 && *p < 32; p++) {
            static const u32 key[10] = {KEY_A, KEY_B, KEY_X, KEY_Y, KEY_L, KEY_R, KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT, KEY_DLEFT | KEY_DRIGHT, KEY_START, KEY_SELECT};
            const int id = SPR_BIG_A + gfx::face(*p);
            const Rect& r = kRects[id];
            float& d = dunk[(int)*p];
            d += ((held & key[gfx::face(*p)] ? 8.f : 0.f) - d) * .35f;
            const float y = LEVEL + wave(x + r.w / 2) - r.h * (*p > 4 ? .42f : .22f) + d + sink;       // the white ones ride high: what is on them stays dry
            for (int k = 1; k < 3 && d > .6f; k++) gfx::rect(x - k * d, LEVEL + wave(x) - 1, r.w + 2 * k * d, 1, part(0x90FFFFFF));      // rings on the water
            gfx::sprite(id, x, y);
            gfx::rect(x + 1, std::max(y, LEVEL + wave(x + r.w / 2) + 5), r.w - 2, y + r.h - std::max(y, LEVEL + wave(x + r.w / 2) + 5), part(0x80644A0C));   // the part under water
            x += r.w + 3;
        }
        cut(p, o, sizeof o);
        x += 1 + gfx::label(FONT_NUMBER, o, x + 1, 222 + sink, gfx::WHITE, 0, .93f);
    } };
    auto wide = [&](const char* p) { float w = -GAP; for (char o[48]; *p;) { w += GAP + 1; for (; *p > 0 && *p < 32; p++) w += kRects[SPR_BIG_A + gfx::face(*p)].w + 3; cut(p, o, sizeof o); w += gfx::width(FONT_NUMBER, o, .93f); } return std::max(0.f, w); };
    put(s, right ? 12 : 160 - wide(s) / 2);
    if (right) put(right, 308 - wide(right));
}
