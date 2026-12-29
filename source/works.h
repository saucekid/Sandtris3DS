#pragma once
// The pump room: the painted room as a real space, and in it pipes, a valve, starting blocks and the pace clock.
#include "scene.h"

class Works {
public:
    static constexpr float SIZE = .65f;           // of a Mii on a block
    float slid = 0;                               // the first block has been pushed over to the valve
    bool plumbing = true, clock = true;
    float fallen = 0;                             // the pipes have been taken off the wall: how much of their shadow has gone
    float lifted = 0;                             // how far up the clock has been pulled
    bool init();
    void place(int n, float px0, float px1 = 0);  // how many starting blocks, and where on the screen
    V3 stand(int k) const;                        // where a Mii's feet go
    static V3 rim(float a, float out = 0, float near_ = 0);      // a place on the valve's wheel; a: 0 to the right, and up from there. Further out, and nearer to us
    void view(float t) const;                     // looks into the room and draws its walls
    void draw(float valve, float clockAt, float shake) const;
    void plinth(V3 top, float scale, int who) const;           // a starting block somewhere else
    void ready(int k, bool on) { said[k] = on; }  // its plate comes out of the band on the block
    bool out(int k) const { return said[k]; }
    void step();
    static const C3D_Mtx& shadow();               // flattens anything onto the wall, away from the light
    static void shading(bool on);                 // around whatever is drawn with it
private:
    gfx::Picture room, ripple;
    C3D_Tex blank;
    scene::Mesh shell, pipes, valveM, block[2], face, hand, plate[2], word, underBlock, underPipe, spot;
    float blocks[2] = {};
    int nblocks = 1;
    bool said[2] = {};
    struct { float x = 0, v = 0; } show[2];
    void all(float valve, float clockAt, float shake, const C3D_Mtx* onto) const;
};
