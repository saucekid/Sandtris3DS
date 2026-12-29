#pragma once
// The longest chain once more, or the biggest clear. Somebody turns the valve the other way: the sand comes up off the floor, through the grate and back into
// the tank, until there is a piece again where there was a heap. Then it runs forward, slowly where it matters. Left and right wind it by hand.
// Everything that flies is where a formula says it is at that moment, so it can be stopped, and goes back the way it came.
#include "gfx.h"
#include "pump.h"
#include "reel.h"
#include "tank.h"
#include <functional>

class Rewind {
public:
    // Both are fed by the game while it goes on.
    void begin(const sand::Board& b) { big.start(b); links.start(b); }
    void see(const sand::Board& b, bool upside) { big.see(b, upside); links.see(b, upside); }
    void stop() { big.stop(); links.stop(); }
    bool init();
    void* room(size_t& n) const { n = most; return links_; }      // for somebody else, in a game that is not recorded
    bool ready() const { return flights && (big.have() || links.have()); }
    bool on() const { return stage != OFF; }
    bool shows() const { return stage >= RISE || other; }  // the tank is ours: what stands in it is `pic`
    bool going() const { return want != 0; }      // the wheel turns
    void start(Tank& tank, Pump& pump);
    void update(u32 down, float lean, Tank& tank, Pump& pump, bool floorClear);      // lean: -1 back .. 1 on, held
    void leave();
    bool leaving() const { return stage >= SINK; }
    bool over() const { return stage == GONE; }   // it has run out again; the results may come back
    void end(Tank& tank, Pump& pump);
    void draw(float x, float y) const;            // how much has gone, over the tank
    void line() const;                            // and on the lower screen: the whole run in a glass, and where it is
    bool cheers() const { return stage == WIND && ended > 0; }      // it has run to its end
    bool both() const { return big.have() && links.have(); }
    void pick(bool chain);                        // the other of the two: this one runs out, that one comes up
    bool touch(bool down, bool held, int x, int y);      // true: the finger is busy here
    bool over(int x, int y) const;                // is that on the glass or its wheel?
    bool atReal() const { return real; }          // as fast as it was played, and not slower where it drains
    bool dragged() const { return grab; }
    bool winds() const { return stage == WIND; }
    float night() const { return dark; }
    float wheel = 0;                              // how far the valve has been turned
    float pace() const { return speed; }
        sand::Board pic;
private:
    sand::Reel big, links{sand::Reel::CHAIN}, *r = &big;
    bool other = false;                           // on the way to the other one
    void* links_ = nullptr; size_t most = 0;
    enum Stage { OFF, WAIT, RISE, WIND, SINK, GONE } stage = OFF;
    enum { BACK = -1, STAND = 0, FORTH = 1 };
    struct Flight { u8 x, y, c, shade; u16 t, in, land; s16 to; };       // a grain: where and when it left, comes through below, and lies down
    static constexpr int MOST = 12000;
    Flight* flights = nullptr;
    u16* order = nullptr;                         // by when they land
    int n = 0, down_ = 0;                         // of these so many lie on the floor
    float c = 0, speed = 0, sunk = 0, dark = 0, vy = 0;
    int want = 0, t = 0, zero = 0, notch = 0;
    bool stamped = false;                         // the piece is among the grains
    float until = 1e9f;                           // what had not left by then stays
    float let = 0;                                // how far the glass has been let down
    static constexpr int LONG_ = 188, TALL = 44, LEFT = 119, TOP = 42;
    static constexpr float FAST = 26;             // ticks a frame, at most, after a finger
    gfx::Canvas print; bool inked[LONG_] = {};    // its picture, and which columns of it there are
    int column(int tick) const;
    void ink(int tick);
    bool real = false, grab = false, ran = false; float goal = 0, off = 0, hot = 0; int ended = 0;
    float mid = 0, mids[sand::Reel::MARKS] = {};  // the height the clear was at, and each of a chain
    void plan(const Pump& pump);
    void show();                                  // the board at c
    void stamp(bool in);
    float slow() const;                           // how fast it runs by itself, there
    void upper(const std::function<void(int, int, u16)>& dot) const;
    void lower(float at, float v, const std::function<void(int, int, u8)>& dot) const;
    int from(float at) const;                     // the first that may still be in the air
    void lie(Pump& pump, int most);
};
