#pragma once
// One player at the tank.
#include "basins.h"
#include "below.h"
#include "bot.h"
#include "coach.h"
#include "lessons.h"
#include "puzzle.h"
#include "shows.h"
#include "fight.h"
#include "tally.h"
#include "rewind.h"
#include "sample.h"
#include "takings.h"
#include "tank.h"

// Sounds for what a board just did. A rival's are quieter, and come from their side.
void cue(const sand::Board& b, bool rival);
// The music follows a board: how high the sand is, what was just drained, what hangs overhead, how long is left.
void score(const sand::Board& b, int ticksLeft = -1);
// The lane ropes a tank hangs between, in the colours from the kiosk, over the red and white ones in the picture.
namespace ropes {
bool init();
void draw(int tank, int which, float alpha = 1);       // tank: 0 the single one, 1 and 2 in versus; which: 0 or none leaves them red
}
// The wall behind the tanks: light off the water next door, a cloud now and then, the flags.
class Wall {
public:
    bool init();
    void draw(float hour, u32 t);                 // hour: 0 day, 1 evening, 2 night
    void flags(u32 t, float up = 0);                            // the line of them, strung across in front of the tanks
private:
    gfx::Picture wall[3], ripple;
};

class Play {
public:
    enum Mode { ENDLESS, TIMED, LESSON, REPAIR, FIRST, PUZZLE };      // LESSON plays itself; FIRST is the first swim, see core/lessons.h
    bool init(Below* below, Wall* wall);
    void start(u32 seed, Mode m);
    void update(u32 down, u32 held);
    void leave();
    void deepest();                               // how deep you got goes into the save
    void drawTop(int eye, bool paused = false);            // paused: everything stays in sight, a little darker
    void drawBottom();
    bool finished() const { return ended > 170; } // the tank has drained and shows the result
    bool ending() const { return ended; }
    // The biggest clear again, from the results
    bool canReplay() const { return ended > 230 && ended < 1 << 28 && !again_.on() && again_.ready() && replays(); }
    bool replays() const { return mode == ENDLESS || mode == TIMED; }      // a repair is about the boss, and that is not in it
    bool replaying() const { return again_.on(); }
    void replay();
    void replayed() { again_.leave(); }
    const Rewind& reel() const { return again_; }
    Mode mode = ENDLESS;
    sand::Board b;
    sand::Bot bot;
    sand::Boss foe;
    int which = 0;                                // which boss, in REPAIR
    bool fixed() const { return mode == REPAIR && fight.ready() && foe.phase == sand::Boss::BEATEN && !foe.going; }
    int lesson = 0, round = 0;                    // which one is being shown, and for the how manieth time
    bool swum() const { return mode == FIRST && swim.stage == sand::Lessons::DONE && swim.at == sand::Lessons::COUNT - 1 && swim.t > 200; }
    static float veil(int t, int length);         // a show starts out of the dark and ends in it
    // PUZZLE: core/puzzle.h. Nothing in it pays or counts anywhere else; what has been solved is in a file of its own.
    sand::Solving quest; int no = 0;              // which one, from 0
    Basins basins;                                // and the wall they are chosen from
    bool atWall() const { return mode == PUZZLE && choosing && !basins.rinsing(); }      // nothing runs or rinses
    bool puzzling() const { return mode == PUZZLE && !choosing && !solved(); }
    bool quits = false;                           // back to the menu
    void choose();                                // the wall comes down again
    void startOver();                              // the sand runs backwards
    bool again = false;                           // the first swim, for somebody who has had theirs
    Coach coach;                                  // the one button on the lower screen
    int airs() const { return lesson == 0 ? 560 : lesson == 1 ? 270 : lesson == 2 ? 275 : 330; }      // how long each show runs
private:
    int aired = 0; bool freeze = false;           // how far it is; it stands still for a look
    int verdict = 0;                              // frames since it was won or lost
    bool solved() const { return quest.state == sand::Solving::WON; }
    bool choosing = false, eager = false;         // at the wall; the chosen one is played as soon as its heap lies still
    float wallUp = 0, swapV = -1, flood = 0;      // how far up the wall is; how fast one heap makes way for the next, or -1; the water in the tank
    void openPuzzles(); u8 puzzle(u32 down, u8 in);
    const char* wish() const; void drawFlood() const, drawPuzzle();
    void splash(); float pouring = 0;             // sand coming in, in the first swim
    Below* below = nullptr;
    Wall* wall = nullptr;
    Tank tank;
    gfx::Picture frame;
    Gear gear;
    Fight fight;
    Tally tally;
    bool fighting = false, paid = false;          // a boss is here
    sand::Turns turns; int coming = 0;            // ENDLESS: whose turn it is next
    int due = 5, met = 0;                         // ENDLESS: the depth the next one comes at, and the one it came at
    void host(); void meet(); void part();
    int took = 0;                                 // frames the fight has lasted
    float deep = 1;                               // how far down the shaft behind the sand is
    float hurried = 0; bool fast = false;         // X while something mends: three times as fast, up to the results; and the strip that says so
    void step(u32 down, u32 held);
    bool mending() const;
    float prompt = 0;                             // the strip with the last move, on its way up
    int botSkill = -1;
    float dusk = 0, shownScore = 0;
    u32 clock = 0;
    int count = 0, left = 0, ended = 0, glanced = 0, joy = 0;
    bool record = false, told = false, sorted = false;
    s32 oldBest = 0;
    void end();
    Rewind again_; void rewind(u32 down, u32 held);
    void results();
    Sample sample;
    Takings takings;                              // what was drained, by colour, once it is over
    u8 teach();
    sand::Lessons swim;
    float lamps[3] = {};                          // how much light is on: beside the tank, in the pump room, everywhere
    int lit = 0, strikes = 0;                     // lessons done; frames since the last lamp was switched on
    void wake(u8 in);
    void dark() const;
    void place() const;
};
