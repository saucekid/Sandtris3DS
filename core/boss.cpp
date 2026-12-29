#include "boss.h"
#include "crack.h"
#include "puzzle.h"
#include "things.h"

#include <algorithm>
#include <cstring>

namespace sand {
void Turns::start(u32 seed) { *this = Turns(); rng.s = seed * 2654435761u ^ 0x5bd1e995u; if (!rng.s) rng.s = 1; for (int k = 0; k < 4; k++) rng.next(); }
BossKind Turns::next() {
    constexpr int SETTLED = 8;
    //                                 HOSE NECKS TUBES COIL LANE PIPES ROLLER CHILL CLOCK
    static constexpr u8 FIRST[BOSSES] = {4,   2,    9,    4,   9,   1,    12,    4,    10}, LATER[BOSSES] = {7, 8, 5, 7, 5, 9, 4, 7, 5};
    const int n = std::min(visits++, SETTLED);
    int w[BOSSES], all = 0, k = 0;
    for (int b = 0; b < BOSSES; b++) { w[b] = b == last[0] || b == last[1] || b == last[2] ? 0 : FIRST[b] * (SETTLED - n) + LATER[b] * n; all += w[b]; }
    for (int at = rng.below(all); at >= w[k]; k++) at -= w[k];
    last[2] = last[1]; last[1] = last[0]; last[0] = (u8)k;
    return (BossKind)k;
}

namespace {
using u64 = unsigned long long;
constexpr u8 THING_CELL = FIXED;
u16 queue[NCELLS];                               // cells the paint is spreading from
int queued = 0, dealt = 0;
u8 dye = 0;                                      // and its colour. It runs on after a drain has ended what counts as painted
u8 floeOf[NCELLS];                               // HEATING OFF: which floe a grain is frozen into
Tape tape;                                        // what the sand did in this loop
u32 tapeRoom[Boss::TAPEROOM];
int tapeAt[Boss::LOOPMOST];                // where on it each piece came down

// A thing turned by sixteenths, made when it is first needed: a bit for every grain, the very ones that are drawn.
struct Posed { int w = 0, h = 0, x = 0, y = 0; u64 m[GRAINS]; bool at(int c, int r) const { return r >= 0 && r < h && c >= 0 && c < w && m[r] >> c & 1; } };
const Posed& posed(int kind, int rot) {
    static Posed all[SHAPES_THROWN][16];
    static constexpr int COS[16] = {256, 237, 181, 98, 0, -98, -181, -237, -256, -237, -181, -98, 0, 98, 181, 237};
    Posed& o = all[kind][rot & 15];
    if (o.w) return o;
    static char g[GRAINS][GRAINS];
    thingGrains(kind, COS[rot & 15], COS[(rot + 12) & 15], g);
    int x0 = GRAINS, x1 = -1, y0 = GRAINS, y1 = -1;
    for (int y = 0; y < GRAINS; y++) for (int x = 0; x < GRAINS; x++) if (g[y][x]) {
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y0 == GRAINS) y0 = y;
        y1 = y;
    }
    for (int y = y0; y <= y1; y++) { o.m[y - y0] = 0; for (int x = x0; x <= x1; x++) if (g[y][x]) o.m[y - y0] |= (u64)1 << (x - x0); }
    o.x = x0; o.y = y0; o.h = y1 - y0 + 1; o.w = x1 - x0 + 1;
    return o;
}
bool within(const Thing& q, int col, int row) { return posed(q.kind, q.rot).at(col - q.x, row - q.y); }
bool loose(u8 c) { return c && !fixed(c); }
int tri(int v, int n) { v %= 4 * n; return v < n ? v : v < 3 * n ? 2 * n - v : v - 4 * n; }      // to and fro between -n and n
}  // namespace
int thingW(int kind, int rot) { return posed(kind, rot).w; }
int thingH(int kind, int rot) { return posed(kind, rot).h; }
int thingRow(int kind, int rot, int row) { const Posed& p = posed(kind, rot); int n = 0; for (int c = 0; c < p.w; c++) n += p.at(c, row); return n; }
void thingCorner(int kind, int rot, int& x, int& y) { const Posed& p = posed(kind, rot); x = p.x; y = p.y; }
void thingGrains(int kind, int co, int si, char (&out)[GRAINS][GRAINS]) {
    const Shape& f = kThings[kind];
    static char raw[GRAINS + 2][GRAINS + 2];
    std::memset(raw, 0, sizeof raw);
    for (int y = 0; y < GRAINS; y++) for (int x = 0; x < GRAINS; x++) {
        const int dx = 2 * x - 39, dy = 2 * y - 39, u = dx * co + dy * si + f.w * 256, v = dy * co - dx * si + f.h * 256;      // twice the place in the picture, in 256ths
        if (u < 0 || v < 0 || u >> 9 >= f.w || v >> 9 >= f.h) continue;
        const char m = f.row[v >> 9][u >> 9];
        if (m != '.') raw[y + 1][x + 1] = m;
    }
    for (int y = 0; y < GRAINS; y++) for (int x = 0; x < GRAINS; x++) {       // a grain that sticks out alone is only the turning: off with it
        const char* p = &raw[y + 1][x + 1];
        out[y][x] = *p && (p[1] != 0) + (p[-1] != 0) + (p[GRAINS + 2] != 0) + (p[-GRAINS - 2] != 0) > 1 ? *p : 0;
    }
}

void Boss::start(BossKind k, u32 seed) {
    *this = Boss{};
    kind = k;
    rng.s = seed ? seed : 77;
    for (int i = 0; i < 3; i++) rng.next();
    lastKind = rng.below(SHAPES_THROWN);
    pipe = rng.below(3);
    queued = dealt = 0;
    tape.give(nullptr, 0);
    std::memset(floeOf, 0, sizeof floeOf);
}
int Boss::whose(int c, int r) { return floeOf[r * W + c]; }
void Boss::prepare(Board& b) {
    b.toyIn = 1 << 28; b.base = pace(); b.ramp = 0; b.gap = 7;
    for (auto& n : b.next) n.toy = NO_TOY;
    b.held.toy = b.piece.toy = NO_TOY;
    for (int i = 0; i < NCELLS; i++) if (solid(b.g[i])) b.g[i] = (u8)((1 + (b.g[i] >> 3 & 3)) | (i * 7 % 4) << 3), b.wake(i % W, i / W);      // toys are taken away; sand of their colour fills the place
    b.ntoys = 0;
    b.changed = true;
}
// White sand gets a colour back: for every white grain, that of the nearest sand that still has one, so it closes up like any other heap.
static void nearest(const u8* g) {
    int n = 0;
    for (int i = 0; i < NCELLS; i++) { const int c = g[i] & COLOR; floeOf[i] = c && c < WHITE ? (u8)c : 0; if (floeOf[i]) queue[n++] = (u16)i; }
    for (int k = 0; k < n; k++) {
        const int i = queue[k], x = i % W;
        for (const int j : {x ? i - 1 : -1, x < W - 1 ? i + 1 : -1, i - W, i + W}) if (j >= 0 && j < NCELLS && !floeOf[j] && (g[j] & COLOR) == WHITE) floeOf[j] = floeOf[i], queue[n++] = (u16)j;
    }
}
static u8 healed(const u8* g, int i) {                                    // it may have slid since: then whatever lies next to it
    int c = floeOf[i];
    for (const int j : {i - 1, i + W, i + 1, i - W}) if (!c && j >= 0 && j < NCELLS && (g[j] & COLOR) < WHITE) c = g[j] & COLOR;
    return (u8)((g[i] & ~COLOR) | (c ? c : 1 + (i / W + i % W / 3) / 14 % 4));
}
void Boss::release(Board& b) {
    if (kind == TUBES) nearest(b.g);
    for (int i = 0; i < NCELLS; i++) {
        u8& c = b.g[i];
        if ((c & COLOR) == WHITE) c = healed(b.g, i);
        if (icy(c)) c = floeOf[i] ? (u8)(inIce(c) | (c >> 5 & 3) << 3) : 0;
        floeOf[i] = 0;
        if (c & WET && !solid(c)) c &= (u8)~WET;
        if (c) b.wake(i % W, i / W);
    }
    floes = 0;
    b.keeps = false;
    if (!going) b.spawnT = 30;
    b.gap = 15;
    b.rush = 0;
    b.wide = W;
    b.only = 0xFF;
    b.paint = false;
    b.toyIn = 9 + rng.below(7);
    b.changed = true;
}
int Boss::swayX(int k) const { return 12 + k * 24 + (hits ? tri((int)(lost / 5) + k * 9, 9) : 0); }

int Boss::surface(const Board& b, int cx) const {
    cx = cx < 0 ? 0 : cx >= W ? W - 1 : cx;
    for (int r = RIM; r < H - 1; r++) if (loose(b.cell(cx, r)) && b.cell(cx, r + 1)) return r - RIM;
    return VISIBLE;
}
// The middle of the highest stretch of sand, 2 * half wide.
int Boss::highest(const Board& b, int half, int from, int to) const {
    int best = 1 << 28, at = (from + to) / 2, sum = 0;
    int top[W];
    for (int i = 0; i < W; i++) top[i] = surface(b, i);
    for (int m = from; m <= to; m += 3) {
        sum = 0;
        for (int i = m - half; i < m + half; i += 2) sum += top[i < 0 ? 0 : i >= W ? W - 1 : i];
        if (sum < best) { best = sum; at = m; }
    }
    return at;
}
int Boss::near() const {
    int n = 0;
    switch (kind) {
    case HOSE: n = phase == WARN || phase == ACT ? 15 : 0; break;         // any drain will do, but only while it is at work
    case NECKS: n = plug * 100 / hold(); break;
    case TUBES: n = painted && paintT ? 60 : 0; break;                   // painted: now drain that colour
    case COIL: n = blow ? drains * 100 / flat() : 0; break;
    case ROLLER: n = laid() ? 10 + shut * 8 / 10 : 0; break;
    case LANE: n = visit ? 0 : back * 100 / wants(); for (int i = 0; i < nthings; i++) if (things[i].freed) { n += 50 / wants(); break; } break;
    case PIPES:
        if (loaded) n = upside ? 75 : 80 + gulped / 55;
        else if (mark && upside) n = (borne - mark + PILE[hits < 3 ? hits : 2]) * 70 / PILE[hits < 3 ? hits : 2];
        break;
    case CHILL: n = floes && phase == ACT && t > FROZEN && !blow ? (100 - held_) * 100 / 66 : 0; break;
    case CLOCK: n = phase == ACT && !blow && loop <= HOLDS && (knows || (visit && hits)) && !provoked ? 20 : 0; break;      // another colour, and in time
    default: break;
    }
    return n < 0 ? 0 : n > 100 ? 100 : n;
}
bool Boss::stays(const Board& b) const {
    if (!hits || since > held() || waited > 2400) return false;                             // nobody has to repair it
    if (phase >= LAST || (misses >= patience() && phase != HURT)) return false;
    int high = 0;
    for (int c = 0; c < W; c++) high += loose(b.cell(c, RIM + 64)) && loose(b.cell(c, RIM + 66));
    return high < 26;
}
void Boss::hurt() {
    hits++;
    drains = misses = since = 0;
    hit = true;
    if (hits >= HITS) go(LAST, 0); else go(HURT, 120);
}

