#pragma once
// Real-time 3D. Left-handed: x right, y up, z away from the viewer.
#include "gfx.h"
#include <cmath>
#include <vector>

struct V3 {
    float x = 0, y = 0, z = 0;
    V3 operator+(V3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    V3 operator-(V3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    V3 operator*(float k) const { return {x * k, y * k, z * k}; }
};
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 norm(V3 a) { float l = len(a); return l > 1e-5f ? a * (1 / l) : V3{0, 1, 0}; }
inline V3 mix(V3 a, V3 b, float t) { return a + (b - a) * t; }

namespace scene {
struct Vert { V3 p, n; float u, v; u32 c; };
struct Mesh { Vert* v = nullptr; u16* i = nullptr; int nv = 0, ni = 0; };      // in linear memory
struct Look {                                                                   // how a draw is coloured
    const C3D_Tex* tex = nullptr;
    float tint[4] = {1, 1, 1, 1};
    float lit = 1, rim = .3f, shine = 0;
    GPU_CULLMODE cull = GPU_CULL_NONE;
    bool shadow = false;
    void shade() { shadow = true; lit = rim = shine = 0; tint[0] = .02f; tint[1] = .16f; tint[2] = .22f; tint[3] = .30f; }
    bool wipe = false;                                                          // nothing to see: what comes next is in front of all of it
    bool flat = false;                                                          // the texture only cuts the shape out
};
bool init();
void frame();                                   // start of a frame: this frame's moving shapes start empty
int most();                                      // the most points one frame has asked for (of 14000)
int corners();                                   // and corners (of 44000)
Mesh keep(const std::vector<Vert>& v, const std::vector<u16>& i);
void trim(Mesh& m, int v, int i);                 // the last fresh() turned out to need only this much
void drop(Mesh& m);                              // both keep the memory until sweep(): the GPU may be drawing from it
void drop(C3D_Tex& t);
void sweep();                                    // right after a frame has begun, when the GPU is done with the last one
Mesh fresh(int nv, int ni);                     // room for a shape that lasts one frame; nv is 0 if there is none left
#ifdef SELFTEST
extern int quarter;                               // a film is drawn in quarters, at twice the size: which one, or -1
#endif
void camera(const C3D_Mtx& view, float fovY, float aspect, float nearZ, float farZ, float eye, float focus, float lift = 0);   // lift: the lens moved up, in half screens
void band(bool upper);                          // keep the 3D between the 2D drawn before it and the 2D drawn after
void flat(float down);                          // for props among flat things on the lower screen: standing still, its wall at 320, all of it so many pixels lower
void draw(const Mesh& m, const C3D_Mtx& world, const Look& l);
void tiles(const Mesh& m, const C3D_Mtx& world, const C3D_Tex* joint, const C3D_Tex* color, const C3D_Tex* water, const float map1[4], const float map2[4], float bright, float alpha, float wet);
void end();                                     // back to 2D
}
