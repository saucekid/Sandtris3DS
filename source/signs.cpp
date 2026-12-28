#include "signs.h"
#include "audio.h"
#include "hall.h"
#include "shape.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace scene;
namespace {
constexpr float U = (Hall::DECK + .1f) / 250;                         // a pixel, where the boards hang
constexpr float W3 = 22, H3 = 20.5f, RIGHT = 251;                    // the depth board, in the gap between the mosaic and your Mii, on cables of its own
constexpr float W1 = 103, H1 = 20.5f, W2 = 103, H2 = 18.5f, TILE = 4.2f;       // half sizes of the mosaic and the plate, in pixels
constexpr float LEFT = 124, HANG = 90;                                // their middle on the screen; how far up the cables are fixed
V3 px(float x, float y) { return {(x - 200) * U, 1.645f + (120 - y) * U, Hall::DECK}; }

// Letters for the mosaic, five tiles wide at most. Each row is a number, the lowest bit on the right.
struct Glyph { char c; u8 w, r[7]; };
constexpr Glyph G[] = {
    {'A', 5, {14, 17, 17, 31, 17, 17, 17}}, {'B', 5, {30, 17, 17, 30, 17, 17, 30}}, {'C', 4, {7, 8, 8, 8, 8, 8, 7}}, {'D', 5, {30, 17, 17, 17, 17, 17, 30}}, {'E', 4, {15, 8, 8, 14, 8, 8, 15}},
    {'F', 4, {15, 8, 8, 14, 8, 8, 8}}, {'G', 5, {15, 16, 16, 19, 17, 17, 15}}, {'H', 5, {17, 17, 17, 31, 17, 17, 17}}, {'I', 1, {1, 1, 1, 1, 1, 1, 1}}, {'J', 4, {1, 1, 1, 1, 1, 9, 6}},
    {'K', 5, {17, 18, 20, 24, 20, 18, 17}}, {'L', 4, {8, 8, 8, 8, 8, 8, 15}}, {'M', 5, {17, 27, 21, 21, 17, 17, 17}}, {'N', 5, {17, 25, 21, 21, 19, 17, 17}}, {'O', 5, {14, 17, 17, 17, 17, 17, 14}},
    {'P', 5, {30, 17, 17, 30, 16, 16, 16}}, {'Q', 5, {14, 17, 17, 17, 21, 18, 13}}, {'R', 5, {30, 17, 17, 30, 20, 18, 17}}, {'S', 4, {7, 8, 8, 6, 1, 1, 14}}, {'T', 5, {31, 4, 4, 4, 4, 4, 4}},
    {'U', 5, {17, 17, 17, 17, 17, 17, 14}}, {'V', 5, {17, 17, 17, 17, 10, 10, 4}}, {'W', 5, {17, 17, 17, 21, 21, 27, 17}}, {'X', 5, {17, 10, 4, 4, 4, 10, 17}}, {'Y', 5, {17, 17, 10, 4, 4, 4, 4}},
    {'Z', 4, {15, 1, 2, 2, 4, 8, 15}}, {'0', 4, {6, 9, 9, 9, 9, 9, 6}}, {'1', 2, {1, 3, 1, 1, 1, 1, 1}}, {'2', 4, {14, 1, 1, 6, 8, 8, 15}}, {'3', 4, {14, 1, 1, 6, 1, 1, 14}}, {'4', 4, {9, 9, 9, 15, 1, 1, 1}},
    {'5', 4, {15, 8, 14, 1, 1, 1, 14}}, {'6', 4, {6, 8, 8, 14, 9, 9, 6}}, {'7', 4, {15, 1, 1, 2, 2, 4, 4}}, {'8', 4, {6, 9, 9, 6, 9, 9, 6}}, {'9', 4, {6, 9, 9, 7, 1, 1, 6}}, {' ', 2, {}}};

template <class F> Mesh made(F f) {
    std::vector<Vert> v(2500);
    std::vector<u16> i(9000);
    Builder b;
    b.m = {v.data(), i.data(), 0, 0};
    f(b);
    v.resize(b.v); i.resize(b.i);
    return keep(v, i);
}
// Lettering as shapes, so it turns with what it is painted on. Middle of the line at (x, y); y up.
int lettering(Mesh& m, int v, int font, const char* s, float x, float y, float scale, float z, u32 color) {
    const Font& f = kFonts[font];
    x -= gfx::width(font, s, scale) / 2;
    for (const char* c = s; *c; c++) {
        const bool key = *c < 32;
        const Rect& r = kRects[key ? SPR_SMALL_A + gfx::face(*c) : f.at[*c - 32]];
        if (*c != ' ' && v + 4 <= m.nv) {
            const float k = key ? 1 : scale, h = r.h * k, top = key ? y + h / 2 : y + f.px * scale / 2;
            const float u0 = r.x / (float)ATLAS, u1 = (r.x + r.w) / (float)ATLAS, v0 = 1 - r.y / (float)ATLAS, v1 = 1 - (r.y + r.h) / (float)ATLAS;
            const u32 col = key ? ~0u : color;
            m.v[v] = {{x, top, z}, {0, 0, -1}, u0, v0, col}; m.v[v + 1] = {{x + r.w * k, top, z}, {0, 0, -1}, u1, v0, col};
            m.v[v + 2] = {{x + r.w * k, top - h, z}, {0, 0, -1}, u1, v1, col}; m.v[v + 3] = {{x, top - h, z}, {0, 0, -1}, u0, v1, col};
            for (int e : {0, 1, 2, 0, 2, 3}) m.i[m.ni++] = (u16)(v + e);
            v += 4;
        }
        x += (r.w + (key ? 1 : 0) + f.gap) * scale;
    }
    return v;
}
Mesh page(const char* a, const char* b, int font, float most, float z, u32 color, float gap) {
    const int n = (int)(std::strlen(a) + std::strlen(b));
    Mesh m = fresh(std::max(1, n) * 4, std::max(1, n) * 6);
    if (!m.v) { m.ni = 0; return m; }
    m.ni = 0;
    auto fit = [&](const char* s) { return std::min(1.f, most / std::max(1.f, gfx::width(font, s))); };
    int v = 0;
    if (*b) { const float k = std::min(fit(a), fit(b)); v = lettering(m, v, font, a, 0, gap, k, z, color); v = lettering(m, v, font, b, 0, -gap, k, z, color); }
    else v = lettering(m, v, font, a, 0, 0, fit(a), z, color);
    m.nv = v;
    return m;
}
}

