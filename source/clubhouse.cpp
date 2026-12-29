#include "clubhouse.h"
#include "clubart.h"
#include "icons.h"
#include "basins.h"
#include "shelf.h"
#include "kiosk.h"
#include "boss.h"
#include "lanes.h"
#include "save.h"
#include "audio.h"
#include "selftest.h"
#include "tank.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

gfx::Picture clubArt;
namespace {
constexpr u32 GOLD = 0xFF1FC6FF, THREAD = 0xFFD8C496;
void art(const Rect& r, float x, float y, float alpha = 1) { gfx::patch(clubArt, r.x, r.y, r.w, r.h, x, y, alpha); }
float fit(int font, const char* s, float most, float k = 1) { return std::min(k, most / gfx::width(font, s)); }
u32 blend(u32 a, u32 b, float t) { u32 o = 0; for (int q = 0; q < 32; q += 8) o |= (u32)((a >> q & 255) * (1 - t) + (b >> q & 255) * t) << q; return o; }
// Light on the dark tiles and on red and blue sand, dark on yellow and green.
void word(int font, const char* s, float x, float y, float dark, float anchor, float k) {
    if (dark < .98f) gfx::text(font, s, x + 1, y + 1, (u32)(0xB0 * (1 - dark)) << 24 | (gfx::INK & 0xFFFFFF), anchor, k);
    if (dark > .02f) gfx::text(font, s, x + 1, y + 1, (u32)(0x90 * dark) << 24 | 0xFFFFFF, anchor, k);
    gfx::text(font, s, x, y, blend(gfx::WHITE, gfx::INK, dark), anchor, k);
}
void tag(const char* s, float right, float y) {                               // enamel, as on the lanes
    const float w = gfx::width(FONT_TEXT, s, .85f) + 10, x = std::round(right - w);
    gfx::rect(x + 1, y + 2, w, 15, 0x50281400); gfx::rect(x, y, w, 15, 0xFFF0FAFA); gfx::rect(x, y + 13, w, 2, 0xFFC8D4D2);
    gfx::text(FONT_TEXT, s, x + w / 2, y + 1.5f, gfx::INK, .5f, .85f);
}
void commas(char* o, size_t n, int v) { if (v < 1000) std::snprintf(o, n, "%d", v); else if (v < 1000000) std::snprintf(o, n, "%d,%03d", v / 1000, v % 1000); else std::snprintf(o, n, "%d,%03d,%03d", v / 1000000, v / 1000 % 1000, v % 1000); }
float share(int p) { const int g = save.club.goal(p); return std::min(1.f, save.club.done[p] / (float)g); }
}
u32 theDay() { return (u32)test::value("day", (int)(osGetTime() / 86400000)); }

void Corners::draw(int t) const {
    const float o = std::round(1 + 1.2f * std::sin(t * .1f)), X = std::round(x), Y = std::round(y), W = std::round(w), H = std::round(h);
    for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) {
        const float cx = a ? X + W + o : X - o, cy = b ? Y + H + o : Y - o;
        for (int p = 0; p < 2; p++) { const float g = p ? 0 : 1; const u32 c = p ? GOLD : gfx::INK; gfx::rect((a ? cx - 13 : cx) - g, (b ? cy - 3 : cy) - g, 13 + 2 * g, 3 + 2 * g, c); gfx::rect((a ? cx - 3 : cx) - g, (b ? cy - 13 : cy) - g, 3 + 2 * g, 13 + 2 * g, c); }
    }
}

