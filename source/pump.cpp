#include "pump.h"
#include <cmath>
#include <algorithm>
#include <cstring>

u16 kGrain[256], kCrust[256];

void makeColors() {
    static const u8 rgb[6][3] = {{0, 0, 0}, {255, 75, 58}, {255, 198, 31}, {61, 109, 255}, {60, 214, 90}, {238, 242, 234}};
    static const float shade[4] = {.84f, .94f, 1.0f, 1.1f};
    for (int i = 0; i < 256; i++) {
        int c = std::min(i & 7, 5);
        auto pack = [&](float mul, float add) {
            u16 out = c ? 1 : 0;
            for (int k = 0; k < 3; k++) {
                float v = rgb[c][k] * (c == 5 ? std::min(1.f, .55f + .16f * (i >> 3 & 3)) : shade[i >> 3 & 3]) * (1 - .11f * (i >> 5 & 3)) * mul + add;
                out |= (u16)(std::min(31, (int)(std::min(v, 255.f) / 8.23f + .5f)) << (11 - 5 * k));
            }
            return out;
        };
        kGrain[i] = pack(1, 0);
        kCrust[i] = pack(.7f, 78);
    }
}

bool Pump::init() { reset(); return pic.init(512, 256, 320, 240) && air.init(512, 256, 320, 240); }
void Pump::reset() {
    n = 0;
    grate.reset();
    tray();
    sinking = empty = boxed = wet = false; shutLids = 0;
    for (auto& d : dunked) d = 0;
    for (auto& h : bin_) h = 0;
    std::memset(binPile, 0, sizeof binPile);
    std::memset(pile, 0, sizeof pile);
    for (auto& t : top) t = FLOOR;
    flying = false;
    if (pic.w) pic.clear(), air.clear();
}
u16 Pump::under(int x, int y) const { u8 c = pile[y][x]; return !c ? 0 : y == top[x] ? kCrust[c] : kGrain[c]; }

void Pump::drop(int x, u8 color, float speed) {
    if (n >= MAX) return;
    grate.push(x);
    x = std::clamp(x, 0, sand::W - 1);
    x = 100 + x / 20 * 20 + 10 + (x % 20 - 10) * 6 / 10;                     // between the two flaps of a pair
    x = std::clamp(x, left, right);
    g[n++] = {(s16)(x * 16), (s16)((4 + rng.below(8)) * 16), (s16)(rng.below(25) + rng.below(25) - 24 + (160 - x) / 10), (s16)(speed * 16), (u8)(color | "\1\1\2\1\2\2\1\2\1\2\2\1\3\2\1\0"[rng.below(16)] << 3)};     // mostly the two middle shades: sand, not static
}

void Pump::spill(float x, float y, float vx, u8 color) {
    if (n >= MAX || y < 2) return;
    g[n++] = {(s16)(std::clamp(x, (float)left, (float)right) * 16), (s16)(std::min(y, 236.f) * 16), (s16)vx, 8, (u8)(color | rng.below(4) << 3)};
}

void Pump::land(int x, u8 c) {
    for (int k = 0; k < 60; k++) {
        bool l = x > left && top[x - 1] - top[x] > 1, r = x < right && top[x + 1] - top[x] > 1;
        if (!l && !r) break;
        x += l && r ? (rng.next() & 1 ? 1 : -1) : r ? 1 : -1;
    }
    if (top[x] <= 60) return;
    int y = --top[x];
    pile[y][x] = c;
    put(x, y, kCrust[c]);
    if (y + 1 < FLOOR && pile[y + 1][x]) put(x, y + 1, kGrain[pile[y + 1][x]]);
    if (y < FULL) sinking = true;
    dirty = true;
}

void Pump::lay(int x, u8 c) {
    if (top[x] <= 60) return;
    const int y = --top[x];
    pile[y][x] = c;
    put(x, y, kCrust[c]);
    if (y + 1 < FLOOR && pile[y + 1][x]) put(x, y + 1, kGrain[pile[y + 1][x]]);
    dirty = true;
}
void Pump::lift(int x) {
    if (top[x] >= FLOOR) return;
    const int y = top[x]++;
    pile[y][x] = 0;
    put(x, y, 0);
    if (y + 1 < FLOOR) put(x, y + 1, under(x, y + 1));
    dirty = true;
}

// The pump is running: the whole pile goes down a row.
void Pump::sink() {
    int high = FLOOR;
    for (int x = 0; x < 320; x++) {
        if (top[x] < high) high = top[x];
        if (top[x] < FLOOR) top[x]++;
    }
    if (high >= FLOOR) { sinking = empty = false; return; }
    std::memmove(pile[high + 1], pile[high], (FLOOR - 1 - high) * 320);
    std::memset(pile[high], 0, 320);
    for (int y = high; y < FLOOR; y++)
        for (int x = 0; x < 320; x++) put(x, y, under(x, y));
    if (high > FLOOR - 42) sinking = false;

    dirty = true;
}