void Boss::ebb(Board& b) {
    b.sift();
    const bool was = b.over;
    b.over = false; tick(b); b.over = was;
}
void Boss::tick(Board& b) {
    hit = eased = coughed = thrown = letGo = fell = turned = blew = heavy = squeezed = pumped = broke = cracked = froze = landed_ = ticked = shrugs = snapped = lifted = began = rose = gives = false; thud = 0;
    took = 0;
    if (b.over || phase == ENTER) return;
    since++; waited += b.brim;
    int cleared = 0, land = -1;
    for (int i = 0; i < b.nevents; i++) {
        const Event& e = b.events[i];
        if (e.type == Ev::Clear) cleared = e.a;
        if (e.type == Ev::Land || e.type == Ev::Slam) land = e.x;
        if (e.type == Ev::Slam && kind == HOSE && !blow && hits >= 2 && phase == ACT && t > 30 && !spit) { spit = 260; coughed = true; }
    }
    if (phase >= LAST) {                         // nothing new comes, and everything it did is undone in peace
        if (!b.pieceLive && !going) b.spawnT = 0;
        if (kind == PIPES && upside && !b.clearT && !b.workT && !b.pieceLive && (!going || b.spawnT > 1)) flip(b);
    }
    if (kind == COIL || kind == CLOCK) for (int i = 0; i < b.nevents; i++) {
        const Event& e = b.events[i];
        if (e.type == Ev::Clear) b.only = 0xFF, mayT = 90;                // what falls together after your own drain counts as well
        else if (e.type == Ev::Land || e.type == Ev::Slam) b.only = (u8)(1 << e.a), mayT = 110, b.changed = true;
    }
    const bool fighting = phase == WARN || phase == ACT;
    if (cleared) switch (kind) {
        case HOSE: if (fighting) hurt(); break;
        case TUBES: if (painted && paintT && (b.g[b.order[0]] & COLOR) == painted && phase < HURT) { painted = 0; hurt(); } break;
        case COIL:                                                        // while it squeezes nothing hurts it: a drain only makes it gasp for a moment. Only the bulge can be hurt
            if (phase != ACT || blow || wide >= narrow() + 20) break;
            eased = true; gasp = 60; t += 60;
            break;
        case LANE:                                                        // a thing goes down with the sand it was lying in
            for (int i = 0; i < nthings; i++) for (int j = b.orderN; j-- && !things[i].freed;) {
                const int c = b.order[j] % W - things[i].x, r = b.order[j] / W - things[i].y;
                const int far = things[i].bedded ? 3 : 9;                 // what is packed in has to lose the sand right beside it
                things[i].freed = c > -far && r > -far && c < thingW(things[i].kind, things[i].rot) + far && r < thingH(things[i].kind, things[i].rot) + far;
            }
            for (int i = 0; i < nthings; i++) if (Thing& a = things[i]; !a.led && !a.freed && ++a.shaken >= (a.y + thingH(a.kind, a.rot) > H - 8 ? 3 : 5)) a.freed = true;      // each drain it sees loosens it a little: nothing stays for good
            break;
        case ROLLER: {                                                    // its own wet coat went down the drain, and it was still stuck to it; or the cut was bridged
            int wet = 0;
            for (int i = 0; i < b.orderN; i++) wet += (b.g[b.order[i]] & WET) != 0;
            tint = b.clearColor;
            if (phase == ACT && (blow ? laid() : tint == coat && wet > 240)) { if (!b.brim) b.lag += wet; hurt(); }      // paint is no sand: it does not count towards the depth
            break;
        }
        case CLOCK: counted(b, cleared); break;
        case PIPES: heap = heap + cleared / 3 > 900 ? 900 : heap + cleared / 3; break;
        default: break;
    }
    // a piece dropped hard on the bulge squeezes air out of it. When it is flat it has had enough
    if (kind == COIL && blow && phase == ACT && blobH > 3) for (int i = 0; i < b.nevents; i++) {
        const Event& e = b.events[i];
        if (e.type != Ev::Slam || e.x < blobX - blobW(blobH) - 4 || e.x > blobX + blobW(blobH) + 4) continue;
        squeezed = true;
        blobTo = blobH > 22 ? blobH - 16 : 6;
        if (pokes()) blobTo = 0, pokeT = TELL + stays_();                 // off it goes
        if (++drains >= flat()) { blobTo = 0; hurt(); }
    }
    if (kind == TUBES && land >= 0) paint(b);
    if (kind == CHILL && land >= 0 && iced() && phase == ACT) {
        bool slam = false, on = false;
        for (int i = 0; i < b.nevents; i++) slam |= b.events[i].type == Ev::Slam;
        if (slam && !blow && t > FROZEN && floe[0].id) for (int c = 0; c < 4 * CELL && !on; c += 2) for (int r = 4 * CELL - 1; r >= 0 && !on; r--) if (b.piece.at(r / CELL, c / CELL)) {
            for (int d = 1; d <= THROUGH; d++) if (const int x_ = b.px + c, y_ = b.py + r + d; x_ >= 0 && x_ < W && y_ < H && floeOf[y_ * W + x_] == 1) on = true;
            break;
        }
        if (!on) freeze(b);
        else {                                                            // ice on ice: the piece goes to bits, and the sheet cracks
            cold = false; cracked = true; brokeX = b.px + 2 * CELL; brokeY = b.py + 3 * CELL - RIM;
            if (++cracks >= (visit ? 1 : hits ? 2 : 1)) shatter(b);          // the first one breaks at once, and shows how it is done
        }
    }
    if (kind == ROLLER && coat) for (int i = 0; i < b.nevents; i++) if ((b.events[i].type == Ev::Land || b.events[i].type == Ev::Slam) && b.events[i].a == coat) answered = true, b.only = 0xFF, b.changed = true;
    if (kind == CLOCK && holdsTime && loop == COUNT) landing(b);
    if (b.clearT || b.workT) { if (kind == CLOCK && holdsTime && loop <= HOLDS) tape.see(b.g); return; }
    t++;
    lost++;
    if (paintT) paintT--;
    const Phase was = phase;
    const bool up = upside;
    switch (kind) {
    case HOSE: hose(b); break;
    case NECKS: necks(b); break;
    case TUBES: tubes(b); break;
    case COIL: coil(b); break;
    case LANE: lane(b); break;
    case PIPES: pipes(b); break;
    case ROLLER: roller(b); break;
    case CHILL: chill(b); break;
    case CLOCK: clock(b); break;
    default: break;
    }
    if (kind == PIPES ? up && !upside : was == ACT && phase == AWAY) misses++;      // the pipes can only be stopped while down is up
    for (int i = 0; i < nthings; i++) if (things[i].freed) misses = 0;
}

// ---- 1. The hose sucks up the top of the highest sand. A clear while it is down there is more than it can swallow. ----
void Boss::hose(Board& b) {
    switch (phase) {
    case AWAY:
        if (t < len) break;
        blow = !blow && belly >= 150;                                     // what it took it gives back next time, all mixed up
        if (blow) { lastKind = b.px + 2 * CELL < W / 2; x = lastKind ? 26 : W - 26; }
        else { x = highest(b, 20, 24, W - 24); belly = 0; }
        y = surface(b, x);
        go(WARN, 130);
        break;
    case WARN: y = surface(b, x); if (t >= len) { lost = 0; more = y + 26; go(ACT, blow ? 330 : hits ? 420 : 340); } break;
    case ACT: {
        if (blow) {                                                       // once across and back, and it all comes down as single grains of any colour
            if (t < 24) break;
            if (t % 2 == 0) { x += lastKind & 1 ? 1 : -1; if (x <= 22 || x >= W - 22) lastKind ^= 1; }
            int up = VISIBLE;                                             // the heap, and not what is still on its way down to it
            for (int i = -20; i <= 20; i += 4) {
                int s = 0;
                for (int deep = 0, c = std::clamp(x + i, 0, W - 1); s < VISIBLE && deep < 5; s++) deep = b.cell(c, RIM + s) ? deep + 1 : 0;
                if (s < VISIBLE) s -= 5;
                if (s < up) up = s;
            }
            y += std::clamp(up - y, -2, 2);
            const bool gush = (t - 24) % SPURT < SPURT / 2;               // a lump at a time, as they come down the hose
            const int left = (len - 20 - t) / 2, r0 = y > 74 ? y - 34 : y > 48 ? 40 : -1;      // never where it would end the game by itself
            for (int n = left > 0 ? gush ? (belly + left - 1) / left : 0 : belly ? 6 : 0; n > 0 && belly; n--) {
                belly--;
                const int c = x - 16 + rng.below(33), r = r0 + rng.below(7);
                if (r0 < 0 || c < 0 || c >= W || b.g[(RIM + r) * W + c]) continue;
                if (b.pieceLive && c >= b.px && c < b.px + 4 * CELL && RIM + r >= b.py && RIM + r < b.py + 4 * CELL) { belly += n > 1; continue; }      // the piece is in the way
                b.put(c, RIM + r, (u8)((1 + rng.below(4)) | rng.below(4) << 3));
                b.changed = true;
            }
            if (t >= len) { belly = 0; go(AWAY, 430 - hits * 60); }
            break;
        }
        if (t < 18) { y = surface(b, x); break; }                         // the brush has to get there first
        if (hits && t % 3 == 0) { if (!lastKind) lastKind = 1; const int d = lastKind & 1 ? 1 : -1; x += d; if (x <= 24 || x >= W - 24) lastKind ^= 1; }
        int up = VISIBLE;
        for (int i = -16; i <= 16; i += 4) { const int s = surface(b, x + i); if (s < up) up = s; }
        y = up;
        for (int n = 0; n < 5 && belly < 850 && !spit; n++) {
            const int c = x - 20 + rng.below(41), r = surface(b, c);
            if (c < 0 || c >= W || r >= more + (hits ? 6 : 0) || r >= VISIBLE - 8) continue;
            u8& g = b.g[(RIM + r) * W + c];
            if (took < 8) { tookColor[took] = g & COLOR; tookX[took] = (u8)c; tookY[took++] = (s16)r; }
            g = 0;
            b.wake(c, RIM + r);
            b.changed = true;
            belly++;
        }
        for (int n = 0; n < 5 && spit; n++) {                             // it chokes on the bang and lets go of a mouthful
            const int c = x - 14 + rng.below(29), r = RIM + (y > 26 ? y - 12 - rng.below(10) : 14);
            spit--;
            if (belly) belly--;
            if (c < 0 || c >= W || b.g[r * W + c]) continue;
            b.put(c, r, (u8)((1 + rng.below(4)) | rng.below(4) << 3));
        }
        if (t >= len) go(AWAY, belly >= 150 ? 170 : 520 - hits * 60);
        break;
    }
    case HURT: spit = belly = 0; blow = false; if (t >= len) go(AWAY, 240); break;      // it has coughed all of it up: that is gone for good
    default: spit = 0; break;
    }
}

