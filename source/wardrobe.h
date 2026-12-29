#pragma once
// Hats and swimsuits. Shapes and cloth only: Mii (mii.cpp) puts them on and moves them.
#include "scene.h"
#include <functional>

namespace wardrobe {
enum { BUCKET, VISOR, BOAT, PARASOL, CONE, JELLYFISH, CASTLE, DIVER, NOODLES, FISHBOWL, SPRINKLER, BOARD, HATS, RAIN = HATS, SNAIL, HOURGLASS, WRAP, TIN, STACK, LEGS, CUP, ALL };      // from HATS on: the secret ones, and then what the kiosk has got since (locker::hatOf)
enum { BATHER, LANE, KOI, SANDGLASS, NIGHT, FROGMAN, LESSON, ROBE, WRAPPED, FOAM, SANDMAN, LANTERN, SUITS };
enum { PLUG, BUBBLES, BALLOON, CAPE, SCARF, FLAGS, HANDFUL, KEY, MEDAL, SNAKE, COMB, ALONGS };          // what comes along with you: dangle.cpp
struct Head { V3 R; float y; std::function<float(V3)> reach, skin; };     // half its size and its middle; how far out hair or head goes that way, and the head alone
struct Made {
    enum Way { STILL, SWING, TURN, CRAWL, WOBBLE, SHRINK };
    scene::Mesh fixed, loose;                         // the loose part hangs at the pivot: it swings to and fro, or turns, or goes round the head
    V3 pivot;
    Way way = STILL;
    float shine = .2f, path[24] = {};                 // path: how high the hair is where it crawls
    bool print = false, grain = false;
    float crest = 0;                                  // the top of the hair
    float edge = 0, room = .985f;                     // how far down it comes, from the top of the head (0: the hair stays as it is), and how much hair fits in
};
void hat(int k, const Head& h, Made& out);
struct Cut { float arm, leg; };                       // how far down the sleeves and the legs go; 0: none
extern const Cut CUT[SUITS];
u32 weave(int suit, float u, float v, u32 favourite, u32 skin, int x, int y);
constexpr float HEM = 21, TALL = 64, CHEST = .80f;    // the towel and the foam go by height: from 21 below the hips, 64 in all; the towel ends at .8 of that
u32 towelling(int towel, float u, float v, u32 favourite, u32 skin, int x, int y);      // towel: from the kiosk, or -1 for a plain one
u32 light(int suit, float u, float v, int x, int y);
u32 page(int x, int y);
u32 sandy(int x, int y);
}
