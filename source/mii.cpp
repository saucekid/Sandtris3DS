#include "mii.h"
#include "audio.h"
#include "selftest.h"
#include "shape.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>

using namespace scene;
namespace {
typedef float Rgb[3];
constexpr Rgb SKIN[6] = {{1, .827, .678}, {1, .714, .42}, {.87, .475, .259}, {1, .667, .549}, {.678, .318, .161}, {.388, .173, .094}};
constexpr Rgb HAIR[8] = {{.118, .102, .094}, {.251, .125, .063}, {.361, .094, .039}, {.486, .227, .078}, {.471, .471, .502}, {.306, .243, .063}, {.533, .345, .094}, {.816, .627, .29}};
constexpr Rgb EYES[6] = {{0, 0, 0}, {.424, .439, .439}, {.4, .235, .173}, {.376, .369, .188}, {.275, .329, .659}, {.22, .439, .345}};
constexpr Rgb GLASS[6] = {{.094, .094, .094}, {.376, .219, .062}, {.658, .062, .031}, {.125, .188, .407}, {.658, .376, 0}, {.47, .439, .407}};
constexpr Rgb LIP[5] = {{.847, .322, .031}, {.941, .047, .031}, {.961, .282, .282}, {.941, .604, .455}, {.549, .314, .251}};
constexpr Rgb LIPIN[5] = {{.51, .188, .094}, {.471, .047, .047}, {.533, .125, .157}, {.863, .471, .314}, {.275, .118, .039}};
constexpr Rgb MOLE = {.16f, .09f, .07f};
constexpr Rgb SHIRT[12] = {{.824, .118, .078}, {1, .431, .098}, {1, .847, .125}, {.471, .824, .125}, {0, .471, .188}, {.039, .282, .706}, {.235, .667, .871},
    {.961, .353, .49}, {.451, .157, .678}, {.282, .22, .094}, {.878, .878, .878}, {.094, .094, .078}};
constexpr Rgb WHITE = {1, 1, 1}, BLACK = {0, 0, 0}, PANTS = {.24, .27, .33}, SHOE = {.17, .19, .24};
constexpr u8 EYE_ROT[62] = {3, 4, 4, 4, 3, 4, 4, 4, 3, 4, 4, 4, 4, 3, 3, 4, 4, 4, 3, 3, 4, 3, 4, 3, 3, 4, 3, 4, 4, 3, 4, 4, 4, 3, 3, 3, 4, 4, 3, 3, 3, 4, 4, 3, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 3, 4, 4, 3, 4, 4};
constexpr u8 BROW_ROT[24] = {6, 6, 5, 7, 6, 7, 6, 7, 4, 7, 6, 8, 5, 5, 6, 6, 7, 7, 6, 6, 5, 6, 7, 5};
constexpr float RAD = (float)M_PI / 180;

u16 u16at(const u8* p) { u16 v; std::memcpy(&v, p, 2); return v; }
u32 u32at(const u8* p) { u32 v; std::memcpy(&v, p, 4); return v; }
s16 s16at(const u8* p) { return (s16)u16at(p); }
float f32at(const u8* p) { float v; std::memcpy(&v, p, 4); return v; }
u32 pack(const Rgb& c) { return C2D_Color32f(c[0], c[1], c[2], 1); }
int morton(int x, int y) { return (x & 1) | (y & 1) << 1 | (x & 2) << 1 | (y & 2) << 2 | (x & 4) << 2 | (y & 4) << 3; }
int inTile(int w, int x, int y) { return (y >> 3) * w * 8 + (x >> 3) * 64 + morton(x & 7, y & 7); }

bool upload(C3D_Tex& t, const std::vector<u32>& px, int w, int h) {           // px: 0xAABBGGRR, top row first
    if (!C3D_TexInit(&t, w, h, GPU_RGBA8)) return false;
    C3D_TexSetFilter(&t, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetWrap(&t, GPU_MIRRORED_REPEAT, GPU_MIRRORED_REPEAT);             // of what is the same on both sides, like glasses, the console may keep only one half. A whole one looks as it would clamped
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) ((u32*)t.data)[inTile(w, x, y)] = __builtin_bswap32(px[y * w + x]);
    C3D_TexFlush(&t);
    return true;
}

// A model of the parts file: positions in 1/256, normals too, texture coordinates in 1/8192.
bool model(const MiiParts& P, const u8* p, int prefix, u32 color, std::vector<Vert>& v, std::vector<u16>& idx) {
    if (!p) return false;
    const u8* end = P.end();                                                  // the console's own file has never been seen here: trust none of its counts
    if (end - p < prefix + 8) return false;
    p += prefix;
    const int C = u16at(p), N = u16at(p + 2), T = u16at(p + 4);
    if (!C || C > 4096) return false;
    const u8* q = p + 8;
    if (end - q < C * (6 + (N == C) * 6 + (T == C) * 4) + (N == 1) * 6 + (T == 1) * 4 + 4) return false;
    v.resize(C);
    for (Vert& e : v) {
        e.p = {s16at(q) / 256.f, s16at(q + 2) / 256.f, s16at(q + 4) / 256.f}; q += 6;
        if (N == C) { e.n = {s16at(q) / 256.f, s16at(q + 2) / 256.f, s16at(q + 4) / 256.f}; q += 6; }
        if (T == C) { e.u = s16at(q) / 8192.f; e.v = s16at(q + 2) / 8192.f; q += 4; }
        e.c = color;
    }
    if (N == 1) { for (Vert& e : v) e.n = {s16at(q) / 256.f, s16at(q + 2) / 256.f, s16at(q + 4) / 256.f}; q += 6; }
    if (T == 1) { for (Vert& e : v) { e.u = s16at(q) / 8192.f; e.v = s16at(q + 2) / 8192.f; } q += 4; }
    const int J = u16at(q + 2);
    if (end - q < 4 + J) return false;
    idx.assign(q + 4, q + 4 + J);
    for (u16 i : idx) if (i >= C) return false;
    return J >= 3;
}
}

u32 shirtColor(int i) { return pack(SHIRT[std::clamp(i, 0, 11)]); }
MiiLook MiiLook::of(const MiiData& d) {
    MiiLook l;
    l.face = d.face_style.shape; l.skin = d.face_style.skinColor; l.wrinkle = d.face_details.wrinkles; l.makeup = d.face_details.makeup;
    l.hair = d.hair_style; l.hairColor = d.hair_details.color; l.hairFlip = d.hair_details.flip;
    l.eye = d.eye_details.style; l.eyeColor = d.eye_details.color; l.eyeSize = d.eye_details.scale; l.eyeTall = d.eye_details.yscale;
    l.eyeTurn = d.eye_details.rotation; l.eyeX = d.eye_details.xspacing; l.eyeY = d.eye_details.yposition;
    // The eyebrows are read by hand: libctru 2.x's struct leaves out the spare bit before their spacing and height.
    u32 e;
    std::memcpy(&e, (const u8*)&d + 0x38, 4);
    l.brow = e & 31; l.browColor = e >> 5 & 7; l.browSize = e >> 8 & 15; l.browTall = e >> 12 & 7; l.browTurn = e >> 16 & 15; l.browX = e >> 21 & 15; l.browY = e >> 25 & 31;
    l.nose = d.nose_details.style; l.noseSize = d.nose_details.scale; l.noseY = d.nose_details.yposition;
    l.mouth = d.mouth_details.style; l.mouthColor = d.mouth_details.color; l.mouthSize = d.mouth_details.scale; l.mouthTall = d.mouth_details.yscale;
    l.mouthY = d.mustache_details.mouth_yposition; l.mustache = d.mustache_details.mustache_style;
    l.mustacheSize = d.beard_details.scale; l.mustacheY = d.beard_details.ypos;       // so named in libctru, but they are the mustache's
    l.mole = d.mole_details.enable; l.moleSize = d.mole_details.scale; l.moleX = d.mole_details.xpos; l.moleY = d.mole_details.ypos;
    l.beard = std::min<u8>(d.beard_details.style, 5); l.beardColor = d.beard_details.color;
    l.glasses = d.glasses_details.style; l.glassesColor = d.glasses_details.color; l.glassesSize = d.glasses_details.scale; l.glassesY = d.glasses_details.ypos;
    l.shirt = d.mii_details.shirt_color; l.tall = std::min<u8>(d.height, 127); l.wide = std::min<u8>(d.width, 127);
    // anything out of range would read past a colour table
    l.skin = std::min<u8>(l.skin, 5); l.hairColor &= 7; l.browColor &= 7; l.beardColor &= 7; l.eyeColor = std::min<u8>(l.eyeColor, 5);
    l.mouthColor = std::min<u8>(l.mouthColor, 4); l.glassesColor = std::min<u8>(l.glassesColor, 5); l.shirt = std::min<u8>(l.shirt, 11);
    l.hair = std::min<u8>(l.hair, MiiParts::STYLES - 1);
    l.eye = std::min<u8>(l.eye, 61); l.brow = std::min<u8>(l.brow, 23);
    return l;
}

bool MiiParts::read(const char* path) {
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    long n = std::ftell(f);
    std::rewind(f);
    bool ok = n > 84 && n < 0x200000;
    if (ok) { d.resize(n); ok = std::fread(d.data(), 1, n, f) == (size_t)n && u16at(d.data()) == 20; }
    std::fclose(f);
    if (!ok) d.clear();
    return ok;
}
bool MiiParts::open() {
#ifdef SELFTEST
    if (read("sdmc:/sandtris/parts-test.dat")) { real = true; order(); return true; }      // tools/hairorder.py: ours, put in the order of the console's
#endif
    // The face library keeps its parts in a system title of its own; they are only ever read from there.
    if (R_SUCCEEDED(romfsMountFromTitle(0x0004009B00010202ULL, MEDIATYPE_NAND, "faces"))) {
        real = read("faces:/CFL_Res.dat");
        const u8* face = item(2, 0);
        real = real && face && u16at(face + 36) > 16;              // emulators carry a dummy whose faces are plain squares
        romfsUnmount("faces");
    }
    if (real) order();
    return real || read("romfs:/parts.dat");
}
// Every hairstyle is there twice: as it is, and pressed flat for under a hat, which leaves the top of a head bare. Nobody has written
// down whether the two lie side by side or in two halves, nor which comes first, so the file is asked. A cap has a picture only for the
// styles that have a cap; the two of a style hang down equally far; and the one for under a hat is lower at the top.
void MiiParts::order() {
    float top[2 * STYLES], low[2 * STYLES];
    std::vector<Vert> v;
    std::vector<u16> idx;
    for (int i = 0; i < 2 * STYLES; i++) {
        top[i] = low[i] = 0;
        if (!model(*this, item(5, i), 72, 0, v, idx)) continue;
        top[i] = -999; low[i] = 999;
        for (u16 k : idx) { top[i] = std::max(top[i], v[k].p.y); low[i] = std::min(low[i], v[k].p.y); }
    }
    int caps[2] = {}, higher[2] = {};
    float hang[2] = {};
    for (int way = 0; way < 2; way++) for (int s = 0; s < STYLES; s++) {
        const int a = way ? s * 2 : s, b = way ? s * 2 + 1 : s + STYLES;
        caps[way] += (item(1, a) || item(1, b)) == (item(9, s) != nullptr);
        if (!item(5, a) || !item(5, b)) continue;
        hang[way] += std::fabs(low[a] - low[b]);
        higher[way] += (top[a] > top[b] + .1f) - (top[b] > top[a] + .1f);
    }
    pairs = std::abs(caps[0] - caps[1]) > 2 ? caps[1] > caps[0] : hang[1] < hang[0];
    second = higher[pairs] < 0;
    std::snprintf(note, sizeof note, "hair: caps %d/%d, ends %.0f/%.0f, tops %d/%d: %s, the %s is worn", caps[0], caps[1], hang[0], hang[1], higher[0], higher[1], pairs ? "side by side" : "in halves", second ? "second" : "first");
    test::log("%s", note);
}
int MiiParts::hair(int style) const { return !real ? style : pairs ? style * 2 + second : style + second * STYLES; }
const u8* MiiParts::item(int s, int i) const {
    if (d.empty() || s >= 20) return nullptr;
    const u32 o = u32at(&d[4 + 4 * s]);
    if (o + 8 > d.size()) return nullptr;
    const int n = u16at(&d[o]);
    if (i < 0 || i >= n || o + 8 + 4 * (n + 1) > d.size()) return nullptr;
    auto at = [&](int k) { return u32at(&d[o + 4 + 4 * k]); };
    if (at(i) >> 22) i = (int)(at(i) >> 22) - 1;
    if (i < 0 || i >= n) return nullptr;
    const u32 a = at(i) & 0x3FFFFF, b = at(i + 1) & 0x3FFFFF, base = o + 4 + 4 * (n + 1);
    return b > a && base + b <= d.size() ? &d[base + a] : nullptr;
}
// Plain intensity becomes the alpha of white, so that a part with one colour looks the same whichever format it came in.
bool MiiParts::texture(int s, int i, std::vector<u32>& out, int& w, int& h, bool whole) const {
    const u8* p = item(s, i);
    if (!p) return false;
    w = u16at(p); h = u16at(p + 2);
    const int fmt = p[5];
    if (w < 1 || h < 1 || w > 256 || h > 256) return false;
    int W = 8, H = 8;                                                         // it is stored filled up to a power of two
    while (W < w) W *= 2;
    while (H < h) H *= 2;
    if (whole) { w = W; h = H; }
    static constexpr u8 BITS[12] = {4, 8, 4, 8, 8, 16, 16, 16, 24, 16, 16, 32};
    if (fmt > 11 || end() - p < 8 + W * H * BITS[fmt] / 8) return false;
    p += 8;
    out.assign(w * h, 0);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        const int k = inTile(W, x, y);
        auto nib = [&] { return (u32)(p[k >> 1] >> (k & 1) * 4 & 15) * 17; };
        const u32 v = fmt >= 4 && fmt <= 10 && fmt != 8 ? (fmt == 4 ? p[k] : u16at(p + k * 2)) : 0;
        auto rgba = [](u32 r, u32 g, u32 b, u32 a) { return r | g << 8 | b << 16 | a << 24; };
        u32 c;
        switch (fmt) {
            case 0: c = nib() << 24 | 0xFFFFFF; break;
            case 1: c = (u32)p[k] << 24 | 0xFFFFFF; break;
            case 2: c = nib() << 24 | 0xFFFFFF; break;
            case 3: c = (u32)p[k] << 24 | 0xFFFFFF; break;
            case 4: c = (v >> 4) * 17 * 0x010101 | (v & 15) * 17 << 24; break;
            case 5: c = (v >> 8) * 0x010101 | (v & 255) << 24; break;
            case 6: c = rgba(v >> 8, v & 255, 0, 255); break;
            case 7: c = rgba((v >> 11) * 255 / 31, (v >> 5 & 63) * 255 / 63, (v & 31) * 255 / 31, 255); break;
            case 8: c = rgba(p[k * 3 + 2], p[k * 3 + 1], p[k * 3], 255); break;
            case 9: c = rgba((v >> 11) * 255 / 31, (v >> 6 & 31) * 255 / 31, (v >> 1 & 31) * 255 / 31, v & 1 ? 255 : 0); break;
            case 10: c = rgba((v >> 12) * 17, (v >> 8 & 15) * 17, (v >> 4 & 15) * 17, (v & 15) * 17); break;
            case 11: c = __builtin_bswap32(u32at(p + k * 4)); break;
            default: return false;
        }
        out[y * w + x] = c;
    }
    return true;
}

// Eyes, brows, mouth and moustache on one transparent sheet, 64 units wide. Of a pair, the inner end is the right edge of the picture,
// and turning lifts the outer end.
// How a face differs from its owner's own: other eyes, how wide open, the brows (degrees that their inner ends go up, and how far up they are), another mouth.
// The mouths below 0 are drawn here, one stroke each, so they mean the same on every console.
enum { FLAT = -5, OH, FROWN, GRIN, KEEP };
static constexpr struct { int eye; float open, tilt, lift; int mouth; } FACE[] = {
    {KEEP, 1, 0, 0, KEEP}, {26, 1, 0, 0, KEEP}, {60, 1, 0, 2, 22}, {KEEP, 1, 0, 1, GRIN}, {KEEP, .94f, 24, 1.2f, FROWN}, {KEEP, .80f, -20, -1.6f, FLAT}, {KEEP, 1.26f, 6, 3.4f, OH}, {KEEP, .9f, 10, 2.4f, FLAT}, {KEEP, .56f, -4, .6f, GRIN}};