// ---- 2. The necks wet the sand under them. A tower that reaches one stops it, but the jet washes the top away: it has to stay buried until it bursts. ----
void Boss::necks(Board& b) {
    b.dry();
    if (hits == 2 || phase == BEATEN) b.dry();                                               // the water runs hot
    if (phase == AWAY && t >= len) {
        for (auto& n : nozzle) n = 0;
        const int want = visit && pace() > 300 ? 1 : hits && !visit ? 3 : 2;      // deep down the pieces are quick enough: one shower will do
        for (int n = 0; n < want;) { const int k = rng.below(NOZZLES); if (!nozzle[k]) nozzle[k] = 1, n++; }
        go(WARN, 130);
    } else if (phase == WARN && t >= len) { for (auto& n : nozzle) n = (u8)(n ? 2 : 0); go(ACT, visit ? briefer(560, 300) : 780); }
    else if (phase == ACT && t >= len && !plug) { for (auto& n : nozzle) n = 0; go(AWAY, 230); }
    else if (phase == HURT && t >= len) { for (auto& n : nozzle) n = 0; go(AWAY, 200); }
    if (phase != ACT) { plug = 0; plugged = -1; return; }
    bool held = false;
    for (int k = 0; k < NOZZLES; k++) if (nozzle[k] == 2) {
        const int mid = swayX(k), reach = t < 14 ? -1 : (68 * (t - 14) + 3 * (t - 14) * (t - 14)) / 40;      // how far the water has fallen since the tap opened
        for (int n = visit && pace() > 200 ? t & 1 : 0; n < (visit ? 1 : 3); n++) {
            const int c = mid - 9 + rng.below(19), r = c < 0 || c >= W ? VISIBLE : surface(b, c);
            if (r - mouth() > reach) continue;                             // it is wet where the drops are, and no sooner
            for (int j = 0; j < 7 && r + j < VISIBLE; j++) { u8& g = b.g[(RIM + r + j) * W + c]; if (loose(g)) g |= WET; }
        }
        int top = VISIBLE, full = 0;
        for (int c = mid - 6; c <= mid + 6; c++) if (c >= 0 && c < W) { const int s = surface(b, c); full += s <= mouth(); if (s < top) top = s; }
        const int far = top - mouth();
        for (int n = far > reach || (visit && (t >> 1) % 5 < (pace() > 250 ? 4 : 3)) ? 0 : far < 44 ? 2 + ((t + k) & 1) : (t + k) % 2 == 0; n > 0; n--) {      // the jet digs: the top is washed off and down the sides, the harder the nearer
            const int c = mid - 9 + rng.below(19), side = mid + (rng.below(2) ? 1 : -1) * (12 + rng.below(9));
            if (c >= 0 && c < W && side >= 0 && side < W) {
                const int r = surface(b, c), to = surface(b, side) - 1;
                if (r < VISIBLE && to > r && !b.g[(RIM + to) * W + side]) {
                    u8& g = b.g[(RIM + r) * W + c];
                    b.g[(RIM + to) * W + side] = g; g = 0;
                    b.wake(c, RIM + r); b.wake(side, RIM + to);
                    b.changed = true;
                }
            }
        }
        if (full < 5 || held || (plug && plugged != k)) continue;
        held = true;
        plugged = k;
        if (++plug < hold()) continue;
        for (auto& n : nozzle) n = 0;
        nozzle[k] = 3;
        for (int i = 0; i < NCELLS; i++) if (b.g[i] & WET) b.g[i] &= (u8)~WET, b.wake(i % W, i / W);       // the water is off: the towers come down
        b.changed = true;
        x = mid;
        plug = 0; plugged = -1;
        hurt();
        return;
    }
    if (!held && plug && (plug -= 2) <= 0) plug = 0, plugged = -1;       // it gets its breath back
}

// ---- 3. The tubes bleach the highest sand. White sand takes the colour of a piece that lands on it. ----
void Boss::paint(Board& b) {
    const Piece& p = b.piece;
    if (spread) return;
    queued = dealt = 0;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (p.at(r, c))
        for (int j = -3; j < CELL + 3; j++) for (int i = -3; i < CELL + 3; i++) {
            const int gx = b.px + c * CELL + i, gy = b.py + r * CELL + j;
            if (gx < 0 || gx >= W || gy < 0 || gy >= H || (b.g[gy * W + gx] & COLOR) != WHITE || queued >= NCELLS) continue;
            b.g[gy * W + gx] = (u8)((b.g[gy * W + gx] & ~COLOR) | p.color);
            queue[queued++] = (u16)(gy * W + gx);
        }
    if (queued) { painted = dye = p.color; paintT = 1300; spread = queued; b.changed = true; }
}
void Boss::tubes(Board& b) {
    for (int n = 0; n < 60 && dealt < queued; n++) {                      // the paint runs on from grain to grain
        const int i = queue[dealt++], cx = i % W, cy = i / W;
        for (int k = 0; k < 8; k++) {
            static constexpr s8 D[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {2, 1}, {-2, 1}, {1, -2}, {-1, 2}};
            const int gx = cx + D[k][0], gy = cy + D[k][1];
            if (gx < 0 || gx >= W || gy < 0 || gy >= H || queued >= NCELLS) continue;
            u8& g = b.g[gy * W + gx];
            if ((g & COLOR) != WHITE || queued >= DYES) continue;
            g = (u8)((g & ~COLOR) | dye);
            queue[queued++] = (u16)(gy * W + gx);
        }
        b.changed = true;
    }
    spread = queued - dealt;
    switch (phase) {
    case AWAY: if (t >= len) {
        x = highest(b, 16, 20, W - 20);
        x2 = x < W / 2 ? highest(b, 12, W / 2 + 10, W - 16) : highest(b, 12, 16, W / 2 - 10);
        y = surface(b, x);
        go(WARN, 140);
    } break;
    case WARN: y = surface(b, x); if (t >= len) go(ACT, 210); break;
    case ACT: {
        y = surface(b, x);
        if (t < 26) break;                                                // the tubes are still on their way down
        const int R = t < 122 ? 12 + (t - 26) / 3 : 44;                                 // it eats its way from grain to grain, out from where it drips
        auto white = [&](int gx, int gy) { return gx >= 0 && gx < W && gy >= RIM && gy < H && (b.g[gy * W + gx] & COLOR) == WHITE; };
        for (int k = 0; k < (hits ? 2 : 1); k++) {
            const int mx = k ? x2 : x, rad = k ? R * 3 / 4 : R, my = surface(b, mx) + rad / 3 + (hits == 2 ? 16 : 0);
            for (int n = 0; n < 280; n++) {
                const int dx = rng.below(2 * rad + 1) - rad, dy = rng.below(2 * rad + 1) - rad, gx = mx + dx, gy = RIM + my + dy;
                if (dx * dx + dy * dy > rad * rad || gx < 0 || gx >= W || gy < RIM || gy >= H) continue;
                u8& g = b.g[gy * W + gx];
                if (!loose(g) || (g & GOING) || (g & COLOR) == WHITE) continue;
                if (dx * dx + dy * dy > 49 && !white(gx - 1, gy) && !white(gx + 1, gy) && !white(gx, gy - 1) && !white(gx, gy + 1)) continue;
                if (took < 8) { tookColor[took] = g & COLOR; tookX[took] = (u8)gx; tookY[took++] = (s16)(gy - RIM); }
                g = (u8)((g & ~COLOR) | WHITE);                       // it can only break a bridge, so there is none to look for
            }
        }
        if (t >= len) go(AWAY, 350 - hits * 50);
        break;
    }
    case HURT: if (t >= len) go(AWAY, 240); break;
    default:                                                             // beaten: the white sand gets its colour back, from the left to the right
        if (t <= 1) nearest(b.g);
        if (t <= W * 2) {
            const int to = t < W * 2 ? t / 2 : W - 1, from = t < W * 2 ? std::max(0, to - 5) : 0;      // some of it slides back to where the colour has been: go over it again
            for (int i = 0; i < H; i++) for (int c = from; c <= to; c++) { u8& g = b.g[i * W + c]; if ((g & COLOR) == WHITE) g = healed(b.g, i * W + c); }
        }
        break;
    }
}

