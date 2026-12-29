// Makes sand puzzles and says how hard they are. Runs on a PC; tools/puzzles.py starts it many times over and puts the result together.
//   puzzles make SEED SECONDS          looks for good ones and prints them: fun, hardness, code
//   puzzles rate SEED < codes          lets many players of ten strengths have a go at each: how many of each strength got it
//   puzzles sure < codes               tries everything: is there no way with fewer pieces, and how many ways are there
//   puzzles draw CODE FILE             the tank before every piece and at the end, as raw bytes
//
// How it works. A puzzle is a small tree: every place a piece can go is a branch, and what the sand then does is worked out by the game's own
// rules. The tree is only grown where somebody looks. Players of ten strengths look: a weak one sees one piece ahead and misjudges a lot, a strong
// one sees three ahead and hardly errs. What they get done says how hard it is, and a good puzzle is one the strong ones get and the weak ones
// do not, with a first move that looks right and is wrong. An archive keeps the most fun one for every kind and hardness, and grows by changing those.
#include "../core/puzzle.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <vector>
using namespace sand;
using std::vector;

static u32 rs = 1;
static u32 rnd() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static int below(int n) { return (int)(((uint64_t)rnd() * (u32)n) >> 32); }
static double unit() { return (rnd() >> 8) / 16777216.0; }
static double gauss() { return std::sqrt(-2 * std::log(unit() + 1e-9)) * std::cos(6.2831853 * unit()); }
static long sims = 0;

// A board without its list of cells to clear, which is empty while the sand is still.
struct Snap {
    vector<u8> d;
    static size_t from(const Board& b) { return (const u8*)b.order - (const u8*)&b; }
    void keep(const Board& b) { const size_t a = from(b), z = a + sizeof b.order; d.resize(sizeof b - sizeof b.order); std::memcpy(d.data(), &b, a); std::memcpy(d.data() + a, (const u8*)&b + z, sizeof b - z); }
    void give(Board& b) const { const size_t a = from(b), z = a + sizeof b.order; std::memcpy((void*)&b, d.data(), a); std::memcpy((u8*)&b + z, d.data() + a, sizeof b - z); }
};

// How far a colour is from reaching from wall to wall, in thirds of a block: the cheapest way across, where its own sand is free,
// air costs one and other sand four, for that has to go first.
static int across(const Board& b, int c) {
    constexpr int Q = 4, X = W / Q, Y = H / Q, FAR = 1 << 20;
    static int d[X * Y]; static vector<int> at[5];
    std::fill(d, d + X * Y, FAR);
    auto cost = [&](int i) { const u8 k = b.cell(i % X * Q + 2, i / X * Q + 2) & COLOR; return k == c ? 0 : k ? 4 : 1; };
    int open = 0;
    auto push = [&](int i, int v) { if (v < d[i]) d[i] = v, at[v % 5].push_back(i), open++; };
    for (auto& a : at) a.clear();
    for (int y = RIM / Q; y < Y; y++) push(y * X, cost(y * X));
    for (int v = 0; open; v++) {
        auto& a = at[v % 5];
        for (size_t k = 0; k < a.size(); k++) {
            const int i = a[k]; open--;
            if (d[i] != v) continue;
            if (i % X == X - 1) return v;
            const int near[4] = {i + 1, i % X ? i - 1 : i, i >= X ? i - X : i, i < X * Y - X ? i + X : i};
            for (int j : near) push(j, v + cost(j));
        }
        a.clear();
    }
    return FAR;
}

struct Node {
    int up = -1, ply = 0; Puzzle::Move by;
    s16 cnt[5] = {}, gap[5] = {}; s16 chain = 0, clears = 0, went = 0;
    bool met = false, wins = false, open = false;
    vector<int> kids;
    std::unique_ptr<Snap> snap;
};

