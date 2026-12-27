#include "vats.h"
#include "tank.h"
#include <algorithm>
#include <cmath>
#include <cstring>

bool Vats::init(const char* path, const Rect* o, int n, int plated) {
    if (!gfx::load(art, path) || !pic.init(512, 128, W, H)) return false;
    count = n;
    for (int k = 0; k < n; k++) v[k] = {(o[k].x + 4) / 2, (o[k].x + o[k].w - 4) / 2, (o[k].y + 4) / 2, (o[k].y + o[k].h - 8 - (k >= plated ? 16 : 0)) / 2, 0, 0, 4, 0, 1};
    return true;
}
void Vats::show(int i) {
    if (i >= W * H) return;
    const u8 c = cell[i];
    pic.data()[gfx::swizX[i % W] + gfx::swizY[1][i / W]] = !c ? 0 : i >= W && !cell[i - W] ? kCrust[c] : kGrain[c];
}
void Vats::clear(int k) {
    Vat& q = v[k];
    for (int y = q.y0; y < q.y1; y++) for (int x = q.x0; x < q.x1; x++) cell[y * W + x] = 0, show(y * W + x);
    q.n = 0; q.wide = 4; q.open = 0;
}
void Vats::fill(int k) {
    clear(k);
    Vat& q = v[k];
    const int w = q.x1 - q.x0;
    for (int x = q.x0; x < q.x1; x++) {               // highest under the hatch
        const float hump = 2.6f * std::cos((x - q.x0 + .5f) / w * 6.2832f - 3.1416f);
        const int h = std::clamp((int)(q.want / (float)w + hump + rng.below(2)), 0, q.y1 - q.y0);
        for (int y = q.y1 - h; y < q.y1; y++) cell[y * W + x] = grain(q.color), q.n++;
    }
    for (int y = q.y0; y < q.y1; y++) { awake[k][y] = true; for (int x = q.x0; x < q.x1; x++) show(y * W + x); }
    pic.flush();
}
void Vats::step(int live) {
    busy = false;
    bool changed = false;
    for (int k = 0; k < count; k++) {
        Vat& q = v[k];
        const int slack = (q.x1 - q.x0) / 2, mid = (q.x0 + q.x1) / 2;
        const bool in = q.n < q.want - (q.wide > 4 ? 0 : slack), out = q.n > q.want + (q.open > .5f ? 0 : slack);
        q.wide = in ? std::min<float>(q.wide + 2.4f, q.x1 - q.x0) : 4;
        q.open += ((out ? 1.f : 0.f) - q.open) * .3f;
        busy |= in;
        for (int turn = 0; turn < 3; turn++) {
            if (in) for (int x = std::max(q.x0, mid - (int)q.wide / 2); x < std::min(q.x1, mid + (int)q.wide / 2) && q.n < q.want; x++)
                if (!cell[q.y0 * W + x] && rng.below(100) < 62) set(k, q.y0 * W + x, grain(q.color)), q.n++;
            if (out) for (int x = q.x0; x < q.x1 && q.n > q.want; x++)
                if (cell[(q.y1 - 1) * W + x] && rng.below(100) < 70) set(k, (q.y1 - 1) * W + x, 0), q.n--;
            if (!in && !out && !turn && k == live && q.n && rng.below(6) == 0) {      // one slips out below, another comes in above
                const int x = q.x0 + rng.below(q.x1 - q.x0), y = mid - 6 + rng.below(12);
                if (cell[(q.y1 - 1) * W + x] && !cell[q.y0 * W + y]) set(k, (q.y1 - 1) * W + x, 0), set(k, q.y0 * W + y, grain(q.color));
            }
            for (int y = q.y1 - 2; y >= q.y0; y--) {
                if (!awake[k][y]) continue;
                awake[k][y] = false; changed = true;
                const bool right = rng.below(2);
                for (int e = 0; e < q.x1 - q.x0; e++) {
                    const int x = right ? q.x0 + e : q.x1 - 1 - e, i = y * W + x;
                    const u8 c = cell[i];
                    if (!c) continue;
                    int to = 0;
                    if (!cell[i + W]) to = y + 2 < q.y1 && !cell[i + 2 * W] ? i + 2 * W : i + W;
                    else {
                        const int s = rng.below(2) ? 1 : -1;
                        auto free = [&](int d) { return x + d >= q.x0 && x + d < q.x1 && !cell[i + d] && !cell[i + W + d]; };
                        if (free(s)) to = i + W + s; else if (free(-s)) to = i + W - s;
                    }
                    if (to) set(k, i, 0), set(k, to, c);
                }
            }
        }
    }
    if (changed) pic.flush();
}
void Vats::draw() const { gfx::patch(art, 0, 256, 320, 240, 0, 0, 1); gfx::canvas(pic, 0, 0, 2); }
void Vats::front() const {
    gfx::patch(art, 0, 0, 320, 240, 0, 0, 1);
    for (int k = 0; k < count; k++) {
        const Vat& q = v[k];
        const float x = q.x0 * 2, y = q.y0 * 2, h = (q.y1 - q.y0) * 2, w = (q.x1 - q.x0) * 2;
        gfx::rect(x + 2, y + 2, 2, h * .8f, 0x30FFFFFF); gfx::rect(x + 6, y + 2, 1, h * .8f, 0x1CFFFFFF);
        if (q.open > .05f) for (float a = 5; a < w - 6; a += 12) {              // the grate stands open, and it runs through
            gfx::rect(x + a, y + h, 6, 5 * q.open, 0xFF1A1206);
            for (int e = 0; e < 3; e++) gfx::rect(x + a + rand() % 5, y + h + rand() % 4, 1, 2, kInk[q.color]);
        }
    }
}