void Mii::mask(const MiiParts& P, Face face) {
    const auto& way = FACE[face];
    C3D_Tex& out = masks[face];
    constexpr int R = 128;
    static float px[R * R][4];
    std::memset(px, 0, sizeof px);
    std::vector<u32> t;
    int tw, th;
    auto put = [&](int sec, int id, float x, float y, float w, float h, float deg, int side, const Rgb& r, const Rgb& g, const Rgb& b) {
        if (sec >= 0 && !P.texture(sec, id, t, tw, th)) return;                  // below 0: what lies in t already
        if (&r == &g && &g == &b) for (u32& e : t) e = (e & 0xFF000000) | 0xFF;       // one colour: only the shape counts
        const float a = -deg * RAD * side, c = std::cos(a), s = std::sin(a), reach = side ? std::sqrt(w * w + h * h / 4) : std::sqrt(w * w + h * h) / 2;
        const int x0 = std::max(0, (int)((x - reach) * R / 64)), x1 = std::min(R, (int)((x + reach) * R / 64) + 1);
        const int y0 = std::max(0, (int)((y - reach) * R / 64)), y1 = std::min(R, (int)((y + reach) * R / 64) + 1);
        for (int Y = y0; Y < y1; Y++) for (int X = x0; X < x1; X++) {
            const float dx = ((X + .5f) * 64 / R - x) / .88961464f, dy = ((Y + .5f) * 64 / R - y) / .9276675f;
            const float rx = dx * c + dy * s, ry = -dx * s + dy * c;
            const float u = side ? 1 - rx / w * side : rx / w + .5f, v = ry / h + .5f;
            if (u <= 0 || u >= 1 || v <= 0 || v >= 1) continue;
            const float fx = u * tw - .5f, fy = v * th - .5f;
            const int ix = (int)std::floor(fx), iy = (int)std::floor(fy);
            float q[4] = {};
            for (int k = 0; k < 4; k++) {
                const int sx = std::clamp(ix + (k & 1), 0, tw - 1), sy = std::clamp(iy + (k >> 1), 0, th - 1);
                const float wt = (k & 1 ? fx - ix : 1 - fx + ix) * (k >> 1 ? fy - iy : 1 - fy + iy);
                const u32 e = t[sy * tw + sx];
                const float al = (e >> 24) / 255.f * wt;
                q[3] += al;
                for (int j = 0; j < 3; j++) q[j] += (e >> 8 * j & 255) / 255.f * wt;
            }
            if (q[3] <= .003f) continue;
            const float al = std::min(1.f, q[3]);
            float* o = px[Y * R + X];
            for (int j = 0; j < 3; j++) {
                const float col = std::min(1.f, (q[0] * r[j] + q[1] * g[j] + q[2] * b[j]) / al);
                o[j] = col * al + o[j] * (1 - al);                              // premultiplied here, undone below
            }
            o[3] = al + o[3] * (1 - al);
        }
    };
    const MiiLook& m = look;
    auto high = [](float p) { return p * 1.0760943f + 4.629278f; };
    const Rgb& hc = HAIR[m.browColor];
    float k = .4f * m.mouthSize + 1, ky = k * (.12f * m.mouthTall + .64f);
    const Rgb& bc = HAIR[m.beardColor];
    const float mk = .4f * m.mustacheSize + 1;
    // from the bottom up: mole, eyes, brows, mouth, and the moustache over all of them
    auto lips = [&] {
    k = .4f * m.mouthSize + 1; ky = k * (.12f * m.mouthTall + .64f);
    if (way.mouth < KEEP) {
        const Rgb& ink = way.mouth == OH ? LIPIN[m.mouthColor] : BLACK;         // a mouth that is a line is black, as the console's are
        tw = th = 32; t.assign(32 * 32, 0);
        for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
            const float u = x - 15.5f, v = y - 15.5f;
            float d = 9;                                                        // how far from the stroke
            if (way.mouth == GRIN) d = std::fabs(u) < 13 ? std::fabs(v + 4 - 8.5f * (1 - u * u / 169)) : 9;
            if (way.mouth == FROWN) d = std::fabs(u) < 11 ? std::fabs(v - 5 + 7.5f * (1 - u * u / 121)) : 9;
            if (way.mouth == FLAT) d = std::fabs(u) < 10 ? std::fabs(v + .08f * u) : 9;
            if (way.mouth == OH) d = (std::sqrt(u * u / 42 + v * v / 110) - 1) * 7 + 2;
            t[y * 32 + x] = (u32)(std::clamp(2.9f - d, 0.f, 1.f) * 255) << 24 | 0xFF;
        }
        put(-1, 0, 32, high(m.mouthY) + 24.629572f, 6.1875f * std::max(k, 2.2f), 4.5f * std::max(ky, 2.2f), 0, 0, ink, ink, ink);
    } else put(17, way.mouth == KEEP ? m.mouth : way.mouth, 32, high(m.mouthY) + 24.629572f, 6.1875f * k, 4.5f * ky, 0, 0, LIP[m.mouthColor], LIPIN[m.mouthColor], WHITE);
    if (m.mustache) for (int s : {-1, 1}) put(18, m.mustache, 32, m.mustacheY * 1.0760943f + 31.763554f, 4.5f * mk, 9 * mk, 0, s, bc, bc, bc);
    };
    auto brows = [&] {
    k = .4f * m.browSize + 1; ky = k * (.12f * m.browTall + .64f);
    for (int s : {-1, 1}) put(11, m.brow, 32 + s * m.browX * .88961464f, high(m.browY - way.lift) + 11.920528f, 5.0625f * k, 4.5f * ky, (m.browTurn + 32 - BROW_ROT[m.brow]) % 32 * 11.25f - way.tilt, s, hc, hc, hc);
    };
    if (m.mole) { const float z = .4f * m.moleSize + 1; put(16, 1, 17.766165f + m.moleX * 1.7792293f, 17.95986f + m.moleY * 1.0760943f, z, z, 0, 0, MOLE, MOLE, MOLE); }
    k = .4f * m.eyeSize + 1; ky = k * (.12f * m.eyeTall + .64f);
    // eyes that are always shut, or always smile, cannot look worried or surprised: for that they open
    const bool shut = m.eye == 14 || m.eye == 21 || m.eye == 23 || m.eye == 26 || m.eye == 47 || m.eye == 60;
    const int eye = way.eye != KEEP ? way.eye : shut && (face == WORRY || face == FIERCE || face == WOW || face == DOUBT) ? 2 : m.eye;
    const bool own = eye == m.eye;
    for (int s : {-1, 1}) put(10, eye, 32 + s * m.eyeX * .88961464f, high(m.eyeY) + 13.822246f, 5.34375f * k, own || way.eye == KEEP ? 4.5f * ky * way.open : std::max(4.5f * ky, 9.f), (m.eyeTurn + 32 - EYE_ROT[m.eye]) % 32 * 11.25f, s, BLACK, WHITE, EYES[m.eyeColor]);
    brows();
    lips();
    std::vector<u32> o(R * R);
    for (int i = 0; i < R * R; i++) {
        const float a = px[i][3];
        float c[3];
        for (int j = 0; j < 3; j++) c[j] = a > 0 ? px[i][j] / a : 0;
        if (a <= 0)                                                             // clear pixels borrow a colour, or lines get dark edges
            for (int n : {i - 1, i + 1, i - R, i + R}) if (n >= 0 && n < R * R && px[n][3] > .1f) { for (int j = 0; j < 3; j++) c[j] = px[n][j] / px[n][3]; break; }
        o[i] = C2D_Color32f(c[0], c[1], c[2], a);
    }
    upload(out, o, R, R);
}

bool Mii::make(const MiiParts& P, const MiiLook& l) {
    if (made && !std::memcmp(&look, &l, sizeof l)) return true;
    if (made) {
        for (Part& p : head) scene::drop(p.m);
        for (auto& t : masks) scene::drop(t);
        for (auto& t : extra) scene::drop(t);
        head.clear();
        nextra = 0;
    }
    look = l;
    made = true;
    // the console's own rule for height and build, measured against somebody in the middle of both
    sx = (l.wide * (l.tall * .003671875f + .4f) / 128 + l.tall * .001796875f + .4f) / .8325f;
    sy = (l.tall * .006015625f + .5f) / .885f;
    mask(P, OWN);
    from = &P; todo = 2;
    blink = std::max(blink, 30);
    std::vector<Vert> v;
    std::vector<u16> i;
    const u8* f = P.item(2, l.face);
    if (!model(P, f, 36, pack(SKIN[l.skin]), v, i)) return false;
    V3 lo = {99, 99, 99}, hi = {-99, -99, -99};                                  // how big this head is, for the hands to keep clear of
    for (const Vert& e : v) { lo = {std::min(lo.x, e.p.x), std::min(lo.y, e.p.y), std::min(lo.z, e.p.z)}; hi = {std::max(hi.x, e.p.x), std::max(hi.y, e.p.y), std::max(hi.z, e.p.z)}; }
    skull = {(hi.x - lo.x) / 2 + 2, (hi.y - lo.y) / 2 + 1, (hi.z - lo.z) / 2 + 2};
    skullY = (hi.y + lo.y) / 2;
    test::log("head %.0f x %.0f x %.0f, middle %.0f", skull.x * 2, skull.y * 2, skull.z * 2, skullY);
    const V3 hairAt = {f32at(f), f32at(f + 4), f32at(f + 8)}, noseAt = {f32at(f + 12), f32at(f + 16), f32at(f + 20)}, beardAt = {f32at(f + 24), f32at(f + 28), f32at(f + 32)};
    eyeAt = noseAt.y + 6 + (12 - l.eyeY) * 1.5f; eyeWide = std::clamp(7 + l.eyeX * 2.2f, 9.5f, 15.f);
    head.push_back({keep(v, i), nullptr, {}});
    auto sheet = [&](int sec, int id) -> C3D_Tex* {
        std::vector<u32> t;
        int w, h;
        if (nextra == 6 || id < 0 || !P.texture(sec, id, t, w, h, true)) return nullptr;
        if (sec == 12) for (u32& c : t) c = (c & 0xFF000000) | (pack(HAIR[l.beardColor]) & 0xFFFFFF);
        if (sec == 13 || sec == 19) for (u32& c : t) c &= 0xFF000000;             // the lines of a face and a nose are black
        if (sec == 9) {                                                         // a cap is solid: the picture only says how bright the cloth is
            const bool thin = P.item(sec, id)[5] < 4;
            for (u32& c : t) { const u32 k = thin ? c >> 24 : c & 255; c = 0xFF000000 | k * 0x010101; }
        }
        if (sec == 15) for (u32& c : t) {                                       // spectacles take their colour; clear glass stays clear
            const bool two = P.item(sec, id)[5] == 6;                            // two plain channels: how solid it is, and how bright
            const u32 al = two ? c & 255 : c >> 24, lum = two ? c >> 8 & 255 : c & 255;
            u32 o = al << 24;
            for (int j = 0; j < 3; j++) o |= (u32)((al > 229 && !two ? 255 : al ? lum : 255) * GLASS[l.glassesColor][j]) << 8 * j;      // where there is nothing it has the colour of the frame, or the frame gets a dark edge
            c = o;
        }
        return upload(extra[nextra], t, w, h) ? &extra[nextra++] : nullptr;
    };
    for (auto [sec, id] : {std::pair{14, (int)l.makeup}, std::pair{13, (int)l.wrinkle}, std::pair{12, l.beard > 3 ? l.beard - 3 : 0}})
        if (C3D_Tex* t = id ? sheet(sec, id) : nullptr) { for (Vert& e : v) e.c = ~0u; head.push_back({keep(v, i), t, {0, 0, .12f}}); }
    // hair, the scalp that shows where it parts, and what is worn in it: a hat or a ribbon in the favourite colour
    const V3 way = {l.hairFlip ? -1.f : 1.f, 1, 1};
    const int h = P.hair(l.hair);
    hairV.clear(); hairI.clear(); shell.clear(); netted = false; nets = 0;
    auto lies = [&](V3 to) { for (u16 k : i) shell.push_back({v[k].p.x * (to.x == hairAt.x && to.y == hairAt.y ? way.x : 1) + to.x, v[k].p.y + to.y, v[k].p.z + to.z}); };
    lies({0, 0, 0});
    bare = shell.size();
    if (model(P, P.item(5, h), 72, pack(HAIR[l.hairColor]), v, i)) {
        if (!P.real) for (Vert& e : v) {                                          // our hair is cut for one head: on a broader one the skin would come through
            const V3 o = V3{e.p.x * way.x + hairAt.x, e.p.y + hairAt.y - skullY, e.p.z + hairAt.z};
            const float far = len(o), skin = reach({0, skullY, 0}, norm(o), true) + 3.2f;
            if (far > 5 && far < skin) { const V3 k = o * (skin / far); e.p = {(k.x - hairAt.x) * way.x, k.y + skullY - hairAt.y, k.z - hairAt.z}; }
        }
        head.push_back({keep(v, i), nullptr, hairAt, way, true, true, true});
        lies(hairAt);
        hairV = v; hairI = i;
        for (Vert& e : hairV) { e.p = {e.p.x * way.x + hairAt.x, e.p.y + hairAt.y, e.p.z + hairAt.z}; e.n.x *= way.x; }
    }
    if (model(P, P.item(3, h), 0, pack(SKIN[l.skin]), v, i)) {                  // on a console most of the forehead is this piece, and it lies over the face: what is worn has to clear it. It goes with the hair under a hat, unless the head is bald: then it is the crown
        head.push_back({keep(v, i), nullptr, hairAt, way, true, false, true});
        const size_t scalp = head.size() - 1;
        std::vector<V3> brow;
        brow.reserve(i.size());
        for (u16 k : i) brow.push_back({v[k].p.x * way.x + hairAt.x, v[k].p.y + hairAt.y, v[k].p.z + hairAt.z});
        shell.insert(shell.begin() + bare, brow.begin(), brow.end());
        bare += brow.size();
        const V3 mid = {0, eyeAt + 8, 0};
        int open = 0;
        for (int q = 0; q < 8; q++) { const V3 d = norm({.45f * std::sin(q * .785f + .2f), 1, .45f * std::cos(q * .785f + .2f)}); open += reach(mid, d) <= reach(mid, d, true) + .3f; }
        head[scalp].locks = open < 5;
    }
    {                                                                           // on a console the face may end at the forehead, and that piece makes up the rest: the size of the head is that of both
        lo = {99, 99, 99}; hi = {-99, -99, -99};
        for (size_t k = 0; k < bare; k++) { const V3 p = shell[k]; lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)}; }
        float locks = -99;                                                      // and where neither has a crown, the hair closes it: a head is about a fifth taller than it is wide
        for (size_t k = bare; k < shell.size(); k++) if (std::fabs(shell[k].x) < 12) locks = std::max(locks, shell[k].y);
        hi.y = std::max(hi.y, std::min(locks - 3, lo.y + 1.18f * (hi.x - lo.x)));
        skull = {(hi.x - lo.x) / 2 + 2, (hi.y - lo.y) / 2 + 1, (hi.z - lo.z) / 2 + 2};
        skullY = (hi.y + lo.y) / 2;
        this->locks = {};
        for (size_t k = bare; k < shell.size(); k++) this->locks = {std::max(this->locks.x, std::fabs(shell[k].x) + 1), std::max(this->locks.y, skullY - shell[k].y), 0};
        test::log("with its forehead %.0f x %.0f x %.0f, middle %.0f", skull.x * 2, skull.y * 2, skull.z * 2, skullY);
    }
    if (model(P, P.item(1, h), 0, pack(SHIRT[l.shirt]), v, i))
        if (C3D_Tex* t = sheet(9, l.hair); t || !P.real) { head.push_back({keep(v, i), t, hairAt, way, true, false, true}); lies(hairAt); }      // ours has no picture
    if (l.beard && l.beard < 4 && model(P, P.item(0, l.beard), 0, pack(HAIR[l.beardColor]), v, i)) head.push_back({keep(v, i), nullptr, beardAt});
    if (model(P, P.item(8, l.nose), 0, pack(SKIN[l.skin]), v, i)) {
        const float s = .175f * l.noseSize + .4f;
        head.push_back({keep(v, i), nullptr, noseIs = noseAt + V3{0, (l.noseY - 8) * -1.5f, 0}, {s, s, s}});
        head.back().nose = true;
    }
    if (model(P, P.item(6, l.face), 0, ~0u, v, i)) head.push_back({keep(v, i), &masks[0], {0, 0, .3f}, {1, 1, 1}, false});
    if (model(P, P.item(7, l.nose), 0, ~0u, v, i)) {                            // the line that gives a nose its edge
        const float s = .175f * l.noseSize + .4f;
        if (!P.real && v.size() == 4) {                                         // ours: laid over the tip, or it stands off the nose from the side
            const V3 a = v[0].p, b = v[3].p;
            v.clear(); i.clear();
            for (int y = 0; y < 5; y++) for (int x = 0; x < 5; x++) {
                const V3 p = {a.x + (b.x - a.x) * x / 4, a.y + (b.y - a.y) * y / 4, 0};
                v.push_back({{p.x, p.y, a.z - .9f - (p.x * p.x + (p.y + 2) * (p.y + 2)) * .055f}, {0, 0, 1}, x / 4.f, 1 - y / 4.f, ~0u});
                if (x < 4 && y < 4) for (int e : {0, 5, 1, 1, 5, 6}) i.push_back((u16)(y * 5 + x + e));
            }
        }
        if (C3D_Tex* t = sheet(19, l.nose)) head.push_back({keep(v, i), t, noseAt + V3{0, (l.noseY - 8) * -1.5f, 0}, {s, s, s}, false}), head.back().nose = true;
    }
    if (l.glasses && model(P, P.item(4, 0), 0, ~0u, v, i)) {
        const float s = .15f * l.glassesSize + .4f;
        const V3 at = noseAt + V3{0, (l.glassesY - 11) * -1.5f + 5, 2.f};
        if (C3D_Tex* t = sheet(15, l.glasses)) {
            if (P.real) head.push_back({keep(v, i), t, at, {s, s, s}, false, false, false, true});
            else {                                                              // ours: bent round the face, and held by the ears
                constexpr int N = 12;
                const float w = 31 * s, h = 25 * s;
                auto bend = [&](float x) { return -x * x * .0075f / s; };
                float front = -99;                                              // so far out that nothing of the face comes through
                for (int k = 0; k <= 8; k++) for (int j = -2; j <= 2; j++) {
                    const float x = (k / 4.f - 1) * w * .9f, y = at.y + j * h * .2f;
                    float z = -99;
                    for (size_t q = 0; q + 2 < shell.size(); q += 3) {
                        const V3 a = shell[q], b = shell[q + 1], c = shell[q + 2];
                        const float d = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
                        if (std::fabs(d) < 1e-4f) continue;
                        const float m = ((x - a.x) * (c.y - a.y) - (c.x - a.x) * (y - a.y)) / d, n = ((b.x - a.x) * (y - a.y) - (x - a.x) * (b.y - a.y)) / d;
                        if (m >= 0 && n >= 0 && m + n <= 1) z = std::max(z, a.z + (b.z - a.z) * m + (c.z - a.z) * n);
                    }
                    front = std::max(front, z - bend(x));
                }
                front = std::min(std::max(front + 1.6f, at.z - 1), at.z + 6);
                v.clear(); i.clear();
                for (int k = 0; k <= N; k++) for (int j = 0; j < 2; j++) {
                    const float x = (2.f * k / N - 1) * w;
                    v.push_back({{x, at.y + (j ? -h : h), front + bend(x)}, {0, 0, 1}, (float)k / N, 1.f - j, ~0u});
                }
                for (int k = 0; k < N; k++) for (int e : {0, 1, 2, 2, 1, 3}) i.push_back((u16)(k * 2 + e));
                head.push_back({keep(v, i), t, {}, {1, 1, 1}, false, false, false, true});
                std::vector<Vert> av(200); std::vector<u16> ai(900);
                Builder b; b.m = {av.data(), ai.data(), 0, 0};
                for (int q = -1; q <= 1; q += 2) {
                    const float x = q * w * .89f, y = at.y + h * .12f, ear = q * std::max(skull.x - 1.5f, 10.f);
                    const V3 p[5] = {{x, y, front + bend(x) - .3f}, {x + (ear - x) * .25f, y, front + bend(x) - 4}, {ear, y, skull.z * .30f}, {ear, y - .5f, -1}, {ear * .97f, y - 5, -6}};
                    const float r[5] = {1.5f, 1.4f, 1.2f, 1.2f, .8f};
                    b.tube(p, r, 5, 5, pack(GLASS[l.glassesColor]), .8f);
                }
                av.resize(b.v); ai.resize(b.i);
                head.push_back({keep(av, ai), nullptr, {}, {1, 1, 1}, true, false, false, true});
            }
        }
    }
    noseIs = noseAt + V3{0, (l.noseY - 8) * -1.5f, 0};
    hip[1].x = -40;
    static const V3 h0[2] = {{-22, -37, 9}, {28, -31, 2}}, f0[2] = {{-7, -78, 5}, {13, -77, -1}};
    for (int s = 0; s < 2; s++) { hand[s][0].x = h0[s].x; hand[s][1].x = h0[s].y; hand[s][2].x = h0[s].z; foot[s][0].x = f0[s].x; foot[s][1].x = f0[s].y; foot[s][2].x = f0[s].z; }
    t = std::rand() % 400;
    return true;
}

