#pragma once
// The first menu, a rack of glass tanks; today's plan in three glasses; the towel with the badges; and the cards that say what you just earned.
#include "vats.h"
#include "gfx.h"
#include "club.h"

struct Corners {                                  // the yellow corners round what is chosen glide from one to the next
    float x = 0, y = 0, w = 0, h = 0;
    void go(float X, float Y, float W, float H, float k = .34f) { x += (X - x) * k; y += (Y - y) * k; w += (W - w) * k; h += (H - h) * k; }
    void draw(int t) const;
};
class Rack {
public:
    enum { ENDLESS, MINUTES3, REPAIRS, PUZZLES, VERSUS, TODAY, BADGES, KIOSK, OPTIONS, N };
    static constexpr int NONE = -1, BACK = -2;
    bool init();
    void open();                                  // before it is seen
    int update(u32 down);                         // the one confirmed, or BACK
    void idle() { gauges(); vats.step(); }        // on its way out
    void draw() const;
    int pick = 0;
private:
    Vats vats;
    Corners frame;
    float dark[N] = {};                           // how dark the lettering is: white is lost on yellow and green sand
    float awake[4] = {};                          // the small ones: how much each moves about
    int t = 0, going = 0;
    void gauges();
};
class Today {
public:
    bool init();
    void open();
    bool update(u32 down);                        // true to go back
    void draw() const;
private:
    Vats vats;
    int t = 0;
};
class Towel {
public:
    void open();
    bool update(u32 down);
    void draw(const gfx::Picture& wall) const;
    int pick = 0;
    int secret() const { return side ? odd : -1; }      // the one looked at on the back; -1 on the front
    bool changed = false;                         // your Mii has put something on or off
private:
    bool side = false; int odd = 0; float roll = 0, down_ = 0, low = 0;      // down_: how far it is pulled up to see its end, and where that is going; it is pulled over the rail: 0 the front, 1 the back. Only for those who found something
    // Turned over, it is tugged round by its lower edge: the twist runs up to the rope, goes too far, and comes back
    static constexpr int ROWS = 108, ROW = 2;
    float turn[ROWS] = {}, spin[ROWS] = {};       // how far round each row of it is, and how fast it goes
    int wave = -1;                                // since the tug; -1: it hangs still
    mutable bool aim = false, flat = false;       // both sides are to be photographed; it is being, without its sway
    float shown = 1;                              // the frame round what is picked waits for the cloth
    struct Grain { float x, y, vx, vy; u32 c; } grain[56] = {};
    int grains = 0;
    void flip();
    void twist();
    void twisted() const;
    void front(float up) const;
    void face(float dy) const;
    void back(float dy) const;
    Corners frame;
    int t = 0, sewing = -1, at = 0;               // the badge that is being sewn on, and for how long
    u64 fresh = 0;                                // by badge, and then the secrets
    float sway(float y) const;
};
namespace news {
void add(const club::Report& r);
bool update(bool may, u32 down);                  // may: this is a moment for it. True: the finger was for the card, and for nothing behind it
bool pending();
void draw();
bool secret();                                    // the next one is about a secret: that is told on the spot
}
extern gfx::Picture clubArt;
u32 theDay();                                     // in days, on the console's clock
