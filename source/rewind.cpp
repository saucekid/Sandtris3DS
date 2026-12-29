#include "rewind.h"
#include "audio.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <3ds.h>
using namespace sand;

namespace {
constexpr int THROUGH = VISIBLE + 46;             // the grate and its hinge, as in Tank::move
constexpr int LONG = 130;                         // no grain is longer on its way than this
constexpr size_t REEL = 2560 * 1024, LINKS = 3072 * 1024;
u32 mix(u32 i) { i = (i ^ 61) ^ (i >> 16); i *= 9; i ^= i >> 4; i *= 0x27d4eb2d; return i ^ i >> 15; }
int push(u32 h) { return 6 + (int)(h & 31) * 26 / 32; }                        // how it sets off, in 1/16 pixel a tick
int aside(u32 h) { return (int)(h >> 5 & 15) * 12 / 15 - 6; }
int push2(u32 h) { return 13 + (int)(h >> 9 & 31) * 39 / 32; }
int aside2(u32 h) { return (int)(h >> 14 & 31) + (int)(h >> 19 & 31) - 31; }
float fallen(float v, float n) { return (v * n + 2 * n * (n + 1)) / 16; }      // the same fall as Tank::move and Pump::step
float falls(float v, float far) { return (-(v + 2) + std::sqrt((v + 2) * (v + 2) + 8 * far * 16)) / 4; }      // and how long it takes
int gate(int x) { return 100 + x / 20 * 20 + 10 + (x % 20 - 10) * 6 / 10; }    // between the flaps of a pair, as in Pump::drop
float ease(float u) { u = std::clamp(u, 0.f, 1.f); return u * u * (3 - 2 * u); }
}

bool Rewind::init() {
    if (flights) return true;
    void* mem = linearAlloc(REEL);
    flights = (Flight*)linearAlloc(sizeof(Flight) * MOST);
    order = (u16*)linearAlloc(sizeof(u16) * MOST);
    if (!mem || !flights || !order) {                                          // then there is none, and the game does not offer it
        if (mem) linearFree(mem);
        if (flights) linearFree(flights);
        if (order) linearFree(order);
        flights = nullptr; order = nullptr;
        return false;
    }
    print.init(512, 64, LONG_, TALL);
    big.give(mem, REEL);
    if (void* more = linearAlloc(LINKS)) links.give(more, LINKS, 2048), links_ = more, most = LINKS;         // (or only the biggest clear)
    return true;
}

// Every grain's whole way, worked out once: when it leaves, when it comes through below, and where on the heap it ends.
void Rewind::plan(const Pump& pump) {
    n = 0; zero = r->first();
    float sum = 0; int many = 0, all = 0;
    for (int i = r->first(); i <= r->last(); i++) all += r->at(i).gone;
    const int step = all / MOST + 1;                                           // more than there is room for: every other one stands for all
    int k = 0;
    float at[Reel::MARKS][2] = {};
    for (int i = r->first(); i <= r->last(); i++) {
        const Reel::Tick& a = r->at(i);
        const u16* g = r->gone(i);
        for (int q = 0; q < a.gone && n < MOST; q++, k++) {
            const int x = g[q] % W, y0 = g[q] / W - RIM, y = a.upside ? VISIBLE - 1 - y0 : y0;
            if (y < 0) continue;
            if (i >= r->clear() && i <= r->cleared()) sum += y, many++;
            for (int m = 0; m < r->marks(); m++) if (i >= r->mark(m).clear && i <= r->mark(m).done) at[m][0] += y, at[m][1]++;
            if (k % step) continue;
            const u32 h = mix((u32)n);
            Flight& f = flights[n];
            // (a tick later the clear is over, and the board has forgotten its colour)
            f = {(u8)x, (u8)y, a.clearColor, (u8)("\1\1\2\1\2\2\1\2\1\2\2\1\3\2\1\0"[h >> 28] << 3), (u16)(i - zero), 0, 0, 0};
            f.in = (u16)(f.t + std::ceil(falls((float)push(h), (float)(THROUGH - y))));
            order[n] = (u16)n;
            n++;
        }
    }
    mid = many ? std::clamp(sum / many - 40, 44.f, VISIBLE - 60.f) : 120;
    for (int m = 0; m < r->marks(); m++) mids[m] = at[m][1] ? std::clamp(at[m][0] / at[m][1] - 40, 44.f, VISIBLE - 60.f) : mid;
    // the heap, in the order they come down
    static s16 top[320]; static u16 last[320];
    constexpr int FLOOR = 226;
    for (int x = 0; x < 320; x++) top[x] = (s16)pump.height(x), last[x] = 0;
    auto due = [&](int i, float to) { return flights[i].in + falls((float)push2(mix((u32)i)), to - 8) / 2; };
    for (int i = 0; i < n; i++) flights[i].land = (u16)due(i, FLOOR);
    std::sort(order, order + n, [&](u16 a, u16 b) { return flights[a].land != flights[b].land ? flights[a].land < flights[b].land : a < b; });
    const int left = pump.leftmost(), right = pump.rightmost();
    for (int q = 0; q < n; q++) {
        const int i = order[q]; Flight& f = flights[i]; const u32 h = mix((u32)i);
        const float nn = (f.land - f.in) * 2.f;
        int x = std::clamp((int)(std::clamp(gate(f.x), left, right) + aside2(h) * nn / 64), left, right);
        const int side = h >> 24 & 1 ? 1 : -1;
        for (int r = 0; r < 60; r++) {
            const bool a = x > left && top[x - 1] - top[x] > 1, b = x < right && top[x + 1] - top[x] > 1;
            if (!a && !b) break;
            x += a && b ? side : b ? 1 : -1;
        }
        if (top[x] > 70) top[x]--;
        f.to = (s16)x;
        f.land = std::max((u16)std::max<float>(f.in + 1.f, due(i, top[x])), last[x]);       // in one column they lie as they came
        last[x] = f.land;
    }
    std::stable_sort(order, order + n, [&](u16 a, u16 b) { return flights[a].land < flights[b].land; });
}