// ---- 4. The tentacle squeezes the tank. A clear while it holds on makes it let go. ----
bool Boss::squeeze(Board& b) {
    const int c = wide - 1;
    if (b.pieceLive) {                                                    // the piece is pushed along; if it is stuck, the wall waits
        for (int n = 0; n < 2; n++) {
            bool in = false;
            for (int r = 0; r < 4; r++) for (int k = 0; k < 4; k++) in |= b.piece.at(r, k) && b.px + (k + 1) * CELL > c;
            if (!in) break;
            if (b.collides(b.piece, b.px - 1, b.py)) return false;
            b.px--;
        }
    }
    u8 spare[H];
    int n = 0;
    for (int r = H - 1; r >= 0; r--) {
        u8* row = b.g + r * W;
        if (row[c]) {
            int k = c - 1;
            while (k >= 0 && row[k]) k--;
            if (k >= 0) std::memmove(row + k, row + k + 1, (size_t)(c - k)), b.wake(k, r), b.wake(c - 1, r);
            else {                                                        // no room in this row: it shoves along as far as it can, and there one column is lifted by a grain. So layers stay layers, and get thicker
                u8 up = row[c];
                const int u = rng.below(c), v = rng.below(c);
                k = u > v && r % 3 == 0 ? u : v;                          // a little more often near the wall: that is where it heaps up
                const bool under = b.pieceLive && k >= b.px - 1 && k <= b.px + 4 * CELL;
                if (under) k = (k + c / 2) % c;
                for (int i = c - 1; i >= k; i--) { const u8 g = row[i]; row[i] = up; up = g; }
                b.wake(k, r); b.wake(c - 1, r);
                int y = r - 1;
                for (; y >= 0 && b.g[y * W + k]; y--) { const u8 g = b.g[y * W + k]; b.g[y * W + k] = up; up = g; b.wake(k, y); }
                if (y >= 0) b.g[y * W + k] = up, b.wake(k, y); else spare[n++] = up;
            }
        }
        row[c] = THING_CELL;
    }
    for (int tries = 0; n && tries < 4 * W; tries++) {                    // what a full row could not take comes out on top, all along it
        const int k = more = (more + 7) % c;
        int r = H - 1;
        while (r > 0 && b.g[r * W + k]) r--;
        if (r < RIM / 2) continue;
        b.g[r * W + k] = spare[--n];
        b.wake(k, r);
    }
    wide--;
    b.wide = wide;
    b.changed = true;
    return true;
}
void Boss::widen(Board& b) {
    for (int r = 0; r < H; r++) { b.g[r * W + wide] = 0; b.wake(wide, r); }
    b.wide = ++wide;
    b.changed = true;
}
// It heaves against the sand: the wall goes in and out, and the colours beside it are mixed, so a join there breaks.
void Boss::knead(Board& b) {
    if (visit && !heave) return;                                         // mixed sand never sorts itself out again: that lost most games of an endless swim. There it only does it once each time
    for (int n = visit ? 16 : 44; n > 0; n--) {
        const int c = wide - 1 - rng.below(34), r = RIM + rng.below(VISIBLE), c2 = c + rng.below(13) - 6, r2 = r + rng.below(17) - 8;
        if (c2 < 0 || c2 >= wide || r2 < RIM || r2 >= H) continue;
        u8 &p = b.g[r * W + c], &q = b.g[r2 * W + c2];
        if (!loose(p) || !loose(q) || (p | q) & GOING) continue;
        const u8 k = p; p = q; q = k;
        b.changed = true;
    }
}
// The end of it swells under the sand, a row at a time, and lifts what lies on it: every column goes up by a grain, so layers stay layers.
// (It took grains out from under the heap and laid them on top, which turned the lowest colours into crumbs all over it.)
void Boss::swell(Board& b, int h) {
    const int most = h > blobH ? h : blobH, half = blobW(most);
    for (int r = H - most; r < H; r++) for (int c = blobX - half; c <= blobX + half; c++) {
        u8& g = b.g[r * W + c];
        const bool in = blob(c, r, h), was = (g & COLOR) == FIXED;
        if (in == was) continue;
        if (in && g) {
            u8 hand = g;
            for (int up = r - 1; up >= 0; up--) {
                u8& over = b.g[up * W + c];
                if (over && !loose(over)) continue;                       // (past what is no sand and stays where it is)
                const u8 k = over; over = hand; hand = k;
                b.wake(c, up);
                if (!k) break;
            }
        }
        g = in ? THING_CELL : 0;
        b.wake(c, r);
    }
    blobH = h;
    b.changed = true;
}
void Boss::coil(Board& b) {
    if (blobH && !(blow && phase == ACT)) swell(b, blobH - 1);      // whatever happens, the air goes out of it first
    if (blow && phase < LAST) {
        b.only = 0xFF;
        if (phase == AWAY) { if (!blobH) blow = false; return; }
        if (phase == HURT) { if (t >= len) go(AWAY, 100); return; }
        if (phase == WARN && t >= len) { drains = blobH = blobTo = pokeT = 0; go(ACT, pokes() ? 540 : 270); }
        if (phase != ACT) return;
        if (pokes()) {
            if (pokeT == 0) pumped = true;
            pokeT++;
            blobTo = pokeT > TELL && pokeT <= TELL + stays_() ? 16 + 2 * hits : 0;
            const int half = blobW(blobH) + 2;
            const bool under = b.pieceLive && b.px + 4 * CELL > blobX - half && b.px < blobX + half && b.py + 4 * CELL > RIM + surface(b, blobX) - 14;
            if (blobH > blobTo) swell(b, blobH - 1); else if (blobH < blobTo && !under && !b.clearT) swell(b, blobH + 1);
            if (pokeT > TELL + stays_() && !blobH) {
                if (t >= len) { drains = 0; go(AWAY, 60); return; }
                const int was = blobX;
                for (int k = 0; k < 20 && (blobX - was) * (blobX - was) < 34 * 34; k++) blobX = 22 + rng.below(W - 43);      // somewhere else
                pokeT = 0;
            }
            return;
        }
        const bool more_ = t < 28 * 5 ? !drains : drains && t % 84 < 28 && t > 28 * 7 && blobTo < 24;
        if (more_ && t % 28 == 1) pumped = true;
        if (more_ && t % 28 == 21) blobTo += visit ? 5 + hits : 7 + hits;                    // the gulp of air has come all the way along it by now
        const int half = blobW(blobH) + 2;
        const bool under = b.pieceLive && b.px + 4 * CELL > blobX - half && b.px < blobX + half && b.py + 4 * CELL > RIM + surface(b, blobX) - 14;      // never up into a piece about to land
        if (blobH > blobTo) swell(b, blobH - 1); else if (blobH < blobTo && t % 2 && !under && !b.clearT) swell(b, blobH + 1);
        if (t >= len) { drains = 0; go(AWAY, 60); }
        return;
    }
    if (gasp) gasp--;
    if (mayT) mayT--;
    if (wide == W && phase != ACT) b.only = 0xFF; else if (!mayT) b.only = 0;
    if (phase != ACT || gasp) heave = 0;
    if (phase == ACT && gasp > 40) { if (wide < narrow() + 18 && t % 2 == 0) widen(b); }
    else if (phase == ACT && (heave || (wide <= narrow() && (visit ? t == 240 : t % 150 == 0)))) {
        heave++;
        if (heave % 4 == 0) { if (heave / 20 % 2 == 0) { if (wide < narrow() + 6) widen(b); } else if (wide > narrow()) squeeze(b); }
        knead(b);
        if (heave >= 80) heave = 0;
    }
    else if (phase == ACT) { if (wide > narrow() && t > 28) { if (t % 2 == 0) squeeze(b); knead(b); } } else if (wide < W && (lost_ || (t % 3 == 0 && (phase != HURT || t > 14)))) widen(b);      // no faster than the sand can follow. The arm lies against the wall before the wall moves, and has let go before it comes back
    if (phase == AWAY && t >= len && wide == W && !blobH) {
        blow = turnB = !turnB || (visit && (hits == 2 || (hits && rng.below(2))));      // on a visit it often comes up again at once when it has been hurt: there is no other place to hurt it
        if (blow) blobX = highest(b, 20, 34, W - 34);
        go(WARN, blow ? 90 : 120);
    }
    else if (phase == WARN && t >= len) {
        grip = NARROW;
        if (visit && !blow) {
            int sand = 0;
            for (int c = 0; c < W; c += 4) sand += VISIBLE - surface(b, c);
            grip += CELL * std::clamp(sand / (W / 4) / 40, 1, 2);
        }
        go(ACT, visit ? 540 : 630);
    }
    else if (phase == ACT && t >= len) go(AWAY, (visit ? 330 : 130) - hits * 20);
    else if (phase == HURT && t >= len) go(AWAY, 160);
}

