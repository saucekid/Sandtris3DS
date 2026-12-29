#include "bot.h"

namespace sand {

void Bot::start(int s, u32 seed) {
    skill = s < 0 ? 0 : s > 2 ? 2 : s;
    rng.s = seed ? seed : 7;
    forPiece = -1;
    stage = wait = calm = 0;
    last = 0;
}

void Bot::copy(const Board& b) {
    edge = b.wide / S - 1;                             // the tank is not always as wide as it was
    for (int x = 0; x < W; x++) {
        int y = RIM - CELL;
        while (y < H && !(b.cell(x, y) && (y + 1 >= H || b.cell(x, y + 1)))) y++;
        top[x] = (s16)y;
    }
    for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) {
        const u8 c = b.cell(x * S + 1, y * S + 1);
        now[y][x] = !c ? 0 : (c & COLOR) == FIXED ? (u8)FAST : wetness(c) || colorOf(c) > 4 ? (u8)ALIEN : colorOf(c);
    }
}

// Finds the patches of connected colour and how far each one reaches from side to side.
void Bot::look(const u8 (&g)[GH][GW]) {
    static u16 stack[GH * GW];
    for (auto& r : group) for (auto& c : r) c = 0;
    for (int& r : reachOf) r = 0;
    npatch = 1;
    auto colorAt = [&](int gx, int gy) { const u8 c = g[gy][gx]; return c > 4 ? 0 : c; };
    for (int y = GH - 1; y >= RIM / S; y--)
        for (int x = 0; x < GW; x++) {
            int c = colorAt(x, y);
            if (!c || group[y][x] || npatch >= 700) continue;
            Patch& p = patch[npatch] = {(u8)c, (u8)x, (u8)x, 0};
            int n = 0;
            stack[n++] = (u16)(y * GW + x);
            group[y][x] = (u16)npatch;
            while (n) {
                p.n++;
                int i = stack[--n], cx = i % GW, cy = i / GW;
                if (cx < p.x0) p.x0 = (u8)cx;
                if (cx > p.x1) p.x1 = (u8)cx;
                const int nx[4] = {cx - 1, cx + 1, cx, cx}, ny[4] = {cy, cy, cy - 1, cy + 1};
                for (int k = 0; k < 4; k++) {
                    if (nx[k] < 0 || nx[k] >= GW || ny[k] < 0 || ny[k] >= GH || group[ny[k]][nx[k]] || colorAt(nx[k], ny[k]) != c) continue;
                    group[ny[k]][nx[k]] = (u16)npatch;
                    stack[n++] = (u16)(ny[k] * GW + nx[k]);
                }
            }
            if (p.x1 - p.x0 + 1 > reachOf[c]) reachOf[c] = p.x1 - p.x0 + 1;
            npatch++;
        }
}

// Higher is better: join patches of the same colour into a wider one, stay low, do not bury a colour that is doing well.
s32 Bot::rate(Piece p, int x) const {
    int drop = H, minX = W, maxX = -1;
    for (int c = 0; c < 4; c++) {
        int low = -1;
        for (int r = 0; r < 4; r++) if (p.at(r, c)) low = r;
        if (low < 0) continue;
        int gx = x + c * CELL;
        if (gx < 0 || gx + CELL > W) return -1000000;
        if (gx < minX) minX = gx;
        if (gx + CELL - 1 > maxX) maxX = gx + CELL - 1;
        for (int i = 0; i < CELL; i += 2) {
            int d = top[gx + i] - (low + 1) * CELL;
            if (d < drop) drop = d;
        }
    }
    int x0 = (minX - 5) / S, x1 = (maxX + 5) / S;            // it crumbles a little wider than it is
    if (x0 < 0) x0 = 0;
    if (x1 >= GW) x1 = GW - 1;
    s32 v = 0;
    int peak = H, buried = 0, air = 0;
    auto join = [&](int gx, int gy) {
        if (gx < 0 || gx >= GW || gy < 0 || gy >= GH) return;
        const Patch& q = patch[group[gy][gx]];
        if (!group[gy][gx] || q.color != p.color) return;
        if (q.x0 < x0) x0 = q.x0;
        if (q.x1 > x1) x1 = q.x1;
    };
    for (int c = 0; c < 4; c++)
        for (int r = 0; r < 4; r++) {
            if (!p.at(r, c)) continue;
            int gx = x + c * CELL, gy = drop + r * CELL;
            if (gy < peak) peak = gy;
            for (int i = 1; i < CELL; i += S) {
                join((gx - 4) / S, (gy + i) / S);
                join((gx + CELL + 3) / S, (gy + i) / S);
            }
            if (r < 3 && p.at(r + 1, c)) continue;
            for (int i = 1; i < CELL; i += S) {
                int t = top[gx + i];
                air += t - (gy + CELL);
                if (t >= H) continue;
                int g = group[(t + 1 < H ? t + 1 : H - 1) / S][(gx + i) / S];
                if (!g) continue;
                if (patch[g].color == p.color) join((gx + i) / S, (t + 1 < H ? t + 1 : H - 1) / S);
                else buried += patch[g].x1 - patch[g].x0;
            }
        }
    int wide = x1 - x0 + 1, gain = p.color == shun ? 0 : wide - reachOf[p.color];
    if (wide > edge) v += p.color == shun ? -900 : 900;
    v += wide * 6 + (gain > 0 ? gain * (skill == 2 ? 14 : 9) : 0);
    v -= buried / (skill == 2 ? 2 : 3) + air / 4;
    v += peak * (skill == 2 ? 2 : 1);
    if (peak < RIM + 5 * CELL) v -= (RIM + 5 * CELL - peak) * 8;
    return v;
}