struct Tree {
    const Puzzle& z; vector<Node> all; Board b; int most = 0;
    explicit Tree(const Puzzle& p) : z(p) {}
    bool begin() {
        if (!z.lay(b)) return false;
        all.emplace_back(); look(all[0], 0); all[0].snap = std::make_unique<Snap>(); all[0].snap->keep(b);
        return !all[0].met;
    }
    void look(Node& n, int clears0) {
        int k[8] = {}; for (int i = 0; i < NCELLS; i++) k[b.cells()[i] & COLOR]++;
        for (int c = 1; c <= 4; c++) n.cnt[c] = (s16)k[c], n.gap[c] = (s16)(k[c] ? across(b, c) : 99);
        n.chain = (s16)b.chain; n.clears = (s16)(b.clears - clears0); n.met = z.met(b);
    }
    // Everywhere this piece can go, each way round once.
    const vector<int>& grow(int i) {
        if (all[i].open) return all[i].kids;
        all[i].open = true;
        const int ply = all[i].ply;
        if (ply >= z.n || all[i].met) return all[i].kids;
        if (!all[i].snap) { all[all[i].up].snap->give(b); z.drop(b, ply - 1, all[i].by); sims++; all[i].snap = std::make_unique<Snap>(); all[i].snap->keep(b); }
        const Snap& s = *all[i].snap;
        s.give(b); const int clears0 = b.clears, grains0 = b.grains;
        using u64_t = unsigned long long; vector<u64_t> seen;
        for (int rot = 0; rot < 4; rot++) for (int x = -3; x < 10; x++) {
            Piece p; p.shape = z.shape[ply]; p.color = z.color[ply]; p.rot = (u8)rot;
            if (!Puzzle::fits(b, p, x)) continue;
            int top = 4; for (int r = 3; r >= 0; r--) for (int c = 0; c < 4; c++) if (p.at(r, c)) top = r;
            u64_t m = 0; for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (p.at(r, c)) m |= 1ull << ((r - top) * 10 + x + c);
            if (std::find(seen.begin(), seen.end(), m) != seen.end()) continue;
            seen.push_back(m);
            s.give(b); sims++;
            if (!z.drop(b, ply, {(s8)x, (u8)rot})) continue;
            Node n; n.up = i; n.ply = ply + 1; n.by = {(s8)x, (u8)rot}; look(n, clears0); n.went = (s16)std::min(32000, b.grains - grains0);
            const int me = (int)all.size();
            if (n.met) for (int u = i; u >= 0; u = all[u].up) all[u].wins = true;
            n.wins = n.met;
            all.push_back(std::move(n)); all[i].kids.push_back(me);
        }
        return all[i].kids;
    }
    // How good it looks to somebody who knows the game but does not work it out.
    double looks(const Node& n) const {
        if (n.met) return 60;
        int have[5] = {}; for (int i = n.ply; i < z.n; i++) have[z.color[i]]++;
        auto one = [&](int c) { return n.cnt[c] <= Puzzle::CRUMBS ? 0. : -3 - std::min<int>(n.gap[c], 60) - 8. * std::max(0, (n.gap[c] + 10) / 11 - have[c]) - n.cnt[c] / 700.; };
        if (z.goal == Puzzle::COLOR) return one(z.what);
        if (z.goal == Puzzle::EMPTY) return one(1) + one(2) + one(3) + one(4);
        double v = 14 * n.chain;
        for (int i = n.ply, k = 0; i < z.n && k < 2; i++, k++) v -= std::min<int>(n.gap[z.color[i]], 40) * (k ? .4 : .8);
        return v;
    }
};