bool chooseMii(MiiData& out) {
    static MiiSelectorConf conf;
    static MiiSelectorReturn got;
    miiSelectorInit(&conf);
    miiSelectorSetTitle(&conf, "Who's playing?");
    miiSelectorSetOptions(&conf, MIISELECTOR_CANCEL | MIISELECTOR_GUESTS);
    miiSelectorLaunch(&conf, &got);
    if (got.no_mii_selected || !miiSelectorChecksumIsValid(&got)) return false;
    out = got.mii;
    return true;
}
MiiLook lookOf(const void* p) {
    MiiData d;
    std::memcpy(&d, p, sizeof d);
    return d.version == 3 ? MiiLook::of(d) : MiiLook{};
}
const MiiData& regular(int i) {
    static MiiData all[REGULARS];
    static bool have = false;
    if (!have) {
        have = true;
        std::memset(all, 0, sizeof all);
        if (FILE* f = std::fopen("romfs:/miis.bin", "rb")) { if (std::fread(all, sizeof(MiiData), REGULARS, f) != REGULARS) test::log("miis.bin is short"); std::fclose(f); }
    }
    return all[std::clamp(i, 0, REGULARS - 1)];
}

void Mii::poke(Spot where, float side) {
    if (sulk) { hip[0].v -= side * .5f; sulk = std::min(sulk + 25, 150); return; }           // it feels that, but will not look
    spot = where; from_ = side;
    felt = where == BELLY ? 46 : where == HEAD ? 58 : 34;
    fedUp += 100;
    if (fedUp > 480) { sulk = 150; fedUp = felt = 0; hop(1.3f); return; }
    if (where == HEAD) { turn[0].v -= side * 7; turn[2].v += side * 5; turn[1].v += 2; hip[0].v -= side * .7f; }
    else if (where == BELLY) { bow.v += 5; squash.v -= .035f; hip[0].v -= side * 1.1f; }
    else { hop(1.9f); hip[0].v -= side * .6f; }
}

void Mii::update() {
    if (todo == 2) mask(*from, SHUT);                 // eyes shut
    if (todo == 1) mask(*from, GLAD);                          // delighted
    if (todo) todo--;
    if (made && !netted) net(4);
    if (acting >= 0 && !todo && from && !masks[face()].data) { mask(*from, face()); blink = std::max(blink, 40); }      // one at a time, the first time it is made
    // Where a mood would like everything: head yaw, pitch, roll; hands and feet from the shoulders' height; lean.
    struct Pose { V3 head, hand[2], foot[2]; float lean, sink, bow = 0; };
    static const Pose poses[] = {
        {{-10, 3, 3}, {{-21, -37, 8}, {24, -34, 4}}, {{-9, -78, 5}, {11, -78, -1}}, 2, 0},
        {{-8, -27, -7}, {{-24, -33, 4}, {15, 12, 21}}, {{-12, -78, 5}, {8, -78, 0}}, -2, 0},
        {{4, -14, 6}, {{-33, 22, 8}, {30, 35, 6}}, {{-10, -78, 2}, {13, -78, 3}}, -3, 0},
        {{12, 13, -10}, {{-14, 25, 21}, {20, 18, 20}}, {{-18, -78, 6}, {12, -78, -5}}, 5, 7},
        {{22, -3, 7}, {{-17, -29, 15}, {42, 4, 13}}, {{-14, -78, 0}, {10, -78, 7}}, -4, 0},
        {{-18, -7, -9}, {{-20, -30, 13}, {19, -28, 14}}, {{-12, -78, 6}, {9, -78, 0}}, -3, 0},
        {{0, -12, 0}, {{-17, -50, 34}, {17, -50, 34}}, {{-9, -78, 12}, {11, -78, -10}}, 0, 15, 52}};
    Pose p = poses[want];
    V3 aim[2] = {{-.8f, -.7f, -.35f}, {.8f, -.7f, -.35f}};                       // the elbows
    if (acting >= 0) {
        const float q = acted++ / 60.f, b = std::sin(q * 7), f = std::sin(q * 13);
        const int c = (acted - 1) % ROUND;                                       // for a move that has a beginning and an end
        auto during = [&](int from, int to) { return c >= from && c < to; };
        constexpr u32 WATER = 0xFFF6CE82, SAND = 0xFF1FC6FF, WET = 0xFF2A82FF;
        p = poses[IDLE]; p.head = {0, -4, 0}; p.lean = 0;
        V3 &l = p.hand[0], &r = p.hand[1];
        switch (acting) {
        case WAVE: r = {34 + f * 15, 34, 12}; p.head.z = 7; p.lean = -3; break;
        case CLAP: p.sink = 2 - 1.5f * std::cos(acted * 2 * (float)M_PI / BEAT); p.head = {8 * std::sin(q * 3), -8, 3 * std::sin(q * 3)}; aim[0] = {-1, -.9f, -.1f}; aim[1] = {1, -.9f, -.1f}; if (acted > BEAT / 2 && acted % BEAT == BEAT - 1) snd::play(SFX_CLAP, .8f); break;
        case SHRUG: { const float u = std::clamp(std::sin(q * 3.4f) * 2.2f, -1.f, 1.f); l = {-38, -14 + 13 * u, 15}; r = {38, -14 + 13 * u, 15}; p.head = {0, 2, 15 * u}; p.sink = 2 - 3 * u; } break;
        case FLEX: { const float u = std::clamp(b * 2, -1.f, 1.f); aim[0] = {-.8f, -.9f, 0}; aim[1] = {.8f, -.9f, 0}; l = {-37, 13 + 6 * u, 5}; r = {37, 13 + 6 * u, 5}; p.head = {u * 24, -6, 0}; p.sink = 2 + 2 * u; p.foot[0].x = -14; p.foot[1].x = 15; } break;
        case DISCO: { const float u = std::clamp(b * 3, -1.f, 1.f); r = {10 + 30 * u, 4 + 38 * u, 16}; l = {-23, -28, 10}; p.lean = -7 * u; p.head = {20 * u, -10 * u, -6 * u}; p.foot[1].x = 17; p.sink = 4 + 2 * std::cos(q * 14); } break;
        case LAUGH: l = {-10, -30, 24}; r = {10, -27, 24}; p.bow = 6 + 11 * f; p.head = {0, -22 + 9 * f, 5 * b}; p.sink = 2 + 2 * f; break;
        case BOW: { const float u = std::clamp(std::sin(q * 2.3f) * 2 + .5f, 0.f, 1.f); p.bow = 62 * u * u * (3 - 2 * u); p.head.y = 18 * u; aim[0] = {-1, .1f, -.5f}; aim[1] = {1, .1f, -.5f}; } break;
        case SWIM: {                                                            // each arm comes out behind, goes wide round the head and reaches far ahead; it breathes on one side
            const float a = q * 5.6f; p.bow = 40; p.sink = 3;
            for (int k = 0; k < 2; k++) { const float e = a + k * (float)M_PI, sn = std::sin(e), cs = std::cos(e), side = k ? 1 : -1; p.hand[k] = {side * (20 + 25 * std::max(0.f, sn)), -14 + 36 * sn, 24 + 38 * cs}; aim[k] = {side * 1.f, .5f * std::max(0.f, sn) - .4f, -.2f}; p.foot[k].y += 5 * std::max(0.f, std::sin(q * 12 + k * (float)M_PI)); }
            p.head = {40 * std::clamp(std::sin(a + .5f) * 2 - .9f, 0.f, 1.f), -24, -6 * std::sin(a)};
            } break;
        case SHIVER: {                                                          // just out of the water
            const float w = std::sin(q * 52), hard = .6f + .6f * std::max(0.f, std::sin(q * 2.4f)); aim[0] = {-1, -.6f, .3f}; aim[1] = {1, -.6f, .3f};
            l = {13 + w * hard * 1.6f, -17, 24}; r = {-13 + w * hard * 1.6f, -10, 27}; p.head = {w * hard * 7, 8, 3 * std::sin(q * 3)}; p.sink = 6 + hard * std::sin(q * 47); p.bow = 9; p.lean = w * hard * 1.5f; p.foot[0].x = -6; p.foot[1].x = 6;
            } break;
        case EAR: {                                                             // water in the ear: head to one side, a hop, a slap
            const bool on = c < 96; const int beat = c % 32;
            if (on) { p.head = {-6, 0, 30}; p.lean = 6; p.foot[0].y += 17; p.foot[0].z -= 8; l = {-34, -22, 8}; r = {beat < 14 ? 40.f : 4.f, 36, 6}; aim[1] = {1, -.3f, 0}; }
            else p.head = {std::sin((c - 96) * .35f) * 16, -4, 0};
            if (on && beat == 10 && y <= 0) vy = 1.35f;
            if (on && beat == 24) for (int k = 0; k < 2 + c / 32; k++) toss({-31.f - k * 2, 22, 4}, {-.5f - .22f * k, .5f + .3f * k, .2f * k}, WATER);
            } break;
        case WAIT: {                                                            // hands on its hips, one foot goes; now and then a look at the ceiling
            aim[0] = {-1, .1f, -.3f}; aim[1] = {1, .1f, -.3f}; l = {-23, -31, 9}; r = {23, -31, 9}; const float u = std::clamp(std::sin(q * 2.4f) * 3 - 1, 0.f, 1.f);
            p.head = {16 * std::sin(q * 1.2f), -4 - 20 * u, 6 + 5 * u}; p.lean = 3; p.foot[1].x = 17; p.foot[1].z = 9; p.foot[1].y += 6 * std::max(0.f, std::sin(q * 15)); } break;
        case BOMB:                                                              // the cannonball: crouch, up, small as it gets, and everybody is wet
            if (during(0, 22)) { l = {-27, -34, -16}; r = {27, -34, -16}; p.sink = 15; p.bow = 22; p.head.y = -14; }
            else if (y > 0) { l = {-15, -47, 27}; r = {15, -47, 27}; p.bow = 26; p.head.y = 6; for (V3& e : p.foot) e.z += 13; }
            else if (c < 84) { l = {-34, -22, 14}; r = {34, -22, 14}; p.sink = 13; p.bow = 12; }
            else { l = {-31, 35, 8}; r = {32, 39, 6}; p.sink = 2 + 2 * f; p.head.y = -10; }
            if (c == 22 && y <= 0) vy = 2.75f;
            if (y > 0 && y + vy <= 0) for (int k = 0; k < 14; k++) { const float a = k * .449f; toss({9 * std::sin(a), -80, 7 * std::cos(a)}, {(.9f + .1f * (k % 3)) * std::sin(a), 1.7f + .35f * (k * 5 % 4), .6f * std::cos(a)}, k % 3 ? WATER : 0xFFFFF0D8); }
            break;
        case NOWAY: {                                                           // did you see that? Both hands to its cheeks
            const float u = c < 10 ? 0 : 1; if (c == 4 && y <= 0) vy = 1.25f;
            l = {-28, 12 + 2 * b, 24 * u}; r = {28, 12 + 2 * b, 24 * u}; aim[0] = {-1, -.5f, -.2f}; aim[1] = {1, -.5f, -.2f}; p.bow = -13 * u; p.head = {13 * std::sin(q * 5), -2, 4 * std::sin(q * 5)}; p.sink = 4 * u; } break;
        case SIGH: {                                                            // shoulders up, and all the air goes out
            const float u = c < 30 ? c / 30.f : std::max(0.f, 1 - (c - 30) / 26.f), down = 1 - u;
            l = {-15 + 3 * std::sin(q * 2.3f), -44 + 6 * u, 10 + 9 * down}; r = {15 + 3 * std::sin(q * 2.3f), -43 + 6 * u, 9 + 10 * down}; p.bow = 4 + 17 * down; p.head = {7 * std::sin(q * 1.3f), -12 + 26 * down, 5}; p.sink = 7 * down - 2 * u;
            if (c > 74) p.foot[1].z = 11 * std::max(0.f, std::sin((c - 74) * .17f)) - 2;                                                   // and a kick at nothing
            } break;
        case UNDER: {                                                           // holds its nose and goes down, turning, till only the hand is left waving
            const float u = .5f - .5f * std::cos(c * 2 * (float)M_PI / ROUND);
            l = {-5, 24, 44}; aim[0] = {-1, -.5f, 0}; r = {27 + 6 * std::sin(q * 9), 46, 6}; p.sink = 17 * u; p.lean = 9 * std::sin(q * 5.2f); p.head = {-9 * std::sin(q * 5.2f), 0, 8 * std::sin(q * 5.2f)}; p.foot[0].x = -14; p.foot[1].x = 15; } break;
        case DUST:                                                              // a little sand on that shoulder. There, gone
            if (c < 60) {
                r = {-15 - 9 * std::sin(c * .42f), 3 + 2 * std::cos(c * .42f), 21}; aim[1] = {.9f, -.8f, .5f}; l = {-24, -36, 6}; p.head = {-32, 13, 6}; p.lean = 3;
                if (c > 8 && c % 5 == 0) toss({-20.f - c % 3, -1, 8}, {-.55f - .1f * (c % 4), .55f, .25f}, c % 2 ? SAND : WET);
            } else { const float u = std::min(1.f, (c - 60) / 12.f); aim[0] = {-1, .1f, -.3f}; aim[1] = {1, .1f, -.3f}; l = {-23, -31, 9}; r = {23, -31, 9}; p.head = {8 * u, -15 * u, -9 * u}; p.lean = -5 * u; p.bow = -6 * u; }
            break;
        }
        gazeX = gazeY = 0;
    }
    if (holding == TURN) {
        const float a = pull * 4 * (float)M_PI;                                 // the back goes along, once for every hand
        p.hand[0] = grasp[0]; p.hand[1] = grasp[1];
        aim[0] = {-.9f, -.7f, -.1f}; aim[1] = {.9f, -.7f, -.1f};
        p.sink = 7 - 1.6f * std::sin(a); p.bow = 15 - 3 * std::sin(a); p.lean = 2 * std::cos(a);
        p.foot[0] = {-9, -78, 7}; p.foot[1] = {10, -78, -6}; p.head = {0, 0, 2 * std::cos(a)};
    } else if (holding) {
        static const V3 at[3][2] = {{{-8, -14, 26}, {34, 20, 20}}, {{-6, 34, 24}, {38, 30, 16}}, {{-38, -24, 26}, {38, -24, 26}}};
        p.hand[0] = at[holding - 1][0]; p.hand[1] = at[holding - 1][1];
        p.sink = 0; p.bow = 0;
        if (holding != GRIP) { p.head.x = holding == ACROSS ? 30 : 16; p.head.y = holding == ACROSS ? -4 : -20; }
    }
    for (int k = 0; k < 2; k++) elbow[k] = mix(elbow[k], aim[k], .16f);
    for (Fleck& e : fleck) if (e.t) { e.v.y -= .085f; e.p = e.p + e.v; if (++e.t > 70 || e.p.y < -86) e.t = 0; }
    pop *= .80f;
    if (felt) felt--;
    if (fedUp) fedUp--;
    if (watching) watching--;
    if (sulk && --sulk == 0) hop(1.3f);
    about.go(sulk > 0, .035f, .80f);
    if (felt && spot == HEAD && felt < 50) {                                    // a hand goes to where it was hit
        p.hand[from_ > 0] = {(from_ > 0 ? 25.f : -25.f) + 2 * std::sin(t * .5f), 30 + 3 * std::cos(t * .5f), 14};
        p.head.z += from_ * 7;
    } else if (felt && spot == BELLY) {
        p.hand[0] = {-9, -31, 24}; p.hand[1] = {9, -27, 24};
        p.bow = 24 + 7 * std::sin(felt * .75f); p.head.y -= 6;
    } else if (sulk) { p.hand[0] = {-11, -22, 23}; p.hand[1] = {11, -18, 25}; p.head = {0, 8, 0}; p.lean = 0; p.sink = 0; p.bow = 0; }
    t++;
#ifdef SELFTEST
    if (puppet && when) t = when;
#endif
    const float s = t / 60.f;
    breath = std::sin(s * 2.1f);
    const float sway = std::sin(s * .63f) + .5f * std::sin(s * 1.07f + 2);      // weight goes from one leg to the other
    if (--glance < 0) {                                                         // looks somewhere else now and then
        glance = 70 + std::rand() % 170;
        gazeX = (float)(std::rand() % 36 - 18); gazeY = (float)(std::rand() % 16 - 8);
        if (std::rand() % 3 == 0) gazeX = gazeY = 0;
    }
    if (--blink < -7) blink = std::rand() % 5 == 0 ? 8 : 100 + std::rand() % 190;
#ifdef SELFTEST
    if (puppet && when) {
        const int at = t + (int)(skull.x * 37), n = at / 150; const u32 h = ((u32)n * 374761393u + 668265263u) >> 9;
        gazeX = h % 3 ? (float)((int)(h / 3 % 28) - 14) : 0; gazeY = h % 3 ? (float)((int)(h / 97 % 12) - 6) : 0;
        blink = 140 - at % 148;
    }
#endif

    // what is worn is moved by whoever wears it
    drag[0].v -= turn[0].v * .0016f + turn[2].v * .003f + hip[0].v * .012f; drag[1].v += turn[1].v * .003f - vy * .010f;
    drag[0].go(0, .035f, .945f); drag[1].go(0, .035f, .945f);
    spin += .004f + turn[0].v * .02f + drag[0].v * .5f;
    if (deepT && !--deepT) deep = 0;
    tight.go(24.f / (24 + std::max(0, deep - 1)), .10f, .80f);                   // foam gives way to the water over it: half as big at depth 25, a third at 50, and it springs back up here
    kick += acting >= 0 || want == CHEER ? .34f : want == BRACE ? .22f : .085f;
    slosh.v += hip[0].v * .02f + lean.v * .004f; slosh.go(0, .045f, .94f);
    bob.v -= vy * .10f + squash.v * 6; bob.go(0, .06f, .92f);
    float stir = std::fabs(hip[0].v) * .25f + std::fabs(vy) * .35f + std::fabs(turn[0].v) * .03f;
    for (int k = 0; k < 2; k++) for (int j = 0; j < 3; j++) stir += std::fabs(hand[k][j].v) * .03f;
    glow = std::max(std::max(glow * .965f, .16f), std::min(1.f, stir)); stirred += (stir - stirred) * .12f;

    // jumping: crouch, push off, fly, land
    if (want == CHEER && y <= 0 && !crouch) crouch = 12;
    if (crouch && --crouch == 0) vy = 1.8f + .06f * (std::rand() % 11);
    const bool wasUp = y > 0;
    if (floats) { floats--; vy = (vy + (17 + 2.5f * std::sin(floats * .07f) - y) * .0045f) * .955f; }
    y += vy;
    if (y > 0 && !floats) vy -= .125f;
    if (y <= 0) { if (wasUp) squash.v -= .055f * -vy; y = 0; vy = std::max(0.f, vy); }
    squash.go(crouch ? -.10f : y > 0 ? std::clamp(std::fabs(vy) * .03f, 0.f, .08f) : 0, .16f, .80f);

#ifdef SELFTEST
    if (puppet) {
        auto at = [&](int k) { return V3{puppet[k], puppet[k + 1], puppet[k + 2]}; };
        p = {at(0), {at(3), at(6)}, {at(9), at(12)}, puppet[15], puppet[16], puppet[17]};
        if (mien && !todo && from && !masks[mien].data) mask(*from, (Face)mien);
    }
#endif
    const float up = y - p.sink - (crouch ? 7 : 0);
    hip[0].go(sway * 1.8f, .06f, .78f);
    hip[1].go(up - 40 - std::fabs(sway) * .5f, .30f, .66f);
    hip[2].go(want == BRACE ? -3 : 0, .08f, .78f);
    lean.go(p.lean - sway * 1.6f - hip[0].v * 3, .07f, .82f);                  // the shoulders swing against the hips
    bow.go(p.bow, .07f, .76f);
    if (watching && !felt && !sulk && (!holding || holding == GRIP || holding == TURN)) { p.head.x = lookX; p.head.y = lookY; gazeX = gazeY = 0; }
    turn[0].go(p.head.x + gx + gazeX * (want == IDLE), .045f, .80f);
    turn[1].go(p.head.y + gy + gazeY * (want == IDLE) + vy * -3, .07f, .78f);
    turn[2].go(p.head.z - lean.x * .8f + sway * 1.2f, .05f, .82f);
    for (int k = 0; k < 2; k++) {
        const float side = k ? 1.f : -1.f, wave = holding ? 0 : want == CHEER ? std::sin(s * 15 + k * 2.4f) * 4 : want == BRACE ? std::sin(s * 31 + k) * .8f : 0;
        const V3 h = p.hand[k];
        // hands hang from the shoulders but follow late, so they trail every move
        hand[k][0].go(h.x + hip[0].x * 1.4f + lean.x * -.5f + wave, .055f, .84f);
        hand[k][1].go(h.y + up + breath * .8f - side * lean.x * .3f, .075f, .82f);
        hand[k][2].go(h.z + std::sin(s * 1.3f + k * 2) * 1.2f, .05f, .84f);
        const float tuck = y > 2 ? (acting == BOMB ? 31 : k ? 16 : 5) : 0;
        foot[k][0].go(p.foot[k].x, .2f, .6f);
        foot[k][1].go(p.foot[k].y + y + tuck, .45f, .5f);
        foot[k][2].go(p.foot[k].z + (y > 2 && k && acting != BOMB ? -9.f : 0), .2f, .6f);
        if (y <= 0) foot[k][1].x = std::max(foot[k][1].x, p.foot[k].y);
    }
    if (acting == CLAP || acting == BOW) {                                      // here the hands have to be somewhere, so they do not trail: they go there, and stay with the body
        const float in = std::min(1.f, acted / 16.f), a = lean.x * RAD, u = std::clamp(bow.x / 62, -.1f, 1.1f), open = std::max(0.f, std::fabs(std::sin(acted * (float)M_PI / BEAT)) * 1.3f - .3f);
        for (int k = 0; k < 2; k++) {
            const float side = k ? 1.f : -1.f;
            const V3 g = V3{hip[0].x, hip[1].x, hip[2].x} + (acting == CLAP ? V3{-std::sin(a) * 26 + side * (4.5f + 16.5f * open), 22 - 2 * open, 32 - 3 * open}      // palm to palm in front of the chest, under the chin
                                                                          : V3{side * (21 - 8 * u), -7 - 8 * u, 4 + 9 * u});                                        // from the sides down the thighs, as far as the back goes
            const float to[3] = {g.x, g.y, g.z};
            for (int j = 0; j < 3; j++) { Spring& h = hand[k][j]; const float x = h.x + (to[j] - h.x) * in * in; h.v = in < 1 ? h.v * (1 - in) : 0; h.x = x; }
        }
    }
    gripped = std::clamp(gripped + (holding == TURN && near_ && !felt && !sulk ? .06f : -.12f), 0.f, 1.f);      // the wheel is where it is: a hand that has hold of it goes round with it
    if (gripped > 0 && holding == TURN) for (int k = 0; k < 2; k++) {
        const float in = gripped * gripped * (3 - 2 * gripped), to[3] = {grasp[k].x, grasp[k].y, grasp[k].z};
        for (int j = 0; j < 3; j++) { Spring& h = hand[k][j]; h.x += (to[j] - h.x) * in; h.v *= 1 - in; }
    }
}