// ---- the rack
namespace {
constexpr const char* NAME[Rack::N] = {"ENDLESS", "3 MIN", "REPAIRS", "PUZZLES", "VERSUS", "TODAY", "BADGES", "KIOSK", "OPTIONS"};
constexpr u8 SAND[Rack::N] = {3, 2, 1, 2, 4, 4, 2, 3, 1};
constexpr u8 WAYS[Rack::N][4] = {{5, 2, 1, 1}, {8, 4, 0, 0}, {0, 5, 4, 3}, {0, 6, 2, 4}, {1, 8, 3, 2}, {2, 0, 8, 6}, {3, 0, 5, 7}, {3, 1, 6, 8}, {4, 1, 7, 5}};      // up, down, left, right
}
bool Rack::init() {
    if (!gfx::load(clubArt, "romfs:/club.t3x") || !vats.init("romfs:/rack.t3x", clubart::RACK, N, TODAY) || !icons::init()) return false;
    C3D_TexSetFilter(&clubArt.tex, GPU_NEAREST, GPU_NEAREST);
    for (int i = 0; i < N; i++) vats.color(i, SAND[i]);
    return true;
}
void Rack::gauges() {
    const float day = (share(0) + share(1) + share(2)) / 3, level[N] = {.13f, .13f, .12f + .7f * __builtin_popcount(save.fixed & ((1 << sand::BOSSES) - 1)) / (float)sand::BOSSES, .12f + .7f * solved::count() / (float)sand::SHELF, .13f, .12f + .7f * day, .12f + .7f * save.club.count() / (float)club::BADGES, .13f, .13f};
    for (int i = 0; i < N; i++) vats.want(i, level[i]);
}
void Rack::open() {
    going = 0;
    gauges();
    for (int i = 0; i < N; i++) vats.fill(i);
    const Rect& r = clubart::RACK[pick];
    frame = {(float)r.x, (float)r.y, (float)r.w, (float)r.h};
}
int Rack::update(u32 down) {
    t++;
    gauges();
    vats.want(pick, going ? 0 : .88f);                  // the chosen one is filled; when it is confirmed all of it goes down, and you after it
    vats.step(pick);
    const Rect& r = clubart::RACK[pick];
    frame.go(r.x, r.y, r.w, r.h);
    for (int i = 0; i < N; i++) dark[i] += (((SAND[i] == 2 || SAND[i] == 4) && vats.full(i) > .5f ? 1.f : 0.f) - dark[i]) * .25f;
    for (int i = 0; i < icons::N; i++) awake[i] += ((pick == TODAY + i ? 1.f : 0.f) - awake[i]) * .09f;
    if (going) return --going == 0 ? pick : NONE;
    const int was = pick;
    if (down & KEY_UP) pick = WAYS[pick][0]; else if (down & KEY_DOWN) pick = WAYS[pick][1]; else if (down & KEY_LEFT) pick = WAYS[pick][2]; else if (down & KEY_RIGHT) pick = WAYS[pick][3];
    bool yes = down & (KEY_A | KEY_START);
    if (touchPosition p; down & KEY_TOUCH && test::touch(p)) for (int i = 0; i < N; i++) { const Rect& q = clubart::RACK[i]; if (p.px >= q.x - 3 && p.px < q.x + q.w + 3 && p.py >= q.y - 3 && p.py < q.y + q.h + 3) { yes = i == pick; pick = i; } }
    if (pick != was) snd::play(SFX_STEP, 1, 1.3f - .05f * pick);
    if (yes) { going = 16; snd::play(SFX_YES); }
    if (down & KEY_B) { snd::play(SFX_BACK); return BACK; }
    return NONE;
}
void Rack::draw() const {
    vats.draw();
    for (int i = 0; i < N; i++) {
        const Rect& r = clubart::RACK[i];
        if (i < TODAY) {
            const float k = fit(FONT_BIG, NAME[i], r.w - (r.w < 104 ? 22 : 40), i ? .74f : .92f);
            word(FONT_BIG, NAME[i], r.x + (r.w < 104 ? 11 : 14), r.y + (r.h - 4) / 2 - 20 * k, dark[i], 0, k);
        }
    }
    float at[icons::N][2];
    for (int i = 0; i < icons::N; i++) { const Rect& r = clubart::RACK[TODAY + i]; at[i][0] = r.x + r.w / 2 - (TODAY + i == BADGES && !save.club.anyFresh() ? 12 : 0); at[i][1] = r.y + 28; }      // beside the badge stands how many there are
    gfx::clear();                                                                  // whatever was drawn before is behind them: on the way in that is the whole title screen
    icons::draw(at, awake, t, save.club.paid);
    vats.front();
    char s[12];
    if (const int n = __builtin_popcount(save.fixed & ((1 << sand::BOSSES) - 1)) + test::value("mended", 0)) {
        const Rect& r = clubart::RACK[REPAIRS];
        std::snprintf(s, sizeof s, "%d/%d", n, sand::BOSSES);
        tag(s, r.x + 42, r.y - 3);                                                 // left of the hatch; the button is on the right
    }
    if (const int n = solved::count()) { std::snprintf(s, sizeof s, "%d/%d", n, sand::SHELF); tag(s, clubart::RACK[PUZZLES].x + 48, clubart::RACK[PUZZLES].y - 3); }
    const Rect& b = clubart::RACK[BADGES];
    std::snprintf(s, sizeof s, "%d", save.club.count());
    if (save.club.anyFresh()) tag("NEW", b.x + 34, b.y - 3); else tag(s, b.x + b.w - 7, b.y + 19);      // NEW hangs where the repairs have theirs: beside the badge there is no room for it
    for (int i = TODAY; i < N; i++) {                                              // the names on their plates
        const Rect& r = clubart::RACK[i];
        gfx::text(FONT_TEXT, NAME[i], std::round(r.x + (r.w - gfx::width(FONT_TEXT, NAME[i])) / 2), r.y + r.h - 16, gfx::INK, 0, 1);      // on whole pixels, or it blurs
    }
    frame.draw(t);
    gfx::sprite(SPR_BIG_A + gfx::face(1), frame.x + frame.w - 17, frame.y - 5 + (going ? 3 : 0));
}

