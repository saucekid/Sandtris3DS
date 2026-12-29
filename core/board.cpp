#include "board.h"
#include <algorithm>

#include <cstring>
#include <initializer_list>

namespace sand {
namespace {

// The original game's shapes (include/Tetrimino.hpp), I O T S Z J L.
constexpr u16 SHAPES[7][4] = {
    {0x00f0, 0x2222, 0x00f0, 0x2222}, {0x0660, 0x0660, 0x0660, 0x0660}, {0x0e40, 0x4c40, 0x4e00, 0x4640},
    {0x06c0, 0x4620, 0x06c0, 0x4620}, {0x0c60, 0x2640, 0x0c60, 0x2640}, {0x0e20, 0x44c0, 0x8e00, 0x6440},
    {0x0e80, 0xc440, 0x2e00, 0x4460}};

constexpr int DAS = 9, SLIDE = 3, TAP = 6;       // ticks before sliding; grains a tick; grains for a tap
constexpr int LOCK = 20, SPAWN = 15;
constexpr int TOUCH = 6;                          // loose grains in the air do not stop a piece
constexpr int CHAIN_PIECES = 1;                   // so many may land without a drain before the chain is over
constexpr int DRY_EVERY = 180;                    // ticks for wet sand to lose one of its three levels
constexpr int LEVEL_GRAINS = 3600;
constexpr u8 DIG = 3;                             // rows a toy goes on down once its piece has come to rest as sand, so that it closes over it: only in sand of its own
constexpr int MAX_RUNS = 9000;
constexpr int LINK = 3;                           // a toy is sand of its colour, and joins what lies this near to it: a stray grain between them does not break the line

struct Run { u8 x0, x1, key, walls; u16 parent, n; };

u16 rootOf(Run* r, u16 i) {
    while (r[i].parent != i) { r[i].parent = r[r[i].parent].parent; i = r[i].parent; }
    return i;
}

inline u8 key(u8 c, bool paint) { return (c & WET && !paint) ? 0 : colorOf(c) > 4 ? 0 : colorOf(c); }   // what counts towards a bridge

}  // namespace

u16 Piece::mask() const { return SHAPES[shape % 7][rot & 3]; }

void Piece::toyAt(int& row, int& col) const {
    for (int pass = 0; pass < 2; pass++)                               // one of the middle four if it can be, so it stays put as the piece turns
        for (row = pass ? 0 : 1; row < (pass ? 4 : 3); row++) for (col = pass ? 0 : 1; col < (pass ? 4 : 3); col++) if (at(row, col)) return;
    row = col = 1;
}

u8 Board::shadeAt(int gx, int gy) {
    int x = gx % CELL, y = gy % CELL;
    if (y == 0 || x == 0) return 3;
    if (y == CELL - 1 || x == CELL - 1) return 0;
    u32 h = (u32)(gx * 73 + gy * 151 + gx * gy * 7);
    return ((h >> 2) & 3) == 0 ? 1 : 2;
}

void Board::emit(Ev t, int x, int y, s32 a, s32 b) {
    if (nevents < MAX_EVENTS) events[nevents++] = {t, (s16)x, (s16)y, a, b};
}

void Board::wake(int x, int y) {
    for (int r = y - 1; r <= y; r++) {
        if ((u32)r >= (u32)H) continue;
        int a = x > 0 ? x - 1 : 0, b = x < W - 1 ? x + 1 : W - 1;
        if (a < lo[r]) lo[r] = (s16)a;
        if (b > hi[r]) hi[r] = (s16)b;
    }
}

void Board::start(u32 seed, bool vs, int startLevel) {
    // no memset of *this: order[] is large and only read below orderN
    std::memset(g, 0, sizeof g);
    for (int y = 0; y < H; y++) { lo[y] = W; hi[y] = -1; }
    rng.s = seed ? seed : 0x5a4d;
    for (int i = 0; i < 4; i++) rng.next();
    spray.s = rng.s ^ 0x9e3779b9u;
    if (!spray.s) spray.s = 1;
    gifts.s = rng.s ^ 0x51ed270bu;
    if (!gifts.s) gifts.s = 1;
    toyIn = gives > 1 ? 2 + gifts.below(2) : 5 + gifts.below(5);
    ntoys = workT = 0;
    workColor = work = due[0] = due[1] = NO_TOY;
    versus = vs;
    wide = W;
    only = 0xFF; paint = false;
    base = 256;
    hang = rush = 0;
    gap = SPAWN;
    level = startLevel;
    ticks = 0; score = grains = lag = told = 0; for (s32& c : by) c = 0; guarded = waits = brim = false;
    chain = bestChain = biggest = clears = pieces = 0;
    npours = nsent = nevents = 0;
    clearT = orderN = goneFrom = goneTo = 0;
    clearColor = 0;
    shapeN = colorN = 0;
    fallAcc = lockT = das = dir = chainT = dryT = 0;
    over = holdUsed = changed = thin = false;
    keeps = false; nagain = atAgain = 0;
    held = Piece{}; piece = Piece{};
    for (auto& n : next) n = deal();
    pieceLive = false;
    later = 0;
    spawnT = 1;
}

Piece Board::deal() {
    if (!shapeN) { for (int i = 0; i < 7; i++) shapeBag[i] = (u8)i; shapeN = 7; }
    if (!colorN) { for (int i = 0; i < 8; i++) colorBag[i] = (u8)(1 + i % 4); colorN = 8; }
    Piece p;
    int i = rng.below(shapeN);
    p.shape = shapeBag[i]; shapeBag[i] = shapeBag[--shapeN];
    i = rng.below(colorN);
    p.color = colorBag[i]; colorBag[i] = colorBag[--colorN];
    if (gives && --toyIn <= 0) { p.toy = (u8)(1 + gifts.below(3)); toyIn = gives > 1 ? 3 + gifts.below(3) : 9 + gifts.below(7); }
    return p;
}

int Board::gravity() const {
    int v = base + (level - 1) * ramp;           // 1/256 grain a tick; level 1 crosses the tank in 3.6 s, as the original
    return v > 1400 ? 1400 : v;
}

// Sand still pouring out of a bucket goes round a piece: only wet sand with more of it right below has come to rest.
static bool resting(const u8* p, int y) {
    if (!(*p & WET)) return true;
    for (int k = 1; k <= 6 && y + k < H; k++) if (!p[k * W]) return false;
    return true;
}

bool Board::collides(const Piece& p, int x, int y) const {
    int touching = 0;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) {
            if (!p.at(r, c)) continue;
            int gx = x + c * CELL, gy = y + r * CELL;
            if (gx < 0 || gx + CELL > W || gy + CELL > H) return true;
            for (int j = gy < 0 ? 0 : gy; j < gy + CELL; j++) {
                const u8* row = g + j * W + gx;
                for (int i = 0; i < CELL; i++)
                    if (row[i] && resting(row + i, j) && ++touching > TOUCH) return true;
            }
        }
    return false;
}