// ---- 5. The rope throws things in. They hold sand up until the sand under them has gone and they drop out below. ----
void Boss::stamp(Board& b, const Thing& q, bool on) {
    const Posed& f = posed(q.kind, q.rot);
    for (int j = 0; j < f.h; j++) {
        const int r = q.y + j;
        if (r < 0 || r >= H) continue;
        for (int i = 0; i < f.w; i++) if (f.m[j] >> i & 1) b.g[r * W + q.x + i] = on ? THING_CELL : 0;
    }
}
bool Boss::clearOfPiece(const Board& b, const Thing& q) const {
    if (!b.pieceLive) return true;
    const Posed& f = posed(q.kind, q.rot);
    for (int j = 0; j < f.h; j++) for (int i = 0; i < f.w; i++) if (f.m[j] >> i & 1) {
        const int c = q.x + i - b.px, r = q.y + j - b.py;
        if (c >= 0 && r >= 0 && c < 4 * CELL && r < 4 * CELL && b.piece.at(r / CELL, c / CELL)) return false;
    }
    return true;
}
// Moves a thing by one grain, or turns it by a sixteenth, unless more than `push` grains are in the way; those go where it has just been. Its own cells are off the board meanwhile.
bool Boss::shift(Board& b, Thing& q, int dx, int dy, int push, int turn) {
    Thing to = q;
    to.rot = (u8)((q.rot + turn) & 15);
    const Posed &was = posed(q.kind, q.rot), &f = posed(to.kind, to.rot);
    to.x = (s16)(q.x + dx + (turn ? (was.w - f.w + 40) / 2 - 20 : 0)); to.y = (s16)(q.y + dy + (turn ? (was.h - f.h + 40) / 2 - 20 : 0));
    if (turn && to.x < 0) to.x = 0;
    if (turn && to.x + f.w > W) to.x = (s16)(W - f.w);
    if (to.x < 0 || to.x + f.w > W || (to.y < q.y && to.y < RIM) || (!q.freed && to.y + f.h > H) || !clearOfPiece(b, to)) return false;
    static u16 hitCell[900];
    int n = 0;
    for (int j = 0; j < f.h; j++) for (int i = 0; i < f.w; i++) if (f.m[j] >> i & 1) {
        const int r = to.y + j;
        if (r < 0 || r >= H || within(q, to.x + i, r)) continue;
        const int at = r * W + to.x + i;
        if (!b.g[at]) continue;
        if (fixed(b.g[at]) || n >= push || n >= 900) return false;
        hitCell[n++] = (u16)at;
    }
    pushed = n;
    if (dy > 0 && !dx && !q.led && !q.freed && q.vy > 2) { for (int k = 0; k < n;) { if (b.aside(hitCell[k], std::min<int>(q.x, to.x), std::max(q.x + was.w, to.x + f.w) - 1)) hitCell[k] = hitCell[--n]; else k++; } }
    for (int j = 0; j < was.h && n; j++) for (int i = 0; i < was.w && n; i++) if (was.m[j] >> i & 1) {
        const int r = q.y + j;
        if (r < 0 || r >= H || within(to, q.x + i, r) || b.g[r * W + q.x + i]) continue;
        n--;
        b.g[r * W + q.x + i] = b.g[hitCell[n]];
        b.g[hitCell[n]] = 0;
        b.wake(q.x + i, r);
    }
    while (n) {                                                           // no room behind it: up above it, or else it goes along down the drain
        const int at = hitCell[--n], c = at % W;
        const u8 g = b.g[at];
        b.g[at] = 0;
        for (int r = (to.y < q.y ? to.y : q.y) - 1; r > RIM; r--) if (!b.g[r * W + c]) { b.g[r * W + c] = g; b.wake(c, r); break; }
    }
    for (int j = 0; j < was.h; j++) { const int r = q.y + j; if (r >= 0 && r < H) b.wake(q.x, r), b.wake(q.x + was.w - 1, r); }
    for (int j = 0; j < was.h; j++) { const int r = q.y + j - 1; if (r >= 0 && r < H) for (int i = 0; i < was.w; i += 2) b.wake(q.x + i, r); }
    q = to;
    b.changed = true;
    return true;
}
// It lies on something: the side with nothing under it goes down, until it lies along the slope or drops off the edge.
void Boss::tip(Board& b, Thing& q) {
    const Posed& f = posed(q.kind, q.rot);
    auto gap = [&](int c) {
        int j = f.h - 1;
        while (j > 0 && !f.at(c, j)) j--;
        const int col = q.x + c;
        int n = 0;
        for (int r = q.y + j + 1; n < 14 && r < H; r++, n++) {
            if (b.g[r * W + col]) break;
            const int pc = col - b.px, pr = r - b.py;
            if (b.pieceLive && pc >= 0 && pr >= 0 && pc < 4 * CELL && pr < 4 * CELL && b.piece.at(pr / CELL, pc / CELL)) break;
        }
        return n;
    };
    const int in = f.w / 5, l = gap(in), e = gap(f.w - 1 - in), way = l > e ? -1 : 1;
    if (l - e < 3 && e - l < 3) { q.lies = true; return; }
    if (q.tipped == -way) { q.lies = true; return; }                      // to and fro: that is how it lies
    const bool turned_ = shift(b, q, 0, 0, 24, way), slid = shift(b, q, way, 0, 5);
    if (turned_) q.tipped = (s8)way;
    if (!turned_ && !slid) q.lies = true;
}
// The colour that reaches furthest across, and the columns it is in.
int Boss::widest(const Board& b, bool (&has)[5][W]) const {
    int n[5] = {};
    for (int c = 0; c < W; c++) for (int r = surface(b, c), d = 0; r < VISIBLE && d < 40; r++, d++) if (const int k = b.cell(c, RIM + r) & COLOR; k >= 1 && k <= 4 && !has[k][c]) has[k][c] = true, n[k]++;
    int best = 1;
    for (int k = 2; k <= 4; k++) if (n[k] > n[best]) best = k;
    return best;
}
// Where in the sand a thing would cut that colour in two: in the middle of it, where it is thickest. False if there is no place deep enough.
bool Boss::seam(const Board& b, int w, int h) {
    bool has[5][W] = {};
    const int best = widest(b, has);
    int most = 8;
    bool found = false;
    for (int i = 0; i < 11; i++) {
        const int mid = 4 + w / 2 + rng.below(W - 8 - w), top = surface(b, mid);
        if (VISIBLE - top < h + 14) continue;
        int n = 0, sum = 0;
        for (int r = top; r < VISIBLE; r++) if ((b.cell(mid, RIM + r) & COLOR) == best) n++, sum += r;
        const int row = n ? std::max(top + 8, std::min(sum / n - h / 2, VISIBLE - h - 2)) : 0;
        for (int j = 0; j < nthings; j++) if (const int d = things[j].x + thingW(things[j].kind, things[j].rot) / 2 - mid; d > -26 && d < 26) n -= 40;
        if (n > most) { most = n; found = true; x = mid; deep = RIM + row; }
    }
    return found;
}
// On the end of the rope: quickly down to the sand, then round and round into it, a row in two ticks.
void Boss::bore(Board& b, Thing& q) {
    bool on = false;
    for (int k = 0; k < 4 && q.y < deep; k++) { if (!shift(b, q, 0, 1, 1)) break; on = true; }
    if (!on && b.ticks % 2 == 0) on = q.y < deep && shift(b, q, 0, 1, 500);
    if (b.ticks % 6 == 0) shift(b, q, 0, 0, 90, q.spin);
    if (q.y < RIM + 2 * CELL + 6 && q.y < deep && b.spawnT < 3) b.spawnT = 3;                          // the next piece waits until it is out of the way
    stuckT = on ? 0 : stuckT + 1;
    if (q.y < deep && stuckT < 80) return;
    q.led = plant = false;
    q.bedded = true;
    q.vy = 0;
    letGo = true;
    go(ACT, 60);
}
// Where a thing this wide is most in the way: over the gap that colour still has to close.
int Boss::nuisance(const Board& b, int w) {
    bool has[5][W] = {};
    const int best = widest(b, has);
    int x_ = 0, most = -1;
    for (int i = 0; i < 7; i++) {
        const int mid = 4 + w / 2 + rng.below(W - 8 - w);
        int gap = 0;
        for (int c = mid - w / 2; c < mid + w / 2; c++) gap += !has[best][c];
        for (int j = 0; j < nthings; j++) if (const int d = things[j].x + thingW(things[j].kind, things[j].rot) / 2 - mid; d > -20 && d < 20) gap -= w / 2;      // not on top of the last one
        if (gap > most) most = gap, x_ = mid;
    }
    return x_ ? x_ : W / 2;
}
void Boss::lane(Board& b) {
    for (int i = 0; i < nthings; i++) {
        Thing& q = things[i];
        stamp(b, q, false);
        q.age++;
        q.freed |= phase == BEATEN;
        if (q.led && (q.freed || phase != ACT)) { q.led = plant = false; q.vy = 0; letGo = true; if (phase == ACT) go(ACT, 60); }      // pulled off the rope
        if (q.led) { bore(b, q); q.rest = false; stamp(b, q, true); continue; }
        const bool out = q.freed && q.y + thingH(q.kind, q.rot) >= H;                                  // it is going through the grate
        if (q.vy < (q.freed ? 3 : 6)) q.vy++;
        bool moved = false;
        int slid = 0;
        for (int k = out ? 1 : 1 + q.vy / 3; k > 0; k--) {
            const bool fast = q.vy > 2;
            if (shift(b, q, 0, 1, q.freed ? 900 : fast ? kThings[q.kind].w : kThings[q.kind].w / 3)) {
                moved = true;
                if (!q.freed && fast && pushed > 3) {                     // it has landed: the sand slows it, a brick less than a float
                    if (!thud || pushed > thud) thud = pushed * HEAVY[q.kind], thudX = q.x + thingW(q.kind, q.rot) / 2, thudY = q.y + thingH(q.kind, q.rot);
                    q.vy = (s8)std::max(1, q.vy - (7 - HEAVY[q.kind]));
                }
                continue;
            }
            const int d = (q.x + (int)b.ticks) & 1 ? 1 : -1;
            if (q.kind == 8) { q.vy = 0; break; }                         // a towel stays where it drops: nothing slides under it
            if (shift(b, q, d, 1, 5)) { moved = true; slid = d; continue; }
            if (shift(b, q, -d, 1, 5)) { moved = true; slid = -d; continue; }
            q.vy = 0;
            break;
        }
        if (q.vy > 3) q.bedded = false;
        if (!out) {
            if (moved) { q.lies = false; q.tipped = 0; }
            if (slid) { q.spin = (s8)slid; if (q.age % 4 == 0) shift(b, q, 0, 0, 20, slid); }                     // it rolls down
            else if (moved && q.vy > 3) { if (q.age % 5 == 0) shift(b, q, 0, 0, 6, q.spin); }                     // it turns as it falls
            else if (!moved && !q.lies && q.age % 4 == 0) tip(b, q);
        }
        const Posed& f = posed(q.kind, q.rot);
        if (!moved && (q.kind == 0 || q.kind == 8) && q.age % (q.kind ? 60 : 24) == 0) shift(b, q, 0, 1, 60);                      // the brick goes on sinking, a wet towel nearly as well
        if (!moved && (q.kind == 4 || q.kind == 7) && q.age % (q.kind == 4 ? 9 : 26) == 0 && q.y > RIM + 30) {      // the armband, and more slowly the half empty bottle, comes up through whatever lies on it
            int on = 0;
            for (int c = q.x + 4; c < q.x + f.w - 4; c++) on += loose(b.cell(c, q.y > 0 ? q.y - 1 : 0));
            if (on > f.w / 3) shift(b, q, 0, -1, 60);
        }
        if (moved || !q.freed) q.stuck = 0;
        else if (++q.stuck > 8 && q.stuck < 36) { if (q.stuck % 3 == 0 && !shift(b, q, q.spin, 0, 200)) q.spin = (s8)-q.spin; }      // let go, but something is in its way: off to the side
        else if (q.stuck >= 36) {                                         // or it takes that along
            q.stuck = 0;
            for (int j = 0; j < nthings; j++) if (j != i && things[j].y + thingH(things[j].kind, things[j].rot) > q.y && things[j].x < q.x + f.w && things[j].x + thingW(things[j].kind, things[j].rot) > q.x) things[j].freed = true;
        }
        q.rest = !moved;
        if (q.y >= H) {
            fell = true; fellX = q.x + f.w / 2; fellKind = q.kind;
            things[i--] = things[--nthings];
            if (phase < HURT && ++back >= wants()) { back = 0; hurt(); }
            continue;
        }
        stamp(b, q, true);
    }
    switch (phase) {
    case AWAY: if (t >= len && nthings < MAX_THINGS) {
        lastKind = (lastKind + 1 + rng.below(SHAPES_THROWN - 1)) % SHAPES_THROWN;
        holding = (u8)(lastKind + 1);
        const int w = thingW(lastKind, HANGS[lastKind]);
        plant = (dig || hits == 2 || (visit && !given)) && seam(b, w, thingH(lastKind, HANGS[lastKind]));
        dig = !plant;                                                     // in turn, and only that at the end
        if (!plant) {
            x = nuisance(b, w);
            int top = VISIBLE;                                            // no room to lie on the sand: then into it, or it would stick out of the tank
            for (int c = std::max(0, x - w / 2); c < std::min(W, x + w / 2); c++) top = std::min(top, surface(b, c));
            if (top < thingH(lastKind, HANGS[lastKind]) + 8) plant = seam(b, w, thingH(lastKind, HANGS[lastKind]));
        }
        go(WARN, plant ? 150 : more ? 90 : 150);
    } break;
    case WARN: if (t >= len) {
        Thing q;
        q.kind = (u8)(holding - 1);
        q.rot = HANGS[q.kind];
        const int w = thingW(q.kind, q.rot), h = thingH(q.kind, q.rot);
        q.x = (s16)(x - w / 2);
        q.y = (s16)(RIM + HANG_Y - h / 2);
        q.id = (u8)(given++ & 7);
        q.spin = given & 1 ? 1 : -1;
        bool room = false;
        for (; q.y >= 0; q.y--) {                                         // sand up to there: it starts from higher up. It never waits for the sand to go
            room = clearOfPiece(b, q);
            for (int j = 0; j < h && room; j++) for (int i = 0; i < w; i++) if (b.cell(q.x + i, q.y + j)) { room = false; break; }
            if (room) break;
        }
        if (!room) break;                                                 // it waits with its arm out until there is
        q.vy = 2;
        q.led = plant;
        stuckT = 0;
        things[nthings++] = q;
        stamp(b, q, true);
        holding = 0;
        thrown = true;
        more = more ? 0 : hits ? 1 : 0;
        go(ACT, plant ? 9999 : 50);
    } break;
    case ACT: if (t >= len && !plant) go(AWAY, more ? 20 : 270 - hits * 50); break;
    case HURT: holding = 0; plant = false; if (t >= len) go(AWAY, 220); break;
    default: holding = 0; break;
    }
}

// ---- 6. The pipes blow the sand up. Then they turn the tank over. Sand piled up overhead, above the open one, gets too heavy to stay there, and chokes it. ----
void Boss::flip(Board& b) {
    for (int r = 0; r < VISIBLE / 2; r++) for (int c = 0; c < W; c++) {
        u8 &p = b.g[(RIM + r) * W + c], &q = b.g[(H - 1 - r) * W + c];
        const u8 k = p; p = q; q = k;
    }
    for (int r = 0; r < H; r++) { b.wake(0, r); b.wake(W - 1, r); }
    b.changed = true;
    upside = !upside;
    if (b.spawnT < 200) b.spawnT = 200;                                   // the sand has to get out of the way first
    turned = true;
    b.hang = HANG + 6;
    b.rush = 240;
    b.hung = RIM;
    for (int i = RIM * W; i < NCELLS; i++) if (b.g[i]) b.hung = i / W;
    tilt = bears = gulped = mark = 0;
}
void Boss::pipes(Board& b) {
    switch (phase) {
    case AWAY: {
        const int stay = hits ? 560 - 120 * hits : 9999;                  // once it has been hurt the open one does not stay open: it ducks, and another opens
        if (upside && !tilt && !loaded && t > 160 && (t - 160) % stay == stay - 40) mark = bears = 0;
        if (upside && !tilt && !loaded && t > 160 && (t - 160) % stay == 0) pipe = (pipe + 1 + rng.below(2)) % 3;
        const int mid = PIPE_X[pipe];
        if (upside && !tilt) {
            int deep = 0;
            for (int c = mid - 9; c <= mid + 9; c++) deep += VISIBLE - surface(b, c);
            deep /= 19;
            borne = deep;
            if (t >= 160 && (t - 160) % stay == 0 && !loaded) mark = deep + PILE[hits] < 170 ? deep + PILE[hits] : 170;
            if (mark && !loaded) {
                bears = deep >= mark ? bears + 1 : 0;
                if (bears >= 24) loaded = heavy = true;                     // it has to stay that deep once it has slumped
            }
            pipe2 = (pipe + 1 + t / 240 % 2) % 3;                         // another goes on blowing meanwhile, and that fills the tank
            if (t > 160 && t % 240 < (visit ? briefer(95, 45) : 170)) {
                const int c = PIPE_X[pipe2] - 7 + rng.below(15), i = (RIM + 12 + rng.below(6)) * W + c;
                if (t % 240 > 26 && !(b.pieceLive && c >= b.px && c < b.px + 4 * CELL && i / W >= b.py && i / W < b.py + 4 * CELL) && !b.g[i]) { b.put(c, i / W, (u8)((1 + rng.below(4)) | rng.below(4) << 3)); b.changed = true; }
                blew = true;
            }
        }
        if (loaded && !upside) {                                          // down it comes, into the open mouth
            for (int r = H - 9; r < H; r++) for (int c = mid - 9; c <= mid + 9 && gulped < 1100; c++) if (u8& g = b.g[r * W + c]; loose(g)) { g = 0; b.wake(c, r); b.changed = true; gulped++; }
            if (t >= 170) { loaded = false; hurt(); }
            break;
        }
        if (t >= len || loaded) {
            if (upside || primed) {
                if (!tilt) { if (b.pieceLive || b.spawnT <= 1) break; tilt = TILT; }
                if (b.spawnT < 100) b.spawnT = 100;
                if (--tilt == 0) { flip(b); primed = false; pipe2 = -1; go(AWAY, upside ? 1700 : 200); }
                break;
            }
            pipe = (pipe + 1 + rng.below(2)) % 3;
            pipe2 = hits ? (pipe + 1 + rng.below(2)) % 3 : -1;
            go(WARN, 130);
        }
    } break;
    case WARN: if (t >= len) go(ACT, 200); break;
    case ACT:
        if (t > 26) for (int k = 0; k < (pipe2 < 0 ? 1 : 2); k++) {
            const int mid = PIPE_X[k ? pipe2 : pipe];
            blew = true;
            for (int n = 0; n < 14; n++) {
                const int c = mid - 9 + rng.below(19), s = surface(b, c);
                if (s >= VISIBLE - 6) continue;
                const int deep = s + rng.below(VISIBLE - s < 70 ? VISIBLE - s : 70), up = s - 8 - rng.below(s > 70 ? 62 : s > 12 ? s - 8 : 1), to = c - 7 + rng.below(15);
                if (up < 2 || to < 0 || to >= W) continue;
                u8 &from = b.g[(RIM + deep) * W + c], &air = b.g[(RIM + up) * W + to];
                if (!loose(from) || air) continue;
                air = from; from = 0;
                b.wake(c, RIM + deep); b.wake(to, RIM + up);
            }
            if (heap > 0 && t % (visit ? 4 : 2) == 1) {                                      // what was drained in this fight comes back up
                const int s = surface(b, mid), c = mid - 6 + rng.below(13), r = RIM + (s > 40 ? s - 10 - rng.below(25) : 14);
                if (!b.g[r * W + c]) b.put(c, r, (u8)((1 + rng.below(4)) | rng.below(4) << 3)), heap--;
            }
            b.changed = true;
        }
        if (t >= len) { primed = true; go(AWAY, 40); }
        break;
    case HURT: if (t >= len) go(AWAY, 200); break;
    default: break;
    }
}

