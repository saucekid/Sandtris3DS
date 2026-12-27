// Plays the real rules with the computer player and writes the boards out for tools/preview.py.
// Usage: capture solo|versus out.bin     Each frame: 24 s32 (see put()), then the W*H grains, then the grains that went.
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>
#include "../core/bot.h"
using namespace sand;

static void put(FILE* f, const Board& b) {
    auto pc = [](const Piece& p) { return (s32)(p.shape | p.color << 8 | p.mask() << 16); };
    s32 h[24] = {b.pieceLive, pc(b.piece), b.px, b.py, b.pieceLive ? b.ghostY() : 0, pc(b.held), pc(b.next[0]), pc(b.next[1]), pc(b.next[2]),
                 b.score, b.level, b.clears, b.chain, b.clearT, b.clearColor, b.goneTo - b.goneFrom, b.npours,
                 b.npours ? b.pours[0].color : 0, b.npours ? b.pours[0].x : 0, b.npours ? b.pours[0].amount : 0, b.npours ? b.pours[0].wait : 0, b.grains, 0, 0};
    fwrite(h, 4, 24, f);
    fwrite(b.cells(), 1, NCELLS, f);
    if (b.goneTo > b.goneFrom) fwrite(b.order + b.goneFrom, 2, b.goneTo - b.goneFrom, f);
}

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const bool vs = !strcmp(argv[1], "versus");
    // The first run says when the best moment is, the second one films it.
    u32 bestSeed = 0; int bestAt = 0; s32 best = -1;
    for (int pass = 0; pass < 2; pass++)
        for (u32 seed = pass ? bestSeed : 1; seed <= (pass ? bestSeed : 40); seed++) {
            auto b = std::make_unique<Board>();
            Bot bot;
            b->start(seed, vs);
            bot.start(2, seed);
            FILE* f = pass ? fopen(argv[2], "wb") : nullptr;
            for (int i = 0; i < 60 * 70 && !b->over; i++) {
                if (vs && i % 900 == 500) b->addPour({(u8)(1 + (i / 900 + seed) % 4), (u8)(28 + seed * 13 % 64), 700, 0});
                b->tick(bot.think(*b));
                if (!pass) {
                    s32 v = -1;
                    if (!vs && b->clearT == 1) v = b->orderN + (H - b->topRow()) * 14;
                    if (vs) {
                        int wet = 0;                       // a lump that has landed: wet all round
                        const u8* c = b->cells();
                        for (int k = (RIM + 70) * W; k < NCELLS - W; k++)
                            wet += wetness(c[k]) >= 2 && wetness(c[k - W]) >= 2 && wetness(c[k + W]) >= 2 && wetness(c[k - 1]) >= 2 && wetness(c[k + 1]) >= 2;
                        v = b->pieceLive && b->py > RIM + 20 && wet > 150 ? wet * 4 + (H - b->topRow()) * 3 : -1;
                    }
                    if (v > best) { best = v; bestSeed = seed; bestAt = i; }
                } else if (vs ? i == bestAt : i >= bestAt - 50 && i < bestAt + 150) put(f, *b);
            }
            if (f) fclose(f);
        }
    printf("%s: seed %u tick %d value %d\n", argv[1], bestSeed, bestAt, best);
}
