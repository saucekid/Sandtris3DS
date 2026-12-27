#pragma once
// The sand inside the sign. Every grain is real: it falls, slides, leans with its letter, runs out through a slot at the
// foot and is poured in again at the top.
#include "gfx.h"

class SignSand {
public:
    bool init();
    void step(int letter, float lean);            // lean: sideways pull, in the letter's own frame; 1 is as strong as gravity
    u8 leak(int letter, int foot, int t);         // takes a grain out; its colour, or 0
    u8 wants(int letter) const { return in[letter].left > 0 ? in[letter].color : 0; }     // being filled, with this
    int mouth(int letter) const { return in[letter].mouth; }
    void pour(int letter, int mouth, u8 color);   // a grain arrives
    const C3D_Tex* picture() const { return &pic.tex; }
    int count(int letter) const { return have[letter]; }
private:
    static constexpr int W = 512, H = 256;
    gfx::Canvas pic;
    u8 kind[W * H], cell[W * H];                  // kind of glass over it: 0 none, 1 clear, 2 in shadow, 3 a gleam
    u16 dye[4][2][32], empty[4];
    bool awake[8][100];
    u8 beat[8] = {};
    int have[8] = {}, room[8] = {};
    struct { int left = 0; u8 color = 1, mouth = 0; } in[8];
    u32 seed = 77;
    bool dirty = false;
    u32 roll() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
    void show(int i);
    void wake(int k, int row);
};