// A square is the same however it is turned, and three others look the same after half a turn: no need to try those, or to turn for them.
static bool twin(Piece p) {
    auto snug = [](u16 m) { while (!(m & 0xF000)) m <<= 4; while (!(m & 0x8888)) m <<= 1; return m; };
    const u16 m = snug(p.mask());
    for (u8 k = 0, own = p.rot; k < own; k++) { p.rot = k; if (snug(p.mask()) == m) return true; }
    return false;
}

// Whether the piece can still get there: sideways at the height it is at now, over the heaps in between. One from HOLD starts at the top.
bool Bot::reaches(const Board& b, Piece p, int x, bool fresh) const {
    int low = 0, c0 = 4, c1 = 0;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (p.at(r, c)) { if (r > low) low = r; if (c < c0) c0 = c; if (c > c1) c1 = c; }
    const int from = fresh ? 3 * CELL : b.px, y = (fresh ? RIM - CELL : b.py) + (low + 1) * CELL;
    const int way = from < x ? x - from : from - x, sinks = (way / 3 + 14) * b.speed() / 256;      // it falls meanwhile
    const int a = (from < x ? from : x) + c0 * CELL, z = (from < x ? x : from) + (c1 + 1) * CELL;
    for (int i = a < 0 ? 0 : a; i < z && i < W; i += 2) if (top[i] < y + sinks - 3 && (i < x + c0 * CELL || i >= x + (c1 + 1) * CELL)) return false;
    return true;
}

// The best few, best first.
void Bot::offer(Idea* list, int& n, int most, const Idea& i) {
    int k = n < most ? n++ : most;
    if (k == most && list[--k].v >= i.v) return;
    for (; k && list[k - 1].v < i.v; k--) list[k] = list[k - 1];
    list[k] = i;
}
void Bot::put(u8 (&to)[GH][GW], const u8 (&from)[GH][GW]) { for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) to[y][x] = from[y][x]; }