void Rewind::pick(bool chain) {
    if (stage != WIND || !both() || chain == (r != &big)) return;
    leave(); other = true;
    snd::play(SFX_LATCH, .8f, .9f);
}
void Rewind::start(Tank& tank, Pump& pump) {
    if (!other) r = links.have() ? &links : &big;            // the chain first, if there was one
    stage = WAIT; t = 0; want = STAND; speed = 0; down_ = 0; dark = let = 0; stamped = false; until = 1e9f;
    tank.hush();
    pump.empty = true;
    snd::play(SFX_LATCH, .8f, .8f);
}
void Rewind::leave() {
    const bool going = other;
    other = false;
    if (stage == WAIT && !going) { stage = GONE; return; }
    if (stage == WAIT) { stage = SINK; t = 71; return; }                       // the tank is empty already
    if (stage == OFF) return;
    if (stage < SINK) stage = SINK, t = 0, vy = 0, want = FORTH, until = c - zero;
}
void Rewind::end(Tank& tank, Pump& pump) {
    stage = OFF; other = false; tank.sunk = 0; tank.among = nullptr; tank.part = 0; tank.upside = false; tank.stir();
    pump.ghost = nullptr;
}

// The falling piece goes down, and comes up, with the sand: for that it has to be sand.
void Rewind::stamp(bool in) {
    const Reel::Tick& a = r->at(std::clamp((int)c, r->first(), r->last()));
    if (in == stamped || !a.live) return;
    stamped = in;
    pic.pieceLive = !in;
    u8* g = pic.raw();
    for (int r = 0; r < 4 * CELL; r++) for (int q = 0; q < 4 * CELL; q++) {
        const int x = pic.px + q, y = pic.py + r;
        if (!pic.piece.at(r / CELL, q / CELL) || x < 0 || x >= W || y < 0 || y >= H) continue;
        u8& v = g[y * W + x];
        if (in ? v == 0 : true) v = in ? (u8)(pic.piece.color | Board::shadeAt(q % CELL, r % CELL) << 3) : 0;
    }
}
void Rewind::show() {
    u8* g = pic.raw();
    const int at = std::clamp((int)std::floor(c), r->first(), r->last());
    while (r->now() > at && r->back(g)) ink(r->now());
    while (r->now() < at && r->forth(g)) ink(r->now());
    const Reel::Tick& a = r->at(at);
    pic.ticks = (u32)at; pic.over = false;
    pic.score = a.score; pic.grains = a.grains; pic.level = a.level; pic.px = a.px; pic.py = a.py; pic.piece = a.piece; pic.held = a.held; pic.pieceLive = a.live;
    for (int i = 0; i < 3; i++) pic.next[i] = a.next[i];
    for (int i = 0; i < MAX_TOYS; i++) pic.toys[i] = a.toys[i];
    pic.ntoys = a.ntoys; pic.clearT = a.clearT; pic.clearColor = a.clearColor; pic.work = a.work; pic.workColor = a.workColor; pic.workT = a.workT;
}

