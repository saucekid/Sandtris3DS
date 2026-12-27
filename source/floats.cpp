#include "floats.h"
#include "shape.h"
#include "signs.h"
#include "works.h"
#include <cmath>
using namespace scene;
namespace {
constexpr float HX = 37.5f, HY = 12, MID = 180, TOP = 36, STEP = 30, WALL = 320;
constexpr u32 INK = 0xFF342606;
constexpr u32 FOAM[4] = {0xFFDC5A22, 0xFF5AD63C, 0xFF1FC6FF, 0xFF2A2ED6}, PALE[4] = {0xFFFFC8A4, 0xFFC4F6B4, 0xFFB4F0FF, 0xFFB8BCFF};
constexpr const char* WORDS[2][4] = {{"HELLO!", "COME ON!", "TOO EASY", "UH-OH..."}, {"GOOD GAME", "ONE MORE!", "TOO EASY", "LUCKY!"}};
constexpr float ASKEW[4] = {.030f, -.022f, .016f, -.036f};               // nobody hangs them up straight
constexpr int EDGE = 30;
V3 wallAt(float px, float py, float z) { return {(px - 160) * z / 320, (100 - py) * z / 320, z}; }
// Straight at one end, round at the other. `in` makes it smaller all round.
void outline(V3 (&p)[EDGE], float in) {
    int n = 0;
    auto arc = [&](float cx, float cy, float r, float from, int steps, float span) {
        for (int k = 0; k < steps; k++) { const float a = from + span * k / (steps - 1); p[n++] = {cx + std::cos(a) * (r - in), cy + std::sin(a) * (r - in), 0}; }
    };
    const float pi = (float)M_PI;
    arc(HX - HY, 0, HY, -pi / 2, 16, pi);
    arc(-HX + 4, HY - 4, 4, pi / 2, 7, pi / 2);
    arc(-HX + 4, -HY + 4, 4, pi, 7, pi / 2);
}
template <class F> Mesh made(F f) {
    std::vector<Vert> v(1200);
    std::vector<u16> i(5000);
    Builder b;
    b.m = {v.data(), i.data(), 0, 0};
    f(b);
    v.resize(b.v); i.resize(b.i);
    return keep(v, i);
}
void face(Builder& b, float in, float z, V3 n, u32 color) {
    V3 p[EDGE];
    outline(p, in);
    const int base = b.v;
    b.m.v[b.v++] = {{0, 0, z}, n, .5f, .5f, color};
    for (V3 q : p) { q.z = z; b.m.v[b.v++] = {q, n, .5f, .5f, color}; }
    for (int k = 0; k < EDGE; k++) for (int e : {0, 1 + k, 1 + (k + 1) % EDGE}) b.m.i[b.i++] = (u16)(base + e);
}
void side(Builder& b, float in0, float z0, float in1, float z1, u32 color) {      // from the front to the back
    V3 p[EDGE], q[EDGE];
    outline(p, in0); outline(q, in1);
    const int base = b.v;
    for (int k = 0; k < EDGE; k++) {
        const V3 t = p[(k + 1) % EDGE] - p[(k + EDGE - 1) % EDGE], out = norm(V3{t.y, -t.x, 0});
        const V3 n = norm(out * (z1 - z0) + V3{0, 0, -1} * (in0 - in1));
        p[k].z = z0; q[k].z = z1;
        b.m.v[b.v++] = {p[k], n, .5f, .5f, color};
        b.m.v[b.v++] = {q[k], n, .5f, .5f, color};
    }
    for (int k = 0; k < EDGE; k++) { const int a = base + k * 2, c = base + (k + 1) % EDGE * 2; for (int e : {a, c, a + 1, c, c + 1, a + 1}) b.m.i[b.i++] = (u16)e; }
}
}

