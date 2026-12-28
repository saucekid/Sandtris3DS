#pragma once
// Two tanks side by side. The same screen is the lobby, the match and the result.
#include "below.h"
#include "play.h"
#include "session.h"
#include "tank.h"

class Versus {
public:
    int loose() const { return tank[0].loose + tank[1].loose; }
    int clearing(int k) const { return k ? s.theirs.clearT : s.mine.clearT; }
    bool init(Below* below, Wall* wall);
    void computer(int skill, u32 seed);
    void show(int which);                          // nobody plays: a bucket goes over (0), or one is coming and is made smaller (1), again and again
    bool showing = false;
    u8 press = 0;                                  // what is pressed in the show right now
    int shown() const { return (int)s.mine.ticks; }
    void online(sand::Link* link, bool host, u32 seed);
    // Waiting for somebody: you have the tank to yourself until they come, the other one says how they get in, and the room can be set up.
    enum Door { ROOM = 1, ANYONE, NEARBY };
    void open(Door d, u32 seed);
    bool alone() const { return door; }
    void sign(bool isOpen, const char* code);      // what the empty tank says: nothing until the pool is open
    void update(u32 down, u32 held, bool away);   // away: looking at the pause menu
    void drawTop(int eye);
    void drawBottom();
    bool live() const { return s.phase == sand::Phase::Countdown || s.phase == sand::Phase::Playing; }
    bool lost() const { return s.phase == sand::Phase::Lost; }
    bool canStop() const { return s.cpu || door; }         // only the computer waits for you
    bool waiting() const { return s.phase == sand::Phase::Lobby || (s.phase == sand::Phase::Result && after > 100); }
    bool back();                                   // B, with the rules open: the floats are back. False: B leaves
    const char* reason() const;
    void leave();
    const class Kiosk* kiosk = nullptr;            // has the towels
    void hangUp(u32 ms) { s.update(ms); }
    sand::Session s;
private:
    Below* below = nullptr;
    Wall* wall = nullptr;
    Tank tank[2];
    Sample sample[2];
    Takings takings;
    Pail pail;
    Gear gear;
    gfx::Picture frame;
    sand::Bot bot;
    int botSkill = -1, pours[2] = {}, after = 0, said = -1, theirSaid = -1, saidT[2] = {}, joy[2] = {}, lastCount = 0;
    u32 clock = 0;
    sand::Phase was = sand::Phase::Off;
    u16 theirName[11] = {};
    bool dressed = false, sorted = false;
    int shirt[2] = {};
    static constexpr int MOVE = 130;
    int doing[2] = {}, doT[2] = {}, wear[2][9] = {};      // a move, and for how long; what each has on from the kiosk, -1 for nothing
    int turn = 0;
    static constexpr int OPEN = -1;
    int door = 0, gone = 0, peek = 0;              // peek: how long the rules stay up in place of the floats; OPEN: until B
    bool usual = false;                            // against anyone: the usual rules, and nobody changes them
    bool lit = false, editing = false;             // lit: the empty tank has its words. editing: the buttons are on the rules
    u8 seen = 0xff;                                // the rules as they were a frame ago
    float hush = 0;                                // the light over your tank, turned down while the rules have the buttons
    float cloth = 1, clothV = 0;                   // the rival's towel, let down when they come
    void begin();
    void practise(u32 down, u8 in);
    void rule(u8 r);
    bool runOut();                                 // the sand of the warm-up leaves; true once it has
    void meet();
    void emote(int k, int e);
    int rival = 0;                                             // which computer player
    int botSay = 0, reply = -1, replyT = 0;                    // the computer answers, after a moment

    static void theirTick(void* self, const sand::Board& b);
};
extern const u16* yourName();
