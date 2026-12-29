#pragma once
// What can stand behind the tank in place of its tiled shaft, in real 3D: a kelp forest, a tower with a slide, a cistern. The tank is a
// lift, so it knows how deep it is: the further down, the darker, and all of it goes by.
#include "scene.h"
namespace views {
constexpr int N = 7, MOST = 5;                    // 0 is the shaft itself, 1 kelp, 2 the slide, 3 the cistern, 4 the laundry, 5 a paddling pool, 6 the poolrooms; so many shapes at most to a place
struct Item { scene::Mesh m; C3D_Mtx at; const C3D_Tex* tex; float tint[4]; };
// What the tank itself is lined with in front of a room: its picture and how large that is, the colours of its sides, floor and lid, of
// the bands on the sides, and of the metal round the hatch and along the gutter. Null: it keeps its own.
struct Skin { const C3D_Tex* tex; float size; u32 side, floor, lid, band, shade, metal; };
const Skin* skin(int k);
bool init();
// Everything of one view, back to front; returns how many. tx, ty: the tank on the screen; deep: in depths; tone: how bright, by colour.
int build(int k, float tx, float ty, float deep, u32 t, const float tone[3], Item* out);
}
