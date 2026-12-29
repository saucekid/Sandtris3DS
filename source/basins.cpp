#include "basins.h"
#include "audio.h"
#include "puzzle.h"
#include "save.h"
#include "selftest.h"
#include "shelf.h"
#include "tank.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using sand::SHELF;
using sand::kShelf;

namespace solved {
namespace {
constexpr const char *PATH = "sdmc:/sandtris/puzzles.bin", *TEMP = "sdmc:/sandtris/puzzles.new";
constexpr u32 MAGIC = 0x325A5550;                 // "PUZ2"
std::vector<u32> all; bool read_ = false, unsaved = false; int many = -1;      // many: solved so far, as last counted; -1: count them again
LightLock lock;
u32 name(int i) { u32 h = 2166136261u; for (const char* s = kShelf[i]; *s; s++) h = (h ^ (u8)*s) * 16777619u; return h; }
void read() {
    if (read_) return;
    read_ = true;
    LightLock_Init(&lock);
    if (FILE* f = std::fopen(PATH, "rb")) {
        u32 h[2];
        if (std::fread(h, 4, 2, f) == 2 && h[0] == MAGIC && h[1] < 100000) { all.resize(h[1]); all.resize(std::fread(all.data(), 4, h[1], f)); }
        std::fclose(f);
    }
}
}
bool has(int i) { read(); if (i < test::value("rinsed", 0)) return true; return std::find(all.begin(), all.end(), name(i)) != all.end(); }
int count() { if (many < 0) { many = 0; for (int i = 0; i < SHELF; i++) many += has(i); } return many; }
bool add(int i) {
    if (has(i)) return false;
    LightLock_Lock(&lock); all.push_back(name(i)); many = -1; unsaved = true; LightLock_Unlock(&lock);
    storeSave();
    return true;
}
void forget() { read(); LightLock_Lock(&lock); all.clear(); many = -1; unsaved = true; LightLock_Unlock(&lock); }
void store() {
    if (!read_) return;
    LightLock_Lock(&lock); const bool any = unsaved; const std::vector<u32> now = any ? all : std::vector<u32>(); unsaved = false; LightLock_Unlock(&lock);
    if (!any) return;
    if (FILE* f = std::fopen(TEMP, "wb")) {       // beside the old one, as with the save itself
        const u32 h[2] = {MAGIC, (u32)now.size()};
        const bool ok = std::fwrite(h, 4, 2, f) == 2 && std::fwrite(now.data(), 4, now.size(), f) == now.size();
        if (std::fclose(f) == 0 && ok) { std::remove(PATH); std::rename(TEMP, PATH); }
    }
}
}

namespace {
constexpr float HEAD = 35, PITCH = 78, ROW = 62, X0 = 9, BW = 68, BH = 46, LOW = 217;      // LOW: where the water with the buttons begins
constexpr int DRAINS = 34, FILLS = 78, RUNS = 112;      // when the sand is gone, the water up, and through the pipe
constexpr u32 CREAM = 0xFFF6FAF4, SHADE = 0xFFD6DACC, EDGE = 0xFF9C9678, STEEL = 0xFFB6BAAA, DARK = 0xFF302408, RED = 0xFF363ADE;
float x(int i) { return X0 + i % Basins::COLS * PITCH; }
float ease(float u) { u = std::clamp(u, 0.f, 1.f); return u * u * (3 - 2 * u); }
}

