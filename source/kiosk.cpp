#include "kiosk.h"
#include "audio.h"
#include "glyphs.h"
#include "kioskart.h"
#include "lanes.h"
#include "mii.h"
#include "save.h"
#include "selftest.h"
#include "tank.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
using namespace locker;
constexpr int ICON[ROWS] = {5, 8, 15, 32, 38, 58, 67, 82, 92, 100}, SHELF[ROWS] = {VIEWS, HEAD, HATS, EYES, SUITS, ALONG, MOVES, SHOUTS, TOWELS, LINES};      // from the top
constexpr int place(int r) { int k = 0; while (SHELF[k] != r) k++; return k; }
constexpr float DEEP = 140, BASE = 194, CELLW = 60, ROWH = 71, TOP = 3, LEFT = 44;
constexpr int POUR = 76, OPENS = 80, DONE = 132;
u32 tone(int c, int s) {                           // a grain of sand in one of four shades
    static const float k[4] = {1, .90f, 1.0f, .80f};
    u32 o = 0xFF000000;
    for (int b = 0; b < 24; b += 8) o |= (u32)((kInk[c] >> b & 255) * k[s & 3]) << b;
    return o;
}
float gx(int c) { return 15.f + (c - 1) * 45; }
void commas(char* s, size_t n, int v) { if (v >= 1000000) std::snprintf(s, n, "%d.%dM", v / 1000000, v / 100000 % 10); else if (v >= 100000) std::snprintf(s, n, "%dK", v / 1000); else if (v < 1000) std::snprintf(s, n, "%d", v); else std::snprintf(s, n, "%d,%03d", v / 1000, v % 1000); }
u32 fade(u32 c, float a) { return (c & 0xFFFFFF) | (u32)(std::clamp(a, 0.f, 1.f) * 255) << 24; }
// A word built out of grains; the lowest rows land first.
void grains(const char* s, float mid, float y, int color, int age, int leave) {
    auto mask = [](char c) -> const Mask* { for (auto& m : kMasks) if (m.px == 22 && m.c == c) return &m; return nullptr; };
    float w = 0;
    for (const char* p = s; *p; p++) if (auto* m = mask(*p)) w += m->w + 2;
    float x = std::floor(mid - w / 2);
    for (const char* p = s; *p; p++) {
        const Mask* m = mask(*p);
        if (!m) continue;
        for (int r = 0; r < m->h; r++) {
            const u64 bits = kMaskRows[m->at + r];
            for (int a = 0; a < m->w;) {
                if (!(bits >> a & 1)) { a++; continue; }
                int b = a;
                while (b < m->w && bits >> b & 1 && b - a < 5) b++;
                const int late = (m->h - r) + (a * 7 + r * 5 + (int)x) % 6, f = age - late;
                if (f > 0) {
                    const int l = std::max(0, leave - late / 2);                      // and the lowest go first
                    const float drop = std::max(0.f, 44 - f * f * .55f) - l * l * .55f;
                    if (y + r - drop > 200) { a = b; continue; }
                    gfx::rect(x + a + 1, y + r - drop + 2, b - a, 1, 0x70281400);
                    gfx::rect(x + a, y + r - drop, b - a, 1, tone(color, (a * 5 ^ r * 3) & 3));
                }
                a = b;
            }
        }
        x += m->w + 2;
    }
}
}
int Kiosk::item() const { return FIRST[row] + col[row]; }
int Kiosk::lacks(int c) const { const Cost& k = COST[item()]; return (k.a == c || k.b == c) && !have[item()] && !buying ? std::max(0, k.much - purse[c]) : 0; }
bool Kiosk::canPay() const { const Cost& k = COST[item()]; return k.a && !lacks(k.a) && !(k.b && lacks(k.b)); }
void Kiosk::open() {
    const Kept& k = save.locker;
    for (int i = 0; i < THINGS; i++) have[i] = k.has(i), door[i] = have[i];
    for (int r = 0; r < ROWS; r++) on[r] = k.on(r);
    for (int q = 0; q < 4; q++) key[q] = k.key[q];
    for (int c = 1; c < 5; c++) { purse[c] = k.sand[c]; old[c] = std::min(k.seen[c], k.sand[c]); save.locker.seen[c] = k.sand[c]; }      // what is new is poured in while you watch
    for (int c = 1; c < 5; c++) shown[c] = cut[c] = up[c] = miss[c] = pale[c] = 0;      // they fill up as you walk in
    int size = 50000;
    for (int k = 0; size < *std::max_element(purse + 1, purse + 5); k++) size = k % 3 == 2 ? size / 2 * 5 : size * 2;      // 50, 100, 200, 500 thousand, and so on
    most = size;
    row = SHELF[0]; hung = 0; behind = 0; air.start(1, false); air.pieceLive = false; window.fresh();
    named = item(); gone = -1; plate = 24; frameX = LEFT + col[row] * CELLW - slide[row]; frameY = TOP + place(row) * ROWH - rise; lit[row] = 1;
    for (int k = 0; k < THINGS; k++) tick[k] = std::find(on, on + ROWS, k) != on + ROWS;
    t = since = buying = 0; pouring = false;
}
void Kiosk::note() const {                         // into the save, which is written when you pay and when you go
    for (int r = 0; r < ROWS; r++) save.locker.on(r) = (s8)on[r];
    for (int q = 0; q < 4; q++) save.locker.key[q] = (u8)key[q];
}
void Kiosk::bare() { if ((row == HATS || row == HEAD) && on[row] >= 0) save.locker.odd = 0; if (row == HATS && on[HATS] >= 0) on[HEAD] = -1; if (row == HEAD && on[HEAD] >= 0) on[HATS] = -1; }      // one head
void Kiosk::take(int i) {
    on[row] = on[row] == i && row != LINES && row != VIEWS ? -1 : i;
    bare();
    note();
    snd::play(SFX_POP);
}
bool Kiosk::update(u32 down, u32 held, Mii& you, Mii& them) {
    t++; since++;
    const int n = FIRST[row + 1] - FIRST[row], before = item();
    if (buying) down = 0;
    if (down & KEY_LEFT) col[row] = (col[row] + n - 1) % n;
    if (down & KEY_RIGHT) col[row] = (col[row] + 1) % n;
    if (down & KEY_UP) row = SHELF[(place(row) + ROWS - 1) % ROWS];
    if (down & KEY_DOWN) row = SHELF[(place(row) + 1) % ROWS];
    bool yes = down & KEY_A;
    // a finger drags a row along, or taps a door: once to look, again to take
    touchPosition at;
    if (held & KEY_TOUCH && test::touch(at) && !buying && at.py < 216) {
        if (px < 0) { px = at.px; py = at.py; grabbed = SHELF[std::clamp((int)((at.py + rise) / ROWH), 0, ROWS - 1)]; from = slide[grabbed]; dragged = false; }
        if (std::abs(at.px - px) > 7) dragged = true;
        if (dragged) slide[grabbed] = std::clamp(from + px - at.px, 0.f, std::max(0.f, (FIRST[grabbed + 1] - FIRST[grabbed]) * CELLW + 2 - (320 - LEFT)));
    } else if (px >= 0) {
        const int g = grabbed, m = FIRST[g + 1] - FIRST[g];
        if (dragged) { row = g; col[g] = std::clamp((int)((slide[g] + 144) / CELLW), 0, m - 1); }
        else if (px < LEFT) row = g;
        else if (const int c = (int)((px - LEFT + slide[g]) / CELLW); c < m) { if (g == row && c == col[g]) yes = true; else row = g, col[g] = c; }
        px = -1;
    }
    const int i = item();
    if (i != before) { gone = before; goneFor = 0; seen = since; since = 0; hop = 1; snd::play(SFX_STEP, .8f, 1 + .05f * (i % 7)); }
    if (yes) {
        if (have[i]) { if (row == MOVES) since = 0, hop = 1, snd::play(SFX_HOP); else take(i); }
        else if (canPay()) {
            buying = 1;
            for (int c = 1; c < 5; c++) was[c] = shown[c], old[c] = purse[c];
            save.locker.buy(i);
            for (int c = 1; c < 5; c++) save.locker.seen[c] = purse[c] = save.locker.sand[c];
            if (row != MOVES) save.locker.on(row) = (s8)i;
            if (row == HATS || row == HEAD) save.locker.odd = 0;
            if (row == HATS) save.locker.on(HEAD) = -1;
            if (row == HEAD) save.locker.on(HATS) = -1;
            storeSave();                                    // paid and got in one go, whatever happens to the battery now
            snd::play(SFX_VALVE);
        } else { no = 26; snd::play(SFX_NO); }
    }
    if (row == MOVES && have[i]) for (int k = 0; k < 4; k++) if (down & (u32[4]){KEY_X, KEY_Y, KEY_L, KEY_R}[k]) {
        for (int q = 0; q < 4; q++) if (key[q] == i) key[q] = key[k];                 // the two change places
        key[k] = i; since = 0; hop = 1; note();
        snd::play(SFX_LATCH);
    }
    if (buying) {
        buying++;
        const float u = std::clamp(buying / (float)POUR, 0.f, 1.f);
        for (int c = 1; c < 5; c++) shown[c] = was[c] + (purse[c] - was[c]) * u;
        if (buying < POUR) snd::pour(.6f);
        if (buying == OPENS) { have[i] = true; since = 0; hop = 1; snd::play(SFX_LATCH); if (row != MOVES) on[row] = i, bare(), note(); you.hop(1.7f); snd::play(SFX_JOIN); }
        if (buying > DONE) buying = since = 0;
    }
    if (no) no--;
    if (++goneFor > 40) gone = -1;
    if (!buying) for (int c = 1; c < 5; c++) { 
        const int to = t < 84 ? old[c] : purse[c];
        const float d = to - shown[c];
        const bool more = t >= 84 && purse[c] > old[c] && d > 40;      // what you have drained since the last time
        fall[c] = more ? fall[c] + 1 : 0;
        shown[c] = std::fabs(d) < 40 ? to : shown[c] + (more ? std::clamp(d * .035f, std::min(d, most / 800), most / 77) : d * (t > 40 ? .10f : t > 8 ? .07f : 0));
    }
    pouring = !buying && (fall[1] || fall[2] || fall[3] || fall[4]);
    if (pouring) snd::pour(.45f);
    for (int c = 1; c < 5; c++) {                                              // each glass for itself: the part it would cost, what is missing, and whether it has a say
        const Cost& k = COST[i];
        const bool asked = (k.a == c || k.b == c) && !have[i] && !buying;
        const float cost = asked && !lacks(c) ? k.much : 0, need = asked && lacks(c) ? k.much : 0;
        up[c] += ((cost > 0 ? 1.f : 0.f) - up[c]) * .16f;
        if (cost > 0) cut[c] = cut[c] < 1 || up[c] < .1f ? cost : cut[c] + (cost - cut[c]) * .2f; else if (up[c] < .03f) cut[c] = 0;
        miss[c] += (need - miss[c]) * .2f;
        pale[c] += ((asked || have[i] || !k.a || buying ? 0.f : 1.f) - pale[c]) * .14f;
    }
    if (named != i) { plate += (30 - plate) * .4f; if (plate > 25) named = i; } else plate += (0 - plate) * .28f;
    for (int r = 0; r < ROWS; r++) lit[r] += ((r == row ? 1.f : 0.f) - lit[r]) * .25f;
    for (int k = 0; k < THINGS; k++) tick[k] += ((std::find(on, on + ROWS, k) != on + ROWS ? 1.f : 0.f) - tick[k]) * .22f;
    frameX += (LEFT + col[row] * CELLW - slide[row] - frameX) * .38f; frameY += (TOP + place(row) * ROWH - rise - frameY) * .38f;
    hop *= .86f;
    for (int k = 0; k < THINGS; k++) if (have[k]) door[k] = std::min(1.f, door[k] + 1 / 42.f);
    for (int r = 0; r < ROWS; r++) if (!(px >= 0 && grabbed == r)) {
        const float room = std::max(0.f, (FIRST[r + 1] - FIRST[r]) * CELLW + 2 - (320 - LEFT));
        slide[r] += (std::clamp(col[r] * CELLW - 114, 0.f, room) - slide[r]) * .22f;
    }
    for (int r = 0; r < ROWS; r++) {                                       // what hangs there is left behind by the wall
        const float v = slide[r] - last[r];
        last[r] = slide[r];
        vswing[r] = (vswing[r] + v * .11f - swing[r] * .055f) * .93f;
        swing[r] = std::clamp(swing[r] + vswing[r], -7.f, 7.f);
    }
    for (int k = 0; k < THINGS; k++) lamp[k] += ((k == i ? 1.f : 0.f) - lamp[k]) * .16f;
    if (px < 0) rise += (std::clamp(place(row) - 1, 0, ROWS - 3) * ROWH - rise) * .2f;
    lift += ((!have[i] && !buying ? 1.f : 0.f) - lift) * .18f;
    guest_ += ((row >= MOVES && row <= TOWELS ? 1.f : 0.f) - guest_) * .1f;
    // a tank comes down on its cables and rides up and down, so that all of a view is seen
    if (row == VIEWS) behind = i - FIRST[VIEWS];
    hung += ((row == VIEWS ? 1.f : 0.f) - hung) * .12f;
    window.view = behind; window.covers = true;
    window.move(air, 1 + 4 * (1 - std::cos(since * .008f)), 0, 0, false);
    // the Mii tries on whatever is looked at
    dress(you, true);
    you.act(row == MOVES ? i - FIRST[MOVES] : -1);
    you.mood(buying > OPENS && row != MOVES ? Mii::CHEER : row == SHOUTS ? Mii::POINT : Mii::IDLE);
    them.gaze(row >= MOVES && row <= TOWELS ? 34 : 0, 0);
    them.act(row == MOVES && since > 80 ? Mii::answer(i - FIRST[MOVES]) : row == SHOUTS && since > 60 ? Mii::LAUGH : -1);
    if (down & KEY_B && !buying) { note(); storeSave(); snd::play(SFX_BACK); you.act(-1); them.act(-1); them.gaze(0, 0); dress(you, false); return true; }
    return false;
}