int Board::ghostY() const {
    // drop distance from each block's lowest edge, using the columns under it
    int best = H;
    for (int c = 0; c < 4; c++) {
        int low = -1;
        for (int r = 3; r >= 0; r--) if (piece.at(r, c)) { low = r; break; }
        if (low < 0) continue;
        int bottom = py + (low + 1) * CELL;
        for (int x = px + c * CELL; x < px + (c + 1) * CELL; x++) {
            if (x < 0 || x >= W) continue;
            int y = bottom < 0 ? 0 : bottom;
            const u8* p = g + y * W + x;
            // skip loose grains: solid means two in a column
            while (y < H && !(p[0] && (y + 1 >= H || p[W]) && resting(p, y))) { y++; p += W; }
            if (y - bottom < best) best = y - bottom;
        }
    }
    return py + (best < 0 ? 0 : best);
}

void Board::spawn(Piece p) {
    piece = p;
    piece.rot = 0;
    int low = 0;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (piece.at(r, c)) low = r;
    px = 3 * CELL;
    py = RIM - (low + 1) * CELL + 4;
    fallAcc = lockT = 0;
    pieceLive = true;
    if (collides(piece, px, py)) {
        over = true;
        pieceLive = false;
        emit(Ev::Over);
    }
}

void Board::advance() {
    Piece p = next[0];
    next[0] = next[1];
    next[1] = next[2];
    if (atAgain < nagain) next[2] = again[atAgain++];
    else {
        next[2] = deal();
        if (!keeps) nagain = atAgain = 0;
        else if (nagain < 16) again[nagain++] = next[2], atAgain = nagain;
    }
    holdUsed = false;
    spawn(p);
}

bool Board::tryRotate(int d) {
    static constexpr signed char KICK[][2] = {{0, 0}, {0, -3}, {-6, 0}, {6, 0}, {-12, 0}, {12, 0},
                                              {-6, -8}, {6, -8}, {0, -12}, {-24, 0}, {24, 0}};
    Piece p = piece;
    p.rot = (u8)((p.rot + d) & 3);
    for (auto& k : KICK) {
        if (collides(p, px + k[0], py + k[1])) continue;
        piece = p;
        px += k[0];
        py += k[1];
        if (lockT > 4) lockT = 4;
        emit(Ev::Rotate, px + 2 * CELL, py + 2 * CELL, d);
        return true;
    }
    return false;
}

void Board::merge(bool slam) {
    bool out = false;
    int minX = W, maxX = 0, maxY = 0;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) {
            if (!piece.at(r, c)) continue;
            int gx = px + c * CELL, gy = py + r * CELL;
            if (gy + CELL <= RIM) out = true;
            if (gx < minX) minX = gx;
            if (gx + CELL > maxX) maxX = gx + CELL;
            if (gy + CELL > maxY) maxY = gy + CELL;
            for (int j = 0; j < CELL; j++) {
                int y = gy + j;
                if (y < 0 || y >= H) continue;
                for (int i = 0; i < CELL; i++) {
                    u8& t = g[y * W + gx + i];
                    if (!t) t = (u8)(piece.color | shadeAt(i, j) << 3);
                }
                wake(gx, y);
                wake(gx + CELL - 1, y);
            }
        }
    for (int y = (py > 0 ? py - 1 : 0); y < maxY && y < H; y++) {
        if (minX < lo[y]) lo[y] = (s16)minX;
        if (maxX - 1 > hi[y]) hi[y] = (s16)(maxX - 1);
    }
    for (int i = 0; i < ntoys; i++) {                                  // the knock of a piece makes a toy that lies free jump
        Sunk& t = toys[i];
        const int mid = (minX + maxX) / 2, dx = t.x - mid;
        if (dx < -44 || dx > 44 || t.y < maxY - 2 * CELL || t.y > maxY + 2 * CELL) continue;
        t.vy = slam ? -4 : -2;
        t.vx = (s8)((dx < 0 ? -1 : 1) * (slam ? 8 : 4));
    }
    pieceLive = false;                             // before the toy: it stays where it was in its block, which must not be in its way
    if (piece.toy) {
        int r, c;
        piece.toyAt(r, c);
        addToy(piece.toy, piece.color, px + c * CELL + CELL / 2, py + r * CELL + CELL / 2);
        toys[ntoys - 1].dig = DIG;
    }
    changed = true;
    pieces++;
    if (chainT) chainT--; else chain = 0;          // a chain goes on with sand that brings down more sand, and with a next piece that drains as well: that can be planned
    pieceLive = false;
    emit(slam ? Ev::Slam : Ev::Land, (minX + maxX) / 2, maxY, piece.color, maxX - minX);
    if (out) {
        over = true;
        emit(Ev::Over);
        return;
    }
    spawnT = gap;
}

// One pass from the bottom up; a grain falls up to two rows. Settled sand is outside [lo, hi] and is not looked at.
void Board::stepSand() {
    const int pace = rush || ticks % 3 == 0 ? 2 : 1;                       // four rows in three ticks. Slower still, and heaps do not settle between two pieces
    const int holds = hang ? RIM - 26 + (hung - RIM + 26) * (hang < HANG ? hang : HANG) / HANG : -99;      // rows up to this one have not let go yet
    for (int y = H - 2; y >= 0; y--) {
        int a = lo[y], b = hi[y];
        if (a > b) continue;
        lo[y] = W;
        hi[y] = -1;
        bool ltr = (ticks + (u32)y) & 1;
        for (int n = b - a, i = 0; i <= n; i++) {
            int x = ltr ? a + i : b - i;
            u8 c = g[y * W + x];
            if (!c || fixed(c)) continue;
            if (y < holds + 26 && y < holds + (int)(((u32)x / 5 * 7 + (u32)y / 6 * 11) % 5 * 4 + ((u32)x * 73 ^ (u32)y * 151) % 10)) { wake(x, y); continue; }      // in clumps, and with a ragged edge
            int cx = x, cy = y;
            for (int k = 0; k < pace && cy < H - 1; k++) {
                u8* p = g + cy * W + cx;
                if (!p[W]) {
                    p[W] = c; p[0] = 0; cy++;
                    continue;
                }
                if (c & WET) break;
                bool l = cx > 0 && !p[W - 1] && !p[-1], r = cx < W - 1 && !p[W + 1] && !p[1];
                if (l && r) (((u32)cx * 31 + (u32)cy * 17 + ticks) & 1) ? l = false : r = false;
                if (l) { p[W - 1] = c; p[0] = 0; cx--; cy++; }
                else if (r) { p[W + 1] = c; p[0] = 0; cx++; cy++; }
                else break;
            }
            if (cy != y) {
                wake(x, y);
                wake(cx, cy);
                changed = true;
            }
        }
    }
}

