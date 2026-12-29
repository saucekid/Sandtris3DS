#pragma once
// The inside of a tank. The tank is a lift in a tiled shaft: sand that drains lets it down with a lurch and the tiles go by.
// One lamp hangs over the hatch, out of sight; only its light is seen, and it sways with whatever shakes the tank. Nothing
// in here is a thing of its own, because it all lies behind the pieces and has to stay quieter than they are.
#include "board.h"
#include "gfx.h"
#include "scene.h"
#include "views.h"

class Shaft {
public:
    int view = 0;                                 // what is behind the glass: 0 the shaft, else one of views.h
    bool covers = false;                          // something stands behind it: it is hidden
    static bool init();                           // the tiles, shared by all tanks
    // once a frame: how far the sand reaches. grain is the palette it is painted with, front how far a clear's light has come
    void look(const sand::Board& b, bool upside, const u16* grain, int front, int low = 0);
    void move(const sand::Board& b, float deep, float jolt, float gravity, bool busy);      // once a frame. deep: where the tank should be, in depths; gravity: 0 down, 1 up; busy: a boss is about, so it is darker still
    // Behind the picture of the sand. Leaves the 3D open for what stands among the sand.
    void draw(const sand::Board& b, float tx, float ty, float jolt, int eye, bool full);      // full: with the sand and the shadow of the piece
    static void close();
    void fresh();
    float sun = 0, reach = 0;                    // daylight through the hatch once the tank is empty: how bright, and how far down it has come
private:
    static constexpr int N = sand::W / 2;
    // Sand on the floor, and sand under the lid once gravity has turned over. Both may be there while it changes sides.
    float edge[2][N];                            // where it ends: rows from the top of the picture
    float ink[2][N][3] = {};
    bool known[2][N] = {};
    float at = -1, fall = 0;                     // depth, and how fast it goes down
    float swing = 0, spin = 0, knocked = 0;      // the lamp: angle, speed, and the jolt they last felt
    float light[3] = {.72f, .95f, .84f}, alarm = 0, quiet = 0;
    static constexpr int PARTS = 7;
    struct { scene::Mesh m; const C3D_Tex* tex; bool wipe; } part[PARTS];      // built for the first eye, drawn again for the second
    int parts = 0, places = 0;
    views::Item place[views::MOST];
    void keep(const C3D_Tex* tex, bool wipe = false);
    void build(const sand::Board& b, float tx, float ty, bool full);
    u32 turn = 0, clock = 0;
    bool over = false;
};