V3 Mii::toBody(V3 w, V3 at, float k, float yaw) const {      // `draw`, the other way round
    const V3 d = w - at - V3{0, 84 * k * sy, 0};
    const float c = std::cos(yaw), s = std::sin(yaw);
    return {(d.x * c - d.z * s) / (k * sx), d.y / (k * sy), -(d.x * s + d.z * c) / (k * sx)};
}
int Mii::answer(int a) {
    static constexpr Act back[ACTS] = {WAVE, BOW, SHRUG, FLEX, DISCO, SHRUG, BOW, CLAP, SHIVER, LAUGH, SHRUG, CLAP, DUST, CLAP, UNDER, NOWAY};
    return a >= 0 && a < ACTS ? back[a] : WAVE;
}
Mii::Face Mii::face() const {
    static constexpr Face of[ACTS] = {SMILE, SMILE, DOUBT, FIERCE, GLAD, GLAD, OWN, FIERCE, WORRY, DOUBT, FIERCE, FIERCE, WOW, WORRY, SHUT, SLY};
    if (acting < 0) return OWN;
    const int c = std::max(0, acted - 1) % ROUND;
    if (acting == BOW) return bow.x > 24 ? SHUT : OWN;
    if (acting == EAR && c >= 96) return SMILE;
    if (acting == BOMB && c >= 80) return GLAD;
    if (acting == DUST && c < 60) return DOUBT;
    return of[acting];
}

V3 Mii::toHead(V3 p, V3 neck) const {
    const float a = turn[2].x * RAD + lean.x * RAD * .5f, b = turn[0].x * RAD, c = turn[1].x * RAD;
    V3 q = {(p.x - neck.x) * sx, (p.y - neck.y + 1) * sy, (p.z - neck.z) * sx};
    q = {q.x * std::cos(a) + q.y * std::sin(a), q.y * std::cos(a) - q.x * std::sin(a), q.z};
    q = {q.x * std::cos(b) - q.z * std::sin(b), q.y, q.z * std::cos(b) + q.x * std::sin(b)};
    return {q.x, q.y * std::cos(c) + q.z * std::sin(c), q.z * std::cos(c) - q.y * std::sin(c)};
}
V3 Mii::fromHead(V3 q, V3 neck) const {
    const float a = turn[2].x * RAD + lean.x * RAD * .5f, b = turn[0].x * RAD, c = turn[1].x * RAD;
    q = {q.x, q.y * std::cos(c) - q.z * std::sin(c), q.z * std::cos(c) + q.y * std::sin(c)};
    q = {q.x * std::cos(b) + q.z * std::sin(b), q.y, q.z * std::cos(b) - q.x * std::sin(b)};
    q = {q.x * std::cos(a) - q.y * std::sin(a), q.y * std::cos(a) + q.x * std::sin(a), q.z};
    return {neck.x + q.x / sx, neck.y - 1 + q.y / sy, neck.z + q.z / sx};
}
// The head is an egg on the neck, the body a post from the hips to the shoulders. Whatever is too deep in one comes out the nearest way.
V3 Mii::offHead(V3 p, V3 neck, float room) const {
    const V3 d = toHead(p, neck) - V3{0, skullY, 0};
    const float wide = cap == CAPS + wardrobe::DIVER ? 7 : cap >= 0 ? 2 : 0;
    const V3 R = {skull.x + wide + room * sx, skull.y + wide + room * sy, skull.z + wide + room * sx};
    // long hair stands off at the sides and hangs lower than a chin does
    const float side = std::min(1.f, d.x * d.x / (R.x * R.x)), X = R.x + std::max(0.f, locks.x - skull.x) * (d.z < 0 ? 1 : .6f), low = d.y < 0 ? std::min(-d.y, locks.y * side) : 0, y = d.y + low;
    const float k = std::sqrt(d.x * d.x / (X * X) + y * y / (R.y * R.y) + d.z * d.z / (R.z * R.z));
    if (k >= 1) return p;
    return fromHead(V3{0, skullY - (k > .05f ? low - low / k : 0), 0} + (k > .05f ? d * (1 / k) : V3{0, 0, R.z}), neck);
}
V3 Mii::offBody(V3 h, V3 H, V3 neck, float room) const {
    const V3 ax = neck - H;
    const float t = std::clamp(dot(h - H, ax) / dot(ax, ax), 0.f, .8f);
    const V3 q = H + ax * t, out = h - q;
    const float need = 17.2f - 3 * t + room + (suit == wardrobe::LESSON && t < .5f ? 9 : suit == wardrobe::ROBE || suit == wardrobe::WRAPPED ? 1.5f : suit == wardrobe::FOAM ? 7.5f : 0), l = len(out);      // the ring keeps the arms off
    return l < need ? q + (l > .5f ? out * (need / l) : V3{h.x < q.x ? -need : need, 0, 0}) : h;
}
void Mii::clear(V3& h, V3 H, V3 neck) const {
    constexpr float HAND = 6.6f;
    h = offBody(offHead(h, neck, HAND), H, neck, HAND);
}

