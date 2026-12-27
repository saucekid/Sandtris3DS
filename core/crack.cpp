#include "crack.h"

namespace sand {
namespace {
u32 mix(u32 h) { h *= 2654435761u; h ^= h >> 15; h *= 2246822519u; return h ^ h >> 13; }
int root(int v) { int r = 0; while ((r + 1) * (r + 1) <= v) r++; return r; }
Crack all[VISIBLE][W];
bool ready = false;
void prepare() {
    ready = true;
    int px[PLATES], py[PLATES];
    for (int k = 0; k < PLATES; k++) {
        const u32 h = mix(k + 91);
        px[k] = k % PLATES_X * PLATE_W + 2 + (int)(h % (PLATE_W - 4));
        py[k] = k / PLATES_X * PLATE_H + 1 + (int)(h / 256 % (PLATE_H - 2));
    }
    for (int r = 0; r < VISIBLE; r++) for (int c = 0; c < W; c++) {
        int a = 0, b = 0, da = 1 << 20, db = 1 << 20;
        for (int gy = r / PLATE_H - 2; gy <= r / PLATE_H + 2; gy++) for (int gx = c / PLATE_W - 2; gx <= c / PLATE_W + 2; gx++) {
            if (gx < 0 || gy < 0 || gx >= PLATES_X || gy >= PLATES_Y) continue;
            const int k = gy * PLATES_X + gx, d = (c - px[k]) * (c - px[k]) + (r - py[k]) * (r - py[k]);
            if (d < da) b = a, db = da, a = k, da = d; else if (d < db) b = k, db = d;
        }
        const int apart = (px[a] - px[b]) * (px[a] - px[b]) + (py[a] - py[b]) * (py[a] - py[b]), D = root(apart * 16) + 1;      // in quarters
        const int edge = (db - da) * 8 / D, along = root(4 * da > apart ? 4 * da - apart : 0) / 2;      // from the middle of the border, where it starts, to its ends
        const int when = 26 + (int)(mix(a < b ? a * 256 + b : b * 256 + a) % 38) + along * 3;
        all[r][c] = {(u8)a, (u8)(edge > 255 ? 255 : edge), (u8)(when > 96 ? 96 : when), (u8)(r < py[a])};
    }
}
}
const Crack& crack(int c, int r) { if (!ready) prepare(); return all[r < 0 ? 0 : r >= VISIBLE ? VISIBLE - 1 : r][c]; }
int lets(int plate, int within) { return 1 + (int)(mix(plate * 7 + 5) % (u32)(within - 1)); }
}