// ---- 7. The roller coats the top of the sand in the colour you drained last, and never gets all of it. The same colour in the gap takes its coat away. ----
void Boss::roller(Board& b) {
    auto damp = [&](u8 g) { return ((g & COLOR) == coat || (second && (g & COLOR) == second)) && g & WET && !solid(g); };
    auto lay = [&](int c) {
        if (c < 0 || c >= W || bare(c)) return;
        const int top = RIM + surface(b, c), thick = SWATH - 1 + ((c * 5 + hits * 9) % 31 < 14);
        if (top >= H) return;                                             // nothing there to paint
        for (int r = top; r < top + thick && r < H; r++) if (u8& g = b.g[r * W + c]; loose(g)) g = (u8)((g & SHADE) | WET | coat);
        b.wake(c, top);
        b.changed = true;
    };
    auto bared = [&](int i, int c) {                                      // what is seen there once the paint is off
        const int x_ = i % W - cut + STRIPE, r = i / W - RIM;
        return blow && x_ >= 0 && x_ <= 2 * STRIPE && r >= 0 && under[x_][r] ? (int)under[x_][r] : c;
    };
    switch (phase) {
    case AWAY: if (t >= len) { blow = turnB = !turnB; go(WARN, 150); } break;
    case WARN:
        if (t == 60) coat = tint ? tint : b.next[0].color;                // what is in the tray when it dips. Nothing yet: what you get next
        if (t >= len) {
            int side[2] = {};                                             // it leaves open the wall that has less of this colour by it
            for (int k = 0; k < 2; k++) for (int c = 0; c < UNPAINTED + 6; c += 2) for (int r = 0, x_ = k ? c : W - 1 - c, s = surface(b, x_); r < 30 && s + r < VISIBLE; r += 2) side[k] += (b.cell(x_, RIM + s + r) & COLOR) == coat;
            open = hits == 0 ? side[1] < side[0] : (u8)(hits + 1);
            back_ = open == 1 || (open > 1 && rng.below(2));
            answered = false; shut = second = 0;
            if (blow) {                                                   // where it does the most harm: through the most sand that is not of its colour, not too near a wall
                int best = -1;
                for (int c = 36; c <= W - 36; c += 6) {
                    int n = (int)rng.below(24);
                    for (int r = surface(b, c), k = 0; r < VISIBLE && k < 60; r += 3, k += 3) for (int d = -9; d <= 9; d += 6) n += (b.cell(c + d, RIM + r) & COLOR) != coat;
                    if (n > best) best = n, cut = c;
                }
                brow = VISIBLE;
                for (int c = cut - STRIPE; c <= cut + STRIPE; c++) if (const int s = surface(b, c); s < brow) brow = s;
                if (brow > VISIBLE - 20) brow = VISIBLE - 20;
            }
            b.paint = !blow;                                              // nothing joins through a stripe, not even its own colour: over it is the only way
            b.only = blow ? 0xFF : (u8)~(1 << coat);                      // a coat never finishes a join by itself
            go(ACT, dries() + FLAKES);
        }
        break;
    case ACT: {
        const int to = rolled();
        if (blow) {                                                       // down to the floor, in one go
            const int now = t < comes() ? 0 : pull(), was = t <= comes() ? 0 : now - (t - comes() <= 10 ? 1 : 2 + (t - comes() - 10) / 13);
            if (t == comes()) {                                           // it is pressed in: what lay highest there goes up on both sides
                doneT = 0;
                std::memset(trail, 0, sizeof trail);
                for (int n = 0; n < 4; n++) for (int c = cut - STRIPE + 2 + n; c <= cut + STRIPE - 2 - n; c++) if (const int at = (RIM + surface(b, c)) * W + c; at < NCELLS && loose(b.g[at])) b.aside(at, cut - STRIPE, cut + STRIPE);
            }
            if (t >= comes() && was < way()) for (int k = was < 0 ? 0 : was; k < now && k < way(); k++) for (int side = 0; side < 2; side++) for (int j = 0; j < 4; j++) {      // the layers beside it bend down with it
                static constexpr int LAG[4] = {6, 4, 3, 1};
                const int c = side ? cut + STRIPE - 1 + j : cut - STRIPE + 1 - j;
                u8& g = b.g[(RIM + brow + k) * W + c];
                u8* old = trail[side][j];
                const u8 own = loose(g) && !(g & WET) ? (u8)(g & COLOR) : 0, late = old[LAG[j] - 1];
                std::memmove(old + 1, old, 5);
                old[0] = own;
                if (own && late && own != late && own != coat && late != coat) g = (u8)((g & ~COLOR) | late), b.wake(c, RIM + brow + k), b.changed = true;
            }
            if (t >= comes() && now < way() + 24) for (int k = now > 24 ? now - 24 : 0; k < now && k < way(); k++) for (int c = cut - STRIPE; c <= cut + STRIPE; c++)      // narrow where it leaves the roller, then it spreads
                if (u8& g = b.g[(RIM + brow + k) * W + c]; g && loose(g) && !(g & WET) && striped(c, brow + k, cut, now - k < 15 ? (15 - now + k) / 4 : 0)) under[c - cut + STRIPE][brow + k] = (u8)(g & COLOR), g = (u8)((g & SHADE) | WET | coat), b.wake(c, RIM + brow + k), b.changed = true;
            b.only = t >= comes() && !laid() ? (u8)~(1 << coat) : 0xFF;      // dragging the layers never finishes a join of its colour
            if (!doneT && laid()) doneT = t;
            if (t > dries()) for (int n = 0; n < 70; n++) {               // what was under it is loose now, and trickles
                const int c = cut - STRIPE + rng.below(2 * STRIPE + 1), at = (RIM + brow + rng.below(way() - 1)) * W + c;
                u8 &p = b.g[at], &q = b.g[at + W];
                if (loose(p) && loose(q) && !((p | q) & WET) && p != q) std::swap(p, q), b.wake(c, at / W), b.changed = true;
            }
            x = cut; y = brow + to;
        } else {
        const int was = t - 1 < COMES ? 0 : (t - 1 - COMES) * 2 / 3;
        for (int k = was; k < to; k++) lay(back_ ? W - 1 - k : k);
        x = back_ ? W - 1 - to : to;
        x = x < 0 ? 0 : x >= W ? W - 1 : x;
        int sum = 0, n = 0;
        for (int c = x - 9; c <= x + 9; c += 3) if (c >= 0 && c < W) sum += surface(b, c), n++;
        y = sum / n;
        if (hits >= (visit ? 2 : 1) && t == touchAt() - SEEN) {           // the middle of what it has painted, or of one half of it
            second = b.next[0].color == coat ? 1 + coat % 4 : b.next[0].color;
            touchX = open == 3 ? W / 2 : open == 2 ? (rng.below(2) ? W - (W - UNPAINTED) / 4 : (W - UNPAINTED) / 4) : open == 1 ? (W + UNPAINTED) / 2 : (W - UNPAINTED) / 2;
        }
        if (second && t >= touchAt() && t < touchAt() + 20) for (int c = touchX - TOUCH; c <= touchX + TOUCH; c++) {      // through the coat, and what has come to lie on it
            const int from = RIM + surface(b, c), to_ = std::min(H, from + (t - touchAt() + 1) * 2);
            int low = from;
            for (int r = from; r < H && r < from + 44; r++) if (damp(b.g[r * W + c])) low = r + 1;
            for (int r = from; r < low && r < to_; r++) if (u8& g = b.g[r * W + c]; loose(g) && !(g & GOING) && colorOf(g) && colorOf(g) < 5) { g = (u8)((g & SHADE) | WET | second); b.wake(c, r); b.changed = true; }
        }
        }
        if (t % 30 == 0) for (int i = RIM * W; i < NCELLS; i++) if (damp(b.g[i])) b.g[i] |= WET;      // it stays wet until its time is up
        if (!blow && t % 6 == 0 && t <= dries() - 200) for (int k = 0; k < 10; k++) {      // too much of it in places: runs creep down out of the coat, a grain at a time
            const u32 h = (u32)(k * 37 + hits * 101 + coat * 7) * 2654435761u >> 16;
            const int mid = k * 12 + 2 + (int)(h % 8), most = 4 + (int)(h / 8 % 7), at = back_ ? W - 1 - mid : mid, age = t - COMES - at * 3 / 2;
            for (int d = -1; d <= 1; d++) {
                const int c = mid + d, len = age / 16 < most ? age / 16 : most;
                if (c < 0 || c >= W || bare(c) || age < 0 || (second && c >= touchX - TOUCH - 1 && c <= touchX + TOUCH + 1)) continue;
                int r = RIM, n = 0;
                while (r < H && !damp(b.g[r * W + c])) r++;
                while (r < H && damp(b.g[r * W + c])) r++, n++;
                if (n && r < H && n < SWATH + len - (d ? 2 : 0)) if (u8& g = b.g[r * W + c]; loose(g) && g) { g = (u8)((g & SHADE) | WET | coat); b.changed = true; }
            }
        }
        if (blow && t % 8 == 0 && laid()) {                               // how much of the cut has dry sand over it
            int has = 0;
            for (int c = cut - STRIPE + 1; c < cut + STRIPE; c++) has += !(b.cell(c, RIM + surface(b, c)) & WET);
            shut = has * 100 / (2 * STRIPE - 1);
        }
        if (!blow && t % 8 == 0 && to >= W) {
            int has = 0, all = 0;
            for (int c = 0; c < W; c += 2) if (bare(c) || touched(c)) {
                all++;
                const int s = surface(b, c);
                for (int r = 0; r < SWATH && s + r < VISIBLE; r += 2) if ((b.cell(c, RIM + s + r) & COLOR) == coat) { has++; break; }
            }
            shut = has * 100 / all;
        }
        if (t > dries()) for (int r = 0; r < VISIBLE; r++) for (int c = 0; c < W; c++) {      // too late: plate by plate it comes off, and what is under it is any colour
            u8& g = b.g[(RIM + r) * W + c];
            if (!damp(g) || (t < len && lets(crack(c, r).plate, FLAKES - 10) > t - dries())) continue;
            const u32 down = (r + ((u32)(c / 5) * 2654435761u >> 28) % 4) / 3, along = (c + (down * 2654435761u >> 28) % 5) / 4, q = along * 73856093u ^ down * 19349663u ^ (u32)coat * 83492791u;      // in clumps, as sand falls: single grains look like a fault in the picture
            g = (u8)((g & SHADE) | (1 + (q ^ q >> 7 ^ q >> 15) % 4));
            b.wake(c, RIM + r);
            b.changed = true;
        }
        if (t >= len) { b.only = 0xFF; b.paint = false; go(AWAY, 160 - hits * 40); }
        break;
    }
    case HURT: if (t == 1) coat = 0; if (t >= len) go(AWAY, 170); [[fallthrough]];
    default:                                                             // whatever is left of its coat is only sand
        b.only = 0xFF; b.paint = false;
        if (blow && t <= 46) {                                            // it has to take its stripe back: the layers are there again, from the top down
            for (int i = 0; i < NCELLS; i++) if (b.g[i] & WET && !solid(b.g[i]) && (t == 46 || i / W < RIM + brow + peeled())) b.g[i] = (u8)((b.g[i] & SHADE) | bared(i, b.g[i] & COLOR)), b.wake(i % W, i / W), b.changed = true;
        } else if (t <= 40) for (int i = 0; i < NCELLS; i++) if (b.g[i] & WET && !solid(b.g[i]) && (t == 40 || ((u32)i * 2654435761u >> 20) % 40 < 3)) b.g[i] = (u8)((b.g[i] & SHADE) | bared(i, b.g[i] & COLOR)), b.wake(i % W, i / W), b.changed = true;      // the shine goes out of it bit by bit
        break;
    }
}