static float rnd_(int k) { const u32 h = (u32)k * 374761393u + 668265263u; return ((h ^ h >> 13) * 1274126177u >> 8 & 0xFFFF) / 65536.f; }
void Mii::build() {
    using namespace wardrobe;
    const bool dressed = suit >= 0;
    cloth = trail = along = suds = sheen = {};
    constexpr int N = 16, M = 14;
    const int low = suit == ROBE || suit == WRAPPED || suit == FOAM ? 4 : 0;      // the skirt of the bathrobe, the rest of the towel, foam down to the knees
    Builder q, b;
    struct { V3 a, b, pole; float l, ra, rb; } poured[4]; int npoured = 0;      // the suit of sand: arms and legs run like the rest of it
    if (dressed) { q.m = fresh((M + low) * (N + 1) + (suit == SANDMAN || suit == LANTERN ? 4 * 72 : 0), (M + low - 1) * N * 6 + (suit == SANDMAN || suit == LANTERN ? 4 * 384 : 0)); if (!q.m.v) { body = {}; return; } }      // before anything else: without it there would be a hole in the middle
    b.m = suit == FOAM ? fresh(2220, 11600) : dressed ? fresh(1000, 5200) : fresh(600, 3100);
    if (!b.m.v) { body = {}; return; }
    const u32 own = pack(SKIN[look.skin]), fav = pack(SHIRT[look.shirt]);
    static const u32 armC[SUITS] = {0, 0, 0xFF2C62FA, 0, 0xFF4A2816, 0xFF3A322C, 0, 0, 0, 0, 0xFF84C4EA, 0xFF542C16}, legC[SUITS] = {0, 0xFF4A2E0C, 0xFFF4F8FC, 0xFF4A2E0C, 0xFF4A2816, 0xFF3A322C, 0xFFB8A03C, 0, 0, 0, 0xFF5686B0, 0xFF402010};
    const u32 pale = [&] { u32 o = 0xFF000000; for (int k = 0; k < 24; k += 8) o |= (u32)((fav >> k & 255) * .2f + (0xF2FCFC >> k & 255) * .8f * .95f) << k; return o; }();      // the bathrobe's
    const u32 shirt = dressed ? own : fav, pants = dressed ? own : pack(PANTS), shoe = dressed ? suit == ROBE ? fav : own : pack(SHOE);
    // a piece of a tube round an arm or a leg, from t0 to t1 of its length
    auto cuff = [&](V3 A, V3 B, float length, V3 pole, float ra, float rb, float t0, float t1, u32 c, bool puffed = false) {
        const V3 d = B - A; const float l = std::min(len(d), length * .999f), bend = std::sqrt(length * length - l * l) * .5f;
        const V3 dir = norm(d), way = norm(pole - dir * dot(pole, dir)), mid = (A + B) * .5f + way * (bend * 1.35f);
        V3 p[6]; float r[6];
        static const float puff[6] = {.70f, 1.28f, 1.50f, 1.50f, 1.28f, .70f};
        const int n = puffed ? 6 : t1 - t0 > .5f ? 6 : 5;
        for (int j = 0; j < n; j++) { const float t = t0 + (t1 - t0) * (puffed ? j / 5.f : std::min(1.f, j / (n - 2.f))); p[j] = mix(mix(A, mid, t), mix(mid, B, t), t); r[j] = (ra + (rb - ra) * t) * (puffed ? puff[j] : j == n - 1 ? .8f : 1); }
        if (!puffed) p[n - 1] = p[n - 1] - norm(p[n - 2] - p[n - 3]) * .6f;
        b.tube(p, r, n, 8, c);
    };
    const V3 H = {hip[0].x, hip[1].x, hip[2].x};
    const float a = lean.x * RAD, sq = squash.x;
    // spine: hips, a bend in the middle, shoulders
    const float f = bow.x * RAD;
    const V3 neck = H + V3{-std::sin(a) * 41, std::cos(a) * std::cos(f) * 41 * (1 + sq * .6f), std::sin(f) * 41 - .6f * breath};
    const V3 belly = (H + neck) * .5f + V3{std::sin(a) * 5, std::sin(f) * 6, -std::sin(f) * 4};
    static const float ts[9] = {-.07f, 0, .11f, .4f, .66f, .87f, .96f, 1.0f, 1.02f}, rs[9] = {.5f, 15, 17.4f, 15.6f, 14.6f, 12, 8, 4, .5f};
    V3 p[9];
    float r[9];
    for (int j = 0; j < 9; j++) {
        const float t = ts[j], fat = (1 - sq * .7f) * (1 + (j > 3 && j < 7 ? .022f * breath : 0));
        p[j] = mix(mix(H, belly, t), mix(belly, neck, t), t);
        r[j] = rs[j] * fat;
    }
    if (!dressed) b.tube(p, r, 9, 12, shirt, .8f);
    else {
        if (suit == LESSON) {                                                     // the ring rides on its waist, and lags behind
            const V3 c = H + V3{-hip[0].v * 1.5f, 9 + std::clamp(bob.x, -7.f, 7.f), 0};
            V3 p[21]; float rr[21];
            const int from = b.v;
            for (int k = 0; k <= 20; k++) { const float g = 2 * (float)M_PI * k / 20 + (float)M_PI; p[k] = c + V3{21 * std::sin(g), 1.8f * std::sin(g + slosh.x * 3) * (1 + std::fabs(slosh.x) * 3), 18.5f * std::cos(g)}; rr[k] = 5.6f; }
            b.tube(p, rr, 21, 7, 0xFFF2FCFC);
            for (int k = 0; k <= 20; k++) if (k % 5 < 2) for (int e = 0; e < 7; e++) b.m.v[from + k * 7 + e].c = 0xFF3A4BFF;
        }
        if (suit == ROBE) {                                                       // the belt, its knot and its two ends
            const V3 c = mix(H, belly, .62f); V3 p[17]; float rr[17];
            for (int k = 0; k <= 16; k++) { const float g = 2 * (float)M_PI * k / 16; p[k] = c + V3{17.6f * std::sin(g), 0, 14.2f * std::cos(g)}; rr[k] = 1.9f; }
            b.tube(p, rr, 17, 5, fav);
            const V3 knot = c + V3{4, 0, 14.6f};
            b.ball(knot, {1, 0, 0}, 3, 1.2f, fav);
            for (int k = 0; k < 2; k++) { const float d = 11 + k * 3.f; const V3 e[3] = {knot, knot + V3{(k ? 3.f : -2.f) + slosh.x * 9, -d * .55f, 1.6f}, knot + V3{(k ? 4.f : -3.f) + slosh.x * 24, -d, 1.4f + std::fabs(slosh.x) * 6}}; const float w[3] = {1.4f, 1.7f, 1.9f}; b.tube(e, w, 3, 5, fav); }
        }
        if (suit == WRAPPED) {                                                    // rolled over at the top, and a corner tucked in that swings
            auto at = [&](float g, float up, float out_) { const float t_ = .755f + up; return mix(mix(H, belly, t_), mix(belly, neck, t_), t_) + V3{(17.3f + out_) * std::sin(g), .5f * std::sin(g * 3 + 1), (13.9f + out_) * std::cos(g)}; };
            V3 p[17]; float rr[17];
            for (int k = 0; k <= 16; k++) p[k] = at(.62f + 2 * (float)M_PI * k / 16, 0, 0), rr[k] = 1.7f;
            rr[0] = 2.3f;
            b.tube(p, rr, 17, 6, rolled);
            const V3 from = at(.62f, .02f, .8f); const float sw = std::clamp(slosh.x, -.5f, .5f);
            const V3 e[4] = {from + V3{0, 1.4f, -.4f}, from + V3{.4f, -.6f, 1.5f}, from + V3{1 + sw * 8, -6, 1.7f + std::fabs(sw) * 2}, from + V3{1.6f + sw * 19, -11.5f, 1.3f + std::fabs(sw) * 5}}; const float w[4] = {2.6f, 3.6f, 2.7f, .3f};
            b.tube(e, w, 4, 6, rolled, .32f);
        }
    }
    const V3 across = {std::cos(a), std::sin(a), 0}, spine = norm(neck - H);
    for (int k = 0; k < 2; k++) {
        const float side = k ? 1.f : -1.f;
        const V3 F = {foot[k][0].x, foot[k][1].x, foot[k][2].x}, hipAt = H + V3{side * 7.5f, 3, 0};
        if (suit == FROGMAN) b.limb(hipAt, F + V3{0, 6, 0}, 37, {side * .35f, 0, 1}, 8.2f, 6.2f, legC[suit], 1);
        else if (suit == SANDMAN || suit == LANTERN) poured[npoured++] = {hipAt, F + V3{0, 6, 0}, {side * .35f, 0, 1}, 37, 8.6f, 7.4f};
        else b.limb(hipAt, F + V3{0, 6, 0}, 37, {side * .35f, 0, 1}, dressed ? 7.4f : 8, dressed ? 5.2f : 6, pants, 1);
        if (dressed && suit != FROGMAN && suit != SANDMAN && suit != LANTERN && CUT[suit].leg) {
            const u32 c = suit == BATHER ? fav : legC[suit];
            cuff(hipAt, F + V3{0, 6, 0}, 37, {side * .35f, 0, 1}, 8.8f, 7.2f, 0, CUT[suit].leg, c);
            if (suit == BATHER || suit == NIGHT) cuff(hipAt, F + V3{0, 6, 0}, 37, {side * .35f, 0, 1}, 9.2f, 7.6f, CUT[suit].leg - .10f, CUT[suit].leg + .02f, suit == NIGHT ? 0xFFD8E070 : 0xFFE2F4F8);
        }
        if (suit == FROGMAN) {                                                    // flippers
            const V3 p[6] = {F + V3{0, 1, -6}, F + V3{0, 1.4f, -3}, F + V3{side * .4f, 1, 4}, F + V3{side * 1.2f, .2f, 11}, F + V3{side * 2.2f, -.4f, 19}, F + V3{side * 2.3f, -.5f, 20.5f}};
            const float rr[6] = {.5f, 5.4f, 6, 6.8f, 8.6f, 5};
            const int from = b.v;
            b.tube(p, rr, 6, 10, 0xFF1FC6FF);
            for (int k = from; k < b.v; k++) { V3& e = b.m.v[k].p; const float z = std::clamp((e.z - F.z) / 12, 0.f, 1.f), mid = F.y + 1 - z * 1.4f; e.y = mid + (e.y - mid) * (.95f - .74f * z); }
        } else b.ball(F + V3{side * .5f, dressed && suit != ROBE ? .2f : 1, 3}, {0, 0, 1}, dressed && suit != ROBE ? 5.4f : 6.2f, 1.45f, shoe);
        const V3 S = neck - spine * 8 + across * (side * 11);
        const V3 want_ = V3{hand[k][0].x, hand[k][1].x, hand[k][2].x} - S;
        V3 hd = S + (len(want_) > 43 ? norm(want_) * 43.f : want_);
        clear(hd, H, neck);
        // The whole arm goes round the head: where its curve is too deep in, the hand gives way and the elbow turns, till it is clear.
        V3 pole = elbow[k];
        for (int go = 0; go < 6; go++) {
            const V3 d = hd - S; const float l = std::min(len(d), 43.95f), bend = std::sqrt(44 * 44 - l * l) * .5f; const V3 dir = norm(d), way = norm(pole - dir * dot(pole, dir)), mid = (S + hd) * .5f + way * (bend * 1.35f);
            V3 worst; float deep = .25f, at = 0;
            for (float u : {.35f, .5f, .65f, .8f, .92f}) { const V3 e = mix(mix(S, mid, u), mix(mid, hd, u), u), o = offHead(e, neck, 5.2f - u) - e; if (len(o) > deep) deep = len(o), worst = o, at = u; }
            if (!at) break;
            hd = hd + worst * at; pole = pole + worst * (.10f * (1.2f - at));
            if (const V3 w = hd - S; len(w) > 43) hd = S + norm(w) * 43.f;
            hd = offBody(hd, H, neck, 6.6f);
        }
        bent[k] = pole; palm[k] = hd;
        { const V3 d = hd - S; const float l = std::min(len(d), 43.95f), bend = std::sqrt(44 * 44 - l * l) * .5f; const V3 dir = norm(d); fore[k] = norm(hd - ((S + hd) * .5f + norm(pole - dir * dot(pole, dir)) * (bend * 1.35f))); }
#ifdef SELFTEST
        if (test::value("clip", 0) && acting >= 0) {                            // how deep the arm really is in the head or the hair, by their own triangles
            static float most[ACTS][2]; static int seen_ = 0;
            const V3 d = hd - S; const float l = std::min(len(d), 43.95f), bend = std::sqrt(44 * 44 - l * l) * .5f; const V3 dir = norm(d), way = norm(pole - dir * dot(pole, dir)), mid = (S + hd) * .5f + way * (bend * 1.35f);
            for (float u : {.45f, .7f, .85f, 1.f}) { const V3 q_ = toHead(mix(mix(S, mid, u), mix(mid, hd, u), u), neck) - V3{0, skullY, 0}; for (int skin : {0, 1}) most[acting][skin] = std::max(most[acting][skin], reach({0, skullY, 0}, norm(q_), skin) + 4.f - len(q_)); }
            if (++seen_ % 241 == 0) test::log("arm in the head, %s: act %d hair %.1f skin %.1f", look.hairFlip ? "f" : "-", acting, most[acting][0], most[acting][1]);
        }
#endif
        const u32 sleeve = !dressed ? shirt : suit == BATHER ? 0xFFE2F4F8 : suit == ROBE ? pale : armC[suit];
        const bool full = !dressed || CUT[suit].arm > .8f;
        const int joint = b.v;
        if (suit == SANDMAN || suit == LANTERN) poured[npoured++] = {S, hd, pole, 44, 6.4f, 5.4f};
        else b.limb(S, hd, 44, pole, full ? 5.6f : 5.0f, full ? 4.5f : 4.0f, full ? sleeve : own, .86f);
        if (dressed && !full && CUT[suit].arm) for (int n = joint; n < b.v; n++) if (len(b.m.v[n].p - S) < 44 * CUT[suit].arm * .8f) b.m.v[n].c = sleeve;      // the round of the shoulder belongs to the sleeve
        if (dressed && !full && CUT[suit].arm) cuff(S, hd, 44, pole, 6.9f, 5.4f, 0, CUT[suit].arm, sleeve);
        if (suit == BATHER) cuff(S, hd, 44, pole, 7.5f, 6.6f, CUT[suit].arm - .09f, CUT[suit].arm + .02f, fav);
        if (suit == ROBE) cuff(S, hd, 44, pole, 6.4f, 6.6f, .62f, .84f, fav);
        if (suit == FROGMAN) cuff(S, hd, 44, pole, 6.0f, 5.0f, .66f, .76f, 0xFF1FC6FF);
        if (suit == LESSON) cuff(S, hd, 44, pole, 6.6f, 6.6f, .20f, .50f, 0xFF2A82FF, true);
        b.ball(hd, norm(hd - S), dressed && suit != FROGMAN ? 5.4f : 6, 1.12f, suit == FROGMAN ? 0xFF1E1814 : shirt);      // without a suit in the colour of the sleeve, as on every Mii of the time
    }

    if (suit == FOAM && b.m.v) {                                              // clumps that lie over each other, no two alike, blue underneath. The small ones swell, sink back and come up somewhere else
        constexpr int PTS = 26, TRIS = 144;
        static V3 unit[PTS]; static u16 tri[TRIS]; static u32 ink[3][PTS]; static bool have = false;
        auto tone = [](u32 x, u32 y, float k) { u32 o = 0; for (int c = 0; c < 32; c += 8) o |= (u32)((x >> c & 255) * (1 - k) + (y >> c & 255) * k) << c; return o; };
        if (!have) {
            have = true; unit[0] = {0, 1, 0}; unit[PTS - 1] = {0, -1, 0};
            for (int j = 0; j < 3; j++) for (int k = 0; k < 8; k++) { const float th = (j + 1) * (float)M_PI / 4, g = k * (float)M_PI / 4 + j * .39f; unit[1 + j * 8 + k] = {std::sin(th) * std::cos(g), std::cos(th), std::sin(th) * std::sin(g)}; }
            int n = 0; auto add = [&](int x, int y, int z) { tri[n++] = (u16)x; tri[n++] = (u16)y; tri[n++] = (u16)z; };
            for (int k = 0; k < 8; k++) { const int q = (k + 1) % 8; add(0, 1 + q, 1 + k); for (int j = 0; j < 2; j++) { const int e = 1 + j * 8; add(e + k, e + q, e + 8 + k); add(e + q, e + 8 + q, e + 8 + k); } add(PTS - 1, 17 + k, 17 + q); }
            static const u32 low_[3] = {0xFFDCAE88, 0xFFE4BC9C, 0xFFE8BCC0};
            for (int c = 0; c < 3; c++) for (int k = 0; k < PTS; k++) ink[c][k] = tone(low_[c], 0xFFFFFAF4, std::clamp(.60f + .62f * unit[k].y, 0.f, 1.f));
        }
        auto ball = [&](V3 c, float r_, float flat, int c_) {
            const int base = b.v;
            for (int k = 0; k < PTS; k++) b.m.v[b.v++] = {c + V3{unit[k].x * r_, unit[k].y * r_ * flat, unit[k].z * r_}, unit[k], .5f, .5f, ink[c_][k]};
            for (u16 n : tri) b.m.i[b.i++] = (u16)(base + n);
        };
        // a place on the body: how high above the hips, how far round, how far out of the surface
        auto place = [&](float y, float g, float out_) {
            const float t_ = std::max(0.f, y / 41), lag = 1 - .5f * t_, rad = (y < 0 ? 18.6f - y * .16f : t_ < .66f ? 17.6f : 17.6f - (t_ - .66f) * 26) + out_;
            return (y < 0 ? H + V3{-hip[0].v * -y * .10f, y, -hip[2].v * -y * .1f} : mix(mix(H, belly, t_), mix(belly, neck, t_), t_)) + V3{std::sin(g) * rad + slosh.x * 7 * lag, 0, std::cos(g) * rad * .82f};
        };
        for (int k = 0; k < 46; k++) {
            float R, y, g;
            if (k < 11) { R = 5.4f + 4.4f * rnd_(k * 5 + 2); g = (k + .5f * rnd_(k + 70)) * 2 * (float)M_PI / 11; y = -17.f - 5.5f * rnd_(k * 9 + 4); }      // its lower edge: every one hangs down a different way
            else if (k < 32) { const float u = (k - 11 + .5f) / 21; R = k % 4 == 1 ? 9.6f + 1.6f * rnd_(k) : 4.6f + 4.2f * rnd_(k * 7 + 5); g = k * 2.39996f; y = -12 + 47 * u; }
            else { const float life = t * (.0018f + .0010f * rnd_(k)) + rnd_(k + 40); const int turn_ = (int)life; const float u = life - turn_; g = k * 2.39996f + turn_ * 1.7f; y = -16 + 50 * rnd_(k * 3 + turn_ * 5); R = (2.2f + 1.8f * rnd_(k * 7 + turn_)) * std::sin(std::min(1.f, u * 1.6f) * (float)M_PI / 2) * (u > .84f ? std::cos((u - .84f) / .16f * (float)M_PI / 2) : 1); }
            if (R < .3f) continue;
            const float breathes = k < 32 ? 1 + .05f * std::sin(t * .03f + k * 1.9f) + .012f * std::clamp(bob.x, -5.f, 5.f) * (k & 1 ? 1 : -1) : 1;
            ball(place(y + bob.x * .22f * rnd_(k + 9), g, k < 32 ? -R * .30f : 1.8f), R * breathes, k < 32 ? .86f : 1, k % 5 == 1 ? 1 : k % 7 == 2 ? 2 : 0);
        }
        for (int k = 0; k < 2; k++) {                                         // a heap on each shoulder, and what stuck to the arms
            const float side = k ? 1.f : -1.f, l = std::min(len(palm[k] - (neck - spine * 8 + across * (side * 11))), 43.9f), bend = std::sqrt(44 * 44 - l * l) * .5f;
            const V3 S = neck - spine * 8 + across * (side * 11), dir = norm(palm[k] - S), pole = bent[k], way = norm(pole - dir * dot(pole, dir)), mid = (S + palm[k]) * .5f + way * (bend * 1.35f);      // the arm's own curve
            static const float at_[2][6] = {{.04f, .14f, .25f, .36f, .62f, .72f}, {.05f, .15f, .24f, .33f, .43f, .66f}}, big[2][6] = {{8.4f, 8.8f, 7.6f, 6.0f, 5.6f, 3.6f}, {8.0f, 9.0f, 7.0f, 7.4f, 5.4f, 5.0f}};
            for (int j = 0; j < 6; j++) { const V3 p_ = mix(mix(S, mid, at_[k][j]), mix(mid, palm[k], at_[k][j]), at_[k][j]); ball(p_ + V3{side * (j & 1 ? 1.6f : .2f), j < 2 ? 1.4f : 0, j & 1 ? 1.6f : -.6f}, big[k][j] * (1 + .04f * std::sin(t * .035f + j * 2 + k)), .88f, j == 2 ? 1 : j == 5 ? 2 : 0); }
        }
        Builder z; z.m = fresh(20 * PTS, 20 * TRIS);                          // and the clear ones that sit on top of it all. They are drawn last
        if (z.m.v) {
            for (int k = 0; k < 10; k++) {
                const float life = t * (.0021f + .0012f * rnd_(k + 200)) + rnd_(k + 240); const int turn_ = (int)life; const float u = life - turn_;
                const float R = (3.4f + 3.8f * rnd_(k * 3 + turn_ + 300)) * std::sin(std::min(1.f, u * 1.5f) * (float)M_PI / 2) * (u > .93f ? 1 + (u - .93f) * 3 : 1), a_ = u > .93f ? 1 - (u - .93f) / .07f : 1;      // it goes wide and thin, and is gone
                if (R < .4f) continue;
                const V3 c = place(-16 + 52 * rnd_(k * 11 + turn_ * 3 + 7), k * 2.39996f + 1.1f + turn_ * 2.3f, 5.5f + 2 * u);
                for (int part = 0; part < 2; part++) {
                    const int base = z.v; const V3 c2 = part ? c + V3{-R * .36f, R * .42f, R * .72f} : c; const float r2 = part ? R * .17f : R;
                    for (const V3& n : unit) {
                        const float edge = 1 - std::fabs(n.z); const u32 c_ = part ? 0xFFFFFFFF : tone(tone(0xFFFFD8A0, 0xFFF0B8FF, .5f + .5f * n.y), 0xFFFFFFFF, .35f);
                        z.m.v[z.v++] = {c2 + n * r2, n, .5f, .5f, (c_ & 0xFFFFFF) | (u32)(255 * a_ * (part ? .95f : .16f + .84f * edge * edge)) << 24};
                    }
                    for (u16 n : tri) z.m.i[z.i++] = (u16)(base + n);
                }
            }
            trim(z.m, z.v, z.i); suds = z.m;
        }
    }
    if (b.v > (suit == FOAM ? 2220 : dressed ? 1000 : 600) || b.i > (suit == FOAM ? 11600 : dressed ? 5200 : 3100)) test::log("CHECK "
        "a Mii has %d points and %d corners, more than its room", b.v, b.i);
    trim(b.m, b.v, b.i);
    body = b.m;
    flecks = {};
    if (std::any_of(fleck, fleck + 18, [](const Fleck& e) { return e.t > 0; })) {
        Builder w; w.m = fresh(18 * 6, 18 * 24);
        if (w.m.v) for (const Fleck& e : fleck) if (e.t) {
            const float r = 2.1f * std::min(1.f, (e.t + 1) / 4.f); const int o = w.v;
            for (V3 n : {V3{1, 0, 0}, V3{-1, 0, 0}, V3{0, 1, 0}, V3{0, -1, 0}, V3{0, 0, 1}, V3{0, 0, -1}}) w.m.v[w.v++] = {e.p + n * r + e.v * (n.y * .7f), n, .5f, .5f, e.c};
            for (int a : {0, 1}) for (int c : {2, 3}) for (int d : {4, 5}) for (int n : {a, c, d}) w.m.i[w.i++] = (u16)(o + n);
        }
        trim(w.m, w.v, w.i); flecks = w.m;
    }
    if (dressed) {                                                                // finer than the rest, and with its cloth laid round it
        if (q.m.v) {
            constexpr int KNOTS = 11;
            struct Spot { V3 at; float r; } leg[2 * KNOTS];                       // down the middle of both legs, as Builder::limb bends them
            float out[N + 1] = {}, skirt[6][N + 1];                               // how far the skirt stands off all round: it lies over the legs, wherever they are
            if (low) for (int k = 0; k < 2; k++) {
                const float side = k ? 1.f : -1.f;
                const V3 A = H + V3{side * 7.5f, 3, 0}, B = V3{foot[k][0].x, foot[k][1].x + 6, foot[k][2].x}, d = B - A, pole = {side * .35f, 0, 1};
                const float l = std::min(len(d), 37 * .999f), bend = std::sqrt(37 * 37 - l * l) * .5f;
                const V3 dir = norm(d), mid = (A + B) * .5f + norm(pole - dir * dot(pole, dir)) * (bend * 1.35f);
                for (int n = 0; n < KNOTS; n++) { const float t = n / (KNOTS - 1.f); leg[k * KNOTS + n] = {mix(mix(A, mid, t), mix(mid, B, t), t), 7.4f - 2.2f * t + 1.5f}; }
            }
            if (low) for (int j = low + 1; j >= 0; j--) {                         // from the hips to the hem
                const float d = (low - j) * 5.5f, rad = 17.4f + std::max(0.f, d) * .16f;
                const V3 c = j < low ? H + V3{-hip[0].v * d * .10f, 1 - d, -hip[2].v * d * .1f} : mix(H, belly, j > low ? -.02f : -.14f);
                for (int k = 0; k <= N; k++) {
                    const float g = (k / (float)N - .5f) * 2 * (float)M_PI, x = std::sin(g), z = std::cos(g) * .8f, l = std::sqrt(x * x + z * z);
                    float need = std::max(rad, out[k] * .985f);
                    for (const Spot& s : leg) {
                        if (std::fabs(s.at.y - c.y) > 5.5f) continue;
                        const float dx = s.at.x - c.x, dz = s.at.z - c.z, far = (dx * x + dz * z) / l, by = (dx * z - dz * x) / l, w = s.r * s.r - by * by;
                        if (w > 0) need = std::max(need, (far + std::sqrt(w)) / l);
                    }
                    out[k] = need;
                }
                float was = out[N - 1];                                           // cloth spans what lies between two knees
                for (int k = 0; k < N; k++) { const float me = out[k]; out[k] = std::max(me, (was + out[k + 1]) * .5f); was = me; }
                out[N] = out[0];
                std::copy(out, out + N + 1, skirt[j]);
            }
            for (int j = 0; j < M + low; j++) {
                V3 c, along; float rad, v;
                if (j < low) { const float d = (low - j) * 5.5f; along = {0, 1, 0}; c = H + V3{-hip[0].v * d * .10f, 1 - d, -hip[2].v * d * .1f}; rad = 17.4f + d * .16f; v = .07f - .06f * (low - j) / low; }
                else {
                    static const float at[M] = {-.07f, -.01f, .05f, .12f, .22f, .34f, .46f, .58f, .69f, .79f, .87f, .94f, .99f, 1.02f};
                    const float t = at[j - low]; int k = 0; while (k < 7 && ts[k + 1] < t) k++;
                    const float f = std::clamp((t - ts[k]) / (ts[k + 1] - ts[k]), 0.f, 1.f);
                    rad = r[k] + (r[k + 1] - r[k]) * f + .3f;
                    if (suit == SANDGLASS) rad *= 1 - .13f * std::exp(-(t - .46f) * (t - .46f) * 40) + .04f * std::exp(-(t - .16f) * (t - .16f) * 60);
                    if (suit == WRAPPED && t < .76f) rad = std::max(rad, 16.4f) + .5f;      // a towel hangs straight
                    if (suit == FOAM && t < .97f) rad = std::max(rad, t < .7f ? 16.f : 0.f) + 1.2f;
                    c = mix(mix(H, belly, t), mix(belly, neck, t), t); along = norm(mix(belly - H, neck - belly, std::clamp(t, 0.f, 1.f))); v = (t + .07f) / 1.09f;
                }
                const V3 right = norm(V3{1, 0, 0} - along * along.x), ahead = cross(right, along);
                for (int k = 0; k <= N; k++) {
                    const float g = (k / (float)N - .5f) * 2 * (float)M_PI, sn = std::sin(g), cs = std::cos(g);
                    const float lump = suit == FOAM ? 1.4f * std::sin(k * 1.57f + j * 2.1f) * std::sin(j * 1.7f + 1) : 0;
                    const float roll_ = suit == WRAPPED && towel == 16 && j < low + 8 ? std::remainder(g - t * .034f, 2 * (float)M_PI) : 9, swell = roll_ < 4 ? 3.4f * std::exp(-roll_ * roll_ * 5) * std::min(1.f, (low + 8 - j) / 3.f) : 0;      // the seventh wave goes round and round
                    const V3 o = right * sn + ahead * (cs * .8f), P = c + o * ((low && j < low + 2 ? std::max(skirt[j][k], suit == ROBE ? 0 : rad) : rad) + lump + swell);
                    float w = v;
                    if (suit == WRAPPED || suit == FOAM) w = std::clamp((HEM + (j < low ? 1 - (low - j) * 5.5f : 41 * (-.07f + 1.09f * v))) / TALL, .002f, .998f);
                    if (suit == SANDGLASS && v < .80f) w = std::clamp(.80f * (P.y - H.y + 2 + P.x * slosh.x * .6f + 1.2f * slosh.x * std::sin(P.x * .3f + t * .1f)) / 34, .01f, .78f);      // sand finds its level, whichever way the body leans
                    if (suit == SANDMAN) w = v * 1.45f + regalia.flow;
                    q.m.v[q.v++] = {P, norm(right * sn + ahead * (cs * 1.2f) + along * (j - low > 9 ? .35f * (j - low - 9) : j - low < 1 && !low ? -1.5f : 0)), k / (float)N, w, ~0u};
                }
            }
            for (int j = 0; j < M + low - 1; j++) for (int k = 0; k < N; k++) { const int e0 = j * (N + 1) + k; for (int e : {e0, e0 + 1, e0 + N + 1, e0 + 1, e0 + N + 2, e0 + N + 1}) q.m.i[q.i++] = (u16)e; }
            for (int n = 0; n < npoured; n++) {
                const auto& e = poured[n]; const int o = q.v;
                q.limb(e.a, e.b, e.l, e.pole, e.ra, e.rb, ~0u, n & 1 ? .86f : 1);
                for (int k = o; k < q.v; k++) { const int j = (k - o) / 8, r_ = (k - o) % 8; if (suit == LANTERN) { q.m.v[k].u = .60f + .34f * std::fabs(r_ / 4.f - 1); q.m.v[k].v = .82f - j * .085f; continue; } q.m.v[k].u = std::fabs(r_ / 4.f - 1); q.m.v[k].v = (n & 1 ? 1.3f : .15f) - j * .16f + regalia.flow + (n > 1 ? .5f : 0); }
            }
            cloth = q.m;
            sheen = {};
            const bool tide = suit == WRAPPED && towel == 16, line = suit == WRAPPED && towel == 7;
            if (suit == LANTERN || tide || line) if (Mesh s = fresh(q.v, 0); s.v) {      // the same cloth once more, as light: lamps that wake one after the other, foam on the wave, a gleam
                for (int k = 0; k < q.v; k++) {
                    Vert& e = s.v[k] = q.m.v[k]; const float g = (e.u - .5f) * 2 * (float)M_PI;
                    float on = 0;
                    if (suit == LANTERN) { const float p_ = .5f + .5f * std::sin(e.v * 7.5f + t * .075f); on = std::min(1.f, .22f + .30f * glow + .78f * p_ * p_); }
                    else if (e.v < CHEST - .02f) {
                        float d = g - std::remainder(t * (tide ? .034f : .05f), 2 * (float)M_PI) + (tide ? 0 : (e.v - .4f) * .9f); d = std::remainder(d, 2 * (float)M_PI);
                        on = tide ? .85f * std::exp(-(d - .16f) * (d - .16f) * 34) : .7f * std::exp(-d * d * 26);
                    }
                    e.c = 0xFFFFFF | (u32)(255 * on) << 24;
                }
                s.i = q.m.i; s.ni = q.i; sheen = s;
            }
        }
    }
    // the head sits on the neck and turns with it, a little late
    Mtx_Identity(&headM);
    Mtx_Translate(&headM, neck.x * sx, (neck.y - 1) * sy, neck.z * sx, true);
    Mtx_RotateZ(&headM, turn[2].x * RAD + a * .5f, true);
    Mtx_RotateY(&headM, turn[0].x * RAD, true);
    Mtx_RotateX(&headM, turn[1].x * RAD, true);
    Mtx_Scale(&headM, 1 - sq * .35f, 1 + sq * .5f, 1 - sq * .35f);
    {
        Dangle::Body d; d.hips = H; d.belly = belly; d.neck = neck; d.palm[0] = palm[0]; d.palm[1] = palm[1]; d.fore[0] = fore[0]; d.fore[1] = fore[1]; d.skull = skull; d.skullY = skullY;
        d.roll = turn[2].x * RAD + a * .5f; d.nod = turn[1].x * RAD; d.turn = turn[0].x * RAD; d.girth = suit == ROBE || suit == WRAPPED ? 1.8f : suit == FOAM ? 5 : suit == LESSON ? 1 : .3f; d.yaw = facing + about.x * (float)M_PI; d.t = t; d.head = headM;
        d.low = holding == TURN; d.deep = std::min(1.f, deep / 50.f);
        dangle.step(d);
        along = dangle.round(d, fav); combs = dangle.glow(d);
        trail = dangle.top(d);
        Regalia::On w; w.suit = suit; w.along = with; w.cap = cap == 7; w.lens = eyes == 5; w.stir = stirred;
        if (Regalia::any(w)) {
            for (int k = 0; k < 2; k++) { w.glass[k] = fromHead(lensAt[k], neck); w.out[k] = norm(fromHead(lensAt[k] + lensOut[k], neck) - w.glass[k]); w.foot[k] = {foot[k][0].x, foot[k][1].x, foot[k][2].x}; }
            for (int k = 0; k < 3; k++) w.crown[k] = fromHead(crown[k], neck);
            w.medal = dangle.medal(); w.face = dangle.medalFace();
            regalia.step(d, w); regalia.build(d, w);
        } else regalia.solid = regalia.light = {};
    }
    if (cap == CAPS + JELLYFISH) {                                                // what hangs from it drifts after the head
        Builder q; q.m = fresh(9 * 7 * 5, 9 * 6 * 5 * 6);
        if (q.m.v) for (int k = 0; k < 9; k++) {
            const float g = (.30f + 1.40f * k / 8) * (float)M_PI, down = 30 + (k * 7) % 4 * 6.f;      // all round but in front of the face
            // each grows out of the rim itself, scallops and all: it starts up inside the bell, comes through the hem and hangs from there
            const V3 R = {skull.x * 1.045f, skull.y * 1.07f, skull.z * 1.06f};
            auto bell = [&](float u, float big) { const float th = u * (1.26f + .07f * std::cos(g * 8)); return V3{R.x * std::sin(th) * std::sin(g) * big, skullY + R.y * std::cos(th) * big, R.z * std::sin(th) * std::cos(g) * big}; };
            const V3 in = bell(.90f, 1.225f), root = bell(.985f, 1.255f);
            V3 e[7]; float w[7];
            e[0] = in; w[0] = 3.4f;
            for (int j = 0; j < 6; j++) {
                const float s_ = j / 5.f, bend = s_ * s_;
                e[j + 1] = root + V3{std::sin(g) * bend * 5 + drag[0].x * 60 * bend + 2.6f * s_ * std::sin(t * .05f + j * 1.1f + k * 2), -down * s_, std::cos(g) * bend * 5 + drag[1].x * 60 * bend + 2.2f * s_ * std::cos(t * .043f + j + k)};
                w[j + 1] = 3.6f - 2.8f * std::sqrt(s_);
            }
            const int from = q.v;
            q.tube(e, w, 7, 5, k % 2 ? 0xFFE8D8FF : 0xFFB87CFF);
            for (int n = from; n < from + 10; n++) q.m.v[n].c = 0xFFE8D8FF;      // in the hem's colour where it leaves it
        }
        trail = q.m;
    }
    if (cap == CAPS + wardrobe::LEGS) {                                           // its own, coming out at the top: whoever goes down far enough gets there
        Builder q; q.m = fresh(420, 2200);
        if (q.m.v) {
            const u32 skin = pack(SKIN[look.skin]), fav = pack(SHIRT[look.shirt]);
            const float bob_ = .9f * std::sin(kick * .5f), sway_ = drag[0].x * 14, wide = want == CHEER || acting >= 0 ? .34f : .12f;
            const V3 waist = {0, worn.crest + bob_, 0}, seat = waist + V3{sway_ * .3f, 6.4f, drag[1].x * 4};
            const V3 trunk[4] = {waist, waist + V3{sway_ * .12f, 3, 0}, seat, seat + V3{0, 2.0f, 0}}; const float tr[4] = {8.2f, 8.8f, 8.2f, 4.4f};
            q.tube(trunk, tr, 4, 10, fav);
            for (int s = -1; s <= 1; s += 2) {
                const float a = kick + (s > 0 ? (float)M_PI : 0), out_ = wide + .20f * (1 + std::sin(a)), fro = .38f * std::cos(a), bend = .55f + .50f * std::sin(a - .9f);
                const V3 hip_ = seat + V3{s * 4.3f, -.6f, 0}, up_ = norm({s * out_ + sway_ * .03f, 1, fro}), knee = hip_ + up_ * 9.6f;
                const V3 low = norm({s * (out_ - bend * .55f), 1 - bend * .45f, fro - bend * .9f}), heel = knee + low * 9.0f;
                const V3 leg[6] = {hip_, hip_ + up_ * 4.6f, hip_ + up_ * 4.8f, knee, knee + low * 4.4f, heel}; const float lr[6] = {4.6f, 5.0f, 3.9f, 3.5f, 3.4f, 2.6f};
                const int from = q.v;
                q.tube(leg, lr, 6, 7, skin);
                for (int n = from; n < std::min(q.v, from + 14); n++) q.m.v[n].c = fav;      // the legs of its trunks
                const V3 toe = norm(V3{s * .25f, .35f, .9f}); q.ball(heel + toe * 2.4f + low * .4f, toe, 3.0f, 1.55f, skin);
            }
            for (int k = 0; k < 6; k++) {                                         // what it kicks up
                const float u = std::fmod(kick * .16f + k * .37f, 1.f), g = k * 2.4f + std::floor(kick * .16f + k * .37f) * 1.7f, r = 8 + 13 * u, y_ = worn.crest + 2 + 26 * u * (1 - u) - 7 * u;
                const V3 at = {r * std::sin(g), y_, r * std::cos(g)}, p[3] = {at - V3{0, 1, 0}, at, at + V3{0, 1, 0}}; const float w[3] = {.2f, 1.1f, .2f};
                q.tube(p, w, 3, 4, 0xFF1FC6FF);
            }
            trim(q.m, q.v, q.i);
            trail = q.m;
        }
    }
    if (cap == CAPS + wardrobe::RAIN) {                                           // it rains on whoever sulked: some of it lands on the head, the rest runs past
        constexpr int DROPS = 16;
        Builder q; q.m = fresh(DROPS * 3 * 4, DROPS * 2 * 4 * 6);
        const V3 R = {skull.x * 1.1f, skull.y * 1.12f, skull.z * 1.1f};
        if (q.m.v) for (int k = 0; k < DROPS; k++) {
            const float a = k * 2.4f, r = std::sqrt((k + .5f) / DROPS) * 1.22f, from = skullY + R.y + 12, to = r < .97f ? skullY + R.y * std::sqrt(1 - r * r) : skullY - R.y * 1.1f;
            const float y = from - std::fmod(t * 2.3f + k * 37, 56), wide = y > to + 2 ? 1.0f : 0;
            const V3 at = {R.x * r * std::sin(a), std::max(y, to), R.z * r * std::cos(a)}, p[3] = {at + V3{0, 5, 0}, at + V3{0, 1.4f, 0}, at};
            const float w[3] = {.15f, .9f * wide, .5f * wide};
            q.tube(p, w, 3, 4, 0xFFF6CE82);
        }
        trail = q.m;
    }
}