bool Basins::init(const gfx::Picture* w) {
    wall = w;
    for (int& i : in) i = -1;
    return pic.init(512, 128, GW * SIDE, GH * (SLOTS / SIDE));
}
float Basins::y(int i) const { return HEAD + i / COLS * ROW - roll; }
void Basins::aim(bool now) {
    const float most = std::max(0.f, HEAD + ((SHELF + COLS - 1) / COLS) * ROW - LOW), to = std::clamp(pick / COLS * ROW - ROW * .9f, 0.f, most);
    roll = now ? to : roll + (to - roll) * .2f;
    if (std::fabs(to - roll) < .4f) roll = to;
}
void Basins::open(int p, bool anew) {
    pick = std::clamp(p, 0, SHELF - 1); at = -1;
    aim(true);
    if (anew) for (int& i : in) i = -1;           // (otherwise they are still there from before)
    move(anew);
    frame = {x(pick), y(pick), BW, BH};
    if (anew) turned = solved::count(), said[0] = 0;
}
// Its heap, one pixel a grain, come to rest: the same slopes as in the big tank.
void Basins::bring(int i) {
    const int s = i % SLOTS;
    if (in[s] == i) return;
    in[s] = i;
    std::memset(cell[s], 0, sizeof cell[s]);
    sand::Puzzle p;
    if ((!solved::has(i) || i == at) && p.read(kShelf[i])) {
        for (int r = 0; r < GH; r++) for (int c = 0; c < GW; c++) if (const u8 k = p.cell[r / 6][c / 6]) cell[s][r][c] = (u8)(k | "\1\1\2\1\2\2\1\2\1\2\2\1\3\2\1\0"[rng.below(16)] << 3);
        for (int k = 0; k < 80 && settle(s); k++) {}
    }
    show(s);
}
bool Basins::settle(int s) {
    bool any = false;
    auto& g = cell[s];
    for (int r = GH - 2; r >= 0; r--) {
        const bool right = rng.below(2);
        for (int e = 0; e < GW; e++) {
            const int c = right ? e : GW - 1 - e;
            if (!g[r][c]) continue;
            int to = 0;
            if (g[r + 1][c]) {
                const int d = rng.below(2) ? 1 : -1;
                auto free = [&](int k) { return c + k >= 0 && c + k < GW && !g[r][c + k] && !g[r + 1][c + k]; };
                if (free(d)) to = d; else if (free(-d)) to = -d; else continue;
            }
            g[r + 1][c + to] = g[r][c]; g[r][c] = 0; any = true;
        }
    }
    return any;
}
void Basins::show(int s) {
    const int x0 = s % SIDE * GW, y0 = s / SIDE * GH;
    for (int r = 0; r < GH; r++) for (int c = 0; c < GW; c++) { const u8 v = cell[s][r][c]; pic.data()[gfx::swizX[x0 + c] + gfx::swizY[1][y0 + r]] = !v ? 0 : r && !cell[s][r - 1][c] ? kCrust[v] : kGrain[v]; }
    pic.flush();
}
void Basins::move(bool all) {
    clock++;
    if (cheer) cheer--;
    spin += at >= 0 && t > DRAINS ? .30f : solved::count() ? .015f : 0;
    if (const float to = solved::count() - (at >= 0 && t < FILLS); turned != to) {      // the water has come: the drum rolls on
        turned = turned < to ? std::min(to, turned + .035f) : to;
        if (turned == to) snd::play(SFX_LATCH, .5f, 1.3f);
    }
    aim(false);
    const int first = std::max(0, (int)((roll - HEAD) / ROW)) * COLS;
    for (int i = first; i < std::min(SHELF, first + SLOTS); i++) if (y(i) < 280 && y(i) > -ROW - 40 && in[i % SLOTS] != i) { bring(i); if (!all) break; }      // one a frame: it takes a while
    frame.go(x(pick), y(pick), BW, BH);
    if (at < 0) return;
    t++;
    const int s = at % SLOTS;
    if (t <= DRAINS && in[s] == at) {
        if (t == 1) snd::play(SFX_GULP, .7f);
        if (t > DRAINS - 4) std::memset(cell[s], 0, sizeof cell[s]);
        else for (int k = 0; k < 2; k++) { for (u8& v : cell[s][GH - 1]) if (rng.below(100) < 88) v = 0; settle(s); }
        show(s);
    }
    if (t == DRAINS) snd::play(SFX_SLURP, .5f, 1.2f);
    if (t == FILLS) snd::play(SFX_DRIP, .8f);
    if (t == RUNS) hurry();
}
void Basins::rinse(int i) {
    at = i; t = 0; pick = i;
    in[i % SLOTS] = -1;                           // it is full of sand once more, for a moment
    aim(true); bring(i);
    frame = {x(i), y(i), BW, BH};
}
void Basins::hurry() {                            // on to the next that is still full
    if (at < 0) return;
    const int was = at;
    at = -1; in[was % SLOTS] = -1; bring(was);
    if (solved::count() == SHELF) { cheer = 200; snd::play(SFX_WIN); return; }
    for (int k = 1; k <= SHELF; k++) if (!solved::has((was + k) % SHELF)) { pick = (was + k) % SHELF; break; }
    snd::play(SFX_STEP, 1, 1.2f);
}
int Basins::update(u32 down) {
    if (at >= 0 && t > 6 && down & (KEY_A | KEY_START | KEY_TOUCH | KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)) { hurry(); down = 0; }
    move();
    if (down & KEY_B) { snd::play(SFX_BACK); return BACK; }
    if (at >= 0) return NONE;
    const int was = pick;
    if (down & KEY_LEFT && pick) pick--;
    if (down & KEY_RIGHT && pick < SHELF - 1) pick++;
    if (down & KEY_UP && pick >= COLS) pick -= COLS;
    if (down & KEY_DOWN && pick / COLS < (SHELF - 1) / COLS) pick = std::min(SHELF - 1, pick + COLS);
    bool yes = down & (KEY_A | KEY_START);
    if (touchPosition p; down & KEY_TOUCH && test::touch(p)) {
        if (p.py >= LOW) { if (p.px < 160) yes = true; else { snd::play(SFX_BACK); return BACK; } }
        else for (int i = 0; i < SHELF; i++) if (p.px >= x(i) - 4 && p.px < x(i) + BW + 4 && p.py >= std::max(HEAD, y(i) - 3) && p.py < y(i) + ROW - 3) { yes = i == pick; pick = i; }
    }
    if (pick != was) snd::play(SFX_STEP, 1, 1.25f - .04f * (pick % COLS));
    if (yes) { snd::play(SFX_YES); return pick; }
    return NONE;
}
float Basins::water(int i) const { return i == at ? ease((t - DRAINS) / (float)(FILLS - DRAINS)) : solved::has(i) ? 1 : 0; }
float Basins::flow(int i) const { return i == at ? std::clamp((t - FILLS) / (float)(RUNS - FILLS), 0.f, 1.f) : solved::has(i) ? 1 : 0; }