bool Board::addPour(Pour p) {
    if (p.color < 1 || p.color > 4 || !p.amount || npours >= MAX_POURS) return false;
    if (p.amount > POUR_MAX) p.amount = POUR_MAX;
    if (p.x >= W) p.x = W - 1;
    p.wait = POUR_WAIT;
    pours[npours++] = p;
    emit(Ev::PourAdded, p.x, 0, p.color, p.amount);
    return true;
}

bool Board::takeAttack(Pour& out) {
    if (!nsent) return false;
    out = sent[0];
    for (int i = 1; i < nsent; i++) sent[i - 1] = sent[i];
    nsent--;
    return true;
}

void Board::stepPours() {
    if (!npours) return;
    Pour& p = pours[0];
    if (p.wait) {
        if (--p.wait == 0) emit(Ev::PourStart, p.x, RIM, p.color, p.amount);
        for (int i = 1; i < npours; i++) if (pours[i].wait > POUR_GAP) pours[i].wait--;
        return;
    }
    // a broad stream, two rows a tick so that it falls as one sheet
    int left = p.x - POUR_WIDE / 2;
    if (left < 0) left = 0;
    if (left + POUR_WIDE > W) left = W - POUR_WIDE;
    auto room = [&](int x) { for (int y = POUR_TOP; y < POUR_TOP + 10; y++) if (!g[y * W + x]) return true; return false; };
    int put = 0;
    for (int r = 0; r < 2 && p.amount; r++)
        for (int k = 0; k < POUR_WIDE && p.amount; k++) {
            if ((spray.next() & 0x300) == 0x300 && room(left + k)) {
                u8& t = g[(RIM - 2 + r) * W + left + k];
                if (t) continue;
                t = (u8)(p.color | (spray.next() & 3) << 3 | 3 << 5);
                wake(left + k, RIM - 2 + r);
                put++;
                p.amount--;
            }
        }
    if (put) changed = true;
    else if (p.amount) p.amount = (u16)(p.amount > 7 ? p.amount - 7 : 0);   // no room: it runs down the outside
    if (!p.amount) {
        for (int i = 1; i < npours; i++) pours[i - 1] = pours[i];
        npours--;
        if (npours && pours[0].wait < POUR_GAP) pours[0].wait = POUR_GAP;
        dryT = 0;
    }
}

void Board::dry() {
    if (++dryT < DRY_EVERY) return;
    // spread over a second and a half, row by row, so it never costs a whole-board pass in one tick
    int k = dryT - DRY_EVERY;
    bool any = false;
    for (int y = k; y < H; y += 88) {
        u8* p = g + y * W;
        for (int x = 0; x < W; x++)
            if (p[x] & WET) {
                p[x] = (u8)(p[x] - 0x20);
                if (!(p[x] & WET)) { wake(x, y); any = true; }
            }
    }
    if (any) { changed = true; if (!(k & 15)) emit(Ev::Dry, W / 2, k); }
    if (k >= 87) dryT = 0;
}

// A toy is a solid disc in the sand: grains lie on it and run off it, pieces land on it.
static constexpr s8 HALF[2 * TOY + 1] = {2, 3, 4, 5, 5, 5, 5, 5, 4, 3, 2};

// Whether a run of cells in row y lies on a toy or next to it.
static bool nearToy(const Sunk& t, int x0, int x1, int y) {
    const int dy = std::clamp(y - t.y, -TOY, TOY), h = HALF[dy + TOY] + LINK;
    return x1 >= t.x - h && x0 <= t.x + h;
}

// Joins each row's runs of one colour to the row above. A colour group touching both walls is a bridge.
bool Board::findBridges() {
    static Run runs[MAX_RUNS];
    static u16 first[H + 1];                         // where each row's runs begin
    int n = 0, prevA = 0, prevB = 0;
    bool any = false;
    for (int y = 0; y < H; y++) {
        const u8* row = g + y * W;
        int a = n;
        first[y] = (u16)n;
        for (int x = 0; x < W;) {
            u8 k = key(row[x], paint);
            int x0 = x++;
            while (x < W && key(row[x], paint) == k) x++;
            if (!k) continue;
            if (n >= MAX_RUNS) return false;         // cannot happen on settled sand; try again next time
            runs[n] = {(u8)x0, (u8)(x - 1), k, (u8)(only >> (k & 7) & 1 ? (x0 == 0 ? 1 : 0) | (x == wide ? 2 : 0) : 0), (u16)n, (u16)(x - x0)};
            n++;
        }
        int p = prevA;
        for (int i = a; i < n; i++) {
            while (p < prevB && runs[p].x1 < runs[i].x0) p++;
            for (int q = p; q < prevB && runs[q].x0 <= runs[i].x1; q++) {
                if (runs[q].key != runs[i].key) continue;
                u16 ra = rootOf(runs, (u16)q), rb = rootOf(runs, (u16)i);
                if (ra != rb) { runs[rb].parent = ra; runs[ra].walls |= runs[rb].walls; runs[ra].n = (u16)(runs[ra].n + runs[rb].n); }
            }
        }
        prevA = a;
        prevB = n;
    }
    first[H] = (u16)n;
    for (int k = 0; k < ntoys; k++) {
        const Sunk& t = toys[k];
        int own = -1;
        u8 walls = 0;
        auto join = [&](int i) {
            if (own < 0) { own = rootOf(runs, (u16)i); return; }
            const u16 ra = rootOf(runs, (u16)own), rb = rootOf(runs, (u16)i);
            if (ra != rb) { runs[rb].parent = ra; runs[ra].walls |= runs[rb].walls; runs[ra].n = (u16)(runs[ra].n + runs[rb].n); }
        };
        for (int y = std::max(0, t.y - TOY - LINK); y <= std::min(H - 1, t.y + TOY + LINK); y++)
            for (int i = first[y]; i < first[y + 1]; i++) if (runs[i].key == t.color && nearToy(t, runs[i].x0, runs[i].x1, y)) join(i);
        if (only >> t.color & 1) walls = (u8)((t.x - TOY - LINK <= 0 ? 1 : 0) | (t.x + TOY + LINK >= wide - 1 ? 2 : 0));
        if (own >= 0) runs[rootOf(runs, (u16)own)].walls |= walls;
    }
    bool film = false;
    for (int i = 0; i < n; i++) if (runs[i].parent == i && runs[i].walls == 3) (runs[i].n >= THICK ? any : film) = true;
    if (film && !thin) emit(Ev::Thin);
    thin = film;
    if (!any) return false;
    // mark the cells: walk the rows again, runs come out in the same order
    int i = 0;
    for (int yy = 0; yy < H; yy++) {
        u8* row = g + yy * W;
        for (int x = 0; x < W;) {
            u8 k = key(row[x], paint);
            int x0 = x++;
            while (x < W && key(row[x], paint) == k) x++;
            if (!k) continue;
            const Run& root = runs[rootOf(runs, (u16)i)];
            if (root.walls == 3 && root.n >= THICK)
                for (int j = x0; j < x; j++) row[j] |= GOING;
            i++;
        }
    }
    return true;
}