void Mii::grip(V3 at, float k, float yaw, V3& mid, float& roll) const {
    const V3 m = (palm[0] + palm[1]) * .5f, d = palm[1] - palm[0];
    const float x = m.x * k * sx, z = -m.z * k * sx, c = std::cos(yaw), s = std::sin(yaw);
    mid = at + V3{x * c + z * s, (m.y + 84) * k * sy, z * c - x * s};
    roll = std::clamp(std::atan2(d.y * sy, d.x * sx), -.4f, .4f);
}

// The hair goes under it: pressed to the head there, freed little by little below the edge. A swimmer's fringe is tucked away.
void Mii::press(const std::function<float(float)>& low, float room, bool fringe, V3 R) {
    std::vector<Vert> hv = hairV;
    std::vector<float> lift(hv.size(), -1);
    for (Vert& e : hv) {
        const V3 q = {e.p.x / R.x, (e.p.y - skullY) / R.y, e.p.z / R.z};
        const float far = len(q);
        if (far < .01f) continue;
        const float below = std::acos(std::clamp(q.y / far, -1.f, 1.f)) - low(std::atan2(q.x, q.z)), free_ = below < .09f ? room : room + (below - .09f) * .9f;
        const float f = fringe ? 0 : std::clamp((q.z / far - .10f) / .35f, 0.f, 1.f), most = free_ + (.72f - free_) * f * f * (3 - 2 * f);
        if (far > most) {
            const V3 k = q * (most / far), o = {k.x * R.x, k.y * R.y, k.z * R.z};
            const float skin = f < .5f && below > -.2f ? reach({0, skullY, 0}, norm(o), true) + .7f + (fringe ? std::clamp((below + .05f) / .15f, 0.f, 1.f) : 0) : 0;      // a head is no egg: never into it, and where it shows well clear of it
            e.p = V3{0, skullY, 0} + o * std::max(1.f, skin / std::max(1.f, len(o)));
            if (f < .5f && below > .03f && below < .6f) lift[&e - hv.data()] = 0;
        }
    }
    if (fringe) for (size_t k = 0; k + 2 < hairI.size(); k += 3) {                    // three corners clear of the forehead, and the middle may still be in it
        Vert* const c[3] = {&hv[hairI[k]], &hv[hairI[k + 1]], &hv[hairI[k + 2]]};
        if (lift[c[0] - hv.data()] < 0 && lift[c[1] - hv.data()] < 0 && lift[c[2] - hv.data()] < 0) continue;
        const V3 mid = {0, skullY, 0}, m = (c[0]->p + c[1]->p + c[2]->p) * (1 / 3.f) - mid;
        const float far = len(m), lack = far > 1 ? reach(mid, m * (1 / far), true) + .6f - far : 0;
        for (Vert* e : c) if (float& up = lift[e - hv.data()]; up >= 0) up = std::max(up, std::min(lack, 1.4f));
    }
    for (size_t k = 0; k < hv.size(); k++) if (lift[k] > 0) hv[k].p = hv[k].p + norm(hv[k].p - V3{0, skullY, 0}) * lift[k];      // only what is below the edge: above it the hat is close
    std::vector<u16> hi;
    for (size_t k = 0; k + 2 < hairI.size(); k += 3) {
        const V3 a = hv[hairI[k]].p, b = hv[hairI[k + 1]].p, c = hv[hairI[k + 2]].p, m = (a + b + c) * (1 / 3.f);
        if (!fringe && m.z > R.z * .45f) continue;
        for (int q = 0; q < 3; q++) hi.push_back(hairI[k + q]);
    }
    if (hi.size()) tuck = keep(hv, hi);
    else tuck = {};
}
void Mii::hatted(int k, V3 R) {
    wardrobe::hat(k, {R, skullY, [this](V3 d) { return std::max(12.f, reach({0, skullY, 0}, d)); }, [this](V3 d) { return std::max(12.f, reach({0, skullY, 0}, d, true)); }}, worn);
    if (const float e = worn.edge) press([e](float) { return e; }, worn.room, true, R);
    if (worn.way == wardrobe::Made::CRAWL) for (int n = 0; n < 24; n++) { const float a = n * 2 * (float)M_PI / 24; worn.path[n] = 0; for (float th : {.50f, .62f, .74f}) for (int s = -1; s <= 1; s++) worn.path[n] = std::max(worn.path[n], reach({0, skullY, 0}, norm({std::sin(th) * std::sin(a + s * .2f), std::cos(th), std::sin(th) * std::cos(a + s * .2f)}))); }
    if (worn.print || worn.grain) {
        std::vector<u32> px(64 * 64);
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) px[y * 64 + x] = worn.print ? wardrobe::page(x, y) : wardrobe::sandy(x, y);
        upload(skin_, px, 64, 64);
        if (worn.grain) for (int n = 0; n < worn.fixed.nv; n++) { Vert& e = worn.fixed.v[n]; e.u = (e.p.x + e.p.z * .7f) * .035f; e.v = (e.p.y + e.p.z * .5f) * .035f; }
        if (worn.grain && worn.fixed.v) GSPGPU_FlushDataCache(worn.fixed.v, worn.fixed.nv * sizeof(Vert));
    }
}
void Mii::clothed() {
    drop(weave); drop(glowing); weave = glowing = {};
    if (suit < 0) return;
    std::vector<u32> px(64 * 64);
    for (int part = 0; part < (suit == wardrobe::NIGHT || suit == wardrobe::LANTERN ? 2 : 1); part++) {
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) { const float u = (x + .5f) / 64, v = 1 - (y + .5f) / 64; px[y * 64 + x] = part ? wardrobe::light(suit, u, v, x, y) : suit == wardrobe::WRAPPED ? wardrobe::towelling(towel, u, v, pack(SHIRT[look.shirt]), pack(SKIN[look.skin]), x, y) : wardrobe::weave(suit, u, v, pack(SHIRT[look.shirt]), pack(SKIN[look.skin]), x, y); }
        if (suit == wardrobe::WRAPPED) {                                      // its edge is the mean of what is up there
            u32 sum[3] = {}; for (int x = 0; x < 64; x++) for (int c = 0; c < 3; c++) sum[c] += px[15 * 64 + x] >> 8 * c & 255;
            rolled = 0xFF000000; for (int c = 0; c < 3; c++) rolled |= std::min<u32>(255, sum[c] / 64 + 14) << 8 * c;
        }
        upload(part ? glowing : weave, px, 64, 64);
    }
}