void Pump::intoBin(int x, u8 c) {
    for (int k = 0; k < 40; k++) {
        const bool l = x > 0 && bin_[x] - bin_[x - 1] > .45f, r = x < BINW - 1 && bin_[x] - bin_[x + 1] > .45f;
        if (!l && !r) break;
        x += l && r ? (rng.next() & 1 ? 1 : -1) : r ? 1 : -1;
    }
    bin_[x] += .55f * std::max(0.f, 1 - bin_[x] / BINFULL);                 // the fuller it is, the more it packs: it never runs over
    for (int r = BINROWS - 1; r > 0; r--) binPile[r][x] = binPile[r - 1][x];
    binPile[0][x] = c;
    for (int r = 0; r < BINROWS; r++) put(BINAT + x, r, !binPile[r][x] ? 0 : r ? kGrain[binPile[r][x]] : kCrust[binPile[r][x]]);
    dirty = true;
}
bool Pump::atBin(Grain& q) {
    const int y = q.y >> 4, x = (q.x >> 4) - binL;
    if (y > BINY + 8 || x >= BINW + 6) return false;                        // past it, on the way to the floor
    if (shutLids != 7 && y < 170) {                                         // it is a little narrower than the grate
        if (x < 3) q.x += 12; else if (x > BINW - 4) q.x -= 12;
    }
    const int k = std::clamp(x * 3 / BINW, 0, 2);
    if (shutLids >> k & 1) {
        const int lie = 174 + (q.c * 7 + x) % 6;                            // on the lid, and down along it to where it is open
        if (y < lie) return false;
        int to = 1;
        if (shutLids != 7) for (int d = 1; d < 3; d++) { if (k + d < 3 && !(shutLids >> (k + d) & 1)) break; if (k - d >= 0 && !(shutLids >> (k - d) & 1)) { to = -1; break; } }
        if (wet && x < BINW / 2) to = -1;                                   // a round lid: off it to both sides
        q.y = (s16)(lie * 16);
        q.vy = q.vy > 40 ? -q.vy / 4 : 0;
        q.vx = (s16)std::clamp(q.vx + to * 10, -150, 150);
        return false;
    }
    if (wet) {
        if (y < 173 + (q.c * 7 + x) % 11) return false;
        dunked[q.c & 7]++; dunkX = (float)(q.x >> 4);
        return true;
    }
    if (y < std::min(BINY - 4.f, BINY - bin_[std::clamp(x, 0, BINW - 1)])) return false;
    intoBin(std::clamp(x, 0, BINW - 1), q.c);
    return true;
}
// A fall, played backwards: off the heap, or the bare floor, slowly at first, and faster and faster up between the flaps.
void Pump::rise(int x, u8 color) {
    if (n >= MAX) return;
    x = std::clamp(100 + x / 20 * 20 + 10 + (x % 20 - 10) * 6 / 10, left, right);
    const int from = std::clamp(x + (int)rng.below(31) + (int)rng.below(31) - 30, left, right), y = std::min<int>(top[from], FLOOR) - 1;
    if (top[from] < FLOOR) color = pile[top[from]][from], lift(from); else color = (u8)(color | (rng.below(2) + 1) << 3);
    g[n] = {(s16)(from * 16), (s16)(y * 16), (s16)((x - from) * 64 / 44), 0, color};
    g[n++].up = true;
}

void Pump::step() {
    grate.step();
    u16* a = air.data();
    auto spot = [a](int x, int y) -> u16& { return a[gfx::swizX[x] + gfx::swizY[1][y]]; };
    const bool before = flying;
    for (int i = 0; i < n; i++) {                                    // lift last frame's grains off the picture
        const int x = g[i].x >> 4, y = g[i].y >> 4;
        spot(x, y) = 0;
        if (y > 0) spot(x, y - 1) = 0;
    }
    const bool haunted = ghost && (ghostWas != ghostAt || ghostU != ghostV);
    if (haunted) ghost(ghostWas, ghostU, [&](int x, int y, u8) { spot(x, y) = 0; });
    static int t = 0;
    if ((sinking || empty) && (++t & (empty ? 0 : 3)) == 0) sink();
    int m = 0;
    for (int i = 0; i < n; i++) {
        Grain q = g[i];
        if (q.up) {
            q.vy -= 3; q.y += q.vy; q.x = (s16)std::clamp(q.x + q.vx / 4, left * 16, right * 16);
            if (q.y > 5 * 16) g[m++] = q;
            continue;
        }
        q.vy += 4;
        q.x = (s16)std::clamp(q.x + q.vx / 4, left * 16, right * 16);
        q.y += q.vy;
        int x = q.x >> 4;
        if (boxed) { if (atBin(q)) continue; x = q.x >> 4; }
        if (x > catchL && x < catchR && (q.y >> 4) > 196 + x % 7) { caught++; continue; }
        if ((q.y >> 4) >= top[x] - 1) { land(x, q.c); continue; }
        g[m++] = q;
    }
    n = m;
    for (int i = 0; i < n; i++) {
        const int x = g[i].x >> 4, y = g[i].y >> 4;
        spot(x, y) = kGrain[g[i].c];
        if (y > 0) spot(x, y - 1) = kGrain[g[i].c];
    }
    flying = n || ghost;
    if (haunted) { ghostWas = ghostAt; ghostU = ghostV; ghost(ghostWas, ghostU, [&](int x, int y, u8 c) { spot(x, y) = kGrain[c]; }); }
    if (before || flying) air.flush();
    if (dirty) { pic.flush(); dirty = false; }
}

