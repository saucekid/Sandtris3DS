#pragma once
// A steel bucket of sand in 3D. One unit is a pixel, its handle's top is at the origin.
#include "scene.h"

class Pail {
public:
    bool init();
    // tip: how far it has turned on its handle, 0 upright .. 1 emptied; sway: of the whole thing on its cord; size 1 is 20 pixels tall
    void draw(int color, V3 at, float tip, float sway, float size, const C3D_Mtx* onto = nullptr, float fill = 1) const;     // fill: how much sand is left in it
    void tumble(int color, V3 at, float turn, float size, const C3D_Mtx* onto = nullptr) const;       // thrown: head over heels about its middle
    static void screen(int eye);                  // looks at the top screen so that `at` below puts things on its pixels
    static V3 pixel(float x, float y);            // a place on the top screen
private:
    scene::Mesh steel, band[5], sand[5], handle;
    void parts(int color, const C3D_Mtx& pail, const C3D_Mtx* grip, float fill, const C3D_Mtx* onto) const;
};