// Nearly everything is about to go: then what is left, a hundredth of the tank at most, goes as well.
void Board::dregs() {
    int going = 0, left = 0;
    for (int i = 0; i < NCELLS; i++) if (const u8 c = g[i]) {
        if (c & GOING) going++;
        else if (solid(c) || fixed(c) || ++left > DREGS) return;
    }
    if (!left || going < PLENTY) return;
    for (int i = 0; i < NCELLS; i++) if (g[i]) g[i] |= GOING;
}

// Breadth first from the left wall, so order[] runs along the bridge.
void Board::buildOrder() {
    static u32 seen[NCELLS / 32 + 1];
    std::memset(seen, 0, sizeof seen);
    auto visit = [&](int i) {
        if ((g[i] & GOING) && !(seen[i >> 5] >> (i & 31) & 1)) {
            seen[i >> 5] |= 1u << (i & 31);
            order[orderN++] = (u16)i;
        }
    };
    orderN = 0;
    auto across = [&](const Sunk& t) {                                       // from a toy to all it joins
        for (int y = std::max(0, t.y - TOY - LINK); y <= std::min(H - 1, t.y + TOY + LINK); y++)
            for (int x = std::max(0, t.x - TOY - LINK); x <= std::min(W - 1, t.x + TOY + LINK); x++)
                if (colorOf(g[y * W + x]) == t.color && nearToy(t, x, x, y)) visit(y * W + x);
    };
    for (int y = 0; y < H; y++) visit(y * W);
    for (int k = 0; k < ntoys; k++) if (toys[k].x - TOY - LINK <= 0 && g[toys[k].y * W + toys[k].x] & GOING) across(toys[k]);
    for (int q = 0;; q++) {
        if (q == orderN) {                                                   // nothing left that touches: does one of the toys lead on?
            for (int k = 0; k < ntoys; k++) {
                const Sunk& t = toys[k];
                bool here = false;
                for (int y = std::max(0, t.y - TOY - LINK); y <= std::min(H - 1, t.y + TOY + LINK) && !here; y++)
                    for (int x = std::max(0, t.x - TOY - LINK); x <= std::min(W - 1, t.x + TOY + LINK) && !here; x++) {
                        const int i = y * W + x;
                        here = seen[i >> 5] >> (i & 31) & 1 && colorOf(g[i]) == t.color && nearToy(t, x, x, y);
                    }
                if (here) across(t);
            }
            if (q == orderN) break;
        }
        int i = order[q], x = i % W;
        if (x < W - 1 && colorOf(g[i]) == colorOf(g[i + 1])) visit(i + 1);
        if (x > 0 && colorOf(g[i]) == colorOf(g[i - 1])) visit(i - 1);
        if (i >= W && colorOf(g[i]) == colorOf(g[i - W])) visit(i - W);
        if (i < NCELLS - W && colorOf(g[i]) == colorOf(g[i + W])) visit(i + W);
    }
    for (int i = 0; i < NCELLS; i++) visit(i);                               // the dregs, last
}

void Board::stepClear() {
    goneFrom = goneTo;
    clearT++;
    if (clearT > CLEAR_HOLD) {
        int t = clearT - CLEAR_HOLD;
        goneTo = (int)((s32)orderN * t / CLEAR_RUN);
        for (int k = goneFrom; k < goneTo; k++) g[order[k]] = 0;
    }
    if (clearT >= CLEAR_HOLD + CLEAR_RUN) finishClear();
}

void Board::finishClear() {
    // wake what stood on the cleared sand, and dry what was beside it
    s32 sumX = 0;
    for (int k = 0; k < orderN; k++) {
        int i = order[k], x = i % W, y = i / W;
        sumX += x;
        wake(x, y);
        const int near[4] = {x ? i - 1 : i, x < W - 1 ? i + 1 : i, y ? i - W : i, y < H - 1 ? i + W : i};
        for (int j : near) if (g[j] & WET) { g[j] &= (u8)~WET; wake(j % W, j / W); }
    }
    int n = orderN;
    chain++;
    chainT = CHAIN_PIECES;
    clears++;
    grains += n; by[clearColor] += n;
    if (chain > bestChain) bestChain = chain;
    if (n > biggest) biggest = n;
    score += (n < GOOD ? n * n / GOOD : n) * (1 + chain) / 2 * (9 + level) / 10;
    emit(Ev::ClearEnd, sumX / (n ? n : 1), 0, n, chain);
    deeper();

    if (versus && buckets) {
        int power = n < BUCKET ? 0 : (n - BUCKET) * 6 / 10 * (1 + chain) / 2;
        if (buckets > 1) power = n * 8 / 10 * (1 + chain) / 2;      // every drain throws at least one, and more in it
        // buckets hanging over this board are emptied first
        while (power > 0 && npours) {
            int k = npours - 1;
            if (pours[k].wait == 0) break;
            int take = pours[k].amount < power ? pours[k].amount : power;
            pours[k].amount = (u16)(pours[k].amount - take);
            power -= take;
            emit(Ev::PourBlocked, pours[k].x, 0, pours[k].color, take);
            if (!pours[k].amount) npours--;
        }
        if (buckets > 1 && power >= 240 && nsent < 3) {                 // a big one comes as two, on both sides of the tank and in two colours
            power /= 2;
            sent[nsent++] = {(u8)(clearColor % 4 + 1), (u8)(W - 1 - sumX / n), (u16)(power > POUR_MAX ? POUR_MAX : power), 0};
        }
        if (power > POUR_MAX) power = POUR_MAX;
        if (power >= 60 && nsent < 4) sent[nsent++] = {clearColor, (u8)(sumX / n), (u16)power, 0};
    }
    bool bare = n >= PLENTY;
    for (int i = 0; i < NCELLS && bare; i++) bare = !g[i];
    if (bare) emit(Ev::Bare);
    win();
    clearT = orderN = goneFrom = goneTo = 0;
    changed = true;
    startWork();
}