// ---- today
bool Today::init() { return vats.init("romfs:/today.t3x", clubart::DAYS, club::PARTS); }
void Today::open() {
    t = 0;
    for (int p = 0; p < club::PARTS; p++) {
        const int k = club::taskOf(save.club.day, p);
        vats.color(p, k >= 4 && k <= 7 ? k - 3 : club::colorOf(save.club.day));      // red sand for the one about red sand
        vats.want(p, 0); vats.clear(p);
    }
}
bool Today::update(u32 down) {
    t++;
    for (int p = 0; p < club::PARTS; p++) if (t == 22 + p * 14) vats.want(p, share(p) > 0 ? .05f + .87f * share(p) : 0);
    vats.step();
    if (vats.pouring()) snd::pour(.3f);
    if (down & (KEY_B | KEY_A | KEY_START | KEY_TOUCH) && t > 16) { snd::play(SFX_BACK); return true; }
    return false;
}
void Today::draw() const {
    const club::Kept& k = save.club;
    vats.draw();
    char s[32], q[16];
    for (int p = 0; p < club::PARTS; p++) {
        const Rect& r = clubart::DAYS[p];
        const club::Task& w = club::TASK[club::taskOf(k.day, p)];
        const bool done = k.paid >> p & 1;
        const float mid = r.x + r.w / 2;
        if (done) std::snprintf(s, sizeof s, "DONE");
        else if (w.goal >= 1000) commas(s, sizeof s, w.goal - k.done[p]);
        else std::snprintf(s, sizeof s, "%d/%d", (int)k.done[p], w.goal);
        gfx::rect(r.x + 4, r.y + 38, r.w - 8, 29, 0x90342606);                      // a band on the glass keeps the number readable on any sand
        gfx::label(FONT_NUMBER, s, mid, r.y + 41, gfx::WHITE, .5f, fit(FONT_NUMBER, s, r.w - 16, 1.35f));
        if (!done && w.goal >= 1000) gfx::label(FONT_TEXT, "TO GO", mid, r.y + 69, gfx::WHITE, .5f, .8f);
    }
    vats.front();
    for (int p = 0; p < club::PARTS; p++) {
        const Rect& r = clubart::DAYS[p];
        const club::Task& w = club::TASK[club::taskOf(k.day, p)];
        const float mid = r.x + r.w / 2;
        gfx::text(FONT_TEXT, club::PART[p], mid, 4, gfx::INK, .5f, .85f);
        char a[24], b[24]; club::fill(a, sizeof a, w.a, club::asks(w)); club::fill(b, sizeof b, w.b, club::asks(w));
        gfx::label(FONT_TEXT, a, mid, 20, gfx::WHITE, .5f, fit(FONT_TEXT, a, 92, 1.05f));
        gfx::label(FONT_TEXT, b, mid, 36, gfx::WHITE, .5f, fit(FONT_TEXT, b, 92, 1.05f));
        commas(q, sizeof q, club::PAYS[p]);
        const bool done = k.paid >> p & 1;
        const float wide = gfx::width(FONT_NUMBER, q, .85f) + 17, x = std::round(mid - wide / 2);
        gfx::sprite(SPR_CELL_1 + club::colorOf(k.day) - 1, x, 174, 1, done ? .45f : 1);
        gfx::label(FONT_NUMBER, q, x + 17, 173, done ? 0xFFB0B890 : gfx::WHITE, 0, .85f);
        if (done) gfx::rect(x + 15, 180, wide - 13, 2, 0xFFB0B890);
    }
    // the swim card: a day with all three gets a hole, ten holes get sand of every colour
    gfx::rect(17, 193, 290, 22, 0x60281400); gfx::rect(15, 191, 290, 22, 0xFFF0FAFA); gfx::rect(15, 211, 290, 2, 0xFFC8D4D2);
    gfx::text(FONT_TEXT, "SWIM CARD", 23, 195, gfx::INK, 0, .9f);
    for (int h = 0; h < club::HOLES; h++) {
        const float x = 106 + h * 14, y = 197; const bool got = h < k.holes; const u32 c = got ? 0xFF4E3A12 : 0xFFC4CEC8;
        gfx::rect(x + 2, y, 6, 10, c); gfx::rect(x, y + 2, 10, 6, c); gfx::rect(x + 1, y + 1, 8, 8, c);
        if (!got) gfx::rect(x + 2, y + 1, 6, 8, 0xFFF0FAFA), gfx::rect(x + 1, y + 2, 8, 6, 0xFFF0FAFA);
    }
    for (int c = 0; c < 4; c++) gfx::sprite(SPR_CELL_1 + c, 249 + c * 13, 196, .9f);
    bar("\2BACK");
}