struct Strength { double err; int far, wide; double greed; };
static const Strength kWho[10] = {{16, 1, 1, 9}, {12, 1, 1, 8}, {9, 1, 1, 7}, {7, 1, 1, 6}, {6, 2, 3, 5}, {5, 2, 4, 4}, {4, 2, 5, 3}, {3, 3, 4, 2}, {2, 3, 5, 1}, {1, 3, 8, 0}};
static double worth(Tree& t, int i, const Strength& s, int far) {
    if (t.all[i].met) return 60;
    if (t.all[i].ply == t.z.n) return -60;
    if (!far) return t.looks(t.all[i]) + s.greed * std::min<int>(2, t.all[i].clears) + gauss() * s.err;
    const vector<int> kids = t.grow(i);
    vector<std::pair<double, int>> v;
    for (int k : kids) v.push_back({t.looks(t.all[k]) + s.greed * std::min<int>(2, t.all[k].clears) + gauss() * s.err, k});
    if (v.empty()) return -60;
    if (far == 1) { double best = -1e9; for (auto& p : v) best = std::max(best, t.all[p.second].met ? 60 : t.all[p.second].ply == t.z.n ? -60 : p.first); return best; }
    const int m = std::min<int>(s.wide, (int)v.size());
    std::partial_sort(v.begin(), v.begin() + m, v.end(), [](auto& a, auto& b) { return a.first > b.first; });
    double best = -1e9;
    for (int q = 0; q < m; q++) best = std::max(best, worth(t, v[q].second, s, far - 1));
    return best;
}
static int choose(Tree& t, int i, const Strength& s) {
    const vector<int> kids = t.grow(i);
    vector<std::pair<double, int>> v;
    for (int k : kids) v.push_back({t.looks(t.all[k]) + s.greed * std::min<int>(2, t.all[k].clears) + gauss() * s.err, k});
    if (v.empty()) return -1;
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first > b.first; });
    if (s.far == 1) return v[0].second;
    const int m = std::min<int>(s.wide + 1, (int)v.size());
    double best = -1e9; int at = v[0].second;
    for (int q = 0; q < m; q++) { const double w = worth(t, v[q].second, s, s.far - 1); if (w > best) best = w, at = v[q].second; }
    return at;
}
static int play(Tree& t, const Strength& s, int* first = nullptr) {      // where it ends, or -1
    int i = 0;
    for (;;) {
        const int k = choose(t, i, s);
        if (k < 0) return -1;
        if (first && !i) *first = k;
        i = k;
        if (t.all[i].met) return i;
        if (t.all[i].ply == t.z.n) return -1;
    }
}

struct Judged { double fun = -1, hard = 0; double got[10] = {}; double trap = 0, quiet = 0, pay = 0, firm = 0; };