// ---- dive toys ----

static bool inDisc(int dx, int dy) { return dy >= -TOY && dy <= TOY && dx >= -HALF[dy + TOY] && dx <= HALF[dy + TOY]; }

void Board::stamp(const Sunk& t, bool on) {
    for (int dy = -TOY; dy <= TOY; dy++) {
        const int y = t.y + dy;
        if (y < 0 || y >= H) continue;
        const int h = HALF[dy + TOY];
        for (int x = t.x - h; x <= t.x + h; x++) {
            u8& c = g[y * W + x];
            if (on) c = (u8)(SOLID | (t.color - 1) << 3);
            else if (solid(c)) c = 0;
        }
    }
}

// Whether a toy could be there without being in another one or in the piece. Sand does not count.
bool Board::roomFor(int which, int x, int y) const {
    for (int j = -TOY; j <= TOY; j++) {
        const int h = HALF[j + TOY];
        for (int k = 0; k < ntoys; k++) {
            const int d = y + j - toys[k].y, dx = x - toys[k].x;
            if (k != which && d >= -TOY && d <= TOY && (dx < 0 ? -dx : dx) <= h + HALF[d + TOY]) return false;
        }
        if (pieceLive) for (int i = x - h; i <= x + h; i++)
            if (i >= px && y + j >= py && i < px + 4 * CELL && y + j < py + 4 * CELL && piece.at((y + j - py) / CELL, (i - px) / CELL)) return false;
    }
    return true;
}

void Board::addToy(int kind, int color, int x, int y) {
    if (ntoys == MAX_TOYS) {                                           // the older one is lost
        stamp(toys[0], false);
        wake(toys[0].x - TOY, toys[0].y - TOY); wake(toys[0].x + TOY, toys[0].y - TOY);
        toys[0] = toys[--ntoys];
    }
    Sunk t;
    while (y > RIM - 4 * CELL + TOY && !roomFor(-1, x, y)) y--;          // on top of one that lies there already
    t.kind = (u8)kind; t.color = (u8)color; t.x = (s16)x; t.y = (s16)y;
    toys[ntoys++] = t;
    stamp(t, true);
}

// Moves a toy by one, unless more than `push` grains are in the way. Those go to the room it leaves behind, so none are lost.
// Sand that something presses on goes out to its side, at the depth it lay at: the columns there rise by a grain each and keep the
// order of their layers. So colours bend round a thing and are never mixed or carried down by it. The lowest place nearby is filled first.
bool Board::aside(int cell, int left, int right) {
    const int r = cell / W, c = cell % W;
    int best = -1, top = 0, score = -9999;
    for (int s = 0; s < 2; s++) for (int k = 1; k <= 30; k++) {
        const int x = s ? right + k : left - k;
        if (x < 0 || x >= W) break;
        int y = r;
        while (y > RIM && g[y * W + x] && !fixed(g[y * W + x])) y--;
        if (y <= RIM || g[y * W + x]) continue;                         // full to the brim, or something lies on it
        if (pieceLive && x >= px && y >= py && x < px + 4 * CELL && y < py + 4 * CELL && piece.at((y - py) / CELL, (x - px) / CELL)) continue;
        const int far = s ? x - c : c - x, n = 3 * y - 2 * k - far;
        if (n > score) score = n, best = x, top = y;
    }
    if (best < 0) return false;
    const u8 q = g[cell];
    g[cell] = 0;
    for (int y = top; y < r; y++) g[y * W + best] = g[(y + 1) * W + best];
    g[r * W + best] = q;
    for (int y = top; y <= r; y += 4) wake(best, y);
    wake(best, r);
    changed = true;
    return true;
}
bool Board::shift(Sunk& t, int dx, int dy, int push) {
    const int nx = t.x + dx, ny = t.y + dy;
    if (nx < TOY || nx >= W - TOY || ny >= H - TOY || (dy < 0 && ny < RIM + TOY)) return false;
    int hit[2 * TOY + 1], n = 0;
    for (int j = -TOY; j <= TOY; j++) {
        const int y = ny + j;
        if (y < 0) continue;
        for (int i = -HALF[j + TOY]; i <= HALF[j + TOY]; i++) {
            if (inDisc(i + dx, j + dy)) continue;                      // it is there already
            const int x = nx + i;
            if (pieceLive && x >= px && y >= py && x < px + 4 * CELL && y < py + 4 * CELL && piece.at((y - py) / CELL, (x - px) / CELL)) return false;
            const u8 c = g[y * W + x];
            if (!c) continue;
            if (fixed(c) || n >= push) return false;
            hit[n++] = y * W + x;
        }
    }
    if (dy > 0 && !dx && push > 3) { for (int k = 0; k < n;) { if (aside(hit[k], std::min<int>(t.x, nx) - TOY, std::max<int>(t.x, nx) + TOY)) hit[k] = hit[--n]; else k++; } }
    for (int j = -TOY; j <= TOY && n; j++) {                          // nowhere to go there: to where it has just been
        const int y = t.y + j;
        if (y < 0) continue;
        for (int i = -HALF[j + TOY]; i <= HALF[j + TOY] && n; i++) {
            if (inDisc(i - dx, j - dy) || g[y * W + t.x + i]) continue;
            n--;
            g[y * W + t.x + i] = g[hit[n]];
            g[hit[n]] = 0;
            wake(t.x + i, y);
        }
    }
    for (int j = -TOY; j <= TOY; j++) if (t.y + j >= 0) { wake(t.x - HALF[j + TOY], t.y + j); wake(t.x + HALF[j + TOY], t.y + j); }
    t.x = (s16)nx; t.y = (s16)ny;
    changed = true;
    return true;
}