float Rewind::slow() const {
    if (real) return 1;                                                        // as it was played
    float v = 1, near = 1e9f;
    for (int i = 0; i < r->marks(); i++) {
        const float a = (float)r->mark(i).clear, z = (float)r->mark(i).done;
        const float in = ease((c - (a - 12)) / 10), out = ease((c - (a + CLEAR_HOLD + 10)) / (z - a - CLEAR_HOLD + 30));
        v = std::min(v, 1 - (r->marks() > 1 ? .72f : .80f) * in * (1 - out));
        near = std::min(near, c < a ? a - c : c > z ? c - z : 0);
    }
    return v * (r->marks() > 1 ? 1 + .9f * ease((near - 24) / 30) : 1);        // what lies between two links is only the way there
}
int Rewind::from(float at) const {
    const int early = (int)at - LONG;
    return (int)(std::lower_bound(flights, flights + n, early, [](const Flight& f, int v) { return (int)f.t < v; }) - flights);
}
// In the tank. The faster time goes by, the longer the streak a grain draws.
void Rewind::upper(const std::function<void(int, int, u16)>& dot) const {
    const float at = c - zero;
    for (int i = from(at); i < n && flights[i].t < std::min(at, until); i++) {
        const Flight& f = flights[i];
        const u32 h = mix((u32)i);
        const float k = at - f.t, y = f.y + fallen((float)push(h), k);
        if (y >= VISIBLE + 6) continue;
        const int x = std::clamp((int)(f.x + aside(h) * k / 16), 1, W - 2), len = std::clamp((int)(1.5f + (push(h) + 4 * k) / 16 * std::fabs(speed) * .8f), 2, 9);
        for (int q = 0; q < len; q++) { const int yy = (int)y - q; if (yy >= 0 && yy < VISIBLE) dot(x, yy, kGrain[q ? f.c | f.shade : f.c | 16]); }
    }
}
void Rewind::lower(float at, float v, const std::function<void(int, int, u8)>& dot) const {
    for (int i = from(at); i < n && flights[i].t < std::min(at, until); i++) {
        const Flight& f = flights[i];
        if (at < f.in || at >= f.land) continue;
        const u32 h = mix((u32)i);
        const float k = (at - f.in) * 2, y = 4 + (h >> 25 & 7) + fallen((float)push2(h), k), u = (at - f.in) / std::max(1, f.land - f.in);
        const float x0 = (float)gate(f.x), x = x0 + (f.to - x0) * u;                                   // it ends where it will lie
        const int len = std::clamp((int)(1.5f + (push2(h) + 4 * k) / 8 * std::fabs(v) * .5f), 2, 8);
        for (int q = 0; q < len; q++) { const int yy = (int)y - q; if (yy >= 0 && yy < 226) dot((int)x, yy, (u8)(f.c | f.shade)); }
    }
}
// Lays grains on the floor or takes them off it, until it is as it was at c.
void Rewind::lie(Pump& pump, int most) {
    const float at = c - zero;
    while (most-- > 0 && down_ < n && flights[order[down_]].land <= at) { const Flight& f = flights[order[down_++]]; if (f.t < until) pump.lay(f.to, (u8)(f.c | f.shade)); }
    while (most-- > 0 && down_ > 0 && flights[order[down_ - 1]].land > at) pump.lift(flights[order[--down_]].to);
}