static double level(const double* got) {                                  // the hardness at which players of these strengths would do as they did
    double sum = 0; for (int s = 0; s < 10; s++) sum += std::clamp(got[s], .02, .98);
    double a = -8, z = 8;
    for (int k = 0; k < 40; k++) { const double m = (a + z) / 2; double e = 0; for (int s = 0; s < 10; s++) e += 1 / (1 + std::exp(m - (s - 4.5) * .7)); (e > sum ? a : z) = m; }
    return (a + z) / 2;
}
// Whether it still works when every piece lands a little to the side.
static double firm(const Puzzle& z, int tries) {
    static Board b; int ok = 0;
    for (int k = 0; k < tries; k++) {
        z.lay(b); bool good = true;
        for (int i = 0; i < z.n && good; i++) good = z.drop(b, i, z.best[i], below(5) - 2, below(6)), sims++;
        ok += good && z.met(b);
    }
    return ok / (double)tries;
}
static double least = -99;                                                 // nothing easier than this
static int wish = -1, patience = 7000;                                     // only this goal; and so many drops before it gives a puzzle up
static Judged judge(Puzzle& z, int runs) {
    Judged j;
    Tree t(z);
    if (!t.begin()) return j;
    // Is there a way at all? A wide look first, by the strongest.
    vector<int> now{0}, next; int found = -1;
    for (int ply = 0; ply < z.n && found < 0; ply++) {
        next.clear();
        for (int i : now) for (int k : vector<int>(t.grow(i))) { if (t.all[k].met) { found = k; break; } next.push_back(k); }
        std::sort(next.begin(), next.end(), [&](int a, int b) { return t.looks(t.all[a]) > t.looks(t.all[b]); });
        // the best looking ones, and a few that do not look it
        const int m = std::min<int>(z.n > 3 ? 14 : 20, (int)next.size());
        for (int q = m; q < m + 6 && q < (int)next.size(); q++) std::swap(next[q], next[q + below((int)next.size() - q)]);
        next.resize(std::min<size_t>(next.size(), m + 6)); now = next;
    }
    if (found < 0) {
        // Not that, then. What did come about? Of all that could be asked for it asks for what takes the most pieces, and of those for the rarest.
        int bestPly = 1, few = 1 << 30; Puzzle::Goal g = Puzzle::COLOR; int what = 0;
        const Node& a = t.all[0];
        for (int k = 0; k < 9; k++) {
            if (wish >= 0 && wish != (k < 4 ? Puzzle::COLOR : k == 4 ? Puzzle::EMPTY : Puzzle::CHAIN)) continue;
                                         // a colour gone, all gone, a chain of 2 to 5
            int ply = 99, many = 0, one = -1;
            for (int i = 1; i < (int)t.all.size(); i++) {
                const Node& n = t.all[i];
                bool yes = k < 4 ? a.cnt[k + 1] > Puzzle::CRUMBS && n.cnt[k + 1] <= Puzzle::CRUMBS : k == 4 ? n.cnt[1] + n.cnt[2] + n.cnt[3] + n.cnt[4] <= Puzzle::CRUMBS : n.chain >= k - 3;
                if (!yes || n.ply > ply) continue;
                if (n.ply < ply) ply = n.ply, many = 0, one = i;
                many++;
            }
            if (one < 0 || ply < bestPly || (ply == bestPly && many >= few)) continue;
            bestPly = ply; few = many; found = one; g = k < 4 ? Puzzle::COLOR : k == 4 ? Puzzle::EMPTY : Puzzle::CHAIN; what = k < 4 ? k + 1 : k == 4 ? 0 : k - 3;
        }
        if (found < 0) return j;
        z.goal = g; z.what = (u8)what;
    }
    z.n = (u8)t.all[found].ply;                                            // a piece that is not needed is not in it
    for (int u = found; u > 0; u = t.all[u].up) z.best[t.all[u].ply - 1] = t.all[u].by;
    if (z.n < 1) return j;
    j.firm = firm(z, 8);
    if (j.firm < .6) return j;
    Tree q(z); if (!q.begin()) return j;
    int wrong = 0, tried = 0; vector<int> firsts;
    const long from = sims;
    for (int s = 0; s < 10; s++) for (int r = 0; r < runs; r++) {
        if (sims - from > patience) return j;                                  // too many ways to look into: another one is quicker
        int f = 0; const int e = play(q, kWho[s], &f); j.got[s] += (e >= 0 ? 1. : 0.) / runs;
        if (e >= 0 && q.all[e].ply < z.n) { z.n = (u8)q.all[e].ply; for (int u = e; u > 0; u = q.all[u].up) z.best[q.all[u].ply - 1] = q.all[u].by; return judge(z, runs); }
        if (s >= 2 && s < 7 && z.n > 1) firsts.push_back(f);
    }
    for (int f : firsts) tried++, wrong += !q.all[f].wins;
    j.trap = tried ? wrong / (double)tried : 0;
    int i = found, last = t.all[found].went, burst = t.all[found].clears; double quiet = 0;
    for (int u = t.all[found].up; u > 0; u = t.all[u].up) quiet += !t.all[u].clears;
    (void)i;
    j.quiet = z.n > 1 ? quiet / (z.n - 1) : 0;
    j.pay = std::min(1., last / 3500.) + .35 * std::min(2, burst - 1);
    j.hard = level(j.got);
    const double strong = (j.got[7] + j.got[8] + j.got[9]) / 3, weak = (j.got[0] + j.got[1] + j.got[2]) / 3;
    if (strong < .34) return j;                                            // luck, or nobody sees it
    int colors = 0; for (int c = 1; c <= 4; c++) colors += q.all[0].cnt[c] > 0;
    j.fun = 1.3 * (strong - weak) + .7 * j.trap * strong + .5 * j.quiet + .6 * j.pay + .5 * j.firm + (colors > 1 ? .2 : 0);
    return j;
}