// Falls, rolls down slopes, runs on a little when it reaches level sand and turns back at a wall.
void Board::stepToys() {
    for (int i = 0; i < ntoys; i++) {
        Sunk& t = toys[i];
        stamp(t, false);
        bool air = false;
        if (t.vy < 0) {                                                // knocked up by a piece
            air = true;
            t.dig = 0;
            for (int k = t.vy; k < 0; k++) if (!shift(t, 0, -1, 0)) { t.vy = 0; break; }
            if (t.vx) shift(t, t.vx < 0 ? -1 : 1, 0, 0);
            if (t.vy < 0 && ticks & 1) t.vy++;
        } else if (t.dig) {                                            // just landed: it goes down with its own sand, which closes over it
            air = true;
            t.vx = 0;
            if (t.vy < 4) t.vy++;
            bool fell = false;
            for (int k = 1 + t.vy / 3; k > 0 && shift(t, 0, 1, 1); k--) fell = true;
            if (!fell) {
                t.vy = 0;
                bool own = t.y + TOY + 1 < H;                          // never into another colour: that would be pushed about
                for (int x = t.x - TOY; x <= t.x + TOY && own; x++) for (int y = t.y; y <= t.y + TOY + 1; y++) {
                    const u8 c = x < 0 || x >= W ? 0 : g[y * W + x];
                    if (c && (c & COLOR) != t.color) { own = false; break; }
                }
                if (!own) t.dig = 0;
                else if (ticks & 1) t.dig = shift(t, 0, 1, 2 * TOY + 1) ? (u8)(t.dig - 1) : 0;
            }
        } else {
            if (t.vy < 6) t.vy++;
            for (int k = 1 + t.vy / 3; k > 0; k--) {
                if (shift(t, 0, 1, 3)) { air = true; continue; }
                const int d = t.vx ? (t.vx < 0 ? -1 : 1) : ((t.x + (int)ticks) & 1 ? 1 : -1);
                if (shift(t, d, 1, 3)) { t.vx = (s8)(t.vx + 2 * d); air = true; }
                else if (shift(t, -d, 1, 3)) { t.vx = (s8)(-2 * d); air = true; }
                else if (t.vy > 2 && shift(t, 0, 1, 2 * TOY + 1)) { t.vy = (s8)(t.vy - 1); air = true; }      // hard onto level sand: it leaves a dent
                else { t.vy = 0; break; }
                if (t.vx > 12) t.vx = 12;
                if (t.vx < -12) t.vx = -12;
            }
        }
        if (!air && t.vx) {
            const int d = t.vx < 0 ? -1 : 1;
            for (int k = (t.vx * d + 3) / 4; k > 0; k--)
                if (!shift(t, d, 0, 2) && !shift(t, d, -1, 1)) { t.vx = (s8)(-t.vx / 2); break; }
            if (t.vx && (t.kind != DYE || ticks & 1)) t.vx = (s8)(t.vx - (t.vx < 0 ? -1 : 1));      // a bottle rolls further
        }
        stamp(t, true);
    }
}

// A toy is won: it leaves the sand, and does what it does.
void Board::award(int i) {
    const Sunk t = toys[i];
    emit(Ev::ToyWon, t.x, t.y, t.kind, t.color);
    if (t.kind == DYE) { for (auto& n : next) n.color = t.color; }      // done at once: the next three pieces are dyed
    else due[due[0] ? 1 : 0] = (u8)(t.kind | t.color << 4);
    stamp(t, false);
    wake(t.x - TOY, t.y); wake(t.x + TOY, t.y); wake(t.x, t.y - TOY);
    toys[i] = toys[--ntoys];
}

// Which toys go with the sand that has just gone: those that lay in or against it and were of its colour, and any that lay on
// the floor there, where the grate has opened under them.
void Board::win() {
    for (int i = 0; i < ntoys;) {
        const Sunk t = toys[i];
        bool mine = false;
        const int far = TOY + (t.color == clearColor ? TOY_NEAR : 1);
        if ((t.color == clearColor || t.y >= H - TOY - 4) && orderN >= TOY_CLEAR) for (int k = 0; k < orderN && !mine; k++) {
            const int dx = order[k] % W - t.x, dy = order[k] / W - t.y;
            mine = dx >= -far && dx <= far && dy >= -far && dy <= far;
        }
        if (mine) award(i); else i++;
    }
    for (int i = 0; i < ntoys; i++) stamp(toys[i], true);              // one that stays may have lost cells to the clear
}

void Board::deeper() {
    if (guarded) lag += (grains - told) * 2 / 5;
    told = grains;
    if (const s32 past = depth() - (level * LEVEL_GRAINS - 1); waits && past > 0) lag += past, brim = true;
    const int lv = 1 + depth() / LEVEL_GRAINS;
    if (!versus && lv > level) { level = lv; emit(Ev::LevelUp, 0, 0, level); }
}

void Board::startWork() {
    work = due[0] & 15; workColor = due[0] >> 4; due[0] = due[1]; due[1] = NO_TOY;
    workT = work == PLUG ? PLUG_ROWS + WARN : work == NET ? SWEEP + WARN : 0;
}

void Board::stepWork() {
    if (workT > (work == PLUG ? PLUG_ROWS : SWEEP)) {                  // not yet: it shows what it will take, and the sand comes down into the hole the clear has left
        stepSand(); stepToys();
        workT--;
        return;
    }
    changed = true;
    if (work == PLUG) {
        for (int i = 0; i < ntoys;) if (toys[i].y >= H - TOY - 1) award(i); else i++;      // it goes out with the sand, and that wins it
        for (int i = 0; i < ntoys; i++) stamp(toys[i], false);
        for (int x = 0; x < W; x++) if (const int c = g[(H - 1) * W + x] & COLOR) { grains++; if (c < 5) by[c]++; }
        std::memmove(g + W, g, (size_t)(H - 1) * W);
        std::memset(g, 0, W);
        std::memmove(lo + 1, lo, sizeof lo - sizeof *lo);
        std::memmove(hi + 1, hi, sizeof hi - sizeof *hi);
        lo[0] = W; hi[0] = -1;
        const int first = ntoys == 2 && toys[1].y > toys[0].y;             // the lower one makes room for the other
        for (int n = 0; n < ntoys; n++) { const int i = n ^ first; if (toys[i].y < H - TOY - 1 && roomFor(i, toys[i].x, toys[i].y + 1)) toys[i].y++; }
        for (int i = 0; i < ntoys; i++) stamp(toys[i], true);
    } else {                                                           // the net: every grain of its colour, wet or dry
        const int at = (SWEEP - workT) * (W / SWEEP);
        for (int y = 0; y < H; y++) for (int x = at; x < at + W / SWEEP; x++) if ((g[y * W + x] & COLOR) == workColor) { g[y * W + x] = 0; wake(x, y); grains++; by[workColor]++; }
    }
    if (--workT <= 0) { deeper(); startWork(); }                       // what a toy takes out counts, too
}

void Board::sift() {
    nevents = 0;
    if (clearT || workT) return;
    ticks++;
    if (hang) hang--;
    if (rush) rush--;
    stepSand();
}

