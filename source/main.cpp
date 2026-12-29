#include "film.h"
#include "controls.h"
#include "watch.h"
#include "gfx.h"
#include "hall.h"
#include "play.h"
#include "shelf.h"
#include "audio.h"
#include "save.h"
#include "lanes.h"
#include "repairs.h"
#include "tag.h"
#include "updater.h"
#include "clubhouse.h"
#include "kiosk.h"
#include "net.h"
#include "versus.h"
#include "signs.h"
#include "selftest.h"
#include "stick.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <malloc.h>

#ifdef SELFTEST
void Below::cast(int k, MiiLook* l, int& cap, int& eyes, int& suit) {
    const int pair = test::value("pair", 0);
    if (!pair) return;
    static MiiLook two[2]; static bool have = false;
    if (!have) { have = true; for (int i = 0; i < 2; i++) if (FILE* f = std::fopen(i ? "sdmc:/sandtris/cast1.mii" : "sdmc:/sandtris/cast0.mii", "rb")) { MiiData d; if (std::fread(&d, sizeof d, 1, f) == 1) two[i] = MiiLook::of(d); std::fclose(f); } }
    const int who = (k + pair - 1) & 1;
    if (l) *l = two[who];
    cap = who ? 10 : 8; suit = who ? 6 : 0; eyes = -1;
}
#endif
namespace {
// Between scenes a curtain of sand comes down over both screens, and runs out at the bottom.
struct Curtain {
    float head[100], tail[100], seam[100][4];     // seam: where each colour ends, as a part of the whole
    int t = -1;
    Curtain() { for (int k = 0; k < 100; k++) for (int b = 0; b < 4; b++) seam[k][b] = b == 3 ? 1 : (b + 1 + .09f * std::sin(k * .11f + b * 2 + 2)) / 4; }
    void drop() { t = 0; for (int i = 0; i < 100; i++) { const float w = 26 * std::sin(i * .09f + 1) + 11 * std::sin(i * .23f); head[i] = -50 - w - std::rand() % 6; tail[i] = -720 - 24 * std::sin(i * .07f + 4) - 9 * std::sin(i * .29f) - std::rand() % 6; } }
    bool step() {                                  // true on the frame when everything is hidden
        if (t < 0) return false;
        for (int i = 0; i < 100; i++) { head[i] += 9 + t * .32f; tail[i] += 9 + t * .32f; }
        t++;
        const bool full = t == 38;
        if (t > 90) t = -1;
        return full;
    }
    void draw(int x0, int columns, float up) const {
        if (t < 0) return;
        static const u32 c[4] = {0xFF3A4BFF, 0xFF1FC6FF, 0xFFFF6D3D, 0xFF5AD63C};
        // All of the sand first and then all of the loose grains: going to and fro between pictures and plain colour is what
        // costs, and with 3D on it once filled 94% of the room for the GPU's commands.
        for (int i = 0; i < columns; i++) {
            const int k = i + x0;
            const float y0 = tail[k] - up, y1 = head[k] - up;
            if (y1 <= 0 || y0 >= 240) continue;
            float a = y0;
            for (int b = 0; b < 4; b++) {
                const float e = y0 + (y1 - y0) * seam[k][b];
                if (e > 0 && a < 240) gfx::strip(SPR_SAND_1 + b, k * 5, i * 4, a, 4, e - a);
                a = e;
            }
        }
        for (int i = 0; i < columns; i++) {
            const int k = i + x0;
            const float y1 = head[k] - up;
            if (y1 < 240 && y1 > -70) for (int j = 1; j < 5; j++) gfx::rect(i * 4 + (j * 7 + k) % 4, y1 + j * j * 4 + k % 5, 1, 2, c[3]);
        }
    }
};

enum Screen { TITLE, MENU, OPTIONS, VERSUS, SKILL, NEARBY, HOSTING, LOOKING, ONLINE, CALLING, TROUBLE, HOWTO, SOLO, DUEL, REPAIRS, KIOSK, TODAY, TOWEL, ERASE, CONTROLS };

Hall hall;
Wall wall;
Below below;
Play play;
Versus versus;
Controls controls;
Lanes lanes;
Signs signs;
Kiosk kiosk;
Rack rack;
Today today;
Towel towel;
Repairs repairs;
Tag tag;
Curtain curtain;

Screen now = TITLE, next = TITLE, back = VERSUS;
Play::Mode mode = Play::ENDLESS;
constexpr int BUCKETS = 4, SHOWN = 620;       // the last page of how to play, and how long its show runs
int bucket = 0;
int skill = 0, page = 0, since = 0, dive = 0, leaving = 0, looked = 0, warm = 0, keep[19] = {}, holding = 0;
bool paused = false;
// From the title to the menu and back is one move: this counts its frames, up or down.
constexpr int WAY = 66;
int way = 0;
float part(int from, int to) { const float u = std::clamp((way - from) / (float)(to - from), 0.f, 1.f); return u * u * (3 - 2 * u); }
char note[4][28] = {}, trouble[64] = "";

Screen home() { return mode == Play::REPAIR ? REPAIRS : MENU; }      // where a solo game was chosen
u32 fate() { return (u32)test::value("seed", (int)(svcGetSystemTick() >> 4)); }
bool inHall(Screen s) { return s < HOWTO || s == REPAIRS || s >= KIOSK; }
bool lists(Screen s) { return s == OPTIONS || s == ERASE || s == VERSUS || s == SKILL || s == NEARBY || s == ONLINE || s == LOOKING; }
// The rack is on one floor and what it leads to on the next: between them everything rides up or down.
constexpr int LIFT = 22;
int lift = 0;
Screen from = MENU;
bool floorOf(Screen s) { return s == MENU; }

void commas(char* out, size_t cap, int v) {
    if (v < 1000) std::snprintf(out, cap, "%d", v);
    else if (v < 1000000) std::snprintf(out, cap, "%d,%03d", v / 1000, v % 1000);
    else std::snprintf(out, cap, "%d,%03d,%03d", v / 1000000, v / 1000 % 1000, v % 1000);
}

u32 mended() { return save.fixed | (u32)test::value("mended", 0); }

void listLanes(bool fresh) {
    Lane l[7];
    int n = 0;
    auto add = [&](const char* name, int color, int beads = -1, const char* say = nullptr) { l[n++] = {name, color, beads, say}; };
    if (paused) {
        add("KEEP GOING", 4);
        if (now == SOLO) add("START OVER", 2);
        if (now == SOLO && mode == Play::PUZZLE) add("OTHER PUZZLES", 3);
        add("LEAVE", 1);
    } else switch (now) {
    case VERSUS: add("THE COMPUTER", 2); add("NEARBY", 1); add("ONLINE", 3); add("BACK", 4); break;
    case SKILL: add("PADDLER", 4); add("SWIMMER", 3); add("CHAMPION", 1); add("BACK", 2); break;
    case NEARBY: add("OPEN A POOL", 1); add("FIND A POOL", 3); add("BACK", 2); break;
    case ONLINE: add("ANYONE", 3); add("MAKE A ROOM", 1); add("ENTER A CODE", 4); add("BACK", 2); break;
    case LOOKING:
        for (int i = 0; i < net::found(); i++) {
            const u16* u = net::at(i).name;
            int k = 0;
            for (; k < 10 && u[k]; k++) { const u16 c = u[k] >= 'a' && u[k] <= 'z' ? u[k] - 32 : u[k]; note[i][k] = c > 32 && c < 91 ? (char)c : c == 32 ? ' ' : '-'; }
            note[i][k] = 0;
            add(k ? note[i] : "SOMEBODY", i % 4 + 1);
        }
#ifdef SELFTEST
        for (int i = 0; i < test::value("pools", 0); i++) if (n < 4) add("WWWWWWWWWW", i % 4 + 1);
#endif
        add("BACK", 2);
        break;
    case OPTIONS:
        add("MUSIC", 3, save.music); add("SOUNDS", 1, save.effects);
        add("CONTROLS", 2, -1, save.keys.usual() ? nullptr : "YOURS");
        add("YOUR MII", 4, -1, save.hasMii == 1 ? nullptr : "NOT CHOSEN YET");
        add("HOW TO PLAY", 1);
        add("SERVER", 2, -1, save.server[0] ? "YOUR OWN" : net::everybodys() ? "DEFAULT" : "NOT SET");
        add("RESET PROGRESS", 1);
        break;                                                      // (B goes back: with a lane for it they would be too thin)
    case ERASE: add("KEEP IT ALL", 3); add("ERASE IT ALL", 1, -1, "HOLD"); break;
    default: return;
    }
    if (fresh) lanes.show(l, n, std::min(keep[now], n - 1)); else lanes.refresh(l, n);
}

void go(Screen s) {
    keep[now] = lanes.pick;
    if (inHall(now) && inHall(s) && now != TITLE && floorOf(now) != floorOf(s)) { lift = LIFT; from = now; }
    if (s == MENU && now == TITLE) rack.open();
    if (s == TODAY || s == MENU) save.club.today(theDay());
    if (s == TODAY) today.open();
    if (s == TOWEL) towel.open();
    if (s == CONTROLS) controls.open();
    if (s == REPAIRS) repairs.open(mended());
    now = s;
    since = 0;
    listLanes(true);
}
void curtainTo(Screen s) { if (curtain.t < 0) { next = s; curtain.drop(); } }

float turned = 0, vturned = 0, lit[2] = {}, hint = 0;            // your Mii on its block, turned by L and R; the two buttons beside it
float pair = 0;                                                  // 0: your block stands alone; 1: it has moved over for the other one
float beside() { return pair * pair * (3 - 2 * pair); }
bool paired(Screen s) { return s == VERSUS || s == SKILL || s == TROUBLE; }
int rest = 0;

void dressYou(const MiiLook& l) { below.dress(0, l, locker::crown(save.locker.worn(locker::HEAD), save.locker.hatWorn()), locker::known(locker::EYES, save.locker.worn(locker::EYES)), locker::known(locker::SUITS, save.locker.worn(locker::SUITS)), locker::known(locker::ALONG, save.locker.worn(locker::ALONG)), locker::known(locker::TOWELS, save.locker.worn(locker::TOWELS))); }
void pickMii() {
    if (chooseMii(save.mii)) { save.hasMii = 1; dressYou(MiiLook::of(save.mii)); snd::play(SFX_JOIN); }
    else if (!save.hasMii) save.hasMii = 2;                    // asked once, not every time
    storeSave();
}
bool typed(char* out, int cap, const char* hint, const char* was, int least) {
    static SwkbdState k;
    swkbdInit(&k, SWKBD_TYPE_WESTERN, 2, cap - 1);
    swkbdSetHintText(&k, hint);
    swkbdSetInitialText(&k, was);
    swkbdSetValidation(&k, least ? SWKBD_NOTEMPTY_NOTBLANK : SWKBD_ANYTHING, 0, 0);
    char s[64] = "";
    if (swkbdInputText(&k, s, std::min<int>(cap, sizeof s)) != SWKBD_BUTTON_RIGHT) return false;
    std::snprintf(out, cap, "%s", s);
    return true;
}
void setServer() {
    char s[64], was[72];
    std::snprintf(was, sizeof was, save.server[0] ? "%s:%d" : "", save.server, save.port);
    if (!typed(s, sizeof s, "address or address:port", was, 0)) return;
    save.port = 29470;
    if (char* c = std::strrchr(s, ':')) { const int p = std::atoi(c + 1); if (p > 0 && p < 65536) save.port = (u16)p; *c = 0; }
    char* a = s;
    while (*a == ' ') a++;
    for (char* e = a + std::strlen(a); e > a && e[-1] == ' ';) *--e = 0;
    std::snprintf(save.server, sizeof save.server, "%s", a);
    storeSave();
}
void call(const char* want) {
    const char* server = save.server;
    if (test::value("local", 0)) { server = "127.0.0.1"; save.port = 29470; }
    if (!server[0] && !net::everybodys()) { std::snprintf(trouble, sizeof trouble, "SET A SERVER IN OPTIONS FIRST."); back = VERSUS; go(TROUBLE); return; }
    net::online(server, save.port, want);
    back = ONLINE;
    if (want[0] == 'J') { go(CALLING); return; }       // they are waiting for you: no time to warm up
    warm = want[0] == 'M' ? Versus::ROOM : Versus::ANYONE;
    curtainTo(DUEL);
}
void giveUp(const char* why, Screen to) { net::close(); std::snprintf(trouble, sizeof trouble, "%s", why); back = to; go(TROUBLE); }

// How to play: five shows that run by themselves. The last one is a match.
constexpr int PAGES = 5;
void turnTo(int p) {
    if (page == BUCKETS && versus.showing) versus.leave(), below.cast(1), below.pump.reset(), dressYou(save.hasMii == 1 ? MiiLook::of(save.mii) : MiiLook{});
    page = p; since = 0;
    if (p == BUCKETS) versus.show(bucket = 0); else play.lesson = p, play.round = 0, play.start(3, Play::LESSON), below.clear();      // the match had the clock and the depth scale down there: they are gone at once
}
// The curtain has closed over both screens: change what is behind it.
void arrive() {
    paused = false;
    const bool wasOut = !inHall(now);
    if (versus.showing) versus.leave(), dressYou(save.hasMii == 1 ? MiiLook::of(save.mii) : MiiLook{});      // the last page of how to play
    now = next;
    since = 0;
    hall.sense(inHall(now));
    if (inHall(now)) {
        pair = paired(now);
        if (wasOut) { below.cast(1); below.pump.reset(); below.works.clock = false; }
        hall.home(); hall.pile(test::value("drained", save.drained));
        hall.menu = now != TITLE;
        way = now == TITLE ? 0 : WAY;
        if (now == KIOSK) kiosk.open();
        save.club.today(theDay());
        if (now == MENU) rack.open();
        if (now == TODAY) today.open();
        if (now == TOWEL) towel.open();
        if (now == CONTROLS) controls.open();
        if (now == REPAIRS) repairs.open(mended());
        snd::song(SONG_MENU);
        listLanes(true);
        return;
    }
    hall.home(); hall.pile(test::value("drained", save.drained));
    if (now == SOLO || now == HOWTO) below.cast(1);
    if (now == SOLO) play.start(fate(), mode);
    if (now == HOWTO) turnTo(page);
    if (const int k = test::value("warm", 0)) warm = k;                      // (only in the self-test)
    if (now == DUEL && warm) versus.open((Versus::Door)warm, fate()), warm = 0;
    else if (now == DUEL) { if (net::link()) versus.online(net::link(), net::hosting(), fate()); else versus.computer(skill, fate()); }
    snd::song(now == HOWTO ? SONG_MENU : SONG_NONE);
}

void chosen(int i) {
    if (i == Lanes::NONE) return;
    if (paused) {
        if (i == 0 || i == Lanes::BACK) { paused = false; snd::muffle(false); return; }
        if (now == SOLO && mode == Play::PUZZLE && i < 3) { paused = false; snd::muffle(false); if (i == 1) play.startOver(); else play.choose(); return; }
        if (now == SOLO && i == 1) { snd::muffle(false); play.leave(); storeSave(); curtainTo(SOLO); return; }
        snd::muffle(false);
        if (now == DUEL) versus.leave(), leaving = 12; else play.leave();
        storeSave();
        curtainTo(now == DUEL ? VERSUS : home());
        return;
    }
    const bool out = i == Lanes::BACK || (now != MENU && now != REPAIRS && i == lanes.n - 1);
    switch (now) {
    case MENU:
        if (i == Rack::BACK) { hall.menu = false; now = TITLE; since = 0; }
        else if (i <= Rack::MINUTES3 || i == Rack::PUZZLES) { mode = i == Rack::PUZZLES ? Play::PUZZLE : (Play::Mode)i; dive = 24; hall.dive(); snd::play(SFX_DIVE); next = SOLO; }
        else if (i == Rack::KIOSK) curtainTo(KIOSK);
        else go(i == Rack::REPAIRS ? REPAIRS : i == Rack::VERSUS ? VERSUS : i == Rack::TODAY ? TODAY : i == Rack::BADGES ? TOWEL : OPTIONS);
        break;
    case REPAIRS: if (out) go(MENU); else { mode = Play::REPAIR; play.which = i; dive = 24; hall.dive(); snd::play(SFX_DIVE); next = SOLO; } break;
    case VERSUS: if (out) go(MENU); else go(i == 0 ? SKILL : i == 1 ? NEARBY : ONLINE); break;
    case SKILL: if (out) go(VERSUS); else { skill = save.skill = (u8)i; storeSave(); curtainTo(DUEL); } break;
    case NEARBY:
        if (out) go(VERSUS);
        else if (i == 0) { net::host(yourName(), (const u8*)&save.mii, save.wins); back = NEARBY; warm = Versus::NEARBY; curtainTo(DUEL); }
        else { looked = 0; net::scan(); go(LOOKING); }
        break;
    case LOOKING:
        if (out) { net::close(); go(NEARBY); }
        else if (i < net::found()) { net::join(i); back = NEARBY; go(CALLING); }
        break;
    case ONLINE:
        if (out) go(VERSUS);
        else if (i == 0) call("ANY");
        else if (i == 1) call("MAKE");
        else {
            char c[8] = "", w[16];
            if (const int v = test::value("code", 0)) std::snprintf(c, sizeof c, "%d", v);
            else if (!typed(c, 5, "4 letters", "", 1)) { listLanes(true); break; }
            for (char& q : c) if (q >= 'a' && q <= 'z') q -= 32;
            std::snprintf(w, sizeof w, "JOIN %s", c);
            call(w);
        }
        break;
    case OPTIONS:
        if (out) { storeSave(); go(MENU); }
        else if (i == 2) go(CONTROLS);
        else if (i == 3) { pickMii(); listLanes(true); }
        else if (i == 4) page = 0, curtainTo(HOWTO);
        else if (i == 5) { setServer(); listLanes(true); }
        else if (i == 6) keep[ERASE] = holding = 0, go(ERASE);
        break;
    case ERASE: if (out || i == 0) go(OPTIONS); break;      // the other lane is not chosen, it is filled: see step()
    default: break;
    }
}

void step(u32 down, u32 held) {
    since++;
    net::update();
    if (leaving && --leaving == 0) net::close();
    if (leaving) versus.hangUp((u32)osGetTime());
    below.leap = 0;                                // in a game it stands on its block
    if (inHall(now)) {
        const int was = way;
        way = std::clamp(way + (now == TITLE ? -1 : 1), 0, WAY);
        const float u = std::max(0, way - 9) / 24.f;
        hall.room = part(3, 21);
        below.leap = 250 * u * (1.35f - .35f * u);
        if (was < way && way == 9) snd::play(SFX_LEAP);
        if (was != way && way == (was < way ? WAY - 6 : 8)) { snd::play(SFX_HOP); below.mii[0].hop(.3f); }      // lands
        hall.update();
        if (now == TITLE || way) tag.step(hall.tilt());
        int x; u8 c;
        while (hall.takeDrop(x, c)) if (now == TITLE) below.pump.drop(std::clamp(x - 100, 0, 119), c, 3);
        below.update(false);
    }
    if (dive && --dive == 0) curtainTo(next);
#ifdef SELFTEST
    if (redress && test::value("pair", 0)) { redress = false; int c, e, w; Below::cast(0, nullptr, c, e, w); below.mii[0].wear(c, e, w); }
#endif
    if (redress) redress = false, below.mii[0].wear(locker::crown(save.locker.worn(locker::HEAD), save.locker.hatWorn()), locker::known(locker::EYES, save.locker.worn(locker::EYES)), locker::known(locker::SUITS, save.locker.worn(locker::SUITS)), locker::known(locker::ALONG, save.locker.worn(locker::ALONG)), locker::known(locker::TOWELS, save.locker.worn(locker::TOWELS)));
    if (curtain.t >= 0 && curtain.t < 38) down = 0;
    if (dive) down = 0;
    static bool onCard = false;                                          // a finger that came down on a card stays the card's until it is lifted
    if (!((down | held) & KEY_TOUCH)) onCard = false;
    if (news::update(curtain.t < 0 && !paused && !lift && !dive && (inHall(now) ? (now == TITLE ? !way && !tag.isOpen() && news::secret() : now != TOWEL && way == WAY) : now == SOLO ? (play.finished() && !play.replaying()) || play.atWall() : now == DUEL && versus.waiting()), down)) onCard = true;
    if (onCard) down &= ~(u32)KEY_TOUCH, held &= ~(u32)KEY_TOUCH;
    if (lift) {
        down = 0;
        if (--lift && from == MENU) rack.idle();
        else if (lift && from == REPAIRS) repairs.idle();
    }
    int pick = Lanes::NONE;
    if (now == MENU) pick = rack.update(down);
    if (now == REPAIRS) pick = repairs.update(down);
    if (paused || lists(now)) {
        u32 may = down;
        if (now == ERASE && lanes.pick == 1) {      // nothing goes at one press: the lane has to run full first, and lets go of its sand when you do
            touchPosition p;
            const bool low = (held | down) & KEY_TOUCH && test::touch(p) && p.py > 56, on = curtain.t < 0 && (held & KEY_A || low);
            may &= ~(u32)(KEY_A | KEY_START); if (low) may &= ~(u32)KEY_TOUCH;
            if (on) { if (++holding % 14 == 1) snd::play(SFX_FLICK, .7f, .7f + holding * .005f); } else if (holding && curtain.t < 0) holding = 0, lanes.spill(), snd::play(SFX_STEP);
            lanes.fill = holding / 150.f;
            if (on && holding == 150) { eraseSave(); snd::play(SFX_DIVE); below.mii[0].hop(1.6f); for (int& k : keep) k = 0; curtainTo(MENU); }
        } else holding = 0, lanes.fill = -1;
        pick = lanes.update(may);
        if (now == OPTIONS && lanes.turned && lanes.pick < 2) {
            u8& v = lanes.pick ? save.effects : save.music;
            v = (u8)std::clamp(v + lanes.turned, 0, 5);
            snd::volumes(save.music, save.effects);
            listLanes(false);
        }
    }
    // L and R turn your Mii on its block, so that a hat can be seen from behind. Left alone it comes round again, the short way.
    {
        const bool may = inHall(now) && now != TITLE && now != CONTROLS && way == WAY && !(now == KIOSK && kiosk.takesLR());
        const int push = may ? !!(held & KEY_L) - !!(held & KEY_R) : 0;
        rest = push ? 0 : rest + 1;
        vturned += push * .0075f;
        if (!push && (!may || rest > 240)) { const float home = std::remainder(turned, 2 * (float)M_PI); turned = home; vturned -= home * .0040f; }
        vturned *= .90f;
        turned += vturned;
        for (int k = 0; k < 2; k++) lit[k] += ((held & (k ? KEY_R : KEY_L) && may ? 1.f : 0.f) - lit[k]) * .35f;
        const bool shown = may && pair < .1f && !paired(now) && !dive && !(curtain.t >= 0 && !inHall(next));
        hint += ((shown ? 1.f : 0.f) - hint) * (shown ? .12f : .24f);
        pair = std::clamp(pair + (paired(now) ? .045f : -.045f), 0.f, 1.f);
    }
    static const Mii::Mood moods[7] = {Mii::IDLE, Mii::LOOK, Mii::CHEER, Mii::BRACE, Mii::POINT, Mii::SMUG, Mii::SET};
    if (inHall(now)) below.mii[0].mood(now == VERSUS || now == SKILL ? Mii::POINT : way && way < 11 ? Mii::SET : way && way < WAY - 6 ? Mii::CHEER : now == TITLE ? moods[test::value("mood", 0)] : Mii::IDLE);
    switch (now) {
    case TITLE:
        if (!way) {                                                     // three things nobody is told about (club.h)
            static int alone = 0, over = 0;
            if (alone = down | held || tag.isOpen() ? 0 : alone + 1; alone == test::value("alone", club::ALONE * 3600)) found(club::STILL);
            if (over = std::fabs(hall.tilt()) > .98f ? over + 1 : 0; over == 120) found(club::SPILT);
            if (below.mii[0].sulking()) found(club::SULK);
        }
        if (tag.isOpen()) {                                             // its back is the update menu
            const updater::State u = updater::state();
            if (tag.page() < 0) {                                       // the download
                const updater::Job j = updater::job();
                if (j == updater::GOT) { if (tag.seen() && down & (KEY_A | KEY_B | KEY_START | KEY_TOUCH)) snd::play(SFX_YES), updater::close(); }
                else if (j == updater::BROKE && down & KEY_A) snd::play(SFX_YES), tag.get();
                else if (down & (KEY_B | (j == updater::BROKE ? (u32)KEY_TOUCH : 0u))) tag.quit();      // a stray touch does not stop one
                break;
            }
            if (!tag.page() && u == updater::NEWER && updater::canGet() && down & (KEY_A | KEY_START)) snd::play(SFX_YES), tag.get();
            else if (!tag.page() && down & (KEY_A | KEY_START) && (u == updater::SAME || u == updater::FAILED)) { snd::play(SFX_YES); updater::start(); }
            else if (down & (KEY_RIGHT | KEY_R)) tag.flip(1);
            else if (down & (KEY_LEFT | KEY_L)) tag.flip(-1);
            else if (touchPosition at; down & KEY_TOUCH && test::touch(at) && tag.side(at.px, at.py)) tag.flip(tag.side(at.px, at.py));
            else if (down & (KEY_B | KEY_TOUCH)) tag.open(false);
            break;
        }
        if (tag.tapped() || (down & KEY_X && !way)) { tag.open(true); break; }
        if (touchPosition at; tag.finger(down & KEY_TOUCH, !way && held & KEY_TOUCH && test::touch(at), at.px, at.py)) down &= ~KEY_TOUCH;
        if (touchPosition at; !way && test::touch(at) && !(play.replaying() && (play.reel().dragged() || play.reel().over(at.px, at.py))) && below.finger(down & KEY_TOUCH, true, at.px, at.py)) down &= ~KEY_TOUCH;      // a poke, not a start
        if (down & (KEY_A | KEY_START | KEY_TOUCH)) {
            snd::play(SFX_YES);
            hall.knock(.02f);
            if (!save.hasMii && !test::value("nomii", 0)) pickMii();
            if (!save.taught) { mode = Play::FIRST; play.again = false; curtainTo(SOLO); break; }      // the pool is still shut: see Play::wake
            hall.menu = true;
            hall.heave();
            go(MENU);
        } else if (down & (KEY_LEFT | KEY_RIGHT | KEY_L | KEY_R | KEY_UP | KEY_DOWN)) { hall.knock(.014f); snd::play(SFX_KNOCK); }
        break;
    case LOOKING:
        if (net::state() == net::FAILED) giveUp(net::trouble(), NEARBY);
        else if (net::state() == net::IDLE && pick == Lanes::NONE && since % 90 == 0) net::scan();
        if (net::state() == net::IDLE && net::found() != looked) { looked = net::found(); listLanes(true); snd::play(SFX_JOIN); }
        break;
    case HOSTING: case CALLING:
        if (net::state() == net::READY) { snd::play(SFX_JOIN); curtainTo(DUEL); }
        else if (net::state() == net::FAILED) giveUp(net::trouble(), back);
        else if (down & (KEY_B | KEY_TOUCH) && curtain.t < 0) { snd::play(SFX_BACK); net::close(); go(back); }
        break;
    case TROUBLE:
        if (since == 1) snd::play(SFX_NO);
        if (down & (KEY_A | KEY_B | KEY_START | KEY_TOUCH)) go(back);
        break;
    case TODAY: if (today.update(down)) go(MENU); break;
    case CONTROLS: if (curtain.t < 0 && since > 1 && controls.update(save.keys.menu(down), held, lanes)) go(OPTIONS); if (controls.hops) controls.hops = 0, below.mii[0].hop(.7f); break;
    case TOWEL: if (towel.update(down)) go(MENU); if (towel.changed) towel.changed = false, redress = true; break;
    case KIOSK: if (curtain.t < 0 || curtain.t >= 38) { if (kiosk.update(curtain.t >= 0 ? 0 : down, held, below.mii[0], below.mii[1])) curtainTo(MENU); } break;
    case HOWTO:
        if (page == BUCKETS) { versus.update(0, 0, false); if (versus.shown() > SHOWN) versus.leave(), versus.show(bucket ^= 1); }
        else play.update(0, 0);
        if (curtain.t >= 0) break;
        if (down & (KEY_A | KEY_RIGHT | KEY_TOUCH)) { if (page < PAGES - 1) snd::play(SFX_FLICK), turnTo(page + 1); else if (!(down & KEY_RIGHT)) snd::play(SFX_YES), curtainTo(OPTIONS); }
        else if (down & KEY_LEFT && page) snd::play(SFX_FLICK), turnTo(page - 1);
        else if (down & KEY_X) { snd::play(SFX_YES); mode = Play::FIRST; play.again = true; curtainTo(SOLO); }
        else if (down & KEY_B) { snd::play(SFX_BACK); curtainTo(OPTIONS); }
        break;
    case SOLO:
        if (paused || curtain.t >= 0) break;
        if (play.replaying()) {
            play.update(down, held);
            if (down & KEY_B) { snd::play(SFX_BACK); play.replayed(); }
        } else if (play.mode == Play::PUZZLE && !(play.puzzling() && down & KEY_START)) {
            play.update(down, held);
            if (play.quits) curtainTo(MENU);
        } else if (play.finished()) {
            if (down & KEY_X && play.canReplay()) play.replay();
            play.update(0, 0);
            if (down & KEY_A) { snd::play(SFX_YES); curtainTo(SOLO); }
            if (down & KEY_B) { snd::play(SFX_BACK); curtainTo(home()); }
        } else if (play.mode == Play::FIRST) {
            play.update(down, held);
            const bool skip = down & KEY_START;
            if (skip) snd::play(SFX_BACK);
            if (skip || play.swum()) {                                   // and straight on into the first real game
                if (!save.taught) save.taught = 1, storeSave();
                mode = Play::ENDLESS;
                curtainTo(play.again ? HOWTO : skip ? MENU : SOLO);
            }
        } else if (down & KEY_START && !play.ending()) { paused = true; keep[now] = 0; listLanes(true); snd::play(SFX_FLICK); snd::muffle(true); }
        else play.update(down, held);
        break;
    case DUEL:
        if (!(paused && versus.canStop()) && !(curtain.t >= 0 && versus.canStop())) versus.update(curtain.t >= 0 ? 0 : down, curtain.t >= 0 ? 0 : held, paused);
        if (versus.alone()) {
            const bool acted = test::value("warm", 0);
            versus.sign(net::state() == net::WAITING || acted, acted ? "K7QJ" : net::code());
            if (net::state() == net::READY && curtain.t < 0) {
                if (paused) paused = false, snd::muffle(false);
                versus.online(net::link(), net::hosting(), fate());
            } else if (net::state() == net::FAILED && curtain.t < 0) {
                if (paused) paused = false, snd::muffle(false);
                std::snprintf(trouble, sizeof trouble, "%s", net::trouble());
                versus.leave(); net::close(); curtainTo(TROUBLE);
            }
        }
        if (versus.lost() && curtain.t < 0) { std::snprintf(trouble, sizeof trouble, "%s", versus.reason()); versus.leave(); leaving = 12; back = VERSUS; curtainTo(TROUBLE); }
        else if (!paused && curtain.t < 0) {
            if (down & KEY_START && (versus.live() || versus.alone())) { paused = true; keep[now] = 0; listLanes(true); snd::play(SFX_FLICK); if (versus.canStop()) snd::muffle(true); }
            else if (down & KEY_B && versus.waiting()) { snd::play(SFX_BACK); if (!versus.back()) versus.leave(), leaving = 12, curtainTo(VERSUS); }
        }
        break;
    default: break;
    }
    chosen(pick);
}

// The hall with the sign up: who stands there, and what the chosen lane is about.
void words() {
    struct Page { const char *title, *a, *b; };
    static const Page menu[Rack::N] = {{"ENDLESS", "LINK ONE COLOUR FROM WALL TO WALL", "TO DRAIN IT. PLAY UNTIL YOU FILL UP."}, {"3 MINUTES", "DRAIN AS MUCH SAND AS YOU CAN", "BEFORE THE TIME RUNS OUT."},
        {"REPAIRS", "FIGHT # BROKEN POOL PARTS.", "# HITS FIX EACH ONE."}, {"PUZZLES", "SOLVE EACH TANK WITH ONLY", "THE PIECES YOU ARE GIVEN."}, {"VERSUS", "PLAY THE COMPUTER OR A FRIEND.", "DRAIN TO DUMP SAND IN THEIR TANK."}, {"TODAY", "# NEW GOALS EVERY DAY.", "FINISH THEM TO EARN SAND."}, {"BADGES", "# BADGES TO EARN.", "SOME UNLOCK THINGS IN THE KIOSK."}, {"KIOSK", "SPEND YOUR SAND ON HATS, SUITS,", "MOVES AND MORE."}, {"OPTIONS", "SOUND, CONTROLS, YOUR MII", "AND ONLINE PLAY."}};
    static constexpr s32 COUNT[Rack::N] = {0, 0, sand::BOSSES, 0, 0, club::PARTS, club::BADGES, 0, 0};      // for the # in them
    static const Page vs[4] = {{"VERSUS", "CHOOSE FROM # OPPONENTS,", "EASY TO HARD."}, {"NEARBY", "PLAY SOMEONE IN THE SAME ROOM.", "YOU EACH NEED A 3DS AND THE GAME."}, {"ONLINE", "PLAY ANYONE WHO IS WAITING,", "OR A FRIEND WITH A ROOM CODE."}, {"VERSUS", "BACK TO THE MAIN MENU.", ""}};
    static const Page who[4] = {{"PADDLER", "EASY. TAKES THEIR TIME.", "GOOD FOR A FIRST MATCH."}, {"SWIMMER", "MEDIUM. KEEPS COLOURS TOGETHER", "AND SENDS PLENTY OF BUCKETS."}, {"CHAMPION", "HARD. SAVES UP SAND", "FOR ONE HUGE DRAIN."}, {"VERSUS", "GO BACK.", ""}};
    static const Page near[3] = {{"NEARBY", "WAIT HERE WHILE THE OTHER PLAYER", "CHOOSES FIND A POOL."}, {"NEARBY", "JOIN A PLAYER WHO CHOSE", "OPEN A POOL."}, {"NEARBY", "GO BACK.", ""}};
    static const Page wide[4] = {{"ONLINE", "PLAY THE NEXT PERSON", "WHO IS LOOKING FOR A MATCH."}, {"ONLINE", "GET A CODE TO SHARE", "WITH A FRIEND."}, {"ONLINE", "JOIN A FRIEND'S ROOM", "WITH THEIR CODE."}, {"ONLINE", "GO BACK.", ""}};
    const int i = now == MENU ? rack.pick : now == REPAIRS ? repairs.pick : std::max(0, std::min(lanes.pick, lanes.n - 1));
    Page p = {"", "", ""};
    char s[64] = "", q[24], line[48];
    switch (now) {
    case MENU:
        p = menu[i]; p.a = club::fill(line, sizeof line, p.a, COUNT[i]);
        static char more[48]; p.b = club::fill(more, sizeof more, p.b, sand::HITS);
        if (const s32 top = i < 2 ? test::value("top", save.best[i]) : 0) { commas(q, sizeof q, top); std::snprintf(s, sizeof s, "YOUR BEST: %s", q); }
        if (i == 2 && save.fixed) std::snprintf(s, sizeof s, "%d OF %d FIXED", __builtin_popcount(save.fixed & ((1 << sand::BOSSES) - 1)), sand::BOSSES);
        if (i == Rack::PUZZLES && solved::count()) std::snprintf(s, sizeof s, "%d OF %d SOLVED", solved::count(), sand::SHELF);
        if (i == Rack::VERSUS && (save.wins || save.losses)) std::snprintf(s, sizeof s, "%d WON, %d LOST", save.wins, save.losses);
        if (i == Rack::TODAY && save.club.days) std::snprintf(s, sizeof s, "%d %s FINISHED", save.club.days, save.club.days == 1 ? "DAY" : "DAYS");
        if (i == Rack::BADGES && save.club.count()) std::snprintf(s, sizeof s, "%d SEWN ON", save.club.count());
        if (i == Rack::OPTIONS && !snd::working()) std::snprintf(s, sizeof s, "NO SOUND: DSPFIRM.CDC IS MISSING");
        break;
    case TODAY: {
        static char left[40];
        const int h = 24 - (int)(osGetTime() / 3600000 % 24);
        std::snprintf(left, sizeof left, h > 1 ? "NEW GOALS IN %d HOURS." : "NEW GOALS WITHIN THE HOUR.", h);
        p = {"TODAY", save.club.finished() ? "ALL DONE FOR TODAY." : "EVERY GAME TODAY COUNTS.", left};
        std::snprintf(s, sizeof s, "%d MORE TO FILL THE CARD", club::HOLES - save.club.holes);
        break;
    }
    case TOWEL: {
        const int k = towel.pick;
        int at, of;
        if (const int o = towel.secret(); o >= 0) {
            p = {"SECRETS", club::SECRET[o].name, club::fill(line, sizeof line, club::SECRET[o].how, club::SECRETNUM[o])};
            std::snprintf(s, sizeof s, "%s%s", club::ODDHAT[o], save.locker.odd == o + 1 ? ": ON" : "");
            break;
        }
        club::toward(k, known(), save.club.days, at, of); if (k == club::TENTANKS) of = 0;      // an easy one: nothing to count
        p = {"BADGES", club::BADGE[k].name, club::fill(line, sizeof line, club::BADGE[k].how, club::num(k))};
        const int prize = club::prizeOf(k);
        if (save.club.has(k) && at < of && k >= club::TENTANKS) std::snprintf(s, sizeof s, "SEWN ON. NOW %d OF %d", at, of);      // there are more since
        else if (save.club.has(k)) std::snprintf(s, sizeof s, prize < 0 ? "SEWN ON" : "IN THE KIOSK: %s", prize < 0 ? "" : Kiosk::called(prize));
        else if (of) { char r[16]; commas(q, sizeof q, at); commas(r, sizeof r, of); std::snprintf(s, sizeof s, prize < 0 ? "%s OF %s" : "%s OF %s: WINS %s", q, r, prize < 0 ? "" : Kiosk::called(prize)); }
        else if (prize >= 0) std::snprintf(s, sizeof s, "WINS %s", Kiosk::called(prize));
        break;
    }
    case REPAIRS: p = {EXHIBIT[i].title, EXHIBIT[i].a, EXHIBIT[i].b}; if (mended()) std::snprintf(s, sizeof s, "%d OF %d FIXED", __builtin_popcount(mended()), sand::BOSSES); break;
    case VERSUS: p = vs[i]; p.a = club::fill(line, sizeof line, p.a, (s32)(sizeof who / sizeof *who) - 1); break;
    case SKILL: p = who[i]; break;
    case NEARBY: p = near[i]; break;
    case ONLINE: p = wide[i]; if (save.server[0]) std::snprintf(s, sizeof s, "ON YOUR OWN SERVER"); else if (!net::everybodys()) std::snprintf(s, sizeof s, "NEEDS A SERVER: SEE OPTIONS"); break;
    case OPTIONS: p = {"OPTIONS", i < 2 ? "PRESS LEFT OR RIGHT TO CHANGE IT." : i == 2 ? "CHOOSE WHAT EACH BUTTON DOES." : i == 3 ? "CHOOSE THE MII YOU PLAY AS." : i == 4 ? "SEE HOW THE GAME WORKS," : i == 5 ? "THE SERVER FOR ONLINE PLAY." : "ERASE YOUR PROGRESS AND START OVER.", i == 4 ? "THEN TRY IT YOURSELF." : i == 5 ? save.server[0] || !net::everybodys() ? "THE README SAYS HOW TO RUN ONE." : "LEAVE IT EMPTY FOR THE DEFAULT." : ""}; if (!snd::working()) std::snprintf(s, sizeof s, "NO SOUND: DSPFIRM.CDC IS MISSING"); break;
    case CONTROLS: {
        static const char* const does[4] = {"FOR TURN RIGHT.", "FOR TURN LEFT.", "FOR HOLD.", "FOR DROP."};
        const int k = controls.pick;
        if (k < keys::JOBS) p = {"CONTROLS", controls.asks ? "NOW PRESS THE BUTTON YOU WANT" : "PRESS \1, THEN THE BUTTON YOU WANT", does[k]};
        else if (k == Controls::MENUS) p = {"CONTROLS", "CHOOSE WHICH BUTTONS MEAN", "YES AND BACK IN MENUS."};
        else p = {"CONTROLS", "HOW FAST THE CIRCLE PAD", "MOVES A PIECE."};
        break;
    }
    case ERASE: p = i ? Page{"RESET", "ERASES YOUR SCORES, SAND, ITEMS,", "BADGES AND REPAIRS."} : Page{"RESET", "KEEPS EVERYTHING AS IT IS.", ""}; std::snprintf(s, sizeof s, "SETTINGS AND YOUR MII STAY"); break;
    case HOSTING: p = {"NEARBY", "YOUR POOL IS OPEN.", "WAITING FOR A PLAYER TO JOIN."}; break;
    case LOOKING: p = {"NEARBY", net::found() ? "CHOOSE A POOL TO JOIN." : "LOOKING FOR OPEN POOLS...", ""}; break;
    case CALLING: p = {net::code()[0] ? net::code() : "ONLINE", net::state() != net::WAITING ? "CONNECTING..." : net::code()[0] ? "IS YOUR ROOM CODE. TELL A FRIEND." : "WAITING FOR ANOTHER PLAYER.", ""}; if (back == NEARBY) p = {"NEARBY", "JOINING...", ""}; break;
    case TROUBLE: p = {"OH NO", trouble, ""}; break;
    default: return;
    }
    signs.say(p.title, p.a, p.b, s, now == MENU && i == Rack::ENDLESS ? test::value("deepest", save.deepest) : 0);
}

// Under a show: the pump room, where what is drained up there comes down. One word says what it is about.
void lesson() {
    static const char* const word[PAGES] = {"MOVE", "DRAIN", "CHAIN", "TOYS", "BUCKETS"};
    static const char* const toy[3] = {"PLUG", "NET", "DYE"};
    const char* w = word[page];
    if (page == BUCKETS) versus.drawBottom(); else play.drawBottom();
    gfx::over();
    if (page == 0) { const u8 k = play.coach.shown(); w = k & (sand::IN_SLAM | sand::IN_DOWN) ? "DROP" : k & (sand::IN_CW | sand::IN_CCW) ? "TURN" : k & sand::IN_HOLD ? "HOLD" : "MOVE"; }
    if (page == 3) w = toy[play.round % 3];
    static const char* said = nullptr; static int t = 0;
    if (said != w) said = w, t = 0;
    t++;
    const float k = 1 + .35f * std::exp(-t * .16f) * std::cos(t * .4f);
    gfx::label(FONT_HEAD, w, 108, 30 - 11 * k, gfx::WHITE, 0, k);
    for (int i = 0; i < PAGES; i++) {                                                            // where you are: beads on a line
        const float x = 306 - (PAGES - 1 - i) * 14;
        gfx::sprite(i == page ? SPR_BEAD_RED : SPR_BEAD_WHITE, x - 4, i == page ? 14 : 16, 1, i == page ? 1 : .7f);
    }
    if (page == BUCKETS) if (const float v = Play::veil(versus.shown(), SHOWN); v > 0) gfx::rect(0, 0, 320, 240, 0x1E1206 | (u32)(v * 200) << 24);
    bar(page < PAGES - 1 ? "\1NEXT" : "\1DONE", "\3TRY IT   \2BACK");
}

#ifdef SELFTEST
// set faces 1..: five heads to a page. 1-10 our regulars, 11-22 every shape of head with glasses on; turned by "turn" (degrees), wearing "cap" and "goggles" (from 1), hair by "hair", glasses by "glass".
MiiParts* galleryParts;
void gallery(int e) {
    static Mii m[5];
    static int was = -1;
    const int st = test::value("suit", 0) - 1; const bool whole = test::value("whole", 0);
    const int f = test::value("faces", 0), c = test::value("cap", 0) - 1, g = test::value("goggles", 0) - 1, glass = test::value("glass", 0), hair = test::value("hair", 0), size = test::value("gsize", 4), high = test::value("gy", 10);
    const int key = f + glass * 100 + hair * 1000 + size * 200000 + high * 2000000;
    const int duo = test::value("duo", 0);                                   // the default Mii and the one of `me`, for the trailer; 2: nobody
    for (int k = 0; k < (duo ? 4 - 2 * duo : whole ? 3 : 5); k++) {            // more would not fit into a frame
        const int i = f - 1 + k;
        if (key != was) {
            MiiLook l = duo ? MiiLook::of(k ? save.mii : regular(3)) : test::value("me", 0) > 1 ? MiiLook::of(save.mii) : i < 10 ? MiiLook::of(regular(i)) : MiiLook{};
            if (i >= 10 && test::value("me", 0) < 2) { l.face = (u8)((i - 10) % 12); l.hair = (u8)((i - 10) * 11 % 132); l.hairColor = (u8)(i % 8); l.skin = (u8)(i % 6); l.nose = (u8)(i % 18); l.glasses = (u8)(1 + (i - 10) % 8); l.glassesColor = (u8)(i % 6); l.glassesSize = (u8)size; l.glassesY = (u8)high; }
            if (glass) l.glasses = (u8)glass;
            if (hair) l.hair = (u8)(hair + k);
            m[k].make(*galleryParts, l);
        }
        if (duo && k) { if (key != was) m[k].wear(-1, -1); m[k].wear(test::value("cap2", 0) - 1, g, test::value("suit2", 0) - 1); }
        else
        { if (key != was) m[k].wear(-1, -1); m[k].wear(c >= 0 && whole ? c + k : c, g, st >= 0 && whole ? std::min(st + k, wardrobe::SUITS - 1) : st, test::value("with", 0) - 1, test::value("towel", 0) - 1 + (test::value("towel", 0) && whole ? k : 0)); }
        m[k].act(test::value(k && duo ? "act2" : "act", 0) - 1 + (test::value("acts", 0) ? k : 0));
        m[k].mood((Mii::Mood)test::value("mood", 0));
        static float pose[40][19]; static int poses = -1;                        // sdmc:/sandtris/poses.txt: yaw, face, then Mii::puppet
        if (poses < 0) { poses = 0; if (FILE* f = std::fopen("sdmc:/sandtris/poses.txt", "r")) { while (poses < 40) { int n = 0; while (n < 19 && std::fscanf(f, "%f", &pose[poses][n]) == 1) n++; if (n < 19) break; poses++; } std::fclose(f); } }
        const int po = test::value("pose", 0) - 1;
        m[k].puppet = po >= 0 && po < poses ? pose[po] + 1 : nullptr; m[k].mien = m[k].puppet ? test::value("mien", 0) : 0;
        m[k].gaze((float)test::value("gazex", 0), (float)test::value("gazey", 0));
        if (!e) { m[k].update(); }
        m[k].build();
        V3 at = Hall::spot(duo ? 110.f + 180 * k : whole ? 70.f + 120 * k : 40.f + 80 * k);
        at.y -= whole ? .45f : .60f; at.z += .6f;
        Mii::bodiless = !whole;
        m[k].draw(at, whole ? .0150f : .0205f, (test::value("turn", 0) + (m[k].puppet ? pose[test::value("pose", 1) - 1][0] : 0)) * (float)M_PI / 180);
        Mii::bodiless = false;
    }
    was = key;
    scene::end();
}
#endif
void drawTop(int e) {
#ifdef SELFTEST
    if (film::on()) { film::draw(hall); scene::end(); return; }
#endif
    if (inHall(now)) {
        hall.draw(e);
#ifdef SELFTEST
        if (test::value("faces", 0)) { gallery(e); return; }
#endif
        if (hall.menu || way) {
            if (now == KIOSK) {                                                  // you, and whoever sees what you bought
                const float g = kiosk.guest();
                for (int k = 0; k < 2; k++) {
                    if (k && g < .02f) break;
                    V3 at = Hall::spot(k ? 236.f : 318.f + 26 * g);
                    at.y -= .27f + (k ? (1 - g) * 2.4f : 0);
                    below.works.plinth(at, .0185f, k);
                    below.mii[k].draw(at, .0125f, k ? -.25f : .1f + .1f * g + turned);
                }
            }
            const float in = part(16, 44), v = std::clamp((way - 26) / (float)(WAY - 6 - 26), 0.f, 1.f) - .78f;
            if (way > 16 && now != KIOSK) for (int k = 0; k < (pair > 0 ? 2 : 1); k++) {
                V3 at = Hall::spot(k ? 356.f : 318.f - 42 * beside());
                at.y -= (1 - in) * 2.2f + (k ? (1 - beside()) * 3.6f : 0);
                below.works.plinth(at, .0185f, k);
                if (!k && way < WAY - 6) at.y = Hall::spot(318).y + .28f - 5.8f * v * v, at.z -= .62f * (1 - part(34, 54));      // up out of the lower screen, and down onto the block
                below.mii[k].draw(at, .0125f, (k ? .25f : .1f - .3f * beside() + turned) + test::value("pose", 0) / 10.f);
            }
        }
        signs.draw();
        scene::end();
        gfx::over();
        if (now == KIOSK) kiosk.drawTop(e);
        if (hint > .02f) {                                                          // on both sides of the block, wherever it goes
            const float mid = now == KIOSK ? 318 + 26 * kiosk.guest() : 318 - 42 * beside(), sunk = 60 * (1 - part(16, 44));
            for (int k = 0; k < 2; k++) {
                const Rect& r = kRects[k ? SPR_SMALL_R : SPR_SMALL_L];
                gfx::sprite(k ? SPR_SMALL_R : SPR_SMALL_L, std::round(mid + (k ? 53 : -55) - r.w / 2.f), std::round(192 + 2 * lit[k] + sunk), 1, (.85f + .15f * lit[k]) * hint);
            }
        }
#ifdef SELFTEST
        if (test::value("lineup", 0)) gfx::label(FONT_TEXT, "LINEUP", 4, 4);
#endif
    } else if (now == DUEL) versus.drawTop(e);
    else if (now == HOWTO && page == BUCKETS) versus.drawTop(e);
    else play.drawTop(e, paused);
    gfx::over();
    gfx::near(4);
    curtain.draw(0, 100, 0);
}
void drawFloor(Screen s) {
    if (s == MENU) rack.draw(); else if (s == TODAY) today.draw(); else if (s == TOWEL) towel.draw(lanes.wall()); else if (s == CONTROLS) controls.draw(lanes); else if (s == REPAIRS) repairs.draw(lanes.wall()); else lanes.draw();
}
void drawBottom() {
    below.hung = nullptr;                                                                       // only the title hangs its sign there
    const bool list = paused || now == MENU || now == TODAY || now == TOWEL || now == CONTROLS || now == REPAIRS || lists(now);
    // On the frame of the press the screen has changed but the water has not set off yet: that one belongs to the move, too.
    if (inHall(now) && (now == TITLE ? way > 0 : way < WAY)) {                                  // the water of the strip rises and brings the lanes up with it
        below.hung = &tag;
        below.draw();
        gfx::over();
        const float edge = 217 - 244 * part(4, 56), lane = std::max(0.f, edge + 23);
        gfx::shake(edge - 217);
        bar("\1JUMP IN", nullptr, way * 1.6f);
        gfx::shake(lane);
        rack.draw();
        gfx::over();                                                                            // the water lies over the models, too
        gfx::shake(0);
        // everything under the surface is seen through water, which clears once the surface has gone by
        const float murk = 1 - part(34, WAY);
        auto water = [&](float a) { return 0x644A0C | (u32)(a * murk * 255) << 24; };
        gfx::wash(lane, 70, water(.85f), water(.45f));
        gfx::wash(lane + 70, 240, water(.45f), water(.30f));
    } else if (now == KIOSK) kiosk.drawBottom();
    else if (lift && list) {                                                                    // both floors go by
        const float u = 1 - lift / (float)LIFT, e = u < .5f ? 4 * u * u * u : 1 - 4 * (1 - u) * (1 - u) * (1 - u), y = std::round(240 * e), way = from == MENU ? -1 : 1;
        gfx::shake(way * y); drawFloor(from);
        gfx::shake(way * (y - 240)); drawFloor(now);
        gfx::shake(0);
    } else if (list) paused ? lanes.draw() : drawFloor(now);
    else if (now == HOWTO) lesson();
    else if (now == HOSTING || now == CALLING || now == TROUBLE) {
        lanes.backdrop();
        for (int i = 1; i < 5; i++) gfx::rope(0, 320, i * 44, since / 60.f, i * 1.9f);
        if (now != TROUBLE) for (int i = 0; i < 5; i++) { const float u = std::fmod(since * .012f + i * .16f, 1.6f); gfx::rect(20 + u * 290, 150 + 30 - std::fabs(std::sin(u * 9)) * 24, 6, 6, kInk[i % 4 + 1]); }
        bar(now == TROUBLE ? "\1ALL RIGHT" : "\2STOP");
    } else if (now == DUEL) versus.drawBottom();
    else {
        below.hung = now == TITLE && !tag.near() ? &tag : nullptr;
        if (now == TITLE) below.draw(); else play.drawBottom();            // there the room only: whatever was played last is over
        if (now == TITLE && tag.near()) tag.draw(), gfx::over();
        if (now == TITLE && tag.isOpen()) { const updater::State u = updater::state(); if (!tag.page() && (u == updater::SAME || u == updater::FAILED)) bar("\1CHECK AGAIN", "\2BACK"); else if (!tag.page() && u == updater::NEWER && updater::canGet()) bar("\1DOWNLOAD", "\2BACK"); else if (tag.page() < 0 && updater::job() == updater::BROKE) bar("\1TRY AGAIN", "\2BACK"); else if (tag.page() >= 0) bar("\2BACK"); else if (const updater::Job j = updater::job(); j == updater::GOING || j == updater::CHECKING) bar("\2STOP"); else if (j == updater::GOT && tag.seen()) bar(updater::restarts() ? "\1RESTART" : "\1CLOSE"); else if (j == updater::IDLE) bar("\2BACK"); }
        else if (now == TITLE) { if (since > 20 || hall.settled() > .001f) bar("\1JUMP IN"); }
        else if (play.replaying()) bar(!play.reel().winds() ? "" : play.reel().going() ? play.reel().atReal() ? "\1STOP  \4SLOW MOTION" : "\1STOP  \4REAL TIME" : play.reel().atReal() ? "\1PLAY  \4SLOW MOTION" : "\1PLAY  \4REAL TIME", "\2BACK");
        else if (play.mode == Play::PUZZLE) {}                                                      // (it has its own)
        else if (play.finished()) bar(play.canReplay() ? "\1AGAIN  \3REPLAY" : "\1AGAIN", "\2MENU");
    }
    news::draw();
    gfx::over();
    curtain.draw(10, 80, 200);
}
}
const u16* yourName() {
    static const u16 you[4] = {'Y', 'O', 'U', 0};
    static u16 n[11];
    std::memcpy(n, save.mii.mii_name, 20);         // the record is packed, so it is copied before anybody points at it
    return save.hasMii == 1 && n[0] ? n : you;
}