void Rewind::update(u32 down, float lean, Tank& tank, Pump& pump, bool floorClear) {
    t++;
    dark += ((stage == SINK || stage == GONE ? 0.f : 1.f) - dark) * .06f;
    let += ((stage == RISE || stage == WIND ? 1.f : 0.f) - let) * .10f;
    const float before = c;
    if (stage == WAIT) {
        if (t < (other ? 8 : 34) || !floorClear) { pump.empty = true; return; }           // (the last crumbs of the word on the glass, too)
        pump.empty = false;
        plan(pump);
        r->load(pic.raw());
        std::memset(inked, 0, sizeof inked); if (print.w) print.clear(), print.flush();
        ink(r->last()); grab = false; ended = 0;
        c = (float)r->last();
        show();
        stamp(true);
        tank.among = [this](const std::function<void(int, int, u16)>& dot) { upper(dot); };
        pump.ghost = [this](float at, float v, const std::function<void(int, int, u8)>& dot) { lower(at, v, dot); };
        pump.ghostAt = pump.ghostWas = c - zero; pump.ghostV = pump.ghostU = 0;
        stage = RISE; t = 0; other = false; sunk = VISIBLE;
        tank.sunk = VISIBLE;
        snd::play(SFX_DEEPER, .6f, .7f);
        return;
    }
    if (stage == RISE) {                                                       // it comes back up through the grate, and the heap grows out of the floor
        const float u = std::min(1.f, t / 46.f), e = 1 - (1 - u) * (1 - u) * (1 - u);
        sunk = VISIBLE * (1 - e);
        lie(pump, n / 40 + 1);
        if (u >= 1) { sunk = 0; lie(pump, n); stamp(false); stage = WIND; want = BACK; t = 0; }
    } else if (stage == WIND) {
        const bool stick = std::fabs(lean) > .2f;
        if (stick) want = STAND;
        if (down & KEY_Y) real = !real, snd::play(SFX_FLICK, 1, real ? 1.3f : .8f);
        if (down & KEY_A && !grab) {
            snd::play(SFX_FLICK);
            if (want) want = STAND; else want = c >= r->last() - 1 ? BACK : FORTH;
        }
        const float pull = slow(), far = goal - c;
        const float to = grab ? std::clamp(far * .4f, -FAST, FAST) : stick ? lean * (.35f + 1.4f * pull) : want == BACK ? -std::min(std::clamp((r->last() - r->first()) / 45.f, 8.f, FAST), .8f + (c - r->first()) * .10f) : want == FORTH ? pull : 0;
        speed += (to - speed) * (grab ? .7f : want == BACK ? .16f : std::fabs(to) < std::fabs(speed) ? .20f : .09f);
        if (!grab && ran && std::fabs(speed) > 7) speed *= .8f;                // let go of in mid-throw
        if (!stick && !want && !grab && std::fabs(speed) < .02f) speed = 0;
        c += speed;
        if (c <= r->first()) {
            c = (float)r->first(); speed = std::max(0.f, speed);
            if (want == BACK) { if (t > 26) want = FORTH; }                   // a breath, with the piece hanging there
        } else t = 0;
        if (c >= r->last()) { c = (float)r->last(); speed = std::min(0.f, speed); if (want == FORTH) want = STAND, ended = 1; }
        if (ended && (ended > 110 || want || grab || stick)) ended = 0; else if (ended) ended++;
    } else if (stage == SINK) {
        if (t == 1) stamp(true);
        speed += (1.2f - speed) * .1f;
        c += speed;                                                            // what is in the air still comes down
        vy += .16f; sunk += vy;
        if (sunk >= VISIBLE) { sunk = VISIBLE; 
            if (other && t > 44) {                                             // down goes one, up comes the other
                r = r == &big ? &links : &big;
                pump.ghost = nullptr; tank.among = nullptr;
                start(tank, pump);
            } else if (t > 70) stage = GONE, pump.empty = true;
        }
    } else return;
    // As fast as hands can: the faster the time, the longer the gear.
    const float went = c - before;
    wheel += .11f * went / (1 + .55f * std::fabs(went)) + (stage == RISE ? -.10f * (1 - t / 46.f) : 0);
    hot += (grab - hot) * .25f;
    if (stage == SINK) {                                                       // the picture stands still while it goes; only what flies goes on
        lie(pump, 400);
    } else if (stage == WIND) { show(); lie(pump, 100000); }
    tank.sunk = (int)sunk;
    tank.part = pic.clearT && stage == WIND ? c - std::floor(c) : 0;
    tank.upside = r->at(std::clamp((int)c, r->first(), r->last())).upside;
    if (stage == WIND) mid += (std::clamp<float>((float)(pic.topRow() - RIM - 26), 44, VISIBLE - 60) - mid) * .06f;      // the number stays over the sand
    tank.stir();
    pump.ghostAt = c - zero; pump.ghostV = speed;

    // what it sounds like: the ratchet of the wheel, and sand running, whichever way
    const int tooth = (int)std::floor(wheel * 2.2f);
    if (tooth != notch) { notch = tooth; if (stage == WIND) snd::play(SFX_FLICK, .16f + .05f * std::min(3.f, std::fabs(speed)), .75f + .16f * std::min(3.f, std::fabs(speed)) + (speed < 0 ? 0 : .12f), -.6f); }
    int flying = 0, through = 0;
    for (int i = from(c - zero); i < n && flights[i].t < std::min(c - zero, until); i++) {
        flying += flights[i].land > c - zero;
        const float a = before - zero, b = c - zero, at = flights[i].in - 9.f;
        if ((a < at) != (b < at) && through++ < 12) tank.grate.push(flights[i].x);
    }
    snd::pour(std::min(1.f, flying / 1400.f) * std::min(1.f, .35f + std::fabs(speed) * .5f));
    if (stage == WIND && speed > 0) {
        for (int i = (int)std::floor(before) + 1; i <= (int)std::floor(c); i++) {
            const Reel::Tick& a = r->at(std::min(i, r->last()));
            if (a.slam && speed < 5) snd::play(SFX_SLAM, .8f, .9f), tank.bump(1.6f);
            if (a.clearT != 1) continue;
            float pitch = .9f;
            for (int m = 0; m < r->marks(); m++) if (r->mark(m).clear == i) pitch = .55f * std::exp2(std::min(m, 7) / 6.f), m ? snd::play(SFX_LATCH, .7f, 1 + m * .08f) : (void)0;
            snd::play(SFX_CLEAR, .9f, pitch);                                  // every link a step higher
        }
    }
    if (stage == WIND && speed < 0 && before >= r->clear() && c < r->clear()) snd::play(SFX_HOLD, .8f, .7f);      // whole again
}