static void fall(Puzzle& z) { for (int c = 0; c < 10; c++) { int w = 5; for (int r = 5; r >= 0; r--) if (const u8 v = z.cell[r][c]) z.cell[r][c] = 0, z.cell[w--][c] = v; } }
static Puzzle fresh() {
    Puzzle z; int colors[4] = {1, 2, 3, 4};
    for (int i = 3; i; i--) std::swap(colors[i], colors[below(i + 1)]);
    const int many = 2 + below(3), k = 3 + below(4); int sx[8], sy[8], sc[8];
    for (int i = 0; i < k; i++) sx[i] = below(10), sy[i] = below(6), sc[i] = colors[i < many ? i : below(many)];
    int h = 1 + below(4);
    for (int c = 0; c < 10; c++) {
        for (int r = 5; r > 5 - h; r--) { int best = 999; for (int i = 0; i < k; i++) { const int d = std::abs(c - sx[i]) + 2 * std::abs(r - sy[i]); if (d < best) best = d, z.cell[r][c] = (u8)sc[i]; } }
        h = std::clamp(h + below(3) - 1, 0, 5);
    }
    z.n = (u8)(1 + below(4));
    for (int i = 0; i < z.n; i++) z.shape[i] = (u8)below(7), z.color[i] = (u8)colors[below(many)];
    const int g = below(3); z.goal = (Puzzle::Goal)g; if (wish >= 0) z.goal = (Puzzle::Goal)wish; if (wish >= 0) z.n = (u8)(2 + below(4)); z.what = (u8)(z.goal == Puzzle::COLOR ? colors[below(many)] : z.goal == Puzzle::CHAIN ? 2 + below(3) : 0);
    return z;
}
static void change(Puzzle& z) {
    for (int k = 1 + below(3); k; k--) switch (below(9)) {
        case 0: { const int c = below(10), r = below(6), v = 1 + below(4); for (int i = 0; i < 3; i++) for (int j = 0; j < 2; j++) if (c + i < 10 && r + j < 6 && z.cell[r + j][c + i]) z.cell[r + j][c + i] = (u8)v; break; }
        case 1: { const int c = below(10); for (int r = 0; r < 6; r++) if (z.cell[r][c]) { z.cell[r][c] = 0; break; } break; }
        case 2: { const int c = below(10); int r = 5; while (r > 0 && z.cell[r][c]) r--; z.cell[r][c] = (u8)(r < 5 && below(2) ? z.cell[r + 1][c] : 1 + below(4)); break; }
        case 3: { const int a = below(10), b = below(10); for (int r = 0; r < 6; r++) std::swap(z.cell[r][a], z.cell[r][b]); break; }
        case 4: z.shape[below(z.n)] = (u8)below(7); break;
        case 5: z.color[below(z.n)] = (u8)(1 + below(4)); break;
        case 6: { const int a = below(z.n), b = below(z.n); std::swap(z.shape[a], z.shape[b]); std::swap(z.color[a], z.color[b]); break; }
        case 7: case 8: if (z.n < Puzzle::MOST) { const int a = below(z.n + 1); for (int i = z.n; i > a; i--) z.shape[i] = z.shape[i - 1], z.color[i] = z.color[i - 1]; z.shape[a] = (u8)below(7); z.color[a] = (u8)(1 + below(4)); z.n++; if (z.goal == Puzzle::CHAIN && z.what < 5) z.what++; } break;
    }
    fall(z);
}