#ifdef SELFTEST
// How much of citro2d's room for flat pictures a frame has used, in percent. What does not fit is left out without a word.
extern "C" u32 __C2Di_Context[];
static int crowd = 0;
static int quads() { static int at = -1; if (at < 0) for (int i = 318; i < 323 && at < 0; i++) if (__C2Di_Context[i] == 4096 * 4) at = i; return at < 0 ? -1 : (int)(__C2Di_Context[323] * 100ull / __C2Di_Context[at]); }
#endif
int main(int argc, char** argv) {
#ifdef SELFTEST
    osSetSpeedupEnable(false);                     // measured as on an Old 3DS
#else
    osSetSpeedupEnable(true);                      // a New 3DS may as well use all it has
#endif
    romfsInit();
    stick::init();
    if (!gfx::init() || !scene::init()) return 1;
    test::init();
    std::srand(fate());
    static MiiParts parts;
    if (!parts.open()) return 1;
    test::log("mii parts: %s", parts.real ? "the console's" : "ours");
    loadSave();
#ifdef SELFTEST
    galleryParts = &parts;
#endif
    watch::start(parts.note);
    snd::init();
    snd::volumes(save.music, save.effects);
    MiiLook you = save.hasMii == 1 ? MiiLook::of(save.mii) : MiiLook{};
#ifdef SELFTEST
    if (test::value("me", 0)) if (FILE* f = std::fopen("sdmc:/sandtris/me-test.mii", "rb")) { if (std::fread(&save.mii, sizeof save.mii, 1, f) == 1) save.hasMii = 1, you = MiiLook::of(save.mii); std::fclose(f); }      // a Mii from a real console
#endif
    if (const int w = test::value("who", 0)) { save.mii = regular(w - 1); save.hasMii = 1; you = MiiLook::of(save.mii); }
    HIDUSER_EnableAccelerometer();
    hall.sense(true);
    makeColors();
    versus.kiosk = &kiosk;
    if (!hall.init() || !repairs.init() || !wall.init() || !below.init(parts) || !play.init(&below, &wall) || !versus.init(&below, &wall) || !lanes.init() || !play.basins.init(&lanes.wall()) || !signs.init() || !kiosk.init() || !tag.init() || !rack.init() || !today.init() || !ropes::init()) { test::log("init failed"); return 1; }
    dressYou(you);
    hall.pile(test::value("drained", save.drained));
    below.dress(1, rivalLook(0), RIVALCAP[0], RIVALEYES[0], RIVALSUIT[0]);
    below.works.clock = false;
    keep[SKILL] = skill = save.skill;
    settle();                                      // a save from before there was a towel has earned some already
    storeSave();
#ifdef SELFTEST
    if (const int w = test::value("won", 0)) save.wins = save.losses = (u16)w;
    if (const int k = test::value("woe", 0)) std::snprintf(trouble, sizeof trouble, "%s", (const char*[]){"DIFFERENT VERSIONS. UPDATE BOTH GAMES.", "THE SERVER IS FULL. TRY AGAIN SOON.", "UPDATE THE GAME TO PLAY ONLINE."}[(k - 1) % 3]);
#endif
    if (const int s = test::value("start", 0)) {       // straight to a screen, for the self-test
        mode = (Play::Mode)test::value("mode", 0);
        skill = test::value("skill", 0);
        if (const int k = test::value("boss", 0)) mode = Play::REPAIR, play.which = k - 1;
        next = (Screen)s;
        arrive();
    } else snd::song(SONG_MENU);
    updater::init(argc > 0 ? argv[0] : nullptr);
    updater::start();
    test::log("free after start: %lu K linear, %lu K vram", (unsigned long)linearSpaceFree() / 1024, (unsigned long)vramSpaceFree() / 1024);
    int dressed = 0;
    float worst[3] = {}, sum[3] = {};
    int frames = 0;
    while (aptMainLoop()) {
        hidScanInput();
        test::frame();
        updater::tend();
        const u32 down = save.keys.menu(test::down()), held = save.keys.menu(test::held());      // as the menus see it: A and B may have traded places
        const u64 t0 = svcGetSystemTick();
        watch::scene(now, now == DUEL ? versus.clearing(0) : 0, now == DUEL ? versus.clearing(1) : 0);
        watch::at("playing");
        float arriving = 0;
#ifdef SELFTEST
        if (!film::between())                                                        // the shapes of a film have to last for all four parts of a picture
#endif
        {
        scene::frame();
        step(down, held);
        if (test::value("stall", 0)) for (test::log("standing still"); test::value("stall", 0) == 1;) svcSleepThread(1'000'000);
        watch::at("building shapes");
#ifdef SELFTEST
        if (static int worn = -1; test::value("hair", -1) != worn) {              // every hairstyle in turn: this one, and the one 66 further
            worn = test::value("hair", -1);
            for (int k = 0; k < 2; k++) { MiiLook l; l.hair = (u8)(worn + k * 66); l.hairColor = k ? 7 : 3; l.hairFlip = test::value("flip", 0); below.dress(k, l); }
        }
#endif
        // first the change of screen, then the shapes: they last one frame, and the new screen needs its own
        if (curtain.t >= 0 && curtain.t < 44) snd::pour(.8f);                 // it is sand, too
        if (curtain.step()) { const u64 a = svcGetSystemTick(); arrive(); arriving = (svcGetSystemTick() - a) / (float)CPU_TICKS_PER_MSEC; }
        // the second Mii is whoever is meant right now
        if (inHall(now)) {
            const int want = now == SKILL ? std::min(lanes.pick, 2) : skill;
            if (want != dressed && test::value("hair", -1) < 0) { dressed = want; below.dress(1, MiiLook::of(regular(test::value("other", want))), now == KIOSK ? -1 : RIVALCAP[want], now == KIOSK ? -1 : RIVALEYES[want], now == KIOSK ? -1 : RIVALSUIT[want]); below.mii[1].hop(1.4f); }
            if (now == KIOSK) below.mii[1].mood(Mii::IDLE); else below.mii[1].mood(want == 2 ? Mii::SMUG : Mii::IDLE);
            below.mii[1].update();
            if (hall.menu) words();
            signs.update(now != KIOSK && hall.menu && hall.settled() > .35f);
            signs.build();
            hall.build();
            below.pump.build();
            below.mii[0].build();
            if (hall.menu || way) below.mii[1].build();
        } else { below.build(); dressed = -1; }
        }
        snd::frame();
        const u64 t1 = svcGetSystemTick();
        watch::at("waiting for the graphics chip");
#ifdef SELFTEST
        if (film::on()) film::step(*galleryParts), gfx::ground = film::ground();
#endif
        gfx::beginFrame();
        watch::at("drawing");
        scene::sweep();
        const u64 t2 = svcGetSystemTick();
        for (int e = 0; e < gfx::eyes(); e++) { gfx::top(e); drawTop(test::value("swap", 0) ? 1 - e : e); }
        gfx::bottom();
        drawBottom();
#ifdef SELFTEST
        crowd = std::max(crowd, quads());
#endif
        watch::at("handing the picture over");
        gfx::endFrame();
        watch::at("giving way to the system");
        const u64 t3 = svcGetSystemTick();
        const float ms[3] = {(t1 - t0) / (float)CPU_TICKS_PER_MSEC, (t3 - t2) / (float)CPU_TICKS_PER_MSEC, C3D_GetDrawingTime()};
        if (test::value("slow", 0) && ms[0] + ms[1] > test::value("slow", 0)) test::log("slow frame %d screen %d: update %.1f (arriving %.1f) draw %.1f ms, commands %.0f%%, curtain %d, way %d, sand %d/%d, clear %d/%d", frames, now, ms[0], arriving, ms[1], C3D_GetCmdBufUsage() * 100, curtain.t, way, versus.loose(), below.pump.falling(), versus.clearing(0), versus.clearing(1));
        for (int i = 0; i < 3; i++) { sum[i] += ms[i]; worst[i] = std::max(worst[i], ms[i]); }
        if (++frames % test::value("every", 300) == 0) {
            test::log("frame %d screen %d: update %.2f/%.2f draw %.2f/%.2f gpu %.2f/%.2f ms (mean/worst), commands %.0f%%, heap %d K, linear free %lu K, points %d, corners %d", frames, now, sum[0] / test::value("every", 300), worst[0], sum[1] / test::value("every", 300), worst[1], sum[2] / test::value("every", 300), worst[2], C3D_GetCmdBufUsage() * 100, (int)mallinfo().uordblks / 1024, (unsigned long)linearSpaceFree() / 1024, scene::most(), scene::corners());
#ifdef SELFTEST
            test::log("flat pictures: %d%% of the room at most", crowd); crowd = 0;
#endif
            for (int i = 0; i < 3; i++) worst[i] = sum[i] = 0;
        }
#ifdef SELFTEST
        film::shoot();
#endif
        if (const char* s = test::wantShot()) {
            char path[64];
            std::snprintf(path, sizeof path, "sdmc:/sandtris/shots/%s.bin", s);
            gspWaitForVBlank();
            gfx::save(path);
            test::tookShot();
        }
        if (test::finished() || updater::closing()) break;
    }
    if (now == DUEL) versus.leave(); else if (now == SOLO) play.leave();
    storeSave();
    finishSave();
    watch::stop();
    updater::stop();
    net::quit();
    stick::quit();
    snd::quit();
    HIDUSER_DisableAccelerometer();
    hall.sense(false);
    gfx::quit();
    romfsExit();
    updater::settle();
}