void Kiosk::dress(Mii& you, bool trying) const {
    auto worn = [&](int r) { const int i = trying && row == r ? item() : on[r]; return i < 0 ? -1 : i - FIRST[r]; };
    const bool hat = trying && row == HEAD ? false : worn(HATS) >= 0;
    const int odd = trying && (row == HEAD || row == HATS) ? 0 : save.locker.odd;
    you.wear(odd > 0 ? Mii::CAPS + wardrobe::HATS + odd - 1 : hat ? Mii::CAPS + hatOf(worn(HATS)) : worn(HEAD), worn(EYES), worn(SUITS), worn(ALONG), worn(TOWELS));
}

// One colour of your sand. What the chosen thing costs stands off the top; what is missing is drawn as an empty outline.
void Kiosk::glass(int c) const {
    const Cost& k = COST[item()];
    const bool asked = (k.a == c || k.b == c) && !have[item()];
    const float shake = asked && lacks(c) && no ? std::round(3 * std::sin(no * 1.5f) * no / 26) : 0, x = gx(c) + shake;
    const float GAUGE = DEEP / most, full = std::min(shown[c], most) * GAUGE, cost = std::min(cut[c], std::max(0.f, shown[c])) * GAUGE;
    const float up = 15 * this->up[c] + 1.6f * std::sin(t * .07f) * this->up[c];
    gfx::rect(x + 2, 36, 30, BASE - 32, 0x38281400);
    gfx::rect(x, 34, 30, BASE - 34, 0xC0503418);                                       // the inside, dark enough for yellow
    auto sand = [&](float top, float low, bool heap) {
        if (low - top < 1) return;
        for (int q = 0; q < 7; q++) { const float h = heap ? std::round(2.4f - .8f * std::fabs(q - 3.f)) + (q * 5 + c) % 2 : 0; gfx::pile(c, x + 1 + q * 4, std::round(std::min(low - 1, top - h)), std::round(low), 0); }
    };
    const float level = BASE - full;
    if (fall[c]) for (int q = 0; q < 16; q++) {                                            // down out of the air above, into the open top
        const float y = std::fmod(q * 13.7f + t * 6.f, 208) - 6;
        if (y < level - 3 && y < fall[c] * 6.f) gfx::rect(x + 11 + (q * 7 + t / 3) % 8, y, 2, 4, tone(c, q & 3));
    }
    sand(level + cost, BASE, cost < 1);
    if (cost >= 1) {
        sand(level - up, level + cost - up, true);
        if (up > 3) for (int g = 0; g < 5; g++) { const float f = std::fmod(t * .045f + g * .37f, 1.f); gfx::rect(x + 4 + (g * 11) % 22, level + cost - up + f * up, 2, 2, kInk[c]); }      // a few trickle back
        if (up > 3) gfx::rect(x + 1, level + cost - 1, 28, 1, 0x50FFFFFF);
    }
    if (const float top = std::max(44.f, BASE - miss[c] * GAUGE); top < level - 6) {                       // the room the rest would take
        const float a = .75f + .25f * std::sin(t * .12f);
        gfx::rect(x + 3, top, 24, level - 4 - top, fade(kInk[c], .22f));
        for (float y = top; y < level - 5; y += 7) for (int s = 0; s < 2; s++) gfx::rect(x + 2 + s * 24, y, 2, 4, fade(gfx::WHITE, a));
        for (int q = 0; q < 4; q++) gfx::rect(x + 2 + q * 7, top, 4, 2, fade(gfx::WHITE, a));
    }
    for (int y = 1; y < 4; y++) gfx::rect(x + 24, BASE - y * DEEP / 4, 6, 1, 0x90FFFFFF);          // quarters
    gfx::rect(x + 3, 38, 3, BASE - 44, 0x58FFFFFF); gfx::rect(x + 7, 38, 1, BASE - 44, 0x30FFFFFF);       // glass
    gfx::rect(x, 34, 1, BASE - 34, 0x90FFFFFF); gfx::rect(x + 29, 34, 1, BASE - 34, 0x60FFFFFF);
    gfx::rect(x - 2, 30, 34, 5, 0xFFF2FCFC); gfx::rect(x - 2, 34, 34, 2, 0xFFCECCB0);
    if (pale[c] > .02f) gfx::rect(x, 36, 30, BASE - 36, fade(0xC8D8C0, .28f * pale[c]));
    if (buying && buying < POUR && (k.a == c || k.b == c)) for (int q = 0; q < 14; q++) {          // out through the foot, and off to the lower screen
        const float y = BASE + 18 + std::fmod(q * 5.1f + t * 5.f, 34);
        gfx::rect(x + 11 + (q * 7 + t) % 8, y, 2, 4, tone(c, q & 3));
    }
}
// Something others see, in the air above the Miis: how long it has been there, and how long it has been leaving.
void Kiosk::shown_(int i, int in, int leave) const {
    if (in < 0) return;
    const float off = leave / 22.f, away = off * off;
    if (i >= FIRST[HATS]) return;
    if (i >= FIRST[LINES]) {                                                                // the ropes beside the tank: let down link by link, and pulled up again
        if (leave > 30) return;
        const Rect* b = &shop::BEAD[(i - FIRST[LINES]) * 4];
        for (int k = 0; k < 2; k++) for (int q = 0; q < 25; q++) {
            const float w = std::clamp((in - q * .8f) / 14, 0.f, 1.f), y = -10 + q * 9.f - (1 - w * (2 - w)) * 250 - away * 250;
            if (y > -12) put(b[q / 3 % shop::HUES[i - FIRST[LINES]]], (k ? 376.f : 252.f) + std::round((4 + 6 * std::exp(-in * .04f)) * std::sin(t * .03f + q * .16f + k * 2) * q / 25), y);
        }
    } else if (i >= FIRST[TOWELS]) {                                                         // the line runs, and brings the next towel along
        if (leave > 24) return;
        const Rect& r = shop::CLOTH[i - FIRST[TOWELS]];
        const float u = std::min(1.f, in / 20.f), run = 120 * (1 - u) * (1 - u) * (1 - u) - 190 * away, blow = 7 * std::exp(-in * .05f) * std::cos(in * .25f) + (leave ? 5 : 0);
        gfx::rect(232, 14, 168, 1, fade(0x6A5A42, 1 - off));
        for (int x = 0; x < 100; x += 2) {
            const float px_ = 292 + x + run;
            if (px_ > 400 || px_ < 196) continue;
            const float wave = 1.4f * std::sin(x * .13f + t * .05f) + 1.5f * std::sin(x * .0314f) + blow * std::sin(x * .05f + in * .12f) * .4f, y = 15 + std::round(wave * .5f), a = std::clamp((px_ - 196) / 30, 0.f, 1.f);
            gfx::rect(px_ + 2, y + 3, 2, 26, fade(0x281400, .25f * a));
            gfx::patch(art, r.x + x, r.y, 2, 26, px_, y, a);
            const float light = std::cos(x * .13f + t * .05f);
            gfx::rect(px_, y, 2, 26, light > 0 ? fade(0xFFFFFF, light * .16f * a) : fade(0x503010, -light * .2f * a));
            prize(i - FIRST[TOWELS], x, 100, px_, y, y + 26, t / 60.f, a);
        }
        for (int k = 0; k < 2; k++) if (const float x = 300 + k * 80 + run; x < 400 && x > 226) { gfx::rect(x, 11, 4, 9, 0xFF3A4BFF); gfx::rect(x, 15, 4, 1, 0xFFD8DAD2); }
        if (320 + run < 400 && 320 + run > 226) { gfx::rect(320 + run, 21, 44, 15, 0xE8F2FCFC); gfx::text(FONT_TEXT, "YOU", 342 + run, 23, gfx::INK, .5f); }
    } else if (i >= FIRST[SHOUTS]) grains(shop::NAME[i], 318, 14, (int[7]){3, 1, 4, 2, 3, 1, 3}[i - FIRST[SHOUTS]], in, leave);
}
void Kiosk::drawTop(int eye) const {
    char s[16];
    const int i = item();
    if (hung > .01f) {
        constexpr float X = 254, H = sand::VISIBLE;
        const float y = std::round(8 - 236 * (1 - hung));
        gfx::near(0);
        gfx::rect(X + 6, y + 6, sand::W + 2, H + 4, 0x50281400);
        for (int k = 0; k < 2; k++) gfx::rect(X + 14 + k * (sand::W - 30), 0, 2, std::max(0.f, y), 0xFF8C7450);
        window.draw(air, X, y, 0, eye, false);
        Shaft::close();
        for (int k = 0; k < 2; k++) {
            const float x = k ? X + sand::W : X - 6;
            gfx::rect(x, y - 5, 6, H + 10, 0xFFF2FCFC); gfx::rect(x + (k ? 5 : 0), y - 5, 1, H + 10, 0xFFCECCB0); gfx::rect(k ? x : x + 5, y, 1, H, 0xFF8C7450);
            for (int r = 0; r < 4; r++) gfx::rect(x + 2, y + 10 + r * 62, 2, 2, 0xFF3A3AE0);
        }
        gfx::rect(X, y - 5, sand::W, 5, 0xFFF2FCFC); gfx::rect(X, y - 1, sand::W, 1, 0xFF8C7450); gfx::rect(X, y + H, sand::W, 5, 0xFFF2FCFC); gfx::rect(X, y + H + 4, sand::W, 1, 0xFFCECCB0);
    }
    gfx::near(2);
    if (gone >= 0) shown_(gone, seen + goneFor, goneFor);
    shown_(i, gone >= 0 && gone >= FIRST[SHOUTS] && gone < FIRST[LINES] ? since - 8 : since, 0);
    // the glasses in their rack
    gfx::near(4);
    gfx::rect(8, BASE + 2, 181, 36, 0x48281400);
    for (int c = 1; c < 5; c++) glass(c);
    gfx::rect(6, BASE, 181, 34, 0xFFF2FCFC); gfx::rect(6, BASE + 31, 181, 3, 0xFFCECCB0); gfx::rect(6, BASE, 181, 1, 0xFFFFFFFF);
    for (int c = 1; c < 5; c++) {
        const Cost& k = COST[i];
        const bool asked = (k.a == c || k.b == c) && !have[i];
        gfx::sprite(SPR_CELL_1 + c - 1, gx(c) + 9, BASE + 3);
        commas(s, sizeof s, (int)shown[c]);
        gfx::text(FONT_TEXT, s, gx(c) + 15, BASE + 17, asked && lacks(c) ? 0xFF2030C8 : gfx::INK, .5f, shown[c] < 10000 || shown[c] >= 100000 ? .92f : .84f);
    }
    if (buying && buying < POUR) for (int c = 1; c < 5; c++) if (COST[i].a == c || COST[i].b == c) for (int q = 0; q < 9; q++)
        gfx::rect(gx(c) + 11 + (q * 7 + t) % 8, BASE + 34 + std::fmod(q * 3.7f + t * 4.f, 12), 2, 3, tone(c, q & 3));
    // its name
    const float w = gfx::width(FONT_NUMBER, shop::NAME[named]) + 20, mid = 318 - 26 * guest_, y = 214 + std::round(plate);
    gfx::rect(mid - w / 2 + 2, y + 2, w, 21, 0x58281400);
    gfx::rect(mid - w / 2, y, w, 21, 0xFFF2FCFC); gfx::rect(mid - w / 2, y + 19, w, 2, 0xFFCECCB0);
    gfx::text(FONT_NUMBER, shop::NAME[named], mid, y + 3, gfx::INK, .5f);
    gfx::near(0);
}