// ---- the towel
// The parts of the pool that came later hang right below the first six: their row and that of versus have changed places. Which badge is which
// stays as it is in the save. seat() goes both ways.
namespace {
int seat(int b) { return b >= 18 && b < 24 ? b + 6 : b >= 24 && b < 30 ? b - 6 : b; }
int row(int b) { return b == club::TENTANKS ? 3 : seat(b) / 6; }      // ten puzzles is one of the odd jobs, all of them one of the hard ones
int outline(int b) { return b >= 24 && b < 28 ? 2 : b == club::TENTANKS ? 4 : b > club::TENTANKS ? 5 : b / 6; }          // all repairs are shields
constexpr float TX = 8, TY = 5, CW = 49, CH = 45; float bx(int b) { return TX + 5 + (row(b) == 3 ? (b == club::TENTANKS ? 6 : seat(b) % 6) * 42.f + 3 : (b < club::TENTANKS ? b % 6 : .5f + (b - club::CLEARWATER) * 2) * CW + (CW - 36) / 2); } float by(int b) { return TY + 12 + row(b) * CH + (CH - 36) / 2; } constexpr float FALL = clubart::TOWEL.h + 18.f, LONG = clubart::TOWEL.h - 208.f; float down(int b, float now) { return !row(b) ? 0 : row(b) > 5 ? LONG : std::clamp(now, std::max(0.f, by(b) - 164), std::min(LONG, by(b) - 12)); } constexpr u64 FRONT = (1ull << club::BADGES) - 1; float sx(int s) { return s < 4 ? TX + 26 + s * 72 : TX + 62 + (s - 4) * 72; } float sy(int s) { return TY + 44 + s / 4 * 76; } }
void Towel::open() { t = 0; sewing = wave = -1; grains = 0; shown = 1; aim = false; at = 0; fresh = 0; for (int b = 0; b < club::BADGES + (int)club::SECRETS; b++) if (save.club.isFresh(b)) fresh |= 1ull << b;
    side = (fresh & ~FRONT) != 0; roll = side; down_ = low = down(pick, 0);                                         // what was found is shown first
    if (!(save.club.secrets() >> odd & 1) && save.club.secrets()) odd = __builtin_ctz(save.club.secrets());
    frame = side ? Corners{sx(odd) - 3, sy(odd) - 3, 42, 42} : Corners{bx(pick) - 3, by(pick) - 3, 42, 42};
}
static gfx::Shot shots[2];                                             // its two sides, for as long as it turns
void Towel::flip() {
    side = !side; sewing = -1; shown = 0;
    snd::play(SFX_SLAP, .5f, side ? 1.1f : 1.3f);
    if (!gfx::open(shots[0]) || !gfx::open(shots[1])) return;            // no room: it is pulled over the rope instead
    if (wave < 0) { for (int i = 0; i < ROWS; i++) turn[i] = side ? 0 : 1, spin[i] = 0; aim = true; grains = 0; }
    wave = 0;
}
void Towel::twist() {
    static const u32 c[4] = {0xFF3A4BFF, 0xFF1FC6FF, 0xFFFF6D3D, 0xFF5AD63C};
    for (int i = 0; i < grains;) { Grain& g = grain[i]; g.vy += .16f; g.vx *= .985f; g.x += g.vx; g.y += g.vy; if (g.y > 244) g = grain[--grains]; else i++; }
    if (wave < 0) { shown += (1 - shown) * .22f; return; }
    wave++;
    bool rest = wave > 40;
    float sum = 0, last = turn[ROWS - 1];
    for (int i = ROWS - 1; i >= 0; i--) {                                 // from the edge that was tugged up to the rope
        const float u = std::clamp((wave - 2 - (ROWS - 1 - i) * .17f) / 9, 0.f, 1.f), to = side ? u * u * (3 - 2 * u) : 1 - u * u * (3 - 2 * u), above = i ? turn[i - 1] : turn[i], was = turn[i];
        spin[i] = (spin[i] + (to - was) * .06f + ((last + above) / 2 - was) * .24f) * (.80f - .05f * (1 - i / (float)ROWS));
        turn[i] += spin[i];
        last = was;
        sum += turn[i];
        rest &= std::fabs(turn[i] - side) < .004f && std::fabs(spin[i]) < .002f;
        if (std::fabs(spin[i]) > .052f && grains < 56 && (i * 7 + wave * 13) % 53 == 0) {      // there is always some sand in a towel
            const float q = (i & 1 ? 1 : -1) * std::cos(turn[i] * (float)M_PI);
            grain[grains++] = {TX + 152 + q * 150, TY + (float)i * ROW, q * (1.2f + i % 5 * .3f), -1.2f - i % 7 * .25f, c[(i * 5 + wave) % 4]};
        }
    }
    if (wave == 17) snd::play(SFX_SLAP, .35f, side ? .8f : .95f);           // it has got to the rope
    roll = std::clamp(sum / ROWS, 0.f, 1.f);
    if (rest) roll = side, wave = -1, frame = side ? Corners{sx(odd) - 3, sy(odd) - 3, 42, 42} : Corners{bx(pick) - 3, by(pick) - 3, 42, 42};
}
// Every row of it seen from the front, as far round as it is. Edge on, it is only as wide as it is thick.
void Towel::twisted() const {
    constexpr float HALF = clubart::TOWEL.w / 2.f, FAR = 620;
    struct Strip { float x0, x1, x2, dark; bool back; } s[ROWS];
    for (int i = 0; i < ROWS; i++) {
        const float a = turn[i] * (float)M_PI, co = std::cos(a), si = std::sin(a), kink = std::fabs((i ? turn[i] - turn[i - 1] : 0)) + std::fabs(i < ROWS - 1 ? turn[i + 1] - turn[i] : 0);
        const float w = std::max(1.5f, HALF * std::fabs(co) * (1 - std::min(.30f, kink * 3.2f)));      // where it is wrung, it draws together
        const float near_ = FAR / (FAR - HALF * si), far = FAR / (FAR + HALF * si);
        const float mid = TX + HALF + sway(TY + i * ROW) + 5 * spin[i] * i;
        const bool back_ = co < 0;
        s[i] = {mid - w * (back_ ? near_ : far), mid, mid + w * (back_ ? far : near_), std::min(.62f, .10f * std::fabs(si) + .55f * std::max(0.f, back_ ? -si * co : si * std::fabs(co)) + .34f * si * si), back_};
    }
    for (int i = 0; i < ROWS; i++) gfx::rect(s[i].x0 + 4, TY + i * ROW + 5, s[i].x2 - s[i].x0, ROW, 0x38281400);
    for (int i = 0; i < ROWS; i++) {
        const gfx::Shot& p = shots[s[i].back];
        const float y = TY + i * ROW;
        gfx::slice(p, TX, y, HALF, ROW, s[i].x0, y, s[i].x1 - s[i].x0, 0xFF281400, s[i].dark);
        gfx::slice(p, TX + HALF, y, HALF, ROW, s[i].x1, y, s[i].x2 - s[i].x1, 0xFF281400, s[i].dark);
    }
}
float Towel::sway(float y) const { return flat ? 0 : (y - TY) / clubart::TOWEL.h * (1.8f * std::sin(t * .031f - y * .012f) + .8f * std::sin(t * .053f - y * .02f)); }
bool Towel::update(u32 down) {
    t++;
    if (sewing >= 0 && ++at > 34) sewing = -1;
    if (const u64 mine = fresh & (side ? ~FRONT : FRONT); sewing < 0 && mine && t > 24 && std::fabs(roll - side) < .01f) {      // what is new is sewn on while you watch
        const int next = __builtin_ctzll(mine);
        if (!side && row(pick) != row(next) && std::fabs(low - down_) < 1) { pick = next; low = ::down(next, low); }      // first the cloth, then the needle
        if (side || std::fabs(low - down_) < 1) { sewing = next; at = 0;
        if (side) odd = sewing - club::BADGES; else pick = sewing;
        fresh &= ~(1ull << sewing); }
    }
    twist();
    if (wave < 0) { roll += (side - roll) * .13f; if (std::fabs(roll - side) < .002f) roll = side; }
    if (sewing >= 0 && at == 9) snd::play(SFX_KNOCK, .9f, 1.2f);
    if (sewing >= 0 && at == 30) snd::play(SFX_JOIN, .7f);
    const u32 got = save.club.secrets();
    touchPosition tp;
    const bool corner = got && down & KEY_TOUCH && test::touch(tp) && tp.px > 268 && tp.py > 172 && tp.py < 214 && !side && low >= LONG;
    if (got && (down & KEY_X || corner || (side && down & KEY_B))) { flip(); return false; }
    if (wave >= 0 && !(down & KEY_B)) return false;                        // nothing is picked on a side that cannot be seen yet
    if (side) {
        const int before = odd;
        bool wear = down & KEY_A;
        auto go = [&](int by) { for (int k = 0; k < club::SECRETS; k++) { odd = (odd + by + club::SECRETS) % club::SECRETS; if (got >> odd & 1) break; } };
        if (down & (KEY_LEFT | KEY_UP)) go(-1);
        if (down & (KEY_RIGHT | KEY_DOWN)) go(1);
        if (down & KEY_TOUCH && test::touch(tp)) for (int s = 0; s < club::SECRETS; s++) if (got >> s & 1 && std::fabs(tp.px - sx(s) - 18) < 30 && std::fabs(tp.py - sy(s) - 18) < 30) { if (s == odd) wear = true; odd = s; }
        if (odd != before) snd::play(SFX_STEP, 1, 1.2f - .04f * odd);
        if (wear && save.locker.put(odd)) { changed = true; storeSave(); snd::play(SFX_POP); }
        frame.go(sx(odd) - 3, sy(odd) - 3, 42, 42);
        return false;
    }
    const int was = pick;
    if (down & (KEY_LEFT | KEY_RIGHT)) {                                    // the next in its row, and round again
        const float way = down & KEY_LEFT ? -1 : 1, from = bx(pick); int best = pick; float near = 9999;
        for (int b = 0; b < club::BADGES; b++) if (b != pick && row(b) == row(pick)) if (float d = (bx(b) - from) * way; (d < 0 ? d += 1000 : d) < near) near = d, best = b;
        pick = best;
    }
    if (down & (KEY_UP | KEY_DOWN)) {                                       // to the nearest in the row above or below: the last one has fewer
        constexpr int ROWS_ = (club::BADGES + 5) / 6; const int r = (row(pick) + (down & KEY_UP ? ROWS_ - 1 : 1)) % ROWS_; const float x = bx(pick);
        int best = -1; for (int b = 0; b < club::BADGES; b++) if (row(b) == r && (best < 0 || std::fabs(bx(b) - x) < std::fabs(bx(best) - x) - .5f)) best = b;
        pick = best;
    }
    if (touchPosition p; down & KEY_TOUCH && test::touch(p) && p.py < 212) for (int b = 0; b < club::BADGES; b++) if (std::fabs(p.px - bx(b) - 18) < 25 && std::fabs(p.py + down_ - by(b) - 18) < 23) pick = b;
    if (pick != was) snd::play(SFX_STEP, 1, 1.2f - .02f * seat(pick));
    low = ::down(pick, low);
    down_ += (low - down_) * .16f;
    if (std::fabs(low - down_) < .3f) down_ = low;
    frame.go(bx(pick) - 3, by(pick) - 3, 42, 42);
    if (down & KEY_B) { if (save.club.anyFresh()) { save.club.looked(); storeSave(); } snd::play(SFX_BACK); return true; }
    return false;
}
// Its cloth, dy lower than where it hangs.
void Towel::face(float dy) const {
    const Rect& c = clubart::TOWEL;
    if (!flat) for (int k = 0; k < c.h; k += 4) if (const float y = TY + k + dy; y > -4 && y < 240) gfx::rect(TX + 4 + std::round(sway(TY + k)), y + 5, c.w, 4, 0x38281400);
    for (int k = 0; k < c.h; k += 4) if (const float y = TY + k + dy; y > -4 && y < 240) gfx::patch(clubArt, c.x, c.y + k, c.w, 4, TX + std::round(sway(TY + k)), y, 1);
}
// Round a badge that counts something there is a stitch for each of them: done in yellow, still to come only marked. However many there are.
static void stitches(int b, float x, float y, float t) {
    int now, of; club::toward(b, known(), 0, now, of);
    for (int k = 0; k < of; k++) {
        const float step = 2 * (float)M_PI / of, a = k * step - 1.57f, l = step * .34f, r = 20.5f;
        const float x0 = x + 18 + r * std::cos(a - l + step / 2), y0 = y + 18 + r * std::sin(a - l + step / 2), x1 = x + 18 + r * std::cos(a + l + step / 2), y1 = y + 18 + r * std::sin(a + l + step / 2);
        const bool gleam = now >= of && std::fabs(std::fmod(t * .02f, 2.6f) - k / (float)of) < .07f;      // all of them: now and then a light runs round
        if (k < now) gfx::line(x0 + 1, y0 + 1, x1 + 1, y1 + 1, 2.4f, 0x60281400);
        gfx::line(x0, y0, x1, y1, k < now ? 2.4f : 1.2f, k >= now ? 0xFFA88450 : gleam ? 0xFFFFFFFF : 0xFF1FC6FF);
    }
}
// A badge on it, or on its way there: laid down, and then the needle goes round it once.
static void sewn(const Rect& r, float x, float y, int at) {
    const float drop = at >= 0 && at < 9 ? 1 - at / 9.f : 0;
    if (drop > 0) gfx::patch(clubArt, r.x, r.y, 36, 36, x + 3 + 5 * drop, y + 4 + 10 * drop, .4f, false, true);
    art(r, x, std::round(y - 26 * drop * drop), at >= 0 ? std::min(1.f, at / 4.f) : 1);
    if (at >= 9 && at < 34) { const float a = (at - 9) * .26f - 1.57f; for (int e = 0; e < 6; e++) { const float q = a - e * .16f; gfx::rect(x + 17 + 19 * std::cos(q), y + 17 + 19 * std::sin(q), 2, 2, e ? THREAD : 0xFFFFFFFF); } }
}
void Towel::back(float dy) const {
    face(dy);
    gfx::rect(TX + 1 + sway(110), TY + 12 + std::max(dy, -TY - 12.f), 302, clubart::TOWEL.h - 28.f, 0x30301000);      // the side that lay against the wall
    for (int b = 0; b < club::BADGES; b++) if (save.club.has(b)) art(clubart::THREADS[outline(b)], std::round(TX * 2 + clubart::TOWEL.w - 36 - bx(b) + sway(by(b) + 18)), by(b) + dy, .30f);      // where the needle came through
    for (int s = 0; s < club::SECRETS; s++) {
        const int b = club::BADGES + s; const float x = std::round(sx(s) + sway(sy(s) + 18)), y = std::round(sy(s) + dy);
        if (!save.club.has(b) || fresh >> b & 1) continue;                      // nothing gives away that there are more
        sewn(clubart::SECRET[s], x, y, b == sewing ? at : -1);
        if (save.locker.odd == s + 1) gfx::label(FONT_TEXT, "ON", x + 18, y + 38, GOLD, .5f, .8f);
    }
}
void Towel::front(float up) const {
    face(up);
    for (int b = 0; b < club::BADGES; b++) {
        const float x = std::round(bx(b) + sway(by(b) + 18)), y = by(b) + up;
        const bool wait = fresh >> b & 1, now = b == sewing;
        if (y < -40 || y > 240) continue;
        if (b > club::TENTANKS) stitches(b, x, y, t);
        if (!save.club.has(b) || wait || (now && at < 9)) art(clubart::THREADS[outline(b)], x, y);
        if (save.club.has(b) && !wait) sewn(clubart::BADGE[b], x, y, now ? at : -1);
    }
    if (save.club.secrets()) {                                              // one corner has turned up: there is something behind it
        const float x = TX + 304 + sway(TY + clubart::TOWEL.h - 4), y = TY + clubart::TOWEL.h + up, s = 20 + 1.5f * std::sin(t * .05f);
        gfx::tri(x + 1, y + 1, x - s, y + 1, x + 1, y - s, 0xFF7E5A24);
        gfx::tri(x - s, y, x, y - s, x - s, y - s, 0xFFB08A48); gfx::tri(x - s - 2, y + 2, x - s, y - s, x - s, y, 0x40281400);
    }
}
void Towel::draw(const gfx::Picture& wall) const {
    if (aim) {
        aim = false; flat = true;
        gfx::shoot(shots[0]); front(std::round(-down_));
        gfx::shoot(shots[1]); back(0);
        flat = false;
        gfx::bottom();
    }
    gfx::picture(wall);
    gfx::rect(0, 0, 320, 240, 0x40503C10);
    const float up = std::round(-down_ - FALL * roll), low = std::round(FALL * (1 - roll));
    if (wave >= 0) twisted();
    else if (roll < 1) front(up);
    if (wave < 0 && roll > 0) back(low);
    float pull = 0; for (int i = 0; wave >= 0 && i < ROWS; i++) pull += std::fabs(spin[i]);
    gfx::rope(0, 320, 3 + std::min(3.f, pull * .8f), t / 60.f, 1, .8f);
    for (int i = 0; i < grains; i++) gfx::rect(grain[i].x, grain[i].y, 2, 2, grain[i].c);
    Corners f = frame; f.x += sway(f.y + 20); f.y += side ? low : up; const float o = 16 * (1 - shown); f.x -= o; f.y -= o; f.w += 2 * o; f.h += 2 * o; if (wave < 0 && shown > .15f && std::fabs(roll - side) < .3f) f.draw(t);
    if (side) bar(save.locker.odd == odd + 1 ? "\1TAKE OFF" : "\1PUT ON", "\3TURN OVER"); else if (save.club.secrets()) bar("\3TURN OVER", "\2BACK"); else bar("\2BACK");
}