bool Floats::init() {
    for (int k = 0; k < N; k++) {
        board[k] = made([k](Builder& b) {                                 // three layers of foam glued together
            face(b, 1.3f, -4.6f, {0, 0, -1}, FOAM[k]);
            side(b, 1.3f, -4.6f, 0, -3.4f, FOAM[k]);
            side(b, 0, -3.4f, 0, -1.6f, FOAM[k]);
            side(b, 0, -1.6f, 0, 1.6f, PALE[k]);
            side(b, 0, 1.6f, 0, 4, FOAM[k]);
            for (int j = 0; j < 2; j++) b.box({-HX + 3.4f + j * 2.3f, 0, -4.7f}, {.55f, HY - 6 - j * .8f, .6f}, .4f, PALE[k]);      // to grip it by
            b.disc({HX - 6.5f, 0, -4.7f}, 1.9f, INK);                     // the hole it hangs from
        });
        for (int s = 0; s < 2; s++) word[s][k] = lettered(WORDS[s][k], FONT_TEXT, 47, k == 1 || k == 2 ? INK : gfx::WHITE);
        if (!board[k].v) return false;
    }
    ghost = made([](Builder& b) { face(b, -1.2f, 0, {0, 0, -1}, ~0u); });
    pegs = made([](Builder& b) { for (float x : {-22.f, 14.f}) b.ball({x, -HY - 1.8f, -5}, {0, 0, -1}, 1.8f, 1.6f, 0xFFB4A890); });
    return ghost.v && pegs.v;
}
int Floats::at(int x, int y) const {
    if (!up || x < 121 || x > MID + HX) return -1;
    const int k = (int)std::floor((y - TOP + STEP / 2) / STEP);
    return k >= 0 && k < N && drop[k].x > .8f ? k : -1;
}
void Floats::step() {
    wait = up ? wait + 1 : 0;
    for (int k = 0; k < N; k++) {
        if (up && wait > (N - 1 - k) * 7) { gone[k] = 0; drop[k].go(1, .055f, .70f); }
        else if (!up && drop[k].x > 0) {                                  // off the wall, and out at the bottom
            gone[k] = gone[k] * 1.09f + .5f + .12f * k;
            if (gone[k] > 240) { drop[k] = {}; gone[k] = 0; }
        }
        for (int w = 0; w < 2; w++) out[w][k].go(held[w] == k, held[w] == k ? .040f : .028f, .80f);
    }
}
void Floats::draw(const Mii* mii, const V3* feet, const float* yaw, const C3D_Mtx* onto) const {
    auto put = [&](const Mesh& mesh, C3D_Mtx m) {
        Look l;
        l.shine = .06f; l.rim = .15f;
        if (onto) { C3D_Mtx t; Mtx_Multiply(&t, onto, &m); m = t; l.shade(); }
        scene::draw(mesh, m, l);
    };
    for (int w = 0; w < 2; w++) for (int k = 0; k < N; k++) {
        const float u = std::max(0.f, out[w][k].x);
        if (w ? u < .01f : drop[k].x <= 0) continue;
        V3 home = wallAt(MID, TOP + k * STEP, WALL - 5);
        if (!w && !onto && !gone[k]) {                                    // where it belongs
            C3D_Mtx m;
            Mtx_Identity(&m);
            Mtx_Translate(&m, home.x, home.y, WALL - .5f, true);
            const float s = std::min(1.f, drop[k].x * 1.2f);
            Mtx_Scale(&m, s, s, 1);
            Look l;
            l.shade();
            scene::draw(ghost, m, l);
            Mtx_Translate(&m, 0, 0, .5f, true);
            put(pegs, m);
        }
        home.y += w ? 0 : (1 - drop[k].x) * 200 - gone[k];
        if (w) home = wallAt(316, -34, 270);                              // thrown to them, past their face
        V3 hand;
        float roll;
        mii[w].grip(feet[w], Works::SIZE, yaw[w], hand, roll);
        const float arc = std::sin(std::clamp(u, 0.f, 1.f) * (float)M_PI);
        const V3 p = mix(home, hand + V3{0, 7.5f, 1.5f}, u) + V3{0, w ? 0 : arc * 14, -arc * 16};
        C3D_Mtx m;
        Mtx_Identity(&m);
        Mtx_Translate(&m, p.x, p.y, p.z, true);
        Mtx_RotateY(&m, yaw[w] * .85f * u, true);
        Mtx_RotateX(&m, .30f - .12f * u, true);                            // enough to see that it is foam
        Mtx_RotateZ(&m, roll * u + ASKEW[k] * (1 - u) * !w + (w ? 1 - u : 0) * 2.4f - arc * .35f + gone[k] * (w ? 0 : (k & 1 ? .006f : -.008f)), true);
        const float s = 1 - .22f * std::min(u, 1.f);                      // between the hands, which stay in front of it
        Mtx_Scale(&m, s, s, s);
        put(board[k], m);
        if (onto) continue;
        Mtx_Translate(&m, 1, 0, -4.8f, true);
        Look l;
        l.tex = gfx::letters(); l.flat = true; l.lit = l.rim = 0;
        scene::draw(word[set][k], m, l);
    }
}