// ---- 8. The cold goes into the sand and makes one sheet of it. It is as good as rock, until there is nothing under it. ----
int Boss::crust(const Board& b, int c) const { for (int r = RIM; r < H - 1; r++) if (b.cell(c, r) && b.cell(c, r + 1)) return r; return H; }
void Boss::melt(Board& b, int id) {
    for (Floe& f : floe) if (f.id == id) {
        for (int r = f.y0; r <= f.y1; r++) for (int c = f.x0; c <= f.x1; c++) if (const int i = r * W + c; floeOf[i] == id) { b.g[i] = (u8)(inIce(b.g[i]) | (b.g[i] >> 5 & 3) << 3); floeOf[i] = 0; b.wake(c, r); }
        f.id = 0; floes--;
    }
    b.changed = true;
}
// A row lower, if what is under it lets it. What little is in the way comes out on top of it.
bool Boss::sink(Board& b, Floe& f) {
    int lies = 0, wide_ = 0;
    for (int c = f.x0; c <= f.x1; c++) {
        int r = f.y1;
        while (r >= f.y0 && floeOf[r * W + c] != f.id) r--;
        if (r < f.y0) continue;
        wide_++;
        lies += r + 1 >= H || b.g[(r + 1) * W + c] != 0;
        if (r + 1 >= H) lies += 2 * W;                                    // the grate
        if (b.pieceLive && r + 1 >= b.py && r + 1 < b.py + 4 * CELL && c >= b.px && c < b.px + 4 * CELL && b.piece.at((r + 1 - b.py) / CELL, (c - b.px) / CELL)) return false;
    }
    if (f.sheet) held_ = std::min(100, lies * 100 / std::max(1, wide_));
    if (lies * 100 > wide_ * (f.sheet ? needs_ : 24)) return false;
    for (int go_ = 0; go_ < 2; go_++) for (int r = f.y0; r <= f.y1; r++) for (int c = f.x0; c <= f.x1; c++) {      // it may have a hole where something else was frozen already
        const int i = r * W + c;
        if (floeOf[i] != f.id || floeOf[i + W] == f.id || !b.g[i + W]) continue;
        const u8 g = b.g[i + W];
        if (!go_) { if (fixed(g)) return false; continue; }
        b.g[i + W] = 0;                                                   // hardly anything: it goes round to the top
        for (int n = 0, up = f.y0 - 1; n < NCELLS; n++, up--) {           // straight up, and if there is no room beside it
            if (up < 0) up = f.y0 - 1;
            const int c2 = (c + n / std::max(1, (int)f.y0)) % W;
            if (!b.g[up * W + c2]) { b.g[up * W + c2] = g; b.wake(c2, up); break; }
        }
    }
    for (int r = f.y1; r >= f.y0; r--) for (int c = f.x0; c <= f.x1; c++) if (const int i = r * W + c; floeOf[i] == f.id) {
        b.g[i + W] = b.g[i]; floeOf[i + W] = floeOf[i]; b.g[i] = 0; floeOf[i] = 0;
        if (r == f.y0 || floeOf[i - W] != f.id) b.wake(c, r);
    }
    f.y0++; f.y1++; f.fell++;
    b.changed = true;
    return true;
}
void Boss::shatter(Board& b) {
    const Floe f = floe[0];
    brokeX = (f.x0 + f.x1) / 2; brokeY = (f.y0 + f.y1) / 2 - RIM; broke = true; groan = 0;
    melt(b, 1);
    for (int n = 0; n < 260; n++) {                               // it bursts: the grains along its cracks jump
        const int c = brokeX - broad + rng.below(2 * broad), r = RIM + brokeY - 8 + rng.below(18), up = r - 6 - rng.below(16), to = c + rng.below(13) - 6;
        if (c < 0 || c >= W || to < 0 || to >= W || up < RIM || r >= H || !loose(b.g[r * W + c]) || b.g[up * W + to]) continue;
        b.g[up * W + to] = b.g[r * W + c]; b.g[r * W + c] = 0; b.wake(c, r); b.wake(to, up);
    }
    hurt();
}
void Boss::freeze(Board& b) {                    // the piece that has just come down stays in one piece
    int k = 1; while (k < FLOES && floe[k].id) k++;
    if (k == FLOES) return;
    Floe f = {W, H, -1, -1, (u8)(k + 1), 0, 0, 0, false};
    for (int r = 0; r < 4 * CELL; r++) for (int c = 0; c < 4 * CELL; c++) if (b.piece.at(r / CELL, c / CELL)) {
        const int x_ = b.px + c, y_ = b.py + r;
        if (x_ < 0 || x_ >= W || y_ < 0 || y_ >= H) continue;
        u8& g = b.g[y_ * W + x_];
        if (!loose(g) || (g & GOING) || colorOf(g) > 4) continue;
        g = (u8)(FIXED | ((g & COLOR) - 1) << 3 | (g >> 3 & 3) << 5); floeOf[y_ * W + x_] = f.id;
        f.x0 = std::min<s16>(f.x0, (s16)x_); f.x1 = std::max<s16>(f.x1, (s16)x_); f.y0 = std::min<s16>(f.y0, (s16)y_); f.y1 = std::max<s16>(f.y1, (s16)y_);
    }
    if (f.x1 < 0) return;
    floe[k] = f; floes++;
    cold = false; froze = true;
    b.changed = true;
}
void Boss::chill(Board& b) {
    const bool over_ = phase >= LAST;
    if (cold && phase == ACT && b.pieceLive) {
        if (b.py < seenY) chilled = 0;                                    // another one: put away, or the last has landed
        seenY = b.py;
        if (chilled < AIMS + ICES) chilled++;
    } else chilled = seenY = 0;
    for (Floe& f : floe) if (f.id) {
        f.age++;
        if (over_ ? f.age > 40 : !f.sheet && f.age > (visit ? 210 : 150)) { melt(b, f.id); continue; }
        if (f.sheet && phase == ACT && t <= FROZEN) continue;             // the cold still holds it
        bool moved = false;
        if (f.sheet && !f.vy && !over_) {                                 // it groans before it goes
            int lies = 0, wide_ = 0;
            for (int c = f.x0; c <= f.x1; c++) for (int r = f.y1; r >= f.y0; r--) if (floeOf[r * W + c] == f.id) { wide_++; lies += r + 1 >= H || b.g[(r + 1) * W + c]; break; }
            held_ = lies * 100 / std::max(1, wide_);
            int over_it = 0;
            for (int c = f.x0; c <= f.x1; c += 3) for (int r = f.y0 - 1; r > RIM && b.g[r * W + c]; r--) over_it += 3;
            needs_ = (visit ? 36 : 44) + std::min(26, over_it / 55) + cracks * 16;
            groan = held_ <= needs_ ? groan + 1 : 0;
            if (groan < 22) continue;
        }
        if (f.vy < 5) f.vy++;
        for (int n = 1 + f.vy / 2; n > 0; n--) { if (!sink(b, f)) break; moved = true; }
        if (moved) continue;
        const int fell_ = f.fell;
        f.vy = 0; f.fell = 0; groan = 0;
        if (fell_ > 2) landed_ = true, thud = fell_ * 12, thudX = (f.x0 + f.x1) / 2, thudY = f.y1;
        if (f.sheet && fell_ >= DROPSTO && phase == ACT) {
            shatter(b);
            return;
        }
    }
    switch (phase) {
    case AWAY: if (t >= len) {
        int sand = 0;
        for (int c = 0; c < W; c++) sand += H - crust(b, c);
        broad = (visit ? 34 : 27) + 2 * hits; cracks = 0;
        blow = sand < 40 * W;                                             // too little to stand on: then it only freezes pieces
        x = highest(b, broad, broad + 3, W - broad - 4);
        x += rng.below(9) - 4; x = std::clamp(x, broad + 1, W - broad - 2);
        y = surface(b, x);
        go(WARN, 130);
    } break;
    case WARN: y = surface(b, x); if (t >= len) go(ACT, blow ? 420 : visit ? 660 : 700); break;
    case ACT: {
        if (blow) { if (t % 210 == 30) cold = true; if (t >= len && !iced()) { cold = false; go(AWAY, 200); } break; }
        const int R = icing();
        if (t >= SPREADS && t <= FROZEN) {
            Floe& f = floe[0];
            if (!f.id) f = {(s16)x, H, (s16)x, 0, 1, 0, 0, 0, true}, floes++;
            const int thick = 11 + hits;
            for (int c = x - R; c <= x + R; c++) {
                bool has = false;
                for (int r = f.y0; r <= f.y1 && !has; r++) has = floeOf[r * W + c] == 1;
                if (has) continue;
                const int top = crust(b, c) + 1, edge = broad - (c < x ? x - c : c - x), steep = std::abs(crust(b, std::max(0, c - 2)) - crust(b, std::min(W - 1, c + 2))), th = std::min(thick + std::min(9, steep), 4 + edge);      // as thick on a slope
                for (int r = top; r < top + th && r < H - 14; r++) {
                    u8& g = b.g[r * W + c];
                    if (!loose(g) || g & GOING || (g & COLOR) > 4) continue;
                    if (took < 8) { tookColor[took] = g & COLOR; tookX[took] = (u8)c; tookY[took++] = (s16)(r - RIM); }
                    g = (u8)(FIXED | ((g & COLOR) - 1) << 3 | (g >> 3 & 3) << 5); floeOf[r * W + c] = 1;
                    f.x0 = std::min<s16>(f.x0, (s16)c); f.x1 = std::max<s16>(f.x1, (s16)c); f.y0 = std::min<s16>(f.y0, (s16)r); f.y1 = std::max<s16>(f.y1, (s16)r);
                    b.changed = true;
                }
            }
            if (f.y1 == 0) { f.id = 0; floes--; }
        }
        if (t > FROZEN && (t - FROZEN) % (visit ? 300 : 200) == 40) cold = true;
        if (t > FROZEN && !floe[0].id) { cold = false; go(AWAY, 160); break; }
        if (t >= len) { cold = false; for (Floe& f : floe) if (f.id) melt(b, f.id); go(AWAY, (visit ? 250 : 340) - hits * 40); }      // it has thawed by itself
        break; }
    case HURT: cold = false; if (t >= len) go(AWAY, 230); break;
    default: cold = false; break;
    }
}