static int make(int seed, double secs) {
    if (seed >= 200) wish = seed % 2 ? Puzzle::CHAIN : Puzzle::EMPTY, patience = 14000;
    if (seed >= 300) wish = seed % 3, least = -2.2, patience = 10000;
    rs = (u32)seed * 2654435761u | 1; for (int i = 0; i < 9; i++) rnd();
    const auto t0 = std::chrono::steady_clock::now();
    auto went = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
    struct Kept { Puzzle z; Judged j; }; std::map<int, Kept> shelf;
    int tried = 0, good = 0;
    while (went() < secs) {
        Puzzle z;
        if (shelf.size() < 6 || below(4) == 0) z = fresh();
        else { auto it = shelf.begin(); std::advance(it, below((int)shelf.size())); z = it->second.z; change(z); }
        tried++;
        const Judged j = judge(z, 6);
        if (j.fun < 0 || j.hard < least) continue;
        good++;
        const int bin = z.goal * 100 + z.n * 10 + std::clamp((int)std::floor((j.hard + 4) / 8 * 8), 0, 7);      // a shelf for every kind, length and hardness
        auto it = shelf.find(bin);
        if (it == shelf.end() || j.fun > it->second.j.fun) shelf[bin] = {z, j};
    }
    for (auto& [bin, k] : shelf) { char s[128]; k.z.write(s); std::printf("%.3f %.2f %s trap %.2f quiet %.2f pay %.2f firm %.2f\n", k.j.fun, k.j.hard, s, k.j.trap, k.j.quiet, k.j.pay, k.j.firm); }
    std::fprintf(stderr, "seed %d: %d tried, %d good, %d kept, %ld drops, %.2f ms each\n", seed, tried, good, (int)shelf.size(), sims, went() * 1000 / sims);
    return 0;
}
int main(int argc, char** argv) {
    const std::string op = argc > 1 ? argv[1] : "";
    if (op == "make") return make(std::atoi(argv[2]), std::atof(argv[3]));
    char s[256];
    if (op == "rate") {
        rs = (u32)std::atoi(argv[2]) * 2654435761u | 1; for (int i = 0; i < 9; i++) rnd();
        const int runs = argc > 3 ? std::atoi(argv[3]) : 40;
        while (std::scanf("%255s", s) == 1) {
            Puzzle z; if (!z.read(s)) { std::printf("%s bad\n", s); continue; }
            Tree t(z); if (!t.begin()) { std::printf("%s bad\n", s); continue; }
            std::printf("%s %d", s, runs);
            for (auto& w : kWho) { int k = 0; for (int r = 0; r < runs; r++) k += play(t, w) >= 0; std::printf(" %d", k); }
            std::printf("\n"); std::fflush(stdout);
        }
        return 0;
    }
    if (op == "sure") {
        while (std::scanf("%255s", s) == 1) {
            Puzzle z; if (!z.read(s)) continue;
            Tree t(z); if (!t.begin()) continue;
            int early = 0, ends = 0, ways = 0;
            for (size_t i = 0; i < t.all.size(); i++) { if (t.all[i].met) { (t.all[i].ply < z.n ? early : ways)++; continue; } if (t.all[i].ply == z.n) ends++; else if (t.all[i].ply < std::min<int>(z.n, 3)) { t.grow((int)i); if (t.all[i].ply == 2) t.all[i].snap.reset(); } }
            int first = 0; for (int k : t.all[0].kids) first += t.all[k].wins;
            std::printf("%s early %d ways %d of %d first %d of %d firm %.2f\n", s, early, ways, ways + ends, first, (int)t.all[0].kids.size(), firm(z, 60)); std::fflush(stdout);
        }
        return 0;
    }
    if (op == "draw") {
        Puzzle z; if (!z.read(argv[2])) return 1;
        FILE* f = std::fopen(argv[3], "wb"); static Board b; z.lay(b); std::fwrite(b.cells(), 1, NCELLS, f);
        for (int i = 0; i < z.n; i++) { z.drop(b, i, z.best[i]); std::fwrite(b.cells(), 1, NCELLS, f); }
        std::fclose(f); return z.met(b) ? 0 : 2;
    }
    return 1;
}