// The run lies in a long glass on the wall as the sand itself: every column is the tank at one moment, seen from the side, so it can be seen growing, and going
// down where it drained. It is painted as the wheel winds past it. A small wheel like the valve's rolls along the rail under it: that is now, and can be dragged.
int Rewind::column(int tick) const { return (tick - r->first()) * (LONG_ - 1) / std::max(1, r->last() - r->first()); }
void Rewind::ink(int tick) {
    const int x = column(tick);
    if (x < 0 || x >= LONG_ || inked[x] || !print.w) return;
    inked[x] = true;
    const Reel::Tick& a = r->at(tick);
    const u8* g = pic.raw();
    u16* px = print.data();
    static u8 high[TALL]; if (!high[0]) for (int j = 0; j < TALL; j++) high[j] = (u8)(VISIBLE * std::pow((TALL - j - .5f) / TALL, 1.6f));      // the lower part of the tank, where the sand lies, gets most of the glass
    for (int j = 0; j < TALL; j++) {
        const int y = RIM + (a.upside ? high[j] : VISIBLE - 1 - high[j]);
        int n[8] = {}, all = 0, going = 0;
        for (int q = 1; q < W; q += 4) if (const u8 v = g[y * W + q]) n[v & COLOR]++, all++, going += (v & GOING) != 0;
        int best = 1;
        for (int c = 2; c < 6; c++) if (n[c] > n[best]) best = c;
        u16 v = 0;
        if (all >= 10 && n[best]) v = (going * 2 > all ? kCrust : kGrain)[best | (mix((u32)(x * 61 + j * 7)) & 3) << 3];
        else if (a.live && (y - a.py) >= 0) for (int q = 0; q < 4 && !v; q++) if ((y - a.py) / CELL < 4 && a.piece.at((y - a.py) / CELL, q)) v = kGrain[a.piece.color];      // the piece on its way down
        px[gfx::swizX[x] + gfx::swizY[1][j]] = v;
    }
    print.flush();
}
bool Rewind::over(int x, int y) const { return stage == WIND && x > LEFT - 14 && x < LEFT + LONG_ + 14 && y > TOP - 4 && y < TOP + TALL + 36; }
// A finger on the glass or on its wheel: the time goes where it is. On a name: that one of the two.
bool Rewind::touch(bool down, bool held, int x, int y) {
    if (!held || stage != WIND) {
        if (grab && stage == WIND) want = ran && c < r->last() - 1 ? FORTH : STAND;      // it goes on if it was going
        grab = false;
        return false;
    }
    if (down && both() && y < TOP - 4 && y > 8 && x > LEFT - 10) { pick(x < LEFT + LONG_ / 2); return true; }
    if (down && over(x, y)) {
        const float at = LEFT + column((int)c);
        grab = true; ran = want != STAND; want = STAND;
        off = y > TOP + TALL && std::fabs(x - at) < 16 ? at - x : 0;                     // taken by the wheel it does not jump
        snd::play(SFX_FLICK, .8f, 1.2f);
    }
    if (!grab) return false;
    goal = r->first() + std::clamp((x + off - LEFT) / (LONG_ - 1.f), 0.f, 1.f) * (r->last() - r->first());
    return true;
}
void Rewind::line() const {
    if (let < .01f || !shows()) return;
    const float up = std::round((1 - let) * (1 - let) * -150), y = TOP + up, low = y + TALL;
    constexpr float X = LEFT;
    for (float x : {X + 3, X + LONG_ - 5}) gfx::rect(x + 2, 0, 2, y, 0x40342606), gfx::rect(x, 0, 2, y, 0xFFE4ECE8);
    gfx::rect(X + 2, y + 4, LONG_ + 2, TALL + 6, 0x40342606);
    gfx::rect(X - 1, y, LONG_ + 2, TALL, 0xB0503418);
    gfx::canvas(print, 0, 0, LONG_, TALL, X, y);
    gfx::rect(X, y + 3, LONG_, 1, 0x40FFFFFF);
    gfx::rect(X - 1, y, 1, TALL, 0x90FFFFFF); gfx::rect(X + LONG_, y, 1, TALL, 0x60FFFFFF);
    gfx::rect(X - 3, y - 3, LONG_ + 6, 4, 0xFFF2FCFC); gfx::rect(X - 3, y + 1, LONG_ + 6, 1, 0xFFCECCB0);
    gfx::rect(X - 3, low, LONG_ + 6, 5, 0xFFF2FCFC); gfx::rect(X - 3, low + 5, LONG_ + 6, 1, 0xFFCECCB0);
    for (int q = 0; q < LONG_; q += 5) gfx::rect(X + q, low + 6, 2, 2, 0xFFE4ECE8);                      // the teeth it rolls on
    for (int m = 0; m < r->marks(); m++) {                                                               // where something drained the rail has its colour
        const float a = X + column(r->mark(m).clear), z = std::max(a + 3, X + column(r->mark(m).done));
        gfx::rect(a, low + 1, z - a, 4, kInk[r->at(r->mark(m).clear).clearColor]);
    }
    // now
    const float at = std::round(X + (c - r->first()) * (LONG_ - 1) / std::max(1, r->last() - r->first())), R = 10.5f * (1 + .2f * hot), wy = low + 8 + R, turn = (at - X) / 10.5f;
    gfx::rect(at + 1, y + 1, 2, TALL - 1, 0x60342606); gfx::rect(at - 1, y - 4, 2, TALL + 5, gfx::WHITE);
    auto ring = [&](float x, float cy, float in, float out, u32 c0) {
        for (int k = 0; k < 20; k++) {
            const float p = k * (float)M_PI / 10, q = p + (float)M_PI / 10, c1 = std::cos(p), s1 = std::sin(p), c2 = std::cos(q), s2 = std::sin(q);
            gfx::tri(x + c1 * in, cy + s1 * in, x + c1 * out, cy + s1 * out, x + c2 * out, cy + s2 * out, c0);
            if (in > 0) gfx::tri(x + c1 * in, cy + s1 * in, x + c2 * out, cy + s2 * out, x + c2 * in, cy + s2 * in, c0);
        }
    };
    ring(at + 2, wy + 2, R - 2.6f, R + 1, 0x50342606);
    auto spokes = [&](float thick, u32 c0) { for (int k = 0; k < 3; k++) { const float g = k * (float)M_PI / 3 - turn, dx = std::cos(g) * (R - 1), dy = std::sin(g) * (R - 1); gfx::line(at - dx, wy - dy, at + dx, wy + dy, thick, c0); } };
    ring(at, wy, R - 1, R + 1, 0xFF1A1480); spokes(1.6f, 0xFF3A3AE0); ring(at, wy, R - 2.6f, R, 0xFF4A4AF4);
    ring(at, wy, 0, 2.6f, 0xFFF2FCFC);
    // Which of the two it is; L is the one on the left, R the one on the right.
    char s[24] = "CHAIN";                                                      // how long it got; the tank counts along, this does not
    if (links.have()) std::snprintf(s, sizeof s, "CHAIN %d", links.mark(links.marks() - 1).link);
    const bool two = both();
    const Rect &l = kRects[SPR_BIG_L], &k = kRects[SPR_BIG_R];
    const float ty = y - 22, mid = ty + 6;
    auto name = [&](const char* w, float x, float align, bool on) {
        const float wide = gfx::width(FONT_TEXT, w);
        gfx::label(FONT_TEXT, w, x, ty, on ? gfx::WHITE : 0xFFDCD6B8, align);
        if (on && two) gfx::rect(x - wide * align, ty + 14, wide, 2, gfx::WHITE);
    };
    if (two || r != &big) name(s, X + (two ? 13 + l.w : 10), 0, r != &big);
    if (two || r == &big) name(two ? "BIGGEST" : "BIGGEST CLEAR", two ? X + LONG_ - 14 - k.w : X + 10, two ? 1 : 0, r == &big);
    if (two) gfx::sprite(SPR_BIG_L, X + 9, std::round(mid - l.h / 2.f)), gfx::sprite(SPR_BIG_R, X + LONG_ - 10 - k.w, std::round(mid - k.h / 2.f));
}