bool Kiosk::init() {
    if (!gfx::load(art, "romfs:/kiosk.t3x")) return false;
    C3D_TexSetFilter(&art.tex, GPU_NEAREST, GPU_NEAREST);
    return true;
}
void Kiosk::locker(int i, float x, float y, bool chosen) const {
    if (x > 320 || x < -30 || y > 218 || y < -72) return;
    const Cost& k = COST[i];
    const bool mine = have[i];
    const int kind = (int)(std::upper_bound(FIRST, FIRST + ROWS + 1, i) - FIRST) - 1, n = i - FIRST[kind];
    put(mine ? shop::OPEN : shop::SHUT, x, y);
    if (!mine && lamp[i] > .02f) {                                                          // a lamp comes on in the one you look at
        gfx::rect(x + 6, y + 6, 46, 44, fade(0xC8B878, .34f * lamp[i]));
        gfx::pane(x + 22, y + 6, x + 36, y + 6, y + 50, y + 50, fade(0xF0FFFF, .20f * lamp[i]), fade(0xF0FFFF, 0));
        gfx::rect(x + 25, y + 6, 8, 2, fade(0xE8FFFF, lamp[i]));
    }
    // it hangs from a hook: its foot trails when the row slides, and it comes to rest again
    const Rect& r = shop::ITEM[i];
    const float still = kind == LINES ? .35f : 1, lean = (swing[kind] * (1 + .16f * (n % 3)) + (chosen ? 1.5f * std::sin(t * .055f) * std::exp(-since * .004f) + 6 * hop * std::sin(hop * 11) : 0)) * still;
    const bool acts = chosen && kind == MOVES, flip = acts && since / 18 % 2 && i != FIRST[MOVES] + Mii::BOW;
    const float step = acts ? std::fabs(std::sin(since * (float)M_PI / 18)) * 2 : 0;
    const float ix = x + 29 - r.w / 2, iy = y + 28 - r.h / 2 - std::round(step);
    for (int pass = 0; pass < 2; pass++) {
        const float ox = pass ? 0 : 3, oy = pass ? 0 : 3 + std::round(step), a = pass ? 1 : mine ? .30f : .42f;
        if (std::fabs(lean) < .5f) { gfx::patch(art, r.x, r.y, r.w, r.h, ix + ox, iy + oy, a, flip, !pass); continue; }
        for (int s = 0; s < r.h; s += 3) { const int h = std::min(3, r.h - s); gfx::patch(art, r.x, r.y + s, r.w, h, ix + ox + std::round(lean * (s + 3) / r.h), iy + oy + s, a, flip, !pass); }      // whole rows of pixels, never turned
    }
    gfx::rect(x + 28, y + 6, 2, std::max(1.f, iy - y - 4), 0xFFCECCB0);
    // what you pay fills it, and runs out at the bottom once the door is open
    if (chosen && buying) {
        const float f = buying < OPENS ? std::clamp((buying - 18) / 56.f, 0.f, 1.f) : std::clamp(1 - (buying - OPENS) / 40.f, 0.f, 1.f), h = 44 * f;
        for (int q = 0; q < 23 && f > 0; q++) {
            const float up = std::round(std::min(44.f, h + (f < 1 ? 5 * (1 - std::fabs(q - 11.f) / 11) : 0)));
            for (int e = 0; e < up; e += 2) gfx::rect(x + 6 + q * 2, y + 50 - std::min(up, e + 2.f), 2, std::min(2.f, up - e), tone(k.b && (q / 4 + e / 6) % 2 ? k.b : k.a, (int)(((u32)(q * 73856093) ^ (u32)(e * 19349663)) * 2654435761u >> 27)));
        }
    } else if (mine && k.much) for (int q = 0; q < 9; q++) {                                 // a few grains of it stay behind for good
        const int w = (i * 7 + q * 5) % 13, left = (i + q) % 3;
        gfx::rect(left ? x + 7 + w : x + 50 - w, y + 48 - (w < 4 ? 2 * (q % 2) : 0), 2, 2, tone(k.b && q & 1 ? k.b : k.a, q));
    }
    if (chosen && buying > OPENS && buying < OPENS + 42) for (int q = 0; q < 16; q++) { const float a = std::fmod(t * .9f + q * 5.3f, 26); gfx::rect(x + 5 + (q * 13) % 46, y + 50 + a * a * .09f, 2, 2, kInk[k.b && q & 1 ? k.b : k.a]); }
    // the door
    if (!mine) for (int g = 0; g < 3; g++) gfx::line(x + 10 + g * 5, y + 27, x + 25 + g * 5, y + 7, g == 1 ? 1.f : 2.f, 0x30FFFFFF);
    else if (const float d = door[i]; d >= 1) put(shop::LEAF, x - 2, y + 1);
    else {                                                                                    // swings out on its left edge: narrower, and taller where it comes towards you
        const float a = d * d * (3 - 2 * d) * 1.45f, w = std::max(7.f, 54 * std::cos(a)), grow = 9 * std::sin(a), x0 = x + 1 - 2 * d, x1 = x0 + w;
        const float g0 = x0 + w * .1f, g1 = x1 - w * .1f;
        auto top = [&](float x) { return y + 1 - grow * (x - x0) / w; };
        auto foot = [&](float x) { return y + 69 + grow * (x - x0) / w; };
        auto at = [&](float x, float v) { return top(x) + (foot(x) - top(x)) * v; };      // so far down the door, just there
        auto part = [&](float a, float b, float v0, float v1, u32 c0, u32 c1) { gfx::pane(a, at(a, v0), b, at(b, v0), at(a, v1), at(b, v1), c0, c1); };
        part(x0, x1, 0, .073f, 0xFFB09A50, 0xFFA89248); part(x0, x1, .72f, 1, 0xFFA08A40, 0xFF98823A);
        part(x0, g0, .073f, .72f, 0xFFA89248, 0xFFA08A40); part(g1, x1, .073f, .72f, 0xFFA89248, 0xFFA08A40);
        part(g0, g1, .073f, .72f, fade(0xF0E8C0, .10f + .30f * d), fade(0xE0D098, .06f + .20f * d));      // glass: the sand is seen behind it
        part(g0 + (g1 - g0) * .3f, g0 + (g1 - g0) * .5f, .073f, .72f, fade(0xFFFFFF, .3f), fade(0xFFFFFF, .08f));
        gfx::rect(x1 - 1, y + 1 - grow, 1.5f, 68 + 2 * grow, 0xFFE8DCA8);
    }
    if (!mine) {
        if (!k.a) { gfx::rect(x + 5, y + 53, 48, 13, 0xFF8E762C); put(shop::BADGE, x + 29 - shop::BADGE.w / 2, y + 51); }
        // how far your sand reaches: a sight glass in the door for each colour it costs
        for (int s = 0; s < (k.b ? 2 : 1) && k.a; s++) {
            const int c = s ? k.b : k.a;
            const float w = k.b ? 21 : 44, gx_ = x + 7 + s * 23, u = std::min(1.f, shown[c] / k.much);
            gfx::rect(gx_, y + 54, w, 9, 0xFF3A2208);
            for (int q = 0; q < (int)(w * u / 2); q++) { gfx::rect(gx_ + q * 2, y + 55, 2, 4, tone(c, q * q + q / 3)); gfx::rect(gx_ + q * 2, y + 59, 2, 3, tone(c, q * q * 3 + q / 2 + 1)); }
            gfx::rect(gx_, y + 54, w, 1, 0x80FFFFFF);
            static const char* const sign[5] = {"", "0000000000111110000000000", "0111010001100011000101110", "1000101010001000101010001", "0000001110011100111000000"};      // the mark on that colour's blocks
            for (int m = 0; m < 25; m++) if (sign[c][m] == '1') gfx::rect(gx_ + 2 + m % 5, y + 56 + m / 5, 1, 1, gfx::WHITE);
            if (u >= 1 && !buying && chosen) { const float g = std::fmod(t * .6f + x, 90); if (g < w - 3) gfx::rect(gx_ + g, y + 55, 3, 7, 0x90FFFFFF); }          // enough: it glints
        }
    } else {
        if (tick[i] > .05f) {
            const float tall = std::round(12 * tick[i]);              // the plate comes up out of its slot
            gfx::rect(x + 21, y + 66 - tall, 17, tall, 0xFFF2FCFC); gfx::rect(x + 21, y + 64, 17, 2, 0xFFCECCB0);
            if (tick[i] > .8f) {gfx::line(x + 25, y + 59, x + 28, y + 62, 2.4f, 0xFF30963A); gfx::line(x + 28, y + 62, x + 34, y + 56, 2.4f, 0xFF30963A);}
        }
        for (int q = 0; q < 4; q++) if (key[q] == i) { const float g = chosen ? 1 + .6f * hop : 1; gfx::sprite(SPR_SMALL_X + q, x + (q < 2 ? 40 : 37) - 6 * (g - 1), y + 52 - 6 * (g - 1), g); }
    }
}
void Kiosk::drawBottom() const {
    gfx::rect(0, 0, 320, 240, 0xFF4E3A12);
    const int i = item();
    const float mx = std::round(LEFT + col[row] * CELLW - slide[row]), my = std::round(TOP + place(row) * ROWH - rise);
    auto each = [&](auto&& f) { for (int r = 0; r < ROWS; r++) for (int k = FIRST[r]; k < FIRST[r + 1]; k++) if (k != i) f(k, std::round(LEFT + (k - FIRST[r]) * CELLW - slide[r]), std::round(TOP + place(r) * ROWH - rise)); };
    gfx::from(LEFT - 3);
    each([&](int k, float x, float y) { locker(k, x, y, false); });
    locker(i, mx, my, true);
    gfx::from(LEFT - 4);
    {   // the frame glides from one to the next
        const float x = std::round(frameX), y = std::round(frameY);
        const float o = std::round(1 + 1.2f * std::sin(t * .1f));
        for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) {
            const float cx = a ? x + 58 + o : x - o, cy = b ? y + 70 + o : y - o;
            for (int p = 0; p < 2; p++) { const float g = p ? 0 : 1; const u32 c = p ? 0xFF1FC6FF : gfx::INK; gfx::rect((a ? cx - 13 : cx) - g, (b ? cy - 3 : cy) - g, 13 + 2 * g, 3 + 2 * g, c); gfx::rect((a ? cx - 3 : cx) - g, (b ? cy - 13 : cy) - g, 3 + 2 * g, 13 + 2 * g, c); }
        }
    }
    gfx::from(0);
    // the end wall: one picture for each kind
    gfx::rect(0, 0, LEFT - 3, 240, 0xFF6A5016); gfx::rect(LEFT - 3, 0, 1, 240, 0xFF2A1C06);
    for (int r = 0; r < ROWS; r++) {
        const float y = std::round(TOP - 1 + place(r) * ROWH - rise);
        if (y > 216 || y < -ROWH) continue;
        const float l = lit[r];
        gfx::rect(1, y + 2, LEFT - 5, ROWH - 4, 0xFF7C6424); gfx::rect(1, y + 2, LEFT - 5, ROWH - 4, fade(0xC8BE78, l));
        const Rect& p = shop::ITEM[ICON[r]];
        gfx::patch(art, p.x, p.y, p.w, p.h, 19 - p.w / 2, y + 27 - p.h / 2, .75f + .25f * l);
        if (l > .03f) { const float h = (ROWH - 4) * l; gfx::rect(LEFT - 7, y + ROWH / 2 - h / 2, 3, h, 0xFF1FC6FF); gfx::tri(LEFT - 4, y + 36 - 6 * l, LEFT - 4, y + 36 + 6 * l, LEFT - 4 + 5 * l, y + 36, 0xFF1FC6FF); }
        int got = 0; const int all = FIRST[r + 1] - FIRST[r];
        for (int k = 0; k < all; k++) got += have[FIRST[r] + k];
        for (int k = 0; k < all; k++) gfx::rect(19 - std::min(all, 8) * 2 + k % 8 * 4, y + (all > 8 ? 53 + k / 8 * 7 : 55), 3, all > 8 ? 5 : 6, k < got ? (l > .5f ? gfx::INK : gfx::WHITE) : (l > .5f ? 0x50342606 : 0x40FFFFFF));       // one each: how many are yours
    }
    // the stream from above
    if (buying > 6 && buying < POUR + 6) {
        const Cost& k = COST[i];
        for (int q = 0; q < 34; q++) {
            const float v = std::fmod(q / 34.f + t * .045f, 1.f), y = v * (my + 40);
            if (buying < 24 && v > (buying - 6) / 18.f) continue;
            if (buying > POUR - 10 && v < (buying - POUR + 10) / 16.f) continue;
            const int c = k.b && q & 1 ? k.b : k.a;
            const float x0 = gx(c) + 15 - 40, x1 = mx + 29, x = x1 + (x0 - x1) * (1 - v) * (1 - v);
            gfx::rect(x - 4 + (q * 7 + t) % 9, y, 2, 5, tone(c, q & 3));
        }
    }
    const Cost& k = COST[i];
    bar(have[i] ? row == MOVES ? "\3\4\5\6" : on[row] == i ? row == LINES || row == VIEWS ? "" : "\1OFF" : "\1ON" : !k.a ? "" : canPay() || buying ? "\1" : "", "\2BACK");
    float x = have[i] ? row == MOVES ? 100 : 0 : 34;
    char s[16];
    if (have[i]) { if (row == MOVES) gfx::label(FONT_NUMBER, "SET", 116, 222, gfx::WHITE, 0, .93f); }
    else if (!k.a) {
        char how[48], what[40]; club::fill(what, sizeof what, club::howTo(i), club::askedOf(i)); std::snprintf(how, sizeof how, "%s", what);
        for (int b = club::TENTANKS; b < club::BADGES; b++) if (int at, of; club::prizeOf(b) == i) { club::toward(b, known(), 0, at, of); if (of) std::snprintf(how, sizeof how, "%s: %d OF %d", what, at, of); }
        gfx::label(FONT_NUMBER, how, 14, 222, gfx::WHITE, 0, std::min(.93f, 204 / gfx::width(FONT_NUMBER, how)));
    }
    else for (int q = 0; q < (k.b ? 2 : 1); q++) {
        const int c = q ? k.b : k.a;
        const bool less = lacks(c) && !buying;
        gfx::sprite(SPR_CELL_1 + c - 1, x, 223);
        commas(s, sizeof s, less ? lacks(c) : k.much);
        x += 16; x += gfx::label(FONT_NUMBER, s, x, 222, less ? 0xFFB8C0FF : gfx::WHITE, 0, .93f) + 4;
        if (less && (q || !k.b || !lacks(k.b))) x += gfx::label(FONT_NUMBER, "SHORT", x, 222, 0xFFB8C0FF, 0, .75f);
        x += 8;
    }
}
// The cloth is 100 wide. A narrower towel leaves out its middle, a wider one has more of it, so both ends stay whole.
void Kiosk::towel(int which, int x, int top, int wide, int rows, float px, float py) const {
    const Rect& r = shop::CLOTH[which];
    const int from = x < 48 ? x : x >= wide - 48 ? 100 - wide + x : 48 + x % 4;
    gfx::patch(art, r.x + std::clamp(from, 0, 98), r.y + top, 2, rows, px, py, 1);
}
void Kiosk::prize(int which, float x, float wide, float px, float top, float low, float t, float a) {
    if (which != 16 && which != 7) return;
    const float d = x - (std::fmod(t * 34, wide + 90) - 40);
    if (which == 7) { if (std::fabs(d) < 9) gfx::rect(px, top, 2, low - top, fade(0xFFFFFF, a * (.75f - std::fabs(d) * .07f))); return; }      // a gleam, as over a winner's cup
    const float up = std::exp(-d * d / (d > 0 ? 46.f : 190.f));                                 // the seventh wave: steep in front, long behind
    if (up < .10f) return;
    const float y = std::round(low - 2 - up * (low - top - 5));
    gfx::rect(px, y, 2, low - 1 - y, fade(0xC88C2C, a * .95f)); gfx::rect(px, y + 3, 2, 2, fade(0xE8BC58, a));
    gfx::rect(px, y, 2, up > .55f ? 3 : 2, fade(0xFCFCF2, a));
    if (d > 2 && d < 9) gfx::rect(px, y - 3 - std::fmod(x * 3 + t * 9, 5), 2, 2, fade(0xFCFCF2, a * .9f));      // spray off the crest
}
const char* Kiosk::called(int thing) { return shop::NAME[thing]; }