// Puts the piece into the small tank and lets it crumble there: down, or down and to the side, until nothing moves.
int Bot::drop(Piece p, int x) {
    for (int c = 0; c < GW; c++) { int y = 0; while (y < GH && !sim[y][c]) y++; high[c] = (u8)y; }
    int col[4], low[4], fall = GH;
    for (int c = 0; c < 4; c++) {
        low[c] = -1;
        for (int r = 0; r < 4; r++) if (p.at(r, c)) low[c] = r;
        col[c] = (x + c * CELL) / S;
        if (low[c] < 0) continue;
        if (x + c * CELL < 0 || col[c] + N > GW) return -1;
        for (int i = 0; i < N; i++) { const int d = high[col[c] + i] - (low[c] + 1) * N; if (d < fall) fall = d; }
    }
    int upper = GH, x0 = GW, x1 = -1;
    for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++) if (p.at(r, c)) {
        if (fall + r * N < 0) return -1;
        if (fall + r * N < upper) upper = fall + r * N;
        if (col[c] < x0) x0 = col[c];
        if (col[c] + N - 1 > x1) x1 = col[c] + N - 1;
        for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) sim[fall + r * N + j][col[c] + i] = p.color;
    }
    u8 awake[GH + 2] = {};                               // rows next to something that has just moved
    for (int y = upper; y <= GH - 1 && y <= upper + 4 * N; y++) awake[y] = 1;
    for (int pass = 0; pass < 40; pass++) {
        bool moved = false;
        for (int y = GH - 2; y >= upper; y--) {
            if (!awake[y]) continue;
            awake[y] = 0;
            const int a = x0, b = x1;
            for (int n = 0; n <= b - a; n++) {
                const int cx = (y + pass) & 1 ? a + n : b - n;
                const u8 c = sim[y][cx];
                if (!c || c == FAST) continue;
                int to = cx;
                if (sim[y + 1][cx]) {
                    bool l = cx > 0 && !sim[y + 1][cx - 1] && !sim[y][cx - 1], q = cx < GW - 1 && !sim[y + 1][cx + 1] && !sim[y][cx + 1];
                    if (!l && !q) continue;
                    to = l && (!q || ((cx * 31 + y * 17 + pass) & 1)) ? cx - 1 : cx + 1;
                }
                sim[y][cx] = 0; sim[y + 1][to] = c;
                moved = true;
                awake[y] = awake[y + 1] = 1;
                if (y) awake[y - 1] = 1;
                if (to <= x0 && x0) x0 = to - 1 < 0 ? 0 : to - 1;
                if (to >= x1) x1 = to + 1 < GW ? to + 1 : GW - 1;
            }
        }
        if (!moved) break;
    }
    return upper;
}

// Takes out of sim whatever joins both walls, and says how much that is. By runs of one colour along the rows, as the board does it.
int Bot::bridges(int* sure) {
    struct Run { u8 y, x0, x1, color; u16 parent, n; u8 lo, hi; };
    static Run run[1400];
    auto root = [](int i) { while (run[i].parent != i) i = run[i].parent = run[run[i].parent].parent; return i; };
    int n = 0, before = 0, end = 0;
    for (int y = 0; y < GH; y++) {
        const u8* g = sim[y];
        const int begin = n;
        for (int x = 0; x < GW;) {
            const u8 c = g[x];
            const int x0 = x++;
            while (x < GW && g[x] == c) x++;
            if (!c || c > 4 || n >= 1400) continue;
            run[n] = {(u8)y, (u8)x0, (u8)(x - 1), c, (u16)n, (u16)(x - x0), (u8)x0, (u8)(x - 1)};
            n++;
        }
        for (int i = begin, p = before; i < n; i++) {
            while (p < end && run[p].x1 < run[i].x0) p++;
            for (int q = p; q < end && run[q].x0 <= run[i].x1; q++) {
                if (run[q].color != run[i].color) continue;
                const int a = root(q), b = root(i);
                if (a == b) continue;
                run[b].parent = (u16)a;
                run[a].n = (u16)(run[a].n + run[b].n);
                if (run[b].lo < run[a].lo) run[a].lo = run[b].lo;
                if (run[b].hi > run[a].hi) run[a].hi = run[b].hi;
            }
        }
        before = begin; end = n;
    }
    int all = 0;
    for (int i = 0; i < n; i++) {
        const Run& a = run[root(i)];
        if (a.lo || a.hi < edge || a.n * S * S < THICK) continue;
        for (int x = run[i].x0; x <= run[i].x1; x++) sim[run[i].y][x] = 0;
        all += (run[i].x1 - run[i].x0 + 1) * S * S;
        if (sure && fooled[a.color]) *sure = 30;
    }
    return all;
}

// A bridge drains, and what lay on it comes down. A bigger one is worth more, up to the size of a full bucket; the next in a row, too.
s32 Bot::drained() {
    s32 v = 0;
    for (int chain = 0; chain < 3; chain++) {
        int sure = 100;
        const int n = bridges(chain ? nullptr : &sure);
        if (!n) break;
        v += (n < GOOD ? n * n / GOOD : n < 2 * GOOD ? n : 2 * GOOD + (n - 2 * GOOD) / 2) * (2 + chain) / 2 * sure / 100;
        for (int x = 0; x < GW; x++) {                                     // straight down is near enough
            int to = GH - 1;
            for (int y = GH - 1; y >= 0; y--) if (const u8 c = sim[y][x]) { if (c == FAST) { to = y - 1; continue; } sim[y][x] = 0; sim[to--][x] = c; }
        }
    }
    return v;
}

