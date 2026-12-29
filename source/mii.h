#pragma once
// A Mii: its face from the console's own parts (or our stand-ins), its body as soft tubes hung on springs.
#include "scene.h"
#include "wardrobe.h"
#include "dangle.h"
#include "regalia.h"

struct MiiLook {                                 // the choices made in Mii Maker; as they stand, the system's own standard Mii
    u8 face = 0, skin = 0, wrinkle = 0, makeup = 0, hair = 33, hairColor = 1, hairFlip = 0;
    u8 eye = 2, eyeColor = 0, eyeSize = 4, eyeTall = 3, eyeTurn = 4, eyeX = 2, eyeY = 12;
    u8 brow = 6, browColor = 1, browSize = 4, browTall = 3, browTurn = 6, browX = 2, browY = 10;
    u8 nose = 1, noseSize = 4, noseY = 9, mouth = 23, mouthColor = 0, mouthSize = 4, mouthTall = 3, mouthY = 13;
    u8 mustache = 0, beard = 0, beardColor = 0, glasses = 0, glassesColor = 0, glassesSize = 4, glassesY = 10;
    u8 mustacheSize = 4, mustacheY = 10, mole = 0, moleSize = 4, moleX = 2, moleY = 20;
    u8 shirt = 0, tall = 64, wide = 64;
    static MiiLook of(const MiiData& d);
};

class MiiParts {
public:
    bool open();                                 // the console's parts if it has them, else romfs:/parts.dat
    bool real = false;                           // the console's own
    static constexpr int STYLES = 132;           // hairstyles
    char note[120] = "";                         // what was found out about the console's
    int hair(int style) const;                   // its place in the sections of hair, scalps and caps
    const u8* item(int section, int i) const;
    const u8* end() const { return d.data() + d.size(); }
    bool texture(int section, int i, std::vector<u32>& rgba, int& w, int& h, bool whole = false) const;   // whole: with the filling up to a power of two
private:
    std::vector<u8> d;
    bool pairs = false, second = false;          // the two of a style side by side; the second of them is the one without a hat
    void order();
    bool read(const char* path);
};

