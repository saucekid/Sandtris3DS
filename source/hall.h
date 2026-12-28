#pragma once
// The pool hall in 3D: the sign on its cables, lane ropes, flags, light off the water, and letters full of real sand.
#include "scene.h"
#include "signsand.h"

class Hall {
public:
    bool init();
    void update();
    void build();
    void draw(int eye);                          // the whole top screen
    void sense(bool on);                          // turning and shaking the console moves the sign
    void knock(float force);                     // gives the sign a push
    void pile(int drained);                      // the dune at the far end: all the sand this console ever drained
    void heave() { vraised = -.0045f; }           // the winch takes the strain: the sign dips before it goes up
    void dive() { diving = 1; }
    void home() { diving = 0; dived = 0; }
    float settled() const { return raised; }     // 1 once the deck is all there is to see
    bool menu = false;                           // the sign goes up and we stand on the deck
    float room = 0;                              // 1: the ropes have drawn back from where the starting blocks come up
    static constexpr float DECK = 3.55f;         // how far away somebody stands there; a pixel is DECK / 250 wide
    inline static u32 clock = 0;              // a film's own time: one shot goes on where the last one was
    inline static const float* lens = nullptr;  // a film's own camera: from, to, roll, how wide
    inline static bool empty = false, clear = false;   // and no hall behind it; no lane ropes in it
    static V3 spot(float px) { return {(px - 200) * DECK / 250, .98f, DECK}; }
    int takeDrop(int& x, u8& color);             // sand that left the screen at the bottom: where, on the bottom screen
    float tilt() const { return lean; }
private:
    void feel();
    bool sensing = false;
    int still = 0;
    float level[2] = {}, rest[3] = {}, agree = -1, was = 0;      // which way the two sensors count, compared to each other; where down was a frame ago
    SignSand fill;
    float lean = 0;                              // how far down is from the bottom of the screen, in radians: both sensors together
    gfx::Picture tiles, joint, ripple, sheet, strata, plaster;
    scene::Mesh side[6], windows, rope, dune;
    static constexpr int DX = 33, DZ = 15;
    struct Sign { float x, top, len, w, h, swing, vswing, twist, vtwist, hang, tip = 0, vtip = 0, nod = 0, vnod = 0, bob = 0, vbob = 0; float at() const { return swing + hang + tip; } } sign[8];      // on its cables; about them; how it was hung; about its own hook, sideways and to the back; up and down
    struct Drop { V3 p; float vx, vy; u8 c; s8 into; };      // into: the letter (and mouth) it is falling into, or -1
    static constexpr int MAX = 420;
    Drop drops[MAX];
    int n = 0;
    struct Fallen { s16 x; u8 c; } fallen[32];
    int nfallen = 0;
    int t = 0, diving = 0;
    float dived = 0, raised = 0, vraised = 0, up = 0;
    scene::Mesh backs, faces, cables, flags, sand;
    C3D_Mtx eyeView;
    float focal = 250;
};