// How many spots have to be filled to join both walls in one colour, going over the top of the sand or through what is there of it.
int Bot::gapOf(int color) const {
    static u8 far_[GH][GW];
    static u16 line[2][1200];
    for (auto& r : far_) for (u8& c : r) c = 255;
    int n[2] = {};
    auto reach = [&](int x, int y, int d, int& a, int& b) {               // a: as far as we are, b: one further
        if (x < 0 || x >= GW || y < 0 || y >= GH) return;
        const u8 c = sim[y][x];
        if (c && c != color) return;
        if (!c && y + 3 < high[x]) return;                                 // sand does not stay up there
        const int e = d + !c;
        if (far_[y][x] <= e) return;
        far_[y][x] = (u8)e;
        int& k = c ? a : b;
        if (k < 1200) line[c ? (&a == &n[1]) : (&b == &n[1])][k++] = (u16)(y * GW + x);
    };
    for (int y = 0; y < GH; y++) reach(0, y, 0, n[0], n[1]);
    for (int d = 0; d < 80; d++) {
        const int q = d & 1;
        for (int i = 0; i < n[q]; i++) {                                    // it grows while we go
            const int x = line[q][i] % GW, y = line[q][i] / GW;
            if (far_[y][x] != d) continue;
            if (x >= edge) return d;
            const int nx[4] = {x + 1, x - 1, x, x}, ny[4] = {y, y, y - 1, y + 1};
            for (int k = 0; k < 4; k++) reach(nx[k], ny[k], d, n[q], n[q ^ 1]);
        }
        n[q] = 0;
        if (!n[q ^ 1]) break;
    }
    return 80;
}

// What the small tank is worth as it lies: colours close to joining, not too high, room to come in.
s32 Bot::judge() {
    int sum = 0, peak = GH;
    for (int x = 0; x < GW; x++) { int y = 0; while (y < GH && !sim[y][x]) y++; high[x] = (u8)y; sum += GH - y; if (y < peak) peak = y; }
    int gap[4], n = 0;
    for (int c = 1; c < 5; c++) { const int d = gapOf(c); int k = n++; for (; k && gap[k - 1] > d; k--) gap[k] = gap[k - 1]; gap[k] = d; }
    const int w[4] = {60, 20, 6, 2};
    s32 v = 0;
    for (int k = 0; k < 4; k++) v -= gap[k] * w[k];
    const int mean = sum / GW, tall = GH - peak;
    v -= mean * 10 + tall * 4;
    if (tall > 45) v -= (tall - 45) * 60;
    if (mean > 34) v -= (mean - 34) * 60;
    return v;
}