void Basins::basin(int i) const {
    const float X = x(i), Y = std::round(y(i)), gx = X + 4, gy = Y + 4, w = water(i);
    gfx::rect(X + 2, Y + 3, BW, BH, 0x50281400);
    gfx::rect(X + 1, Y, BW - 2, BH, CREAM); gfx::rect(X, Y + 1, BW, BH - 2, CREAM);
    gfx::rect(X + BW - 1, Y + 1, 1, BH - 2, SHADE); gfx::rect(X + 1, Y + BH - 2, BW - 2, 2, SHADE);
    gfx::rect(gx - 1, gy - 1, GW + 2, GH + 1, EDGE);
    gfx::rect(gx, gy, GW, GH, 0xFF3E2C08);
    for (int k = 1; k < 5; k++) gfx::rect(gx + k * 12, gy, 1, GH, 0x40785C20);
    for (int k = 1; k < 3; k++) gfx::rect(gx, gy + k * 12, GW, 1, 0x40785C20);
    if (in[i % SLOTS] == i && w < 1) gfx::canvas(pic, i % SLOTS % SIDE * GW, i % SLOTS / SIDE * GH, GW, GH, gx, gy);
    if (w > 0) {                                                                // clear, and the light goes right through it
        const float wave = cheer ? std::max(0.f, std::sin(std::clamp((200 - cheer - i % 12 * 7) / 26.f, 0.f, 3.f) * 3.1416f)) * 4 : 0;
        const float h = std::round(w * (GH - 5) - 4 + 4 * w + wave * w), top = gy + GH - h;
        gfx::pane(gx, top, gx + GW, top, gy + GH, gy + GH, 0xFFE4D878, 0xFFC0962C);
        for (int k = 1; k < 5; k++) gfx::rect(gx + k * 12, top, 1, h, 0x38FFFFFF);
        for (int k = 1; k < 3; k++) if (gy + k * 12 > top) gfx::rect(gx, gy + k * 12, GW, 1, 0x38FFFFFF);
        for (int k = 0; k < GW; k += 4) gfx::rect(gx + k, top - 1 + std::round(.9f * std::sin(k * .16f + clock * .06f + i)), 4, 2, 0xFFFFFFFF);
        for (int k = 0; k < 2; k++) { const float a = std::fmod(clock * .10f + k * 31 + i * 17, GW + 14.f) - 14, l = std::max(0.f, a), r = std::min<float>(GW, a + 12 - k * 4); if (r > l && h > 14) gfx::rect(gx + l, top + 7 + k * 8, r - l, 1, 0x80FFFFFF); }
    }
    gfx::rect(gx + 2, gy + 2, 1, GH * .7f, 0x38FFFFFF); gfx::rect(gx + 5, gy + 2, 1, GH * .5f, 0x20FFFFFF);
    for (int k = 0; k < 10; k++) gfx::rect(gx + k * 6, gy + GH + 1, 5, 3, k % 9 ? STEEL : RED);                  // its grate
    // the hatch: shut and red while it is clogged, open once it is not
    const float o = w > .5f ? 1 : 0;
    gfx::rect(X + BW / 2 - 9, Y - 1, 18, 4, DARK); gfx::rect(X + BW / 2 - 9, Y - 1, 18 - 12 * o, 3, o ? 0xFFD8B43C : RED);
    char s[12];
    std::snprintf(s, sizeof s, "%d", i + 1);
    const float pw = std::max(22.f, gfx::width(FONT_TEXT, s) + 10), px = std::round(X + (BW - pw) / 2);
    gfx::rect(px + 1, Y + BH, pw, 14, 0x50281400);
    gfx::rect(px, Y + BH - 1, pw, 14, w > .5f ? 0xFFD8B43C : CREAM); gfx::rect(px, Y + BH + 11, pw, 2, w > .5f ? 0xFFA07C1C : SHADE);
    gfx::text(FONT_TEXT, s, std::round(px + (pw - gfx::width(FONT_TEXT, s)) / 2), Y + BH - 1, gfx::INK);
}