Mesh lettered(const char* s, int font, float most, u32 color) {
    const int n = (int)std::strlen(s);
    std::vector<Vert> v(n * 4);
    std::vector<u16> i(n * 6);
    Mesh m{v.data(), i.data(), n * 4, 0};
    v.resize(lettering(m, 0, font, s, 0, 0, std::min(1.f, most / std::max(1.f, gfx::width(font, s))), 0, color));
    i.resize(m.ni);
    return keep(v, i);
}

bool Signs::init() {
    board = made([](Builder& b) {
        b.box({0, 0, 0}, {W1, H1, 3.2f}, 1.4f, 0xFFE6F0EA);                      // a white enamelled frame round a dark field
        b.box({0, 0, -2.6f}, {W1 - 2.6f, H1 - 2.6f, 1.2f}, .4f, 0xFF5A3C0E);
        for (int s = -1; s <= 1; s += 2) { const V3 c[2] = {{s * (W1 - 22), H1 - 1, 0}, {s * (W1 - 22), H1 + HANG, 0}}; const float r[2] = {.8f, .8f}; b.tube(c, r, 2, 5, 0xFFECF0E2); b.ball({s * (W1 - 22), H1 + .6f, 0}, {0, 1, 0}, 2.4f, .8f, 0xFFB4A890); }
    });
    plate = made([](Builder& b) { b.box({0, 0, 0}, {W2, H2, 1.7f}, 1.5f, 0xFFF2F8F4); for (int x = -1; x <= 1; x += 2) for (int y = -1; y <= 1; y += 2) for (int z = -1; z <= 1; z += 2) b.ball({x * (W2 - 5), y * (H2 - 5), z * 1.6f}, {0, 0, 1}, 1.5f, .6f, 0xFFA09880); });
    link = made([](Builder& b) { for (int k = 0; k < 2; k++) { V3 c = {0, -2.4f - k * 4.4f, 0}; k ? b.ring(c, 2.2f, .6f, 10, 0xFFD2CCBE) : b.ring(c, 2.4f, .6f, 10, 0xFFB4A890); } });
    tagBox = made([](Builder& b) { b.box({0, 0, 0}, {1, 1, 1}, .16f, 0xFF1FC6FF); });
    mark = made([](Builder& b) {                                                  // like the plate beside the tank
        b.box({0, 0, 0}, {W3, H3, 2.4f}, 1.4f, 0xFFF2F8F4);
        b.box({0, H3 - 9.5f, -2.1f}, {W3 - 2.6f, 6.9f, .9f}, .4f, 0xFF1FC6FF);      // yellow, as the tag with the best score: what is yours
        for (int s = -1; s <= 1; s += 2) { const V3 c[2] = {{s * (W3 - 6), H3 - 1, 0}, {s * (W3 - 6), H3 + HANG, 0}}; const float r[2] = {.8f, .8f}; b.tube(c, r, 2, 5, 0xFFECF0E2); b.ball({s * (W3 - 6), H3 + .6f, 0}, {0, 1, 0}, 2.2f, .8f, 0xFFB4A890); }
    });
    markWord = lettered("DEPTH", FONT_TEXT, 35, 0xFF4A2E08);
    deep.x = 1;
    low.x = 1;
    return mark.v && markWord.v && board.v && plate.v && link.v && tagBox.v;
}
void Signs::spell(const char* s, u8 out[ROWS][COLS]) const {
    std::memset(out, 0, ROWS * COLS);
    auto find = [](char c) -> const Glyph& { for (const Glyph& g : G) if (g.c == c) return g; return G[sizeof G / sizeof *G - 1]; };
    int w = -1;
    for (const char* c = s; *c; c++) w += find(*c).w + 1;
    int x = std::max(0, std::min(2, COLS - w));
    for (const char* c = s; *c; c++) {
        const Glyph& g = find(*c);
        for (int r = 0; r < ROWS; r++) for (int k = 0; k < g.w; k++) if (g.r[r] >> (g.w - 1 - k) & 1 && x + k < COLS) out[r][x + k] = 1;
        x += g.w + 1;
    }
}
void Signs::say(const char* s, const char* a, const char* b, const char* n, int d) {
    nextDepth = d;
    if (std::strcmp(s, title)) {
        std::snprintf(title, sizeof title, "%s", s);
        std::memcpy(old, cell, sizeof old);
        spell(title, cell);
        turned = 0;
        sway.v += (std::rand() & 1 ? .0022f : -.0022f);
    }
    char wrapped[2][48];
    std::snprintf(wrapped[0], 48, "%s", a); std::snprintf(wrapped[1], 48, "%s", b);
    if (!*b && gfx::width(FONT_TEXT, a) > 2 * W2 - 12)                            // too long for a line: broken at the space nearest its middle
        for (int half = (int)std::strlen(a) / 2, d = 0; d < half; d++) { const int k = a[half - d] == ' ' ? half - d : a[half + d] == ' ' ? half + d : 0; if (k) { wrapped[0][k] = 0; std::snprintf(wrapped[1], 48, "%s", a + k + 1); break; } }
    if (std::strcmp(wrapped[0], line[0]) || std::strcmp(wrapped[1], line[1])) {
        if (flip.x > -(float)M_PI / 2) std::memcpy(was, line, sizeof was);
        std::memcpy(line, wrapped, sizeof line);
        flip.x = -(float)M_PI; flip.v = 0;
        sway2.v += (std::rand() & 1 ? .004f : -.004f);
    }
    std::snprintf(nextNote, sizeof nextNote, "%s", n);
}
void Signs::update(bool down) {
    t++; turned++;
    if (turned < 40 && turned % 6 == 1 && down) snd::play(SFX_FLICK, .22f, 1.25f + .1f * (turned / 6 % 3));
    low.go(down ? 0 : 1, .020f, down ? .86f : .80f);
    const float wind = .00005f * std::sin(t * .021f) + .00003f * std::sin(t * .034f + 2);
    sway.v += wind; sway2.v += wind * 1.6f;
    sway.go(0, .006f, .985f);
    sway2.go(sway.x * .6f, .012f, .975f);
    flip.go(0, .034f, .86f);
    // the tag goes up behind the plate to be changed
    const bool same = !std::strcmp(note, nextNote);
    tag.go(same && note[0] ? 0 : 1, .05f, .80f);
    if (!same && tag.x > .85f) std::strcpy(note, nextNote);
    deep.go(depth && depth == nextDepth ? 0 : 1, .026f, .84f);
    if (depth != nextDepth && deep.x > .85f) depth = nextDepth;
}

