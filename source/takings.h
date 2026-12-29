#pragma once
// After a game: the heap in the pump room is sorted. Four glasses come down the wall and each colour goes up into its own,
// all at one speed, so what you had most of is the last to finish. What stands in them is what the kiosk gets.
#include "pump.h"

class Takings {
public:
    void begin(const s32 by[5], float x, float y, float w, float pitch, float h);      // x: the middle of the first glass
    void clear() { t = 0; up = 0; }
    bool full() const { if (t < START + AIR) return !t; for (int c = 1; c < 5; c++) if (shown[c] < sum[c]) return false; return true; }
    float up = 0;                                 // pulled up out of the way, 0..1
    bool on() const { return t; }
    void update(Pump& p);
    void draw() const;
    float pouring() const { return t ? going * 60.f : 0; }
private:
    static constexpr int AIR = 32, START = 40, LONG = 150;
    struct Grain { float x0, y0, x1, lift; s16 t; u8 c, shade; } g[72];
    s32 sum[5] = {};
    float shown[5] = {}, drop[5] = {}, fall[5] = {}, hop[5] = {}, most = 1;
    float x = 0, y = 0, w = 30, pitch = 44, h = 90;
    int t = 0, n = 0, going = 0;
    float at(int c) const { return x + (c - 1) * pitch; }
};