class Mii {
public:
    enum Mood { IDLE, LOOK, CHEER, BRACE, POINT, SMUG, SET };        // SET: on the block's edge, waiting for the start
    bool make(const MiiParts& p, const MiiLook& l);
    void mood(Mood m) { want = m; }
    enum Act { WAVE, CLAP, SHRUG, FLEX, DISCO, LAUGH, BOW, SWIM, SHIVER, EAR, WAIT, BOMB, NOWAY, SIGH, UNDER, DUST, ACTS };
    static int answer(int a);                     // what somebody who sees it does back
    void act(int a) { if (a != acting) { acting = a; acted = 0; } }          // a move, over and over; -1: back to its mood
    static constexpr int CAPS = 8;                // the caps come first, then the hats
    void wear(int cap, int eyes, int suit = -1, int along = -1, int towel = -1);  // from the kiosk; -1 for nothing
    void gaze(float yaw, float pitch) { gx = yaw; gy = pitch; }      // degrees; where it would like to look
    void buoy(int ticks) { floats = ticks; }              // it weighs nothing for so long, and comes down gently
    int floats = 0;
    void lit(int color) { dangle.lit(color); }            // that colour just drained
    void under(int depth) { deep = depth; deepT = 40; }    // how far down it is; told again and again, or it is up here
#ifdef SELFTEST
    static const C3D_Mtx* stage;                 // where a film puts it, turned and squashed
    int when = 0;                                // the time in a film: it glances, sways and blinks by that, so one shot goes on where the last one was
    const float* puppet = nullptr;               // posed by hand, for the trailer: head, hands, feet (3 each), lean, sink, bow
    int mien = 0;                                // and the Face it makes
#endif
    void hop(float speed = 2.1f) { if (y <= 0) vy = speed; }
    // A finger on it. Where: 0 the head, 1 the belly, 2 the feet; side: -1 from the left .. 1 from the right.
    // The head is knocked aside and rubbed, the belly tickles, the feet jump. Too much of it and it turns its back for a while.
    enum Spot { HEAD, BELLY, FEET };
    void poke(Spot where, float side);
    void watch(float yaw, float pitch) { lookX = yaw; lookY = pitch; watching = 26; }     // follows a finger, and forgets it soon
    enum Hold : u8 { NOTHING, ACROSS, ABOVE, GRIP, TURN };
    V3 grasp[2];                                 // TURN: where its hands have to be on the wheel beside it, as `toBody` says
    float pull = 0; bool near_ = false;          // and how far into a pull it is, 0..1; it is close enough to take hold
    V3 toBody(V3 world, V3 at, float scale, float yaw) const;      // a place in the room, for somebody drawn like that
    Hold holding = NOTHING;                      // reaching for something beside it, or above it; then with it in both hands
    void grip(V3 feet, float scale, float yaw, V3& mid, float& roll) const;      // between its hands, as drawn there, and how they tilt
    bool sulking() const { return sulk > 0; }
    float height() const { return sy; }
    void update();
    void build();                                // this frame's body
    void draw(V3 at, float scale, float yaw = 0, const C3D_Mtx* onto = nullptr) const;   // onto: flattens it into a shadow
               // at: where the feet are
private:
    void hatted(int k, V3 R);
    void press(const std::function<float(float)>& low, float room, bool fringe, V3 R);      // the hair, under something
    void clothed();
    static constexpr int DISGUISE = 6;            // in the kiosk's row for the eyes
    void disguise();
    struct Part { scene::Mesh m; C3D_Tex* tex = nullptr; V3 at; V3 size = {1, 1, 1}; bool lit = true, shell = false, locks = false, glass = false, nose = false; };
    static constexpr int NA = 24, NT = 12;
    static constexpr float LOW = 2;                // how far round from the top anything it wears reaches
    void net(int spots);
    float out_[NT + 1][NA] = {}, raw[NT + 1][NA] = {}, must[NT + 1][NA] = {}; bool netted = false; int nets = 0;      // how far what it wears has to stretch, all round the head
    std::vector<Part> head;
    scene::Mesh tash; V3 tashAt, noseIs;         // of the disguise: it is stuck on, and twitches
    scene::Mesh hat, specs, tuck;                // tuck: what hair still shows under a cap
    std::vector<scene::Vert> hairV; std::vector<u16> hairI;          // the hair as it stands on this head: the cap presses it down
    std::vector<V3> shell;                       // everything a strap could lie on, three points a triangle
    size_t bare = 0;                             // so much of it is the head itself
    float reach(V3 from, V3 dir, bool skin = false) const;          // how far out that way the last of it is
    wardrobe::Made worn;                         // the hat's two parts
    Dangle dangle;                               // what moves by itself
    scene::Mesh along, combs;
    Regalia regalia;                             // what the hard badges won
    V3 lensAt[2], lensOut[2], crown[3];          // the glasses of the goggles, and three places on the cap, in the head's own units
    scene::Mesh sheen;                           // light on the cloth
    float stirred = 0;
    mutable float facing = 0;                    // as it was drawn last
    int with = -1;
    scene::Mesh suds;                            // clear bubbles on the foam
    scene::Mesh cloth, trail;                    // this frame's: the suit on the body; what hangs from the hat
    C3D_Tex weave = {}, glowing = {}, skin_ = {};      // the suit, what of it lights up, and what the hat is made of
    float spin = 0, glow = 0, eyeAt = 30, eyeWide = 11;
    int towel = -1; u32 rolled = 0;               // the name towel, for who goes about in it, and the colour of its edge
    int suit = -1, cap = -1, eyes = -1, acting = -1, acted = 0;
    float pop = 0;                               // what was just put on settles
    enum Face { OWN, SHUT, GLAD, SMILE, WORRY, FIERCE, WOW, DOUBT, SLY, FACES };
    Face face() const;                           // that goes with what it does just now
    static constexpr int BEAT = 24, ROUND = 128;            // frames: how long a move takes that has a beginning and an end
    struct Fleck { V3 p, v; int t = 0; u32 c = 0; } fleck[18];      // water and sand that a move throws about
    int nextFleck = 0;
    void toss(V3 p, V3 v, u32 c) { fleck[nextFleck++ % 18] = {p, v, 1, c}; }
    scene::Mesh flecks;
    V3 elbow[2] = {{-.8f, -.7f, -.35f}, {.8f, -.7f, -.35f}}, bent[2], fore[2];      // which way they point, and as they were drawn
    C3D_Tex masks[FACES] = {}, extra[6] = {};
    int nextra = 0;
    bool made = false;
#ifdef SELFTEST
public:
    static inline bool bodiless = false;
private:
#endif
    const MiiParts* from = nullptr;
    int todo = 0;                                // faces still to be painted: shut eyes and delight come a frame each later, the others when they are first made
    MiiLook look;
    Mood want = IDLE;
    float gx = 0, gy = 0;
    struct Spring { float x = 0, v = 0; void go(float to, float k, float c) { v += (to - x) * k; v *= c; x += v; } } hip[3], lean, bow, turn[3], hand[2][3], foot[2][3], squash, drag[2], slosh, bob, tight = {1, 0};
    int deep = 0, deepT = 0;
    float kick = 0;
    float y = 0, vy = 0, breath = 0;
    int t = 0, blink = 90, crouch = 0, glance = 60;
    float gazeX = 0, gazeY = 0;
    V3 palm[2] = {{-20, -30, 20}, {20, -30, 20}};      // where the hands were drawn
    float gripped = 0;
    int felt = 0, fedUp = 0, sulk = 0, watching = 0;      // frames: of the last poke, until all are forgiven, with its back to you, of a finger
    Spot spot = HEAD;
    float from_ = 0, lookX = 0, lookY = 0;
    Spring about;                                // 0: facing you, 1: its back
    scene::Mesh body;
    C3D_Mtx headM;
    float sx = 1, sy = 1;                        // build and height; the head stays the same
    V3 skull = {30, 34, 30};
    float skullY = 30;
    V3 locks;                                    // the hair: how far it stands off at the sides, and how far down from the middle it hangs
    V3 toHead(V3 p, V3 neck) const, fromHead(V3 p, V3 neck) const;      // from the body's units into the head's, as it is turned
    V3 offHead(V3 p, V3 neck, float room) const, offBody(V3 p, V3 hips, V3 neck, float room) const;
    void clear(V3& h, V3 hips, V3 neck) const;
    void mask(const MiiParts& p, Face f);
};

u32 shirtColor(int shirt);
bool chooseMii(MiiData& out);                     // the console's own Mii picker; false if they backed out
MiiLook lookOf(const void* data92);              // of a Mii that came over the air; the plain one if it is empty or damaged
constexpr int REGULARS = 10;
const MiiData& regular(int i);                    // our own Miis (tools/miis.py); the first three are the computer players
constexpr int RIVALCAP[3] = {0, 5, 7}, RIVALEYES[3] = {-1, 1, 3}, RIVALSUIT[3] = {wardrobe::LESSON, wardrobe::LANE, wardrobe::ROBE};      // from the kiosk's rows; the last cap cannot be bought
inline MiiLook rivalLook(int skill) { return MiiLook::of(regular(skill)); }