// The heap in the room's own space (see works.cpp: a unit is a pixel on the back wall, the floor is at -120.5).
void Pump::build() {
    constexpr int STEP = 3, ROWS = 4;
    constexpr float GROUND = -120.5f, WALL = 319.6f, SEAM = 220.5f;
    int x0 = left, x1 = right;
    while (x0 < x1 && top[x0] >= FLOOR) x0++;
    while (x1 > x0 && top[x1] >= FLOOR) x1--;
    body.ni = foot.ni = 0;
    if (x1 - x0 < 2) return;
    if (x0 > left) x0 = std::max(left, x0 - 3);                      // tapers out where nothing stops it
    if (x1 < right) x1 = std::min(right, x1 + 3);
    const int n = (x1 - x0 + STEP - 1) / STEP + 1;
    body = scene::fresh(n * ROWS, (n - 1) * (ROWS - 1) * 6);
    foot = scene::fresh(n * 2, (n - 1) * 6);
    if (!body.v || !foot.v) { body.ni = foot.ni = 0; return; }
    auto height = [&](int x) { x = std::clamp(x, left, right); return (float)(FLOOR - top[x]); };
    auto smooth = [&](int x) { float h = 0; for (int k = -6; k <= 6; k += 2) h += height(x + k); return h / 7; };
    static const float up[ROWS] = {1, .74f, .34f, 0}, outward[ROWS] = {0, .24f, .62f, 1};
    for (int k = 0; k < n; k++) {
        const int x = std::min(x0 + k * STEP, x1);
        const float h = height(x), s = smooth(x), slope = (smooth(x + 5) - smooth(x - 5)) / 10;
        const float deep = std::min(33.f, 3 + s * .42f) * std::min(1.f, s / 4), tall = h * SEAM / FLOOR;
        const float fall = std::max(.6f, s / std::max(2.f, deep));
        for (int r = 0; r < ROWS; r++) {
            const float y = r ? tall * up[r] : tall + 1.5f, v = r ? FLOOR - h * up[r] : FLOOR - h - 1.5f;     // a little spare at the top, so the ragged edge is the grains' own
            const V3 nn = norm({-slope * 1.15f, .55f + .35f * (r == 0), -fall * (.45f + .25f * r)});
            const u32 l = r == 3 ? 0xFFB4B0A8 : r == 2 ? 0xFFF0EEEC : 0xFFFFFFFF;                             // dimmer where it meets the floor
            body.v[k * ROWS + r] = {{x + .5f - 160, GROUND + y, WALL - deep * outward[r]}, nn, (x + .5f) / 512, 1 - std::min(v, FLOOR - .6f) / 256, l};
        }
        const float z = WALL - deep;
        foot.v[k * 2] = {{x + .5f - 160, GROUND + .35f, z + 1}, {0, 1, 0}, .5f, .5f, ~0u};
        foot.v[k * 2 + 1] = {{x + .5f - 160 + std::min(4.f, s * .12f), GROUND + .35f, z - std::min(3.5f, s * .16f)}, {0, 1, 0}, .5f, .5f, ~0u};
    }
    int q = 0, f = 0;
    for (int k = 0; k < n - 1; k++) {
        for (int r = 0; r < ROWS - 1; r++) { const int a = k * ROWS + r, b = a + ROWS; for (int e : {a, b, a + 1, b, b + 1, a + 1}) body.i[q++] = (u16)e; }
        for (int e : {0, 2, 1, 2, 3, 1}) foot.i[f++] = (u16)(k * 2 + e);
    }
}
void Pump::heap(const C3D_Mtx* onto) const {
    C3D_Mtx one;
    Mtx_Identity(&one);
    scene::Look l;
    if (onto) {
        l.shade();
        if (body.ni) scene::draw(body, *onto, l);
        return;
    }
    if (!body.ni) return;
    scene::Look dark;
    dark.shade();
    scene::draw(foot, one, dark);
    l.tex = &pic.tex;
    l.rim = 0;
    scene::draw(body, one, l);
}