u8 Bot::think(const Board& b) {
    // so much a tick and no more, or the picture would stutter: what a step costs is known beforehand
    for (int spent = cost(); b.pieceLive && !b.clearT && forPiece == b.pieces * 2 + b.holdUsed && stage <= 0; ) { const int c = cost(); if ((spent += c) > LIMIT) break; step(b); }
    const u8 in = step(b);
    if (skill == 2 && stage < 0 && nidea && !in) {      // on its way there while it still thinks, as anybody would
        const Idea& i = stage == -2 && best > -1000000000 ? Idea{0, (s16)bestX, (u8)bestRot, bestHold} : idea[0];
        if (!i.option) return steer(b, i.rot, i.x);
    }
    return in;
}
int Bot::cost() const { return stage == 0 ? 1 : stage > 0 ? 0 : !part ? 5 : stage == -1 ? 2 : part == 1 ? 6 : 7; }
// One button towards it, or none.
u8 Bot::steer(const Board& b, int rot, int x) {
    u8 in = 0;
    if (b.piece.rot != rot) {
        if (last & (IN_CW | IN_CCW)) { last = 0; return 0; }
        in = ((rot - b.piece.rot) & 3) == 3 ? IN_CCW : IN_CW;
    } else if (b.px < x - 3 || b.px > x + 3) {
        in = b.px < x ? IN_RIGHT : IN_LEFT;
        const int gap = b.px < x ? x - b.px : b.px - x;
        if (gap < 24 && last == in) in = 0;             // tap the last bit
    }
    last = in;
    return in;
}
u8 Bot::step(const Board& b) {
    if (!b.pieceLive || b.clearT) { last = 0; return 0; }
    if (forPiece != b.pieces * 2 + b.holdUsed) {
        if (skill == 2 && !b.holdUsed && calm < 12) { calm++; return 0; }      // lets the sand come to rest before it judges
        calm = 0;
        forPiece = b.pieces * 2 + b.holdUsed;
        copy(b);
        look(now);
        for (bool& q : fooled) q = false;             // seen from this far off a colour can seem to join both walls when it does not
        for (int k = 1; k < npatch; k++) if (patch[k].x0 == 0 && patch[k].x1 >= edge) fooled[patch[k].color] = true;
        tryRot = option = 0;
        tryX = -2 * CELL;
        best = -2000000000;
        bestHold = false;
        stage = nidea = at = part = 0;
        wait = skill == 0 ? 40 : skill == 1 ? 16 : 2;
        return 0;
    }
    if (stage == 0) {                                   // a few places a tick, so thinking is never a bump
        for (int k = 0; k < 8; k++) {
            Piece p = meant(b, option);
            p.rot = (u8)tryRot;
            if (twin(p)) tryX = W + 1;
            s32 v = rate(p, tryX) - option * 25;
            v += rng.below(skill == 0 ? 320 : skill == 1 ? 60 : 6);
            if (skill && v > -500000 && !reaches(b, p, tryX, option)) v -= 3000;
            if (v > -500000) { if (skill) offer(idea, nidea, skill == 2 ? IDEAS : 6, {v, (s16)tryX, (u8)tryRot, (u8)option}); else if (v > best) { best = v; bestRot = tryRot; bestX = tryX; } }
            tryX += 6;
            if (tryX <= W) continue;
            tryX = -2 * CELL;
            if (++tryRot < 4) continue;
            tryRot = 0;
            if (++option == 2 || b.holdUsed || skill == 0) { stage = skill ? -1 : 1; break; }
        }
        return 0;
    }
    if (stage < 0) {                                    // then the best of them in earnest, one step a tick
        if (at >= nidea) {
            if (stage == -2 || skill < 2 || nidea < 2) { stage = 1; return 0; }
            Idea sorted[DEEP];
            int n = 0;
            for (int k = 0; k < nidea; k++) offer(sorted, n, DEEP, idea[k]);
            for (int k = 0; k < n; k++) idea[k] = sorted[k];
            nidea = n; at = part = 0; stage = -2; best = -2000000000;
            return 0;
        }
        Idea& i = idea[at];
        if (!part) {
            Piece p = meant(b, i.option);
            p.rot = i.rot;
            put(sim, now);
            if (drop(p, i.x) < 0) { i.v = -1000000000; at++; return 0; }
            sofar = drained() - i.option * 20;
            part = 1;
            return 0;
        }
        if (stage == -1) {
            i.v = sofar + judge() + rng.below(skill == 2 ? 4 : 260);
            if (i.v > best) { best = i.v; bestRot = i.rot; bestX = i.x; bestHold = i.option; }
            part = 0; at++;
            return 0;
        }
        Piece p = i.option && !b.held.color ? b.next[1] : b.next[0];           // and after that?
        if (part == 1) {
            put(mid, sim);
            look(mid);
            for (int x = 0; x < W; x++) { int y = 0; while (y < GH && !mid[y][x / S]) y++; top[x] = (s16)(y * S); }
            nthen = 0;
            for (p.rot = 0; p.rot < 4; p.rot++) if (!twin(p)) for (int x = -2 * CELL; x <= W; x += CELL) if (const s32 v = rate(p, x); v > -500000) offer(then, nthen, NEXT, {v, (s16)x, p.rot, 0});
            i.v = -1000000000;
            part = 2;
            return 0;
        }
        if (const int k = part - 2; k < nthen) {
            p.rot = then[k].rot;
            put(sim, mid);
            if (drop(p, then[k].x) >= 0) { const s32 v = sofar + drained() * 80 / 100 + judge(); if (v > i.v) i.v = v; }
            part++;
            return 0;
        }
        if (i.v > best) { best = i.v; bestRot = i.rot; bestX = i.x; bestHold = i.option; }
        part = 0; at++;
        return 0;
    }
    if (wait > 0) { wait--; return 0; }
    if (bestHold) { bestHold = false; return IN_HOLD; }
    if (++stage > 90) { bestRot = b.piece.rot; bestX = b.px; }                    // wedged: play it as it lies
    const bool there = b.piece.rot == bestRot && b.px >= bestX - 3 && b.px <= bestX + 3;
    if (there) return last = skill == 2 ? IN_SLAM : IN_DOWN;
    if (skill < 2 && b.piece.rot != bestRot && last & (IN_CW | IN_CCW)) { last = 0; wait = 5; return 0; }
    return steer(b, bestRot, bestX);
}

}  // namespace sand
