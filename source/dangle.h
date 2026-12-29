#pragma once
// What a Mii wears or has with it that has a will of its own: it is thrown about by whoever wears it, and it hangs, floats, bounces or slops back.
// Two shapes a frame, made new: one round the body, one on the head. Both are in the wearer's own units; its feet are at y -84.
#include "scene.h"
#include <algorithm>
#include "wardrobe.h"

class Dangle {
public:
    struct Body {                                // where everything is this frame
        V3 hips, belly, neck, palm[2], fore[2];     // fore: which way each forearm points
        V3 skull; float skullY = 0;              // half its size and its middle, above the neck
        float roll = 0, nod = 0, turn = 0;       // of the head, radians
        float girth = 0;                         // what is worn stands off so much further
        float yaw = 0;                           // which way all of it faces
        int t = 0;
        float deep = 0;                          // how far down in Endless, 1 at depth 50
        bool low = false;                        // no room for a neck that stands up
        C3D_Mtx head;
    };
    void wear(int along);                        // places in the wardrobe; -1 for nothing
    void don(int hat, float crest);
    void step(const Body& b);
    scene::Mesh round(const Body& b, u32 favourite) const;
    scene::Mesh top(const Body& b) const;
    scene::Mesh glow(const Body& b) const;       // what shines by itself
    void lit(int color) { if (color > 0 && color < 5) hue = color, flash = 1; }
    V3 medal() const { return hung[0].p; }
    V3 medalFace() const { const V3 way = hung[0].p - hung[0].q; return norm(V3{std::clamp(way.x * .9f, -.6f, .6f), .10f, 1}); }
private:
    struct Dot { V3 p, q; };                     // now, and a frame ago
    static constexpr int NX = 7, NY = 9, BEADS = 11, LINKS = 8, FOAM = 9, SPRAY = 24;
    void out(V3& p, const Body& b, float room) const;       // of the body
    void turnBy(float a);
    static void tie(Dot& a, Dot& b, float far, float share);
    int along = -1, hat = -1, was = -1;
    float crest = 0, yaw = 0, stir = 0;
    V3 last, speed, jolt;                        // of the neck; how it is thrown about
    float lastTurn = 0;
    Dot cloth[NY][NX], bead[BEADS], link[LINKS];
    static constexpr int FLOATS = 17, ROUND = 7, LINE = 13, GRAINS = 44;      // the lane rope: so many floats, so many of them round the neck; the line of flags
    Dot rope[FLOATS], line[LINE], hung[3];
    struct { V3 p, v; int t = 0; u32 c = 0; } grain[GRAINS];
    V3 lastHand; int poured = 0;
    void ropeAt(const Body& b, int k, V3& p) const;
    void offHead(V3& p, const Body& b, float room) const;
    struct Bubble { V3 p, v; float r = 0, big = 1; int t = 0, life = 0; } foam[FOAM];
    struct Drop { V3 p, v; int t = 0; } spray[SPRAY];
    int nextDrop = 0;
    float plugTurn = 0;
    static constexpr int COILS = 14, TURNS = 8;      // of the drain snake
    float crawl = 0, rear = 0, fright = 0, stretch = 1, stretchV = 0; int cycle = 0;      // where its head is on its way round, how far that is up
    V3 snakeAt(float k) const;                   // so many coils behind its neck; below 0: its neck and head
    // the comb jelly: where it is, how fast, which way its mouth points; its two lines; the colour that was drained last and how much of it is still to be seen
    static constexpr int FISHING = 9;
    V3 swimAt, swimV, mouth{0, 1, 0}; Dot tail[2][FISHING]; float lap = 0, roll_ = 0, flash = 0; int hue = 0;
    void jelly(V3& side, V3& back) const;
    // on the head
    struct Spring { float x = 0, v = 0; void go(float to, float k, float c) { v += (to - x) * k; v *= c; x += v; } } tilt[2], tip, stalk[10][2];
    float ballX = 20, ballV = 0, ballY = 8, ballVy = 0, ballA = 0, squash = 0, arm = 0, armV = .05f, fish = 0, fishV = .02f, fishUp = 0;
    void hang(const Body& b);
};