void Board::drain(int rows) {
    if (rows <= 0 || rows >= H) return;
    std::memmove(g + rows * W, g, (size_t)(H - rows) * W);
    std::memset(g, 0, (size_t)rows * W);
    for (int y = H - 1; y >= 0; y--) lo[y] = y < rows ? W : lo[y - rows], hi[y] = y < rows ? -1 : hi[y - rows];      // what was falling goes on falling
    for (int i = 0; i < ntoys;) { toys[i].y = (s16)(toys[i].y + rows); if (toys[i].y - TOY >= H) toys[i] = toys[--ntoys]; else i++; }
    work = NO_TOY; workT = clearT = 0;
    ticks++;
}

int Board::topRow() const {
    for (int y = 0; y < H - 1; y++)
        for (int x = 0; x < W; x++)
            if (g[y * W + x] && (g[y * W + x] & COLOR) != FIXED && g[(y + 1) * W + x] && (y + 2 >= H || g[(y + 2) * W + x])) return y;
    return H;
}

// The piece: moved, turned, dropped, falling. While sand drains the rest of the board stands still, but not the piece.
void Board::stepPiece(u8 in, bool still) {
    if (in & IN_HOLD && !holdUsed) {
        Piece p = held;
        held = piece;
        held.rot = 0;
        emit(Ev::Hold, px + 24, py + 24, held.color);
        if (p.color) spawn(p); else { Piece q = next[0]; next[0] = next[1]; next[1] = next[2]; next[2] = deal(); spawn(q); }
        holdUsed = true;
        if (over) return;
    }
    if (in & IN_CW) tryRotate(1);
    if (in & IN_CCW) tryRotate(-1);

    int d = (in & IN_LEFT ? -1 : 0) + (in & IN_RIGHT ? 1 : 0), dist = 0;
    const int was = px;
    if (in & IN_FINE && d) { dir = d; das = DAS; dist = 1; }
    else if (d != dir) { dir = d; das = 0; if (d) dist = TAP; }
    else if (d && ++das >= DAS) dist = SLIDE;
    for (int i = 0; i < dist; i++) {
        if (!collides(piece, px + d, py)) px += d;
        else if (lockT == 0 && !collides(piece, px + d, py - 3)) { px += d; py -= 3; }   // ride over a small bump
        else break;
    }
    // heard on a tap and then once for every half block, however fast it goes
    if (px != was && (das == 0 || px / (CELL / 2) != was / (CELL / 2))) emit(Ev::Move, px + 24, py + 24, d);

    if (in & IN_SLAM) {
        int from = py;
        int to = ghostY();
        while (py < to && !collides(piece, px, py + 1)) py++;
        while (!collides(piece, px, py + 1) && py < H) py++;
        score += (py - from) / CELL;
        merge(true);
    } else {
        int v = gravity();
        if (in & IN_DOWN && v < 5 * 256) v = 5 * 256;
        fallAcc += v;
        while (fallAcc >= 256) {
            fallAcc -= 256;
            if (collides(piece, px, py + 1)) { fallAcc = 0; break; }
            py++;
            lockT = lockT > 2 ? lockT - 2 : 0;                 // a fall clears it at once; sand sinking under the piece does not
        }
        if (collides(piece, px, py + 1)) {
            lockT += in & IN_DOWN ? 3 : 1;
            if (still) lockT = lockT > LOCK / 2 ? LOCK / 2 : lockT;        // it never crumbles into sand that is on its way out
            else if (lockT >= LOCK) merge(false);
        }
    }
}

void Board::tick(u8 in) {
    nevents = 0;
    if (over) return;
    ticks++;
    const bool still = clearT || workT;
    if (clearT) stepClear(); else if (workT) stepWork();
    if (pieceLive) {
        if (still) {
            if (!later) later = in & IN_SLAM ? IN_SLAM : in & IN_HOLD;
            in &= (u8)~(IN_SLAM | IN_HOLD);
        } else { in |= later; later = 0; }
        stepPiece(in, still);
    } else if (!still && spawnT && --spawnT == 0) advance();
    if (still || over) return;

    if (versus) { stepPours(); dry(); }
    if (hang) hang--;
    if (rush) rush--;
    stepSand();
    stepToys();

    if (changed && ticks % 3 == 0) {
        changed = false;
        if (findBridges()) {
            dregs();
            buildOrder();
            clearColor = colorOf(g[order[0]]);
            clearT = 1;
            goneFrom = goneTo = 0;
            emit(Ev::Clear, 0, order[0] / W, orderN, chain + 1);
        }
    }
}

// --- comparing and copying boards ---

u32 Board::hash() const {
    u32 h = 2166136261u;
    auto mix = [&](u32 v) { h = (h ^ v) * 16777619u; };
    const u32* p = reinterpret_cast<const u32*>(g);
    for (int i = 0; i < NCELLS / 4; i++) mix(p[i]);
    mix(ticks); mix((u32)px << 16 ^ (u32)py); mix((u32)score); mix(rng.s); mix(spray.s);
    mix((u32)piece.shape | piece.color << 8 | piece.rot << 16 | (u32)pieceLive << 24);
    mix((u32)npours | (u32)clearT << 8 | (u32)over << 16);
    for (const auto& n : next) mix((u32)n.shape | n.color << 8 | n.toy << 16);
    mix((u32)workColor | due[0] << 8 | due[1] << 16 | (u32)later << 24);
    mix(gifts.s); mix((u32)ntoys | (u32)work << 8 | (u32)workT << 16);
    for (int i = 0; i < ntoys; i++) mix((u32)toys[i].x << 16 ^ (u32)toys[i].y ^ (u32)toys[i].kind << 12 ^ (u32)toys[i].color << 14 ^ (u32)(u8)toys[i].vx << 24 ^ (u32)(u8)toys[i].vy << 8 ^ (u32)toys[i].dig << 20);
    return h;
}

namespace {
struct Out {
    u8* p; size_t n = 0, cap;
    void b(u8 v) { if (n < cap) p[n] = v; n++; }
    void w(u32 v) { for (int i = 0; i < 4; i++) b((u8)(v >> (8 * i))); }
    void piece(const Piece& q) { b(q.shape); b(q.color); b(q.rot); b(q.toy); }
};
struct In {
    const u8* p; size_t n, i = 0; bool ok = true;
    u8 b() { if (i >= n) { ok = false; return 0; } return p[i++]; }
    u32 w() { u32 v = 0; for (int k = 0; k < 4; k++) v |= (u32)b() << (8 * k); return v; }
    int r(int lo, int hi) { s32 v = (s32)w(); if (v < lo || v > hi) { ok = false; return lo; } return v; }
    int rb(int lo, int hi) { int v = b(); if (v < lo || v > hi) { ok = false; return lo; } return v; }
    Piece piece() { Piece q; q.shape = (u8)rb(0, 6); q.color = (u8)rb(0, 4); q.rot = (u8)rb(0, 3); q.toy = (u8)rb(0, 3); return q; }
};
}  // namespace