// Caps and goggles are fitted to the skull this Mii has, so they fit every Mii.
// How far out the head and its hair reach, all round: what is worn has to clear it. Once for a head, and it takes a tenth of a second, so it is
// done bit by bit while the Mii stands there; whoever cannot wait asks for the rest at once.
void Mii::net(int spots) {
    const V3 R = {skull.x * 1.045f, skull.y * 1.07f, skull.z * 1.06f};
    for (; spots-- && nets < (NT + 1) * NA; nets++) {
        const int j = nets / NA, k = nets % NA;
        if (!j && k) { raw[0][k] = raw[0][0]; must[0][k] = must[0][0]; continue; }
        const float th = std::max(.01f, LOW * j / NT), a = 2 * (float)M_PI * k / NA;
        const V3 e = {R.x * std::sin(th) * std::sin(a), R.y * std::cos(th), R.z * std::sin(th) * std::cos(a)};
        const float skin = reach({0, skullY, 0}, norm(e), true), locks = std::min(reach({0, skullY, 0}, norm(e)), skin * 1.35f);      // much hair fills a cap out: it is not a bald head
        must[j][k] = std::max(1.f, (skin + 1.4f) / len(e)); raw[j][k] = std::max(must[j][k], (skin + 1.4f + .32f * std::max(0.f, locks - skin - 3)) / len(e));
    }
    if (nets < (NT + 1) * NA) return;
    netted = true;
    for (int j = 0; j <= NT; j++) for (int k = 0; k < NA; k++) {
        float m = raw[j][k];
        for (int y = std::max(0, j - 1); y <= std::min(NT, j + 1); y++) for (int x = -1; x <= 1; x++) m = std::max(m, raw[y][(k + x + NA) % NA] * .985f);
        out_[j][k] = m;
    }
    for (size_t n = 0; n < bare; n++) {                                         // a corner of the skull may lie between two spots of the net
        const V3 p = shell[n] - V3{0, skullY, 0}, q = {p.x / R.x, p.y / R.y, p.z / R.z};
        const float l = len(q), th = std::acos(std::clamp(q.y / std::max(.01f, l), -1.f, 1.f)), a = std::atan2(q.x, q.z), f = .5f + .5f * std::cos(a);
        if (th > 1.86f - .66f * f * f) continue;                                // below the edge of a cap
        const float need = l * (1 + 1.3f / std::max(1.f, len(p))), y = std::min(th / LOW * NT, NT - .001f), x = a / (2 * (float)M_PI) * NA;
        const int j = (int)y, k = ((int)std::floor(x) + NA) % NA;
        for (int s : {j, j + 1}) for (int r : {k, (k + 1) % NA}) must[s][r] = std::max(must[s][r], need), out_[s][r] = std::max(out_[s][r], need);
    }
    for (int n = 0; n < 5; n++) {                                               // hair in tufts would make it lumpy: rubber is drawn smooth over them, but never into the skin
        std::memcpy(raw, out_, sizeof raw);
        float top = 0; for (int k = 0; k < NA; k++) top += raw[1][k] / NA;
        for (int j = 0; j <= NT; j++) for (int k = 0; k < NA; k++) {
            const float mean = j ? (raw[j][k] * 2 + raw[j - 1][k] + raw[std::min(NT, j + 1)][k] + raw[j][(k + 1) % NA] + raw[j][(k + NA - 1) % NA]) / 6 : (raw[0][0] + top) * .5f;
            out_[j][k] = std::max(must[j][k], mean);
        }
    }
    for (int k = 1; k < NA; k++) out_[0][0] = std::max(out_[0][0], out_[0][k]);
    for (int k = 1; k < NA; k++) out_[0][k] = out_[0][0];
}
void Mii::wear(int c_, int e_, int s_, int with_, int towel_) {
    if (with_ != with) { with = with_; dangle.wear(with); }
    if (s_ != suit || (s_ == wardrobe::WRAPPED && towel_ != towel)) { suit = s_; towel = towel_; clothed(); squash.v -= .05f; }
    if (c_ == cap && e_ == eyes) return;
    pop = 1;
    const bool other = c_ != cap;
    cap = c_; eyes = e_;
    drop(hat); drop(specs); drop(tash); tash = {}; drop(tuck); drop(worn.fixed); drop(worn.loose); drop(skin_); hat = specs = tuck = {}; worn = {}; skin_ = {};
    const V3 R = {skull.x * 1.045f, skull.y * 1.07f, skull.z * 1.06f};
    // An egg of this size is what a cap would like to be. Heads are squarer than that, a console's most of all: where the skin would come
    // through, it stretches. Measured in a net of directions, each spot as far out as the highest one near it.
    auto blend1 = [](float a, float b, float u) { return a + (b - a) * u; };
    auto egg = [&](float th, float a) { return V3{R.x * std::sin(th) * std::sin(a), R.y * std::cos(th), R.z * std::sin(th) * std::cos(a)}; };
    if (cap >= 0 || eyes >= 0) while (!netted) net(NA);
    auto at = [&](float th, float a, float big) {
        const float y = std::clamp(th / LOW * NT, 0.f, NT - .001f), x = a / (2 * (float)M_PI) * NA, fx = x - std::floor(x), fy = y - std::floor(y);
        const int j = (int)y, k = (((int)std::floor(x)) % NA + NA) % NA, l_ = (k + 1) % NA;
        const float m = big * blend1(blend1(out_[j][k], out_[j][l_], fx), blend1(out_[j + 1][k], out_[j + 1][l_], fx), fy);
        return V3{0, skullY, 0} + egg(th, a) * m;
    };
    if (cap >= CAPS) hatted(cap - CAPS, R);
    if (other) dangle.don(cap - CAPS, worn.crest);
    if (cap >= 0 && cap < CAPS) {
        constexpr int A = 36, N = 14;
        auto low = [](float a) { const float f = .5f + .5f * std::cos(a); return 1.86f - .66f * f * f; };      // higher over the brow, down over the ears and the neck
        static const u32 base[8] = {0xFF3A4BFF, 0xFFFF6D3D, 0xFF1FC6FF, 0xFF5AD63C, 0xFF3C2C28, 0xFFAC9678, 0xFFF2FCFC, 0xFF1FC6FF}, band[8] = {0, 0, 0xFFF2FCFC, 0, 0xFF288CFF, 0, 0, 0xFF3A4BFF};
        std::vector<Vert> v; std::vector<u16> i;
        auto shade = [](u32 k, float m) { u32 o = k & 0xFF000000; for (int s = 0; s < 24; s += 8) o |= (u32)std::min(255.f, (k >> s & 255) * m) << s; return o; };
        for (int j = 0; j <= N + 1; j++) for (int k = 0; k < A; k++) {
            const float a = 2 * (float)M_PI * k / A, th = std::max(.02f, low(a) * std::min(j, N) / N), big = j > N ? .93f : 1;
            const V3 p = at(th, a, big), n = norm({p.x / (R.x * R.x), (p.y - skullY) / (R.y * R.y), p.z / (R.z * R.z)});
            u32 col = base[cap];
            if (band[cap] && std::fabs(p.x) < R.x * .20f) col = band[cap];
            if (j >= N) col = shade(base[cap], .66f);
            v.push_back({p, n, .5f, .5f, col});
        }
        for (int j = 0; j <= N; j++) for (int k = 0; k < A; k++) { const u16 q = j * A + k, r = j * A + (k + 1) % A; for (int e : {(int)q, q + A, (int)r, (int)r, q + A, r + A}) i.push_back((u16)e); }
        auto disc = [&](float th, float a, float r, u32 col, float up) {              // a round patch that lies on the rubber
            const V3 m = at(th, a, up), n = norm(m - V3{0, skullY, 0}), s = norm(cross({0, 1, .01f}, n)), t = cross(n, s);
            const u16 o = (u16)v.size();
            v.push_back({m + n * .5f, n, .5f, .5f, col});
            for (int k = 0; k < 8; k++) { const float g = k * (float)M_PI / 4; v.push_back({m + s * (r * std::cos(g)) + t * (r * std::sin(g)), n, .5f, .5f, col}); }
            for (int k = 0; k < 8; k++) for (int e : {(int)o, o + 1 + k, o + 1 + (k + 1) % 8}) i.push_back((u16)e);
        };
        crown[0] = at(.66f, -.62f, 1.05f); crown[1] = at(.30f, .5f, 1.05f); crown[2] = at(.92f, .70f, 1.05f);
        if (cap == 7) {                                                                // a champion's star, raised, on the band
            const V3 mid = {0, skullY, 0}, m = at(.86f, 0, 1.0f), n = norm(m - mid), s = norm(cross({0, 1, .01f}, n)), t_ = cross(n, s);
            auto lie = [&](V3 p, float up) { const V3 q = p - mid; const float th = std::acos(std::clamp(q.y / R.y / len({q.x / R.x, q.y / R.y, q.z / R.z}), -1.f, 1.f)); const V3 on = at(th, std::atan2(q.x / R.x, q.z / R.z), 1); return on + norm(on - mid) * up; };      // it follows the rubber
            for (int part = 0; part < 2; part++) {
                const u16 o = (u16)v.size(); const float big = part ? 6.8f : 8.6f, up = part ? 1.9f : .8f;
                v.push_back({m + n * (up + (part ? 1.4f : 0)), n, .5f, .5f, part ? 0xFFFFFFFF : 0xFF1870C0});
                for (int k = 0; k < 10; k++) { const float g = k * (float)M_PI / 5, r = big * (k & 1 ? .46f : 1); v.push_back({lie(m + s * (r * std::sin(g)) - t_ * (r * -std::cos(g)), up), norm(n + (s * std::sin(g) + t_ * std::cos(g)) * .5f), .5f, .5f, part ? (k & 1 ? 0xFFD8F4FF : 0xFFF8FEFF) : 0xFF1870C0}); }
                for (int k = 0; k < 10; k++) for (int e : {(int)o, o + 1 + k, o + 1 + (k + 1) % 10}) i.push_back((u16)e);
            }
        }
        if (cap == 3) for (int r = 0; r < 3; r++) for (int k = 0; k < 4 + r * 4; k++) disc(.30f + r * .36f, (k + r * .5f) * 2 * (float)M_PI / (4 + r * 4), 3.6f, 0xFFF2FCFC, 1.025f);
        if (cap == 6) {
            static const u32 petal[4] = {0xFFA88AFF, 0xFF1FC6FF, 0xFFF6CE82, 0xFF288CFF};
            for (int r = 0; r < 3; r++) for (int k = 0; k < 3 + r * 4; k++) {
                const float th = .26f + r * .40f, a = (k + r * .4f) * 2 * (float)M_PI / (3 + r * 4);
                for (int q = 0; q < 5; q++) { const float g = q * 1.2566f; disc(th + .10f * std::cos(g), a + .10f * std::sin(g) / std::max(.4f, std::sin(th)), 2.7f, petal[(k + r) % 4], 1.03f); }
                disc(th, a, 1.8f, 0xFF283C96, 1.06f);
            }
        }
        if (cap == 5) {                                                                // the fin, thick at its root
            static const float zy[6][2] = {{17, 0}, {8, 12}, {-4, 21}, {-14, 25}, {-10, 12}, {-13, 0}};
            const float top = at(.02f, 0, 1).y - 3;
            for (int s = -1; s <= 1; s += 2) {
                const u16 o = (u16)v.size();
                for (auto& q : zy) v.push_back({{s * (q[1] > 1 ? .7f + (25 - q[1]) * .09f : 4.2f), top + q[1] - (q[1] < 1 ? 1.5f : 0), q[0]}, {(float)s, .25f, 0}, .5f, .5f, 0xFF88705A});
                for (int k = 1; k < 5; k++) for (int e : {(int)o, o + k, o + k + 1}) i.push_back((u16)e);
            }
            const u16 o = (u16)(v.size() - 12);
            for (int k = 0; k < 6; k++) { const int l = (k + 1) % 6; for (int e : {o + k, o + 6 + k, o + l, o + l, o + 6 + k, o + 6 + l}) i.push_back((u16)e); }
        }
        hat = keep(v, i);
        press(low, .985f, false, R);
    }
    if (eyes == DISGUISE) disguise();
    else if (eyes >= 0) {
        static const u32 lens[6] = {0xFFF6CE82, 0xFF288CFF, 0xFFA88AFF, 0xFF58483C, 0xFFF6CE82, 0xFF5A3414}, rim[6] = {0xFF4A2E08, 0xFF4A2E08, 0xFF502878, 0xFFF2FCFC, 0xFF3A4BFF, 0xFF145C98};
        std::vector<Vert> v(3000); std::vector<u16> i(12000);
        Builder b; b.m = {v.data(), i.data(), 0, 0};
        const bool up = cap >= 0 && cap < CAPS, down = cap >= CAPS;                     // on the cap; without one, on the hair's edge; under a hat, over the eyes
        const float level = std::acos(std::clamp((eyeAt - skullY) / R.y, -.5f, .8f));
        const float big = up ? 1.03f : 1.10f;
        V3 sp[26]; float sr[26];
        for (int k = 0; k <= 24; k++) { const float a = 2 * (float)M_PI * k / 24 + (float)M_PI, f = .5f + .5f * std::cos(a); sp[k] = at(down ? level : 1.46f - .44f * f, a, big); sr[k] = 1.7f; }
        const V3 mid = {0, skullY, 0};
        float out[25], even[25];
        if (!up) {                                                                      // it lies on whatever hair there is, and is tight: it spans what is hollow
            for (int k = 0; k <= 24; k++) { const V3 d = norm(sp[k] - mid); out[k] = std::max(reach(mid, d), 12.f) + 1.1f; }
            for (int n = 0; n < 3; n++) { for (int k = 0; k <= 24; k++) even[k] = std::max(out[k], (out[(k + 23) % 24] + out[(k + 1) % 24]) * .5f); std::memcpy(out, even, sizeof out); }
            for (int k = 0; k <= 24; k++) sp[k] = mid + norm(sp[k] - mid) * out[k];
        }
        sp[25] = sp[1]; sr[25] = sr[1];                                                 // it laps over itself, so that it has no ends
        b.tube(sp, sr, 26, 6, rim[eyes]);
        const bool mask = eyes == 4;
        for (int s = mask ? 0 : -1; s <= (mask ? 0 : 1); s += 2) {
            V3 m = down ? at(level, std::asin(std::clamp(s * eyeWide / (R.x * std::sin(level)), -.9f, .9f)), big) : at(1.0f, s * .43f, big);
            const V3 n = norm(m - mid);
            if (!up) {                                                                  // a cup is wide: it rests on the highest spot under it
                float far = 0;
                for (int k = 0; k < 9; k++) far = std::max(far, reach(mid, norm(m + V3{(k % 3 - 1) * 6.f, (k / 3 - 1) * 5.f, 0} - mid)));
                m = mid + n * (std::max(far, 12.f) + .4f);
            }
            const V3 t[5] = {m - n * .5f, m, m + n * 2.6f, m + n * 3.6f, m + n * 3.7f}; const float r[5] = {9.4f, 9.8f, 9.0f, 7.0f, .1f};
            const V3 g[4] = {m + n * 1.9f, m + n * 2.8f, m + n * 3.7f, m + n * 4.1f}; const float gr[4] = {7.6f, 7.5f, 5.2f, .1f};
            const int v0 = b.v;
            lensAt[s > 0] = m; lensOut[s > 0] = n;
            b.tube(t, r, 3, 14, rim[eyes], .74f); b.tube(g, gr, 4, 14, lens[eyes], .74f);
            if (eyes == 5) for (int k = b.v - 4 * 14; k < b.v; k++) {                    // a mirror of gold: the ceiling bright in it, the water dark, and a line between them
                static const u32 up_[4] = {0xFFE8FFFF, 0xFF50DCFF, 0xFF1C9CF0, 0xFF1464B8};
                const float h = std::clamp((v[k].p.y - m.y) / 6.4f, -1.f, 1.f); v[k].c = up_[h > .45f ? 0 : h > .0f ? 1 : h > -.5f ? 2 : 3];
            }
            if (mask) for (int k = v0; k < b.v; k++) { V3& q = v[k].p; q.x *= 2.1f; q.z -= q.x * q.x * .016f; }           // one wide glass, bent round the brow
        }
        v.resize(b.v); i.resize(b.i);
        specs = keep(v, i);
    }
}