void Signs::build() {
    tiles.ni = words[0].ni = label.ni = number.ni = 0;
    if (low.x > .97f) return;
    const V3 pin = px(LEFT, 38 - HANG - 160 * low.x);
    auto turn = [](C3D_Mtx& m, V3 at, float z, float x) { Mtx_Identity(&m); Mtx_Translate(&m, at.x, at.y, at.z, true); Mtx_RotateZ(&m, z, true); if (x) Mtx_RotateX(&m, x, true); };
    turn(boardM, pin, sway.x, 0);
    Mtx_Scale(&boardM, U, U, U);
    Mtx_Translate(&boardM, 0, -HANG, 0, true);
    plateM = boardM;
    Mtx_Translate(&plateM, 0, -H1, 0, true);                                      // from here the chains
    Mtx_RotateZ(&plateM, sway2.x - sway.x, true);
    tagM = plateM;
    Mtx_Translate(&plateM, 0, -8.5f - H2, 0, true);
    const bool front = flip.x > -(float)M_PI / 2;
    Mtx_RotateX(&plateM, front ? flip.x : flip.x + (float)M_PI, true);
    Mtx_Translate(&tagM, 0, -8.5f - 2 * H2 - 15 + 26 * std::max(0.f, tag.x), 3.5f, true);
    Mtx_RotateZ(&tagM, .03f * std::sin(t * .037f) + sway2.v * 6, true);

    turn(markM, px(RIGHT, 38 - HANG - 160 * low.x - 85 * deep.x), sway.x * 1.2f + .004f * std::sin(t * .029f + 1), 0);      // winched up to the ceiling when it is not wanted
    Mtx_Scale(&markM, U, U, U);
    Mtx_Translate(&markM, 0, -HANG, 0, true);

    tiles = fresh(COLS * ROWS * 4, COLS * ROWS * 6);
    if (tiles.v) {
        int v = 0, i = 0;
        for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) {
            const u32 h = (u32)(r * 73 + c * 151 + r * c * 31);
            const float u = std::clamp((turned - c * .55f - r * .9f - (h % 5) * .5f) / 11, 0.f, 1.f), a = u * (float)M_PI;      // left to right, not quite in step
            const bool on = u < .5f ? old[r][c] : cell[r][c];
            const float cx = (c - (COLS - 1) / 2.f) * TILE, cy = ((ROWS - 1) / 2.f - r) * TILE, half = TILE * (on ? .5f : .45f) * std::max(.06f, std::fabs(std::cos(a))), out = -4.0f - 2.2f * std::sin(a);
            const float tall = TILE * (on ? .5f : .45f);                      // no grout inside a letter, so it stays whole at any angle
            static const u32 white[4] = {0xFFF4FCFA, 0xFFE8F6F2, 0xFFFAFEFC, 0xFFDCEEEA}, blue[4] = {0xFF7A5212, 0xFF6E480E, 0xFF845A18, 0xFF6A440C};      // no two tiles from the same firing
            const u32 col = on ? white[h % 4] : blue[h % 4];
            const V3 n = {std::sin(a) * .8f, .15f, -std::max(.2f, std::fabs(std::cos(a)))};
            tiles.v[v] = {{cx - half, cy + tall, out}, n, .5f, .5f, col}; tiles.v[v + 1] = {{cx + half, cy + tall, out}, n, .5f, .5f, col};
            tiles.v[v + 2] = {{cx + half, cy - tall, out}, n, .5f, .5f, col}; tiles.v[v + 3] = {{cx - half, cy - tall, out}, n, .5f, .5f, col};
            for (int e : {0, 1, 2, 0, 2, 3}) tiles.i[i++] = (u16)(v + e);
            v += 4;
        }
    }
    words[0] = page((front ? line : was)[0], (front ? line : was)[1], FONT_TEXT, 2 * W2 - 26, -2.5f, 0xFF4A2E08, 8);
    if (note[0]) label = page(note, "", FONT_TEXT, 180, -3.2f, 0xFF4A2E08, 0);
    if (depth) { char s[12]; std::snprintf(s, sizeof s, "%d", depth); number = page(s, "", FONT_HEAD, std::min(2 * W3 - 10, .82f * gfx::width(FONT_HEAD, s)), -2.9f, 0xFF4A2E08, 0); }
}
void Signs::draw() const {
    if (low.x > .97f) return;
    Look l;
    l.shine = .25f;
    scene::draw(board, boardM, l);
    if (tiles.v) { Look t; t.rim = 0; t.shine = .5f; scene::draw(tiles, boardM, t); }
    for (int s = -1; s <= 1; s += 2) {
        C3D_Mtx m = boardM;
        Mtx_Translate(&m, s * (W1 - 30), -H1, 0, true);
        Mtx_RotateZ(&m, sway2.x - sway.x, true);
        scene::draw(link, m, l);
    }
    scene::draw(plate, plateM, l);
    Look w;
    w.tex = gfx::letters(); w.lit = 0; w.rim = 0;
    if (words[0].ni) scene::draw(words[0], plateM, w);
    if (depth && deep.x < .93f) {
        scene::draw(mark, markM, l);
        C3D_Mtx m = markM;
        Mtx_Translate(&m, 0, H3 - 9.5f, -3.4f, true);
        scene::draw(markWord, m, w);
        m = markM;
        Mtx_Translate(&m, 0, -7.4f, 0, true);
        if (number.ni) scene::draw(number, m, w);
    }
    if (note[0] && tag.x < .9f) {
        C3D_Mtx m = tagM;
        Mtx_Scale(&m, gfx::width(FONT_TEXT, note) / 2 * std::min(1.f, 180 / gfx::width(FONT_TEXT, note)) + 10, 9, 2.2f);
        scene::draw(tagBox, m, l);
        if (label.ni) scene::draw(label, tagM, w);
    }
}