size_t Board::save(u8* out, size_t cap) const {
    Out o{out, 0, cap};
    o.w(ticks); o.w(rng.s); o.w(spray.s); o.w((u32)score); o.w((u32)grains); o.w((u32)px); o.w((u32)py);
    for (int v : {level, chain, bestChain, biggest, clears, pieces, fallAcc, lockT, spawnT, das, dir, chainT, dryT}) o.w((u32)v);
    o.b((u8)(pieceLive | holdUsed << 1 | over << 2 | versus << 3 | changed << 4));
    o.piece(piece); o.piece(held);
    for (auto& q : next) o.piece(q);
    o.b((u8)shapeN); for (int i = 0; i < shapeN; i++) o.b(shapeBag[i]);
    o.b((u8)colorN); for (int i = 0; i < colorN; i++) o.b(colorBag[i]);
    o.w(gifts.s); o.w((u32)toyIn); o.b((u8)ntoys);
    for (int i = 0; i < ntoys; i++) { o.b(toys[i].kind); o.b(toys[i].color); o.w((u32)toys[i].x); o.w((u32)toys[i].y); o.b((u8)toys[i].vx); o.b((u8)toys[i].vy); o.b(toys[i].dig); }
    o.b((u8)(work | workColor << 4)); o.b((u8)workT); o.b(due[0]); o.b(due[1]); o.b(later);
    o.b((u8)npours);
    for (int i = 0; i < npours; i++) { o.b(pours[i].color); o.b(pours[i].x); o.w(pours[i].amount | (u32)pours[i].wait << 16); }
    o.b((u8)clearT); o.b(clearColor); o.w((u32)orderN); o.w((u32)goneTo);
    for (int y = 0; y < H; y++) { o.b((u8)lo[y]); o.b((u8)(hi[y] + 1)); }
    for (int i = 0; i < NCELLS;) {
        u8 c = g[i];
        int n = 1;
        while (i + n < NCELLS && g[i + n] == c && n < 256) n++;
        o.b(c); o.b((u8)(n - 1));
        i += n;
    }
    // while a clear runs, the cells already gone are part of its order
    if (clearT) for (int i = 0; i < orderN; i++) { o.b((u8)order[i]); o.b((u8)(order[i] >> 8)); }
    return o.n <= cap ? o.n : 0;
}

bool Board::load(const u8* in, size_t n) {
    In r{in, n};
    ticks = r.w(); rng.s = r.w(); spray.s = r.w(); score = (s32)r.w(); grains = (s32)r.w();
    px = r.r(-4 * CELL, W); py = r.r(-4 * CELL, H);
    level = r.r(1, 9999); chain = r.r(0, 9999); bestChain = r.r(0, 9999); biggest = r.r(0, NCELLS); clears = r.r(0, 1 << 24);
    pieces = r.r(0, 1 << 24); fallAcc = r.r(0, 1 << 16); lockT = r.r(0, 99); spawnT = r.r(0, 99); das = r.r(0, 1 << 24);
    dir = r.r(-1, 1); chainT = r.r(0, CHAIN_PIECES); dryT = r.r(0, 999);
    u8 f = r.b();
    pieceLive = f & 1; holdUsed = f & 2; over = f & 4; versus = f & 8; changed = f & 16;
    piece = r.piece(); held = r.piece();
    for (auto& q : next) q = r.piece();
    shapeN = r.rb(0, 7); for (int i = 0; i < shapeN; i++) shapeBag[i] = (u8)r.rb(0, 6);
    colorN = r.rb(0, 8); for (int i = 0; i < colorN; i++) colorBag[i] = (u8)r.rb(1, 4);
    gifts.s = r.w(); toyIn = r.r(0, 99); ntoys = r.rb(0, MAX_TOYS);
    for (int i = 0; i < ntoys; i++) { toys[i].kind = (u8)r.rb(1, 3); toys[i].color = (u8)r.rb(1, 4); toys[i].x = (s16)r.r(TOY, W - TOY - 1); toys[i].y = (s16)r.r(-4 * CELL, H - TOY - 1); toys[i].vx = (s8)r.b(); toys[i].vy = (s8)r.b(); toys[i].dig = (u8)r.rb(0, DIG); if (toys[i].vy < -8) r.ok = false; }
    const u8 w = r.b();
    work = w & 15; workColor = w >> 4; workT = r.rb(0, SWEEP + WARN); due[0] = r.b(); due[1] = r.b(); later = r.b();
    if (later & ~(IN_SLAM | IN_HOLD)) r.ok = false;
    for (u8 d : {w, due[0], due[1]}) if ((d & 15) > NET || (d >> 4) > 4) r.ok = false;
    if (!work != !workT || !gifts.s) r.ok = false;
    npours = r.rb(0, MAX_POURS);
    for (int i = 0; i < npours; i++) {
        pours[i].color = (u8)r.rb(1, 4);
        pours[i].x = (u8)r.rb(0, W - 1);
        u32 v = r.w();
        pours[i].amount = (u16)v; pours[i].wait = (u16)(v >> 16);
        if (pours[i].amount > POUR_MAX || pours[i].wait > POUR_WAIT) r.ok = false;
    }
    clearT = r.rb(0, CLEAR_HOLD + CLEAR_RUN - 1); clearColor = (u8)r.rb(0, 4);
    orderN = r.r(0, NCELLS); goneTo = r.r(0, orderN); goneFrom = goneTo;
    if (clearT && (!orderN || !clearColor)) r.ok = false;
    for (int y = 0; y < H; y++) { lo[y] = (s16)r.rb(0, W); hi[y] = (s16)(r.rb(0, W) - 1); }
    if (!r.ok) return false;
    for (int i = 0; i < NCELLS;) {
        u8 c = r.b();
        int m = r.b() + 1;
        if (!r.ok || i + m > NCELLS || ((c & COLOR) > 4 && !solid(c)) || (!(c & COLOR) && c)) return false;
        std::memset(g + i, c, (size_t)m);
        i += m;
    }
    if (clearT) for (int i = 0; i < orderN; i++) {
        int v = r.b(); v |= r.b() << 8;
        if (v >= NCELLS) return false;
        order[i] = (u16)v;
    }
    nsent = nevents = 0;
    return r.ok && r.i == n && rng.s != 0 && spray.s != 0;
}

}  // namespace sand
