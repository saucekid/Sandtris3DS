#pragma once
// Builds round things out of points.
#include "scene.h"
#include <algorithm>

// A round, bending tube through a few points; r is its thickness at each.
struct Builder {
    scene::Mesh m;
    int v = 0, i = 0;
    void tube(const V3* p, const float* r, int n, int sides, u32 color, float deep = 1) {
        if (!m.v) return;
        V3 side = {1, 0, 0};
        const int base = v;
        const bool ring = n > 3 && len(p[n - 1] - p[0]) < .01f;                    // its ends meet: there it runs on in the same direction, or it would show a crack
        for (int j = 0; j < n; j++) {
            const V3 dir = ring && (!j || j == n - 1) ? norm(p[1] - p[n - 2]) : norm(p[std::min(j + 1, n - 1)] - p[std::max(j - 1, 0)]);
            const V3 out = norm(j ? side - dir * dot(side, dir) : std::fabs(dir.x) > .9f ? cross(dir, {0, 0, 1}) : V3{1, 0, 0} - dir * dir.x);
            const V3 back = cross(dir, out);
            side = out;
            const float slope = (r[std::min(j + 1, n - 1)] - r[std::max(j - 1, 0)]) / std::max(.01f, len(p[std::min(j + 1, n - 1)] - p[std::max(j - 1, 0)]));
            for (int k = 0; k < sides; k++) {
                static float cs[25][24], sn[25][24];
                static bool have[25];
                if (!have[sides]) { have[sides] = true; for (int q = 0; q < sides; q++) { cs[sides][q] = std::cos(2 * (float)M_PI * q / sides); sn[sides][q] = std::sin(2 * (float)M_PI * q / sides); } }
                const V3 o = out * cs[sides][k] + back * (sn[sides][k] * deep);
                m.v[v++] = {p[j] + o * r[j], norm(o - dir * slope), .5f, .5f, color};
            }
        }
        for (int j = 0; j < n - 1; j++) for (int k = 0; k < sides; k++) {
            const int a = base + j * sides + k, b = base + j * sides + (k + 1) % sides, c = a + sides, d = b + sides;
            for (int q : {a, b, c, b, d, c}) m.i[i++] = (u16)q;
        }
    }
    // Upper and lower arm or leg as one soft curve; it bends the way of `pole` when the ends come closer than its length.
    void limb(V3 a, V3 b, float length, V3 pole, float ra, float rb, u32 color, float upTo) {
        const V3 d = b - a;
        const float l = std::min(len(d), length * .999f), bend = std::sqrt(length * length - l * l) * .5f;
        const V3 dir = norm(d), way = norm(pole - dir * dot(pole, dir)), mid = (a + b) * .5f + way * (bend * 1.35f);
        V3 p[9];
        float r[9];
        for (int j = 0; j < 9; j++) {
            const float t = j == 0 ? 0 : j == 8 ? upTo : (j - 1) / 6.f * upTo;
            p[j] = mix(mix(a, mid, t), mix(mid, b, t), t);
            r[j] = ra + (rb - ra) * t;
        }
        p[0] = p[1] - norm(p[2] - p[1]) * (ra * .7f); r[0] = .3f;
        p[8] = p[7] + norm(p[7] - p[6]) * (rb * .7f); r[8] = .3f;
        tube(p, r, 9, 8, color);
    }
    void ball(V3 c, V3 dir, float r, float stretch, u32 color) {
        V3 p[6];
        float q[6];
        for (int j = 0; j < 6; j++) { const float a = (float)M_PI * std::clamp(j / 5.f, .03f, .97f); p[j] = c - dir * (std::cos(a) * r * stretch); q[j] = std::sin(a) * r; }
        tube(p, q, 6, 8, color);
    }
    // A box with rounded edges. It is made of six 4 x 4 patches; `slope` lowers the top towards the viewer.
    void box(V3 c, V3 half, float round, u32 color, float slope = 0) {
        const float in[3] = {half.x - round, half.y - round, half.z - round};
        for (int f = 0; f < 6; f++) {
            const int ax = f / 2, u = (ax + 1) % 3, w = (ax + 2) % 3, base = v;
            for (int a = 0; a < 4; a++) for (int d = 0; d < 4; d++) {
                static const float at[4] = {-1, -.001f, .001f, 1};
                float dir[3], q[3];
                dir[ax] = f & 1 ? 1 : -1; dir[u] = a == 0 ? -1 : a == 3 ? 1 : 0; dir[w] = d == 0 ? -1 : d == 3 ? 1 : 0;      // the same direction on both sides of an edge, so it closes
                q[ax] = dir[ax] * in[ax]; q[u] = (at[a] < 0 ? -1 : 1) * in[u]; q[w] = (at[d] < 0 ? -1 : 1) * in[w];
                const V3 n = norm({dir[0], dir[1], dir[2]});
                V3 p = V3{q[0], q[1], q[2]} + n * round;
                if (p.y > 0) p.y += slope * p.z;
                m.v[v++] = {c + p, n, .5f, .5f, color};
            }
            for (int a = 0; a < 3; a++) for (int d = 0; d < 3; d++) { const int k = base + a * 4 + d; for (int e : {k, k + 1, k + 4, k + 1, k + 5, k + 4}) m.i[i++] = (u16)e; }
        }
    }
    void ring(V3 c, float R, float r, int n, u32 color) {              // facing the viewer
        V3 p[40];
        float q[40];
        for (int j = 0; j <= n; j++) { const float a = 2 * (float)M_PI * j / n; p[j] = c + V3{R * std::sin(a), R * std::cos(a), 0}; q[j] = r; }
        tube(p, q, n + 1, 7, color);
    }
    void disc(V3 c, float R, u32 color, V3 n = {0, 0, -1}) {
        const int base = v;
        m.v[v++] = {c, n, .5f, .5f, color};
        for (int j = 0; j < 28; j++) { const float a = 2 * (float)M_PI * j / 28; m.v[v++] = {c + V3{R * std::sin(a), R * std::cos(a), 0}, n, .5f, .5f, color}; }
        for (int j = 0; j < 28; j++) for (int e : {0, 1 + j, 1 + (j + 1) % 28}) m.i[i++] = (u16)(base + e);
    }
};

// A surface turned round the upright axis through (r, y) pairs.
inline void turned(std::vector<scene::Vert>& v, std::vector<u16>& i, const float (*p)[2], int n, u32 color, float face, float bump = 0) {
    constexpr int SIDES = 16;
    const int base = (int)v.size();
    for (int j = 0; j < n; j++) {
        const int a = std::max(0, j - 1), b = std::min(n - 1, j + 1);
        const float dr = p[b][0] - p[a][0], dy = p[b][1] - p[a][1];
        for (int k = 0; k < SIDES; k++) {
            const float t = 2 * (float)M_PI * k / SIDES, c = std::cos(t), s = std::sin(t), lift = bump * std::sin(k * 2.4f + j * 1.9f) * (p[j][0] > 1);
            v.push_back({{p[j][0] * c, p[j][1] + lift, p[j][0] * s}, norm({-dy * c * face, dr * face, -dy * s * face}), .5f, .5f, color});
        }
    }
    for (int j = 0; j < n - 1; j++) for (int k = 0; k < SIDES; k++) {
        const int a = base + j * SIDES + k, b = base + j * SIDES + (k + 1) % SIDES;
        for (int q : {a, b, a + SIDES, b, b + SIDES, a + SIDES}) i.push_back((u16)q);
    }
}