// Glasses with a nose, brows and a moustache on them. It all goes by this face: how far apart its eyes are, and where its nose is.
void Mii::disguise() {
    constexpr u32 BLACK = 0xFF2C2420, HAIR = 0xFF2A2C3C, STRAND = 0xFF46485C, ROSY = 0xFF90B4F6, WARM = 0xFF7C96EE;
    std::vector<Vert> v(2600); std::vector<u16> i(12000);
    Builder b; b.m = {v.data(), i.data(), 0, 0};
    auto skinAt = [&](float x, float y) { return std::max(0.f, reach({x, y, 0}, {0, 0, 1}, true)); };
    const float wide = std::clamp(eyeWide, 10.f, 13.5f), y = eyeAt, big = std::min(8.6f, wide - 1.6f), under = std::min(noseIs.y, y - 6.5f);
    float z = 0; for (int s : {-1, 0, 1}) for (float e : {0.f, .7f, -.7f}) z = std::max(z, skinAt(s * wide + e * big, y + e * big * .6f));
    z += 1.6f;
    auto bend = [&](float x) { return -x * x * .008f; };
    for (int s : {-1, 1}) {
        V3 p[19]; float r[19];
        for (int k = 0; k <= 18; k++) { const float a = 2 * (float)M_PI * k / 18, x = s * wide + big * 1.06f * std::sin(a); p[k] = {x, y + big * .96f * std::cos(a), z + bend(x)}; r[k] = 1.35f; }
        b.tube(p, r, 19, 6, BLACK);
        const float x0 = s * (wide + big * 1.06f), ear = s * std::max(skull.x - 1, std::fabs(x0) - 1);      // and back over the ears
        const V3 t[5] = {{x0, y + 1.5f, z + bend(x0)}, {x0 + (ear - x0) * .45f, y + 1.6f, z + bend(x0) - 4}, {ear, y + 1.4f, skull.z * .34f}, {ear, y + .8f, -2}, {ear * .97f, y - 4, -7}}; const float tr[5] = {1.3f, 1.4f, 1.3f, 1.2f, .8f};
        b.tube(t, tr, 5, 5, BLACK);
        V3 e[8]; float er[8];                                                          // a brow, tufted
        for (int k = 0; k < 8; k++) { const float u = k / 7.f, x = s * (wide - big * .95f + u * big * 2.0f); e[k] = {x, y + big + 2.6f + 2.8f * std::sin(u * 2.5f + .25f), z + bend(x) + .8f}; er[k] = k == 0 ? .5f : k == 7 ? .3f : 2.5f - .9f * u + .35f * (k & 1); }
        const int v0 = b.v; b.tube(e, er, 8, 6, HAIR);
        for (int k = v0; k < b.v; k++) if ((k - v0) % 6 % 2) v[k].c = STRAND;
    }
    const V3 bridge[3] = {{-(wide - big) - .4f, y + 1.6f, z}, {0, y + 2.8f, z + .4f}, {wide - big + .4f, y + 1.6f, z}}; const float br[3] = {1.3f, 1.4f, 1.3f};
    b.tube(bridge, br, 3, 5, BLACK);
    const float tip = std::max(skinAt(0, under), z - 3) + 5.2f;                          // the nose: down from between the glasses, and round at the end
    const V3 n[7] = {{0, y + 1.6f, z - .8f}, {0, y + .6f, z}, {0, (y + under) / 2 + .6f, z + 1.9f}, {0, under + 1.6f, tip - 2.2f}, {0, under - .8f, tip - 2.4f}, {0, under - 3.0f, tip - 3.8f}, {0, under - 3.9f, tip - 4.6f}}; const float nr[7] = {.4f, 1.9f, 2.9f, 4.6f, 4.9f, 3.0f, .3f};
    b.tube(n, nr, 7, 10, ROSY);
    for (int s : {-1, 1}) b.ball({s * 4.1f, under - 1.4f, tip - 5.0f}, {0, 1, 0}, 2.7f, .95f, WARM);
    v.resize(b.v); i.resize(b.i); specs = keep(v, i);
    v.assign(900, {}); i.assign(5000, 0); Builder m; m.m = {v.data(), i.data(), 0, 0};
    const float low = under - 5.6f; tashAt = {0, low + 1.5f, skinAt(0, low)};
    for (int s : {-1, 1}) for (int l = 0; l < 3; l++) {                                  // three locks a side, one over the other, that turn up at their ends
        V3 p[7]; float r[7];
        for (int k = 0; k < 7; k++) { const float u = k / 6.f, x = s * (.3f + (12.8f - l * 1.9f) * u), h = low + 1.5f - l * 1.35f - 3.0f * std::sin(u * 2.7f) + (l ? 0 : 1.6f * u * u); p[k] = V3{x, h, std::max(skinAt(x, h), skinAt(x * .8f, h)) + 1.3f + .5f * (l == 1)} - tashAt; r[k] = k == 6 ? .25f : k == 0 ? 1.3f : 1.5f + .8f * std::sin(u * (float)M_PI); }
        const int v0 = m.v; m.tube(p, r, 7, 6, HAIR);
        for (int k = v0; k < m.v; k++) if ((k - v0) % 6 == l % 3 || (k - v0) % 6 == 4) v[k].c = STRAND;
    }
    v.resize(m.v); i.resize(m.i); tash = keep(v, i);
}
float Mii::reach(V3 from, V3 dir, bool skin) const {
    float far = 0;
    for (size_t k = 0, all = skin ? bare : shell.size(); k + 2 < all; k += 3) {
        const V3 a = shell[k] - from, u = shell[k + 1] - shell[k], w = shell[k + 2] - shell[k], h = cross(dir, w);
        const float d = dot(u, h);
        if (std::fabs(d) < 1e-5f) continue;
        const V3 s = a * -1.f, q = cross(s, u);
        const float m = dot(s, h) / d, n = dot(dir, q) / d;
        if (m >= -.001f && n >= -.001f && m + n <= 1.001f) far = std::max(far, dot(w, q) / d);
    }
    return far;
}

#ifdef SELFTEST
const C3D_Mtx* Mii::stage;
#endif
void Mii::draw(V3 at, float k, float yaw, const C3D_Mtx* onto) const {
    C3D_Mtx w;
    Mtx_Identity(&w);
#ifdef SELFTEST
    if (stage) Mtx_Copy(&w, stage);
#endif
    Mtx_Translate(&w, at.x, at.y + 84 * k * sy, at.z, true);
    Mtx_RotateY(&w, yaw + about.x * (float)M_PI, true);
    Mtx_Scale(&w, k, k, -k);                                                    // its face looks out of the screen
    if (onto) { C3D_Mtx t; Mtx_Multiply(&t, onto, &w); w = t; } else facing = yaw;
    Look l;
    if (onto) l.shade();
    C3D_Mtx bw = w;
    Mtx_Scale(&bw, sx, sy, sx);
#ifdef SELFTEST
    if (!bodiless)
#endif
    {
        scene::draw(body, bw, l);
        if (flecks.ni && !onto) scene::draw(flecks, bw, l);
        if (regalia.solid.ni && !onto) scene::draw(regalia.solid, bw, l);
        if (cloth.ni) {
            Look q = l; if (!onto) q.tex = &weave;
            scene::draw(cloth, bw, q);
            if (suds.ni) { scene::Look l; l.shine = .9f; l.rim = .8f; scene::draw(suds, bw, l); }
            if (!onto && sheen.ni) { q.tex = suit == wardrobe::LANTERN ? &glowing : nullptr; q.lit = q.rim = 0; scene::draw(sheen, bw, q); }
            else if (!onto && glowing.data && glow > .02f) { q.tex = &glowing; q.lit = q.rim = 0; q.tint[3] = std::min(1.f, glow); scene::draw(cloth, bw, q); }
        }
    }
    C3D_Mtx hw;
    Mtx_Multiply(&hw, &w, &headM);
    const Face f = face(); Face shown = todo ? OWN : felt && spot == HEAD && felt > 22 ? SHUT : want == CHEER || (felt && spot == BELLY) ? GLAD : f != OWN && masks[f].data ? f : blink < 0 ? SHUT : OWN;      // whoever makes a face does not blink
#ifdef SELFTEST
    if (puppet) shown = masks[mien].data ? (Face)mien : OWN;
#endif
    for (const Part& p : head) {
        if (tuck.ni && p.locks) continue;                                       // pressed under what it wears
        if ((cap >= CAPS || eyes == DISGUISE) && eyes >= 0 && p.glass) continue;      // goggles go where the glasses were
        if (eyes == DISGUISE && p.nose) continue;
        if (onto && p.tex) continue;                                            // a face throws no shadow of its own
        C3D_Mtx m = hw;
        Mtx_Translate(&m, p.at.x, p.at.y, p.at.z, true);
        Mtx_Scale(&m, p.size.x, p.size.y, p.size.z);
        Look q;
        q.tex = p.tex;
        q.lit = p.lit;
        q.rim = p.lit && !p.shell ? .3f : 0;                                      // the inside of hair would glow
        q.shine = p.lit ? .12f : 0;
        if (onto) q.shade();
        if (p.tex == &masks[0]) q.tex = &masks[shown];
        scene::draw(p.m, m, q);
    }
    if (tuck.ni) { Look q; q.rim = 0; q.shine = .12f; if (onto) q.shade(); scene::draw(tuck, hw, q); }
    for (const Mesh* w_ : {&hat, &specs}) if (w_->ni) {
        C3D_Mtx m = hw;
        const float h = pop * pop * 16;
        Mtx_Translate(&m, 0, h, 0, true);
        Look q; q.rim = .3f; q.shine = w_ == &specs ? .5f : .22f;
        if (onto) q.shade();
        scene::draw(*w_, m, q);
    }
    if (tash.ni) {                                                              // a glued-on moustache itches: now and then it gives a twitch, and it hops with whatever is said
        C3D_Mtx m = hw; const int e = t % 260; const float q = e < 34 ? std::sin(e * .74f) * (1 - e / 34.f) * .20f : 0, go = acting >= 0 ? .07f * std::sin(t * .42f) : 0;
        Mtx_Translate(&m, tashAt.x, tashAt.y + pop * pop * 16 + std::fabs(q) * 2.4f, tashAt.z, true); Mtx_RotateZ(&m, q + go, true);
        Look l; l.rim = .3f; l.shine = .1f; if (onto) l.shade();
        scene::draw(tash, m, l);
    }
    if (worn.fixed.ni || worn.loose.ni) {
        C3D_Mtx m = hw;
        Mtx_Translate(&m, 0, pop * pop * 16, 0, true);
        Look q; q.rim = .25f; q.shine = worn.shine;
        if (skin_.data) q.tex = &skin_;
        if (onto) q.shade();
        if (worn.fixed.ni) scene::draw(worn.fixed, m, q);
        q.tex = nullptr;
        if (trail.ni) scene::draw(trail, m, q);
        if (worn.loose.ni) {
            Mtx_Translate(&m, worn.pivot.x, worn.pivot.y, worn.pivot.z, true);
            if (worn.way == wardrobe::Made::SWING) { Mtx_RotateZ(&m, drag[0].x * .5f, true); Mtx_RotateX(&m, .95f + std::clamp(drag[1].x, -.5f, .6f), true); }      // it lies at the back of the neck
            else if (worn.way == wardrobe::Made::SHRINK) { Mtx_RotateZ(&m, drag[0].x * .40f + .03f * std::sin(t * .037f), true); Mtx_RotateX(&m, std::clamp(drag[1].x * .5f, -.22f, .22f), true); const float k = std::max(.12f, tight.x), w_ = std::max(.12f, k - tight.v * 1.5f); Mtx_Translate(&m, 0, 2 * std::max(0.f, 1 - k), 0, true); Mtx_Scale(&m, w_, k, w_); }
            else if (worn.way == wardrobe::Made::TURN) Mtx_RotateY(&m, spin, true);
            else if (worn.way == wardrobe::Made::WOBBLE) { Mtx_RotateZ(&m, drag[0].x * .45f + .035f * std::sin(t * .043f), true); Mtx_RotateX(&m, std::clamp(drag[1].x * .6f, -.25f, .25f), true); }
            else if (worn.way == wardrobe::Made::CRAWL) {                         // once round in a good half minute
                const float a = std::fmod(t * .0032f, 2 * (float)M_PI), q = a / (2 * (float)M_PI) * 24; const int n = (int)q;
                const float up_ = worn.path[n % 24] + (worn.path[(n + 1) % 24] - worn.path[n % 24]) * (q - n), push = .5f + .5f * std::sin(t * .09f);
                Mtx_RotateY(&m, a, true); Mtx_RotateX(&m, .62f, true); Mtx_Translate(&m, 0, up_, 0, true); Mtx_Scale(&m, 1 + .07f * push, 1 - .04f * push, 1);
            }
            scene::draw(worn.loose, m, q);
        }
    }
    if (along.ni) { Look q; q.rim = .25f; q.shine = with == wardrobe::CAPE ? .02f : with == wardrobe::BUBBLES || with == wardrobe::COMB ? .6f : with == wardrobe::MEDAL || with == wardrobe::SNAKE ? .7f : .35f; if (onto) q.shade(); if (!(onto && (with == wardrobe::BUBBLES || with == wardrobe::COMB))) scene::draw(along, bw, q); }
    if (combs.ni && !onto) { Look q; q.lit = q.rim = q.shine = 0; q.cull = GPU_CULL_NONE; scene::draw(combs, bw, q); }
    if (regalia.light.ni && !onto) { Look q; q.lit = q.rim = q.shine = 0; scene::draw(regalia.light, bw, q); }      // last: it shines through nothing
}
