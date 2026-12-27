#pragma once
// The inspection tag of the pump room: an enamel plate on a ball chain with the version of the game on it. It can be flicked and pulled
// about, and it feels the console lean. When there is a newer version a yellow one comes down the chain and lands on it.
// Tapped, it swings up to you and turns over: on its back is what there is to know about
// updates. Under it, on the same ring, hangs a plate for each version with what changed. They are flipped over the top, like a fan of colour cards.
// A download has a plate of its own that swings down over them, with a tank in it (spell.h).
#include "changes.h"
#include "scene.h"
#include "spell.h"
class Tag {
public:
    bool init();
    bool finger(bool down, bool held, float x, float y);      // on the lower screen; true while it is being held
    bool tapped() { const bool k = tap; tap = false; return k; }
    void open(bool on);
    void flip(int by);                            // to the next plate, or the one before
    int side(float x, float y) const;             // where a finger is on it: -1 left, 1 right, 0 beside it
    void get();                                   // the plate of the download comes down, and it starts
    void quit();                                  // stop it: the sand runs out, and the plate goes up again
    bool seen() const { return done >= 1 && rest > 80; }      // the stamp is on it, and there was time to read it
    int page() const { return at_ - 1; }          // -1 is the download, 0 the state of things
    bool isOpen() const { return up; }
    bool near() const { return big > .001f; }     // it is in front of everything else
    void step(float lean);                        // how the console is held, as the hall has it
    void draw() const;
private:
    static constexpr int N = 10;                  // the hook, the chain, and the middle of the plate
    struct Dot { float x, y, px, py; } d[N];
    scene::Mesh plate[2], word[2], number[2];
    float yaw = 0, vyaw = 0, slip = 0, vslip = 0, rock = 0, vrock = 0;      // it turns about the chain; how far the new one has come down; how that one sways on its own
    float gx = 0, gy = 0;
    int t = 0;
    bool grabbed = false, news = false, tap = false, up = false;
    int held_ = 0; float moved = 0, mx = 0, my = 0;               // a tap is short, and stays where it is
    float big = 0, stamp = 0, vstamp = 0;         // how far it has come; the stamp on its way down
    static constexpr int LINES = 9, PAGES = 2 + CHANGED;
    scene::Mesh back, tick, hot, rule, arrow, frame, glass;
    Spell spell;
    struct Page {
        struct Line { scene::Mesh m; float x, y; } line[LINES];
        int n = 0;
        float a = 0, v = 0;                       // how far it has been flipped, in half turns
    } page_[PAGES];
    int at_ = 1, wrote = -1, said = -1, shown = -1;                      // the plate on top; and what the first one says, which is written once for each state
    void put(Page& p, const char* s, int font, float x, float y, float most, u32 color, float side);
    bool leaving = false;
    int rest = 0, was = 0;
    float done = 0, vdone = 0;                    // the same stamp, for a download
    void stampDown(float& a, float& v);
    void write();
    void tell();
};