// Above the tanks, over the ledge they pass under: the pipe all their water leaves by. What the chosen one asks for hangs on it, and at its end
// is a meter like the one under every sink. Its drums roll over when the water of another tank comes through, and a wheel turns while it runs.
void Basins::top() const {
    gfx::patch(*wall, 0, 0, 320, 28, 0, 0, 1);
    gfx::rect(0, 28, 320, 1, gfx::WHITE); gfx::rect(0, 29, 320, 2, CREAM); gfx::rect(0, 31, 320, 1, SHADE); gfx::rect(0, 32, 320, 1, EDGE); gfx::rect(0, 33, 320, 3, 0x48281400);
    // the sign: up behind the pipe with one, and down with the next
    const float w = gfx::width(FONT_TEXT, said) + 18, y0 = 11 + std::round(hang);
    for (float a : {8 + 9.f, 8 + w - 11}) gfx::rect(a, 6, 2, std::max(0.f, y0 - 5), 0xFF6E5A34);
    gfx::rect(10, y0 + 2, w, 16, 0x50281400);
    gfx::rect(9, y0, w - 2, 16, CREAM); gfx::rect(8, y0 + 1, w, 14, CREAM); gfx::rect(9, y0 + 14, w - 2, 2, SHADE);
    for (float a : {11.f, 8 + w - 5}) gfx::rect(a, y0 + 7, 2, 2, EDGE);
    gfx::text(FONT_TEXT, said, 17, y0 + 1, gfx::INK);
    // the pipe
    gfx::rect(0, 7, 320, 3, 0x38281400);
    gfx::rect(0, 0, 320, 7, CREAM); gfx::rect(0, 1, 320, 1, gfx::WHITE); gfx::rect(0, 4, 320, 2, SHADE); gfx::rect(0, 6, 320, 1, EDGE);
    auto collar = [](float a) { gfx::rect(a, 0, 6, 9, RED); gfx::rect(a, 1, 6, 1, 0xFF8088F8); gfx::rect(a, 7, 6, 2, 0xFF20208C); };
    collar(0);

    constexpr int DRUMS = SHELF > 99 ? 3 : 2, DW = 12, WY = 4, WH = 18;
    char all[12], one[2] = {};
    std::snprintf(all, sizeof all, "/%d", SHELF);
    const float tw = gfx::width(FONT_TEXT, all), W0 = 25 + DRUMS * DW + 4 + tw + 6, X = std::round(308 - W0), wx = X + 24;
    collar(X - 5); collar(307);
    gfx::rect(X + 2, 2, W0, 25, 0x50281400);
    gfx::rect(X + 1, 0, W0 - 2, 26, CREAM); gfx::rect(X, 1, W0, 24, CREAM); gfx::rect(X + 1, 1, W0 - 2, 1, gfx::WHITE); gfx::rect(X + 1, 23, W0 - 2, 3, SHADE);
    const float cx = X + 13, cy = 13;                                       // the wheel
    for (int r = -8; r < 8; r++) { const float q = std::round(std::sqrt(64.f - (r + .5f) * (r + .5f))); gfx::rect(cx - q, cy + r, 2 * q, 1, 0xFF402A06); }
    for (int k = 0; k < 3; k++) {
        const float q = spin + k * 2.0944f, c = std::cos(q) , n = std::sin(q);
        gfx::tri(cx + c * 7, cy + n * 7, cx - c - n * 3, cy - n + c * 3, cx - c + n * 3, cy - n - c * 3, turned >= 1 ? 0xFFD8B43C : 0xFF8C7450);
    }
    gfx::rect(cx - 1, cy - 1, 2, 2, gfx::WHITE);
    gfx::rect(wx - 1, WY - 1, DRUMS * DW + 1, WH + 2, EDGE);
    const float now = gfx::shaken() ? std::round(turned) : turned;           // (nothing rolls while the wall itself goes by)
    const int whole = (int)now; const float f = ease(now - whole);
    if (f > 0) gfx::band(WY, WY + WH);
    for (int k = 0, p = 1; k < DRUMS; k++, p *= 10) {
        const float x0 = wx + (DRUMS - 1 - k) * DW;
        const int d = whole / p % 10; const bool goes = whole % p == p - 1;     // the one beside it takes it along when that comes round to nought
        gfx::rect(x0, WY, DW - 1, WH, 0xFF30200A);
        for (int e = 0; e < (goes && f > 0 ? 2 : 1); e++) {
            one[0] = (char)('0' + (d + e) % 10);
            const bool lead = k && (e ? whole + 1 : whole) < p;                 // a nought in front
            gfx::text(FONT_TEXT, one, std::round(x0 + (DW - 1 - gfx::width(FONT_TEXT, one)) / 2), 6 + std::round((e - (goes ? f : 0)) * WH), lead ? 0xFF806A48 : gfx::WHITE);
        }
        gfx::rect(x0, WY, DW - 1, 3, 0x80201000); gfx::rect(x0, WY + WH - 3, DW - 1, 3, 0x80201000);      // they are round
    }
    if (f > 0) gfx::above(240);
    gfx::text(FONT_TEXT, all, wx + DRUMS * DW + 3, 6, gfx::INK);
}
void Basins::say(const char* w) {
    if (cheer || (at < 0 && solved::count() == SHELF && !std::strcmp(said, "EVERY TANK IS CLEAR.") && was == pick)) w = "EVERY TANK IS CLEAR.";
    was = pick;
    if (!said[0]) hang = fall = 0;
    else if (std::strcmp(said, w)) { fall = std::max(-6.f, std::min(fall, 0.f) - .7f); hang += fall; if (hang > -20) return; hang = -20; fall = 0; }
    else { fall = 0; hang = hang > -.5f ? 0 : hang * .80f; return; }      // let down on its hooks: slower and slower, and it hangs still
    std::snprintf(said, sizeof said, "%s", w);
    if (hang) snd::play(SFX_CLANK, .15f, 1.6f);
}
void Basins::draw() const {
    gfx::picture(*wall);
    gfx::wash(0, 240, 0x58402A06, 0x70402A06);
    // one pipe through all of them, in the order they come; at the end of a row it goes into the wall, and comes out again a row further down
    for (int i = -1; i < SHELF; i++) {
        const bool out = i >= 0 && i % COLS == COLS - 1, first = i < 0;
        const float f = i < 0 ? 1 : flow(i);
        auto pipe = [&](float a, float b, float Y, float full) {
            Y = std::round(Y + 17);
            if (Y < -12 || Y > 240 || b <= a) return;
            gfx::rect(a, Y + 2, b - a, 11, 0x50281400);
            gfx::rect(a, Y, b - a, 11, STEEL); gfx::rect(a, Y, b - a, 2, CREAM); gfx::rect(a, Y + 9, b - a, 2, EDGE);
            gfx::rect(a, Y + 3, b - a, 5, DARK);
            if (full > 0) { const float w = std::round((b - a) * full); gfx::rect(a, Y + 3, w, 5, 0xFFD8B43C); gfx::rect(a, Y + 3, w, 1, 0xFFF4ECC0); if (full >= 1) gfx::rect(a + std::fmod(clock * .3f + i * 5, b - a), Y + 5, 2, 1, 0xC0FFFFFF); }
        };
        if (first) pipe(0, X0, y(0), 1);
        else if (out) { pipe(x(i) + BW, 320, y(i), std::min(1.f, f * 2)); if (i + 1 < SHELF) pipe(0, X0, y(i + 1), std::max(0.f, f * 2 - 1)); }
        else if (i + 1 < SHELF) pipe(x(i) + BW, x(i + 1), y(i), f);
        else pipe(x(i) + BW, 320, y(i), f);
    }
    for (int i = 0; i < SHELF; i++) if (y(i) < 240 && y(i) > -ROW) basin(i);
    frame.draw(clock);
    if (at < 0) gfx::sprite(SPR_BIG_A + gfx::face(1), frame.x + frame.w - 14, frame.y - 5);
    top();
    const float most = std::max(0.f, HEAD + ((SHELF + COLS - 1) / COLS) * ROW - LOW), nod = std::round(1.5f * std::sin(clock * .1f));      // there is more that way
    if (roll < most - 8) gfx::tri(153, 206 + nod, 167, 206 + nod, 160, 213 + nod, gfx::WHITE);
    if (roll > 8) gfx::tri(153, 46 - nod, 167, 46 - nod, 160, 39 - nod, gfx::WHITE);
}