// ---- 9. The clock. ----
static int tapeTop = 0;
int Boss::taped() { return tapeTop; }
float Boss::wound() const { return loop < WIND ? 0 : loop > WIND || !full ? 1 : 1 - (float)tape.length() / full; }
// From here on everything is written down. What is known to be coming already is part of it.
void Boss::begins(Board& b) {
    int m = 0;
    for (int i = b.atAgain; i < b.nagain; i++) b.again[m++] = b.again[i];
    b.nagain = (u8)m; b.atAgain = 0; b.keeps = true;
    for (int i = 0; i < 3; i++) next0[i] = b.next[i];
    held0 = b.held;
    tape.give(tapeRoom, sizeof tapeRoom); tape.start(b.g);
    holdsTime = began = true; undid = provoked = false;
    notch = down = out = drains = gone = 0;
    loop = COUNT; loopT = 0;
}
// It lets go of time, whatever it was at: the sand falls on from where it is.
void Boss::frees(Board& b) {
    if (!holdsTime) return;
    holdsTime = false;
    if (loop >= WIND) { for (int i = 0; i < 3; i++) b.next[i] = next0[i]; b.held = held0; b.holdUsed = false; b.atAgain = 0; }
    b.keeps = false;
    for (int i = 0; i < NCELLS; i++) if (b.g[i]) b.wake(i % W, i / W);
    b.changed = true;
    if (!b.pieceLive) b.spawnT = 14;
    b.base = pace();
}
// One row of what had been drained comes up through the grate, in patches, and lifts all the rest.
void Boss::rise(Board& b) {
    if (b.topRow() <= RIM + 5 * CELL + 6) { owed = 0; return; }          // it leaves room to play in
    std::memmove(b.g, b.g + W, NCELLS - W);
    const int band = risen / CELL % 16, y = risen % CELL;
    for (int c = 0; c < W; c++) {
        const int at = c + (band & 1 ? 9 : 0) + (int)((u32)(risen / 2 * 7 + 3) * 2654435761u >> 30);
        b.g[(H - 1) * W + c] = (u8)(patch[band][at / 24 % 6] | Board::shadeAt(c % CELL, CELL - 1 - y) << 3);
    }
    owed--; risen++;
    rose = b.changed = true;
}
// A drain while it counts. The first one teaches it a colour and it turns back at once; from then on only another colour breaks it, be it at the end of a chain.
void Boss::counted(Board& b, int cleared) {
    lastDrain = cleared; lastColor = b.clearColor;
    if (phase != ACT || blow || loop == READY || loop > HOLDS) return;
    const u8 c = b.clearColor;
    gone += cleared;
    if (provoked && !known(c) && !also) also = c;                         // the chain goes on into another colour: it learns that one as well
    if (provoked || known(c)) { undid = true; shrugs = !provoked; loopT = 0; return; }      // it will take that back
    if (!knows && !(visit && hits)) {                                     // a visit is short: once is all it learns there
        knows = c;
        undid = spared = provoked = snapped = true; notch = notches;
        if (loop == COUNT && !b.pieceLive) b.spawnT = 1 << 28, loop = HOLDS;
        loopT = 0;
        return;
    }
    frees(b);
    hurt();
}
void Boss::landing(Board& b) {
    for (int i = 0; i < b.nevents; i++) if (b.events[i].type == Ev::Land || b.events[i].type == Ev::Slam) {
        tape.see(b.g, true);
        if (down < LOOPMOST) drop[down] = {b.piece, (s16)b.px, (s16)b.py}, tapeAt[down++] = std::max(0, tape.length() - 1);
        ticked = true;
        if (notch < notches) notch++;
        if (notch >= notches) b.spawnT = 1 << 28, loop = HOLDS, loopT = 0;
        return;
    }
}
void Boss::looping(Board& b) {
    loopT++;
    switch (loop) {
    case READY:                                                           // between two pieces, and not while a chain is still going: that one belongs to what was before
        if (b.pieceLive) { loopT = 0; break; }
        if ((b.clearT || !b.still()) && loopT < 90) { if (b.spawnT < 2) b.spawnT = 2; break; }
        begins(b);
        break;
    case COUNT: {
        tape.see(b.g);
        b.base = visit ? std::min(pace() * (4 + fails) / 4, std::max(usual, PACE)) : PACE * (4 + fails) / 4;
        break;
    }
    case HOLDS:                                                           // whatever still drains counts
        tape.see(b.g);
        if (loopT < 44 || (!b.still() && loopT < (b.clearT || b.workT ? 110 : 70))) break;      // a few last grains are not worth a wait
        tape.see(b.g, true);
        full = tape.good() ? tape.length() : 0; out = 0; tapeTop = (int)tape.used();
        for (int y = 0; y < H; y++) b.lo[y] = W, b.hi[y] = -1;            // from here on nothing falls by itself
        loop = WIND; loopT = 0;
        break;
    case WIND: {
        // One piece after the other, each slow to come loose and quick to be out.
        const int k = down - 1 - out, from = k + 1 < down ? tapeAt[k + 1] : full, u = std::min(loopT - out * BACKFOR, BACKFOR);
        if (k >= 0) {
            const int left_ = from - (int)((long long)(from - tapeAt[k]) * u * u * (3 * BACKFOR - 2 * u) / (BACKFOR * BACKFOR * BACKFOR));
            while (tape.length() > left_) tape.back(b.g);
            if (u >= BACKFOR) { out++; lifted = true; b.next[2] = b.next[1]; b.next[1] = b.next[0]; b.next[0] = drop[k].p; b.next[0].rot = 0; }
        } else {
            while (tape.length()) tape.back(b.g);                         // what the sand had still been doing when it began
            gives = b.held.shape != held0.shape || b.held.color != held0.color; heldWas = b.held;
            for (int i = 0; i < 3; i++) b.next[i] = next0[i];
            b.held = held0; b.holdUsed = false; b.atAgain = 0;
            fails++; loop = FLIES; loopT = 0;
        }
        b.changed = false;
        break; }
    case FLIES:
        if (loopT < 16) break;
        loop = RISE; loopT = 0; risen = 0;
        owed = undid ? 0 : std::clamp(lastDrain / W, CELL, 2 * CELL);
        for (int j = 0; j < 16; j++) for (int k = 0; k < 6; k++) {        // no colour lies beside itself, and none goes from wall to wall
            const int mine = lastColor < WHITE ? lastColor : 0;
            int c = mine;
            if (!mine || k % 3 != j % 3) do c = 1 + rng.below(4); while (c == mine || (k && patch[j][k - 1] == c) || (k == 5 && patch[j][0] == c));
            patch[j][k] = (u8)c;
        }
        break;
    case RISE:
        if (owed > 0) { if (loopT % RISES == 0) rise(b); break; }
        if (loopT < 20) break;
        lastDrain = 0;                                                    // that has been paid
        if (fails >= tries()) { frees(b); go(AWAY, visit ? 200 : 260); break; }
        frees(b);
        loop = READY; loopT = notch = down = 0; provoked = false; b.spawnT = 14;
        break;
    }
}
// Every step of it goes through the heap: grains roll off whatever stands higher, and those near the top change places.
void Boss::shake(Board& b, int rolls, int swaps) {
    for (int n = 0; n < rolls + swaps; n++) {
        const int c = rng.below(W), to = c + (rng.below(2) ? 1 : -1) * (2 + rng.below(6));
        if (to < 0 || to >= W) continue;
        const int r = surface(b, c);
        if (n < rolls) {
            const int s = surface(b, to) - 1;
            if (r < 0 || s < r + 5 || s >= VISIBLE || b.g[(RIM + s) * W + to]) continue;
            b.g[(RIM + s) * W + to] = b.g[(RIM + r) * W + c]; b.g[(RIM + r) * W + c] = 0;
            b.wake(c, RIM + r); b.wake(to, RIM + s);
        } else {
            const int d = r + 2 + rng.below(26);
            if (d >= VISIBLE) continue;
            u8 &p = b.g[(RIM + d) * W + c], &q = b.g[(RIM + d) * W + to];
            if (!loose(p) || !loose(q) || (p | q) & GOING) continue;
            const u8 k = p; p = q; q = k;
        }
        b.changed = true;
    }
}
void Boss::clock(Board& b) {
    if (mayT) mayT--;
    const bool looped = phase == ACT && !blow;
    if (!looped) b.only = 0xFF; else if (!mayT) b.only = 0;               // only what you have just landed drains: what comes back up joins nothing by itself
    if (!looped) frees(b);
    b.base = pace();
    switch (phase) {
    case AWAY: if (t >= len) {
        int sand = 0;
        for (int c = 0; c < W; c++) sand += VISIBLE - surface(b, c);
        turnB = !turnB;
        if (visit && hits) turnB = false;                                 // who has it on the run gets the loop again at once: a visit is short
        blow = turnB;
        if (sand < (visit ? 6 : 12) * W) blow = turnB = true;                          // too little to turn back; the next time, then
        loop = READY; loopT = notch = fails = drains = 0;
        notches = visit && hits ? LOOPMOST : 6; down = 0; spared = false;
        knows = also = 0;
        go(WARN, visit && hits ? 60 : 120);
    } break;
    case WARN: if (t >= len) go(ACT, blow ? 520 : 9999); break;
    case ACT:
        if (!blow) { looping(b); break; }
        {                                                                 // time runs in steps: nothing falls, and then all of it does
            const int k = t % beat();
            b.base = visit ? k < leap() ? 1400 : 1 : k < 7 ? 1024 : 1;
            if (k == 0) {
                ticked = true;
                shake(b, visit ? 320 : 95, visit ? 320 : 34);
            }
            if (t >= len) { b.base = pace(); go(AWAY, visit ? 90 : 150); }
        }
        break;
    case HURT: if (t >= len) go(AWAY, visit ? 30 : 210); break;
    default: break;
    }
}

}  // namespace sand