// ---- cards
namespace {
struct Card { char head[24], text[32]; Rect pic; int color; bool secret; } cards[8];
int ncards = 0, shown = 0;
float cardY = -70;
void push(const char* head, const char* text, const Rect& pic, int color = 0) { if (ncards == 8) return; Card& c = cards[ncards++]; std::snprintf(c.head, sizeof c.head, "%s", head); std::snprintf(c.text, sizeof c.text, "%s", text); c.secret = false; c.pic = pic; c.color = color; }
}
void news::add(const club::Report& r) {
    int badges = 0;
    for (int i = 0; i < r.count; i++) badges += r.n[i].what == club::News::BADGE;
    if (badges > 3) { char s[32]; std::snprintf(s, sizeof s, "%d BADGES", badges); push("FOR YOUR TOWEL", s, clubart::ICON[1]); }
    for (int i = 0; i < r.count; i++) switch (const int k = r.n[i].which; r.n[i].what) {
    case club::News::BADGE: if (badges <= 3) push("NEW BADGE", club::BADGE[k].name, clubart::BADGE[k]); break;
    case club::News::TASK: { char s[32], n[12], h[24]; commas(n, sizeof n, club::PAYS[k]); std::snprintf(s, sizeof s, "+%s", n); std::snprintf(h, sizeof h, "%s DONE", club::PART[k]); push(h, s, clubart::ICON[0], club::colorOf(save.club.day)); break; }
    case club::News::SECRET: push("SECRET FOUND", club::SECRET[k].name, clubart::SECRET[k]); if (ncards) cards[ncards - 1].secret = true; break;
    case club::News::CARD: { char s[24]; push("SWIM CARD FULL", club::fill(s, sizeof s, "# OF EACH", club::CARD), clubart::ICON[0]); } break;
    case club::News::THING: push("IN THE KIOSK FOR YOU", Kiosk::called(k), clubart::ICON[2]); break;
    }
}
bool news::secret() { return ncards && cards[0].secret; }
bool news::pending() { return ncards; }
bool news::update(bool may, u32 down) {
    if (!ncards) return false;
    const bool up = shown > 150 || !may;
    if (may || shown) shown++;
    if (shown == 1) snd::play(SFX_FLICK, .8f, 1.2f);
    if (shown == 12) snd::play(SFX_JOIN, .8f);
    touchPosition p;
    const bool mine = down & KEY_TOUCH && test::touch(p) && p.px >= 44 && p.px < 276 && p.py < cardY + 60;
    if (mine && shown > 20) shown = std::max(shown, 151);
    cardY += ((up || !shown ? -74.f : 6.f) - cardY) * (up ? .16f : .2f);
    if (up && shown > 150 && cardY < -66) { shown = 0; ncards--; for (int i = 0; i < ncards; i++) cards[i] = cards[i + 1]; }
    return mine;
}
void news::draw() {
    if (!ncards || cardY < -68) return;
    const Card& c = cards[0];
    const Rect& r = clubart::TOWEL;
    const float y = std::round(cardY), w = 232, x = 44;                               // a hand towel on two threads
    gfx::rect(x + 20, 0, 2, y + 2, THREAD); gfx::rect(x + w - 22, 0, 2, y + 2, THREAD);
    gfx::rect(x + 4, y + 5, w, 56, 0x50281400);
    gfx::patch(clubArt, r.x, r.y, w, 40, x, y, 1); gfx::patch(clubArt, r.x, r.y + r.h - 16, w, 16, x, y + 40, 1);
    gfx::patch(clubArt, c.pic.x, c.pic.y, c.pic.w, c.pic.h, x + 28 - c.pic.w / 2, y + 28 - c.pic.h / 2, 1);
    gfx::label(FONT_TEXT, c.head, x + 54, y + 12, GOLD, 0, .85f);
    float at = x + 54;
    if (c.color) gfx::sprite(SPR_CELL_1 + c.color - 1, at, y + 26), at += 17;
    gfx::label(FONT_HEAD, c.text, at, y + 24, gfx::WHITE, 0, fit(FONT_HEAD, c.text, x + w - 8 - at, .8f));
}