// It counts as the grains leave, and backwards as they return.
void Rewind::draw(float tx, float ty) const {
    if (stage != WIND || c < r->clear()) return;
    int first = r->clear(), last = r->cleared(), link = 0; float mid = this->mid;            // in a chain every drain has a number of its own
    for (int m = 0; m < r->marks(); m++) if (r->marks() > 1 && c >= r->mark(m).clear) first = r->mark(m).clear, last = r->mark(m).done, mid = mids[m], link = r->mark(m).link;
    const float at = c - zero, done = (float)(last - zero), fade = std::clamp((done + 46 - at) / 16, 0.f, 1.f);
    if (fade <= 0) return;
    const float a = (float)(first - zero + CLEAR_HOLD), u = std::clamp((at - a) / std::max(1.f, done - a), 0.f, 1.f);
    int gone = 0;
    for (int i = first; i <= std::min((int)c, last); i++) gone += r->at(i).gone;
    if ((int)c < last) gone += (int)(r->at((int)c + 1).gone * (c - std::floor(c)));
    if (!gone) return;
    char s[24];
    if (gone > 999) std::snprintf(s, sizeof s, "%d,%03d", gone / 1000, gone % 1000); else std::snprintf(s, sizeof s, "%d", gone);
    const float pop = u >= 1 ? 1 + .25f * std::exp(-(at - done) * .22f) * std::cos((at - done) * .5f) : 1, k = std::min(1.25f, 112 / gfx::width(FONT_HEAD, s)) * pop;
    const u32 ink = (u32)(fade * 255) << 24;
    static const s8 ring[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, 2}, {1, 2}, {-1, -1}, {1, -1}};
    const float x = tx + W / 2.f, y = ty + mid - 11 * k;
    for (auto& r : ring) gfx::text(FONT_HEAD, s, x + r[0], y + r[1], (gfx::INK & 0xFFFFFF) | ink, .5f, k);
    gfx::text(FONT_HEAD, s, x, y, (gfx::WHITE & 0xFFFFFF) | ink, .5f, k);
    if (link < 2) return;                                                      // said as it was in the game
    std::snprintf(s, sizeof s, "CHAIN %d", link);
    for (auto& r : ring) gfx::text(FONT_NUMBER, s, x + r[0], y - 19 + r[1], (gfx::INK & 0xFFFFFF) | ink, .5f);
    gfx::text(FONT_NUMBER, s, x, y - 19, (kInk[2] & 0xFFFFFF) | ink, .5f);
}
