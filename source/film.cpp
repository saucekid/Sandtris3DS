#include "film.h"
#ifdef SELFTEST
#include "gfx.h"
#include "hall.h"
#include "mii.h"
#include "scene.h"
#include "save.h"
#include "selftest.h"
#include "wardrobe.h"
#include <cmath>
#include <cstdio>
#include <cstring>

#ifdef FILMING                                                                   // a build to film with, not to test with: it takes the room for its stage from the heap (put a #define on top)
extern "C" { u32 __ctru_heap_size = 14 << 20, __ctru_linear_heap_size = 44 << 20; }
#endif
namespace film {
namespace {
using scene::Vert;
struct Head { float eye[3], at[3], roll, fov; u32 flags, ground; s32 foot[4], word; u32 miis, groups; } h;      // flags: 1 the hall, 2 a cut
struct Actor { float p[3], turn[3], size[3], pose[18]; s32 who, mien, wear; } actor[4];
struct Group { u32 tex, lit, quads; } group[24];
struct __attribute__((packed)) Packed { s16 p[3]; s8 n[3], pad; u16 u, v; u32 c; };   // 18 bytes
FILE *in, *feet, *word, *out;
C3D_Tex tex[6];                                                                  // the atlas, four screens, and the letters of the title with the sand in them
s32 shown[4] = {-1, -1, -1, -1}, spelt = -1;
Vert* buf[2]; u16* quad; Packed* raw;
constexpr int MAXV = 48000;
int page, count; bool ready, over;
Mii who[6]; int worn[6] = {-1, -1, -1, -1, -1, -1};
MiiParts* theirs;
bool get(void* p, size_t n) { return std::fread(p, 1, n, in) == n; }
void begin(MiiParts& parts) {
    in = std::fopen("sdmc:/sandtris/film.bin", "rb"); feet = std::fopen("sdmc:/sandtris/feet.bin", "rb"); word = std::fopen("sdmc:/sandtris/word.bin", "rb"); out = std::fopen("sdmc:/sandtris/out.bin", "wb");
    static char big[1 << 16]; if (in) std::setvbuf(in, big, _IOFBF, sizeof big);
    for (int k = 0; k < 2; k++) buf[k] = (Vert*)linearAlloc(MAXV * sizeof(Vert));
    raw = new Packed[MAXV]; quad = (u16*)linearAlloc(16000 * 6 * 2);
    for (int k = 0; k < 16000; k++) { const int o[6] = {0, 1, 2, 0, 2, 3}; for (int j = 0; j < 6; j++) quad[k * 6 + j] = (u16)(k * 4 + o[j]); }
    GSPGPU_FlushDataCache(quad, 16000 * 12);
    C3D_TexInit(&tex[0], 512, 512, GPU_RGBA8); for (int k = 1; k < 5; k++) C3D_TexInit(&tex[k], 512, 256, GPU_RGB565);
    C3D_TexInit(&tex[5], 512, 256, GPU_RGBA8);
    for (auto& t : tex) C3D_TexSetFilter(&t, GPU_NEAREST, GPU_LINEAR);      // hard pixels up close, no shimmer from afar
    if (FILE* f = std::fopen("sdmc:/sandtris/atlas.bin", "rb")) { std::fread(tex[0].data, 1, tex[0].size, f); std::fclose(f); C3D_TexFlush(&tex[0]); }
    for (int k = 0; k < 6; k++) {                                                // cast0.mii ...: whoever plays in it
        char n[40]; std::snprintf(n, sizeof n, "sdmc:/sandtris/cast%d.mii", k);
        auto one = save.mii; if (FILE* f = std::fopen(n, "rb")) { std::fread(&one, sizeof one, 1, f); std::fclose(f); who[k].make(parts, MiiLook::of(one)); }
    }
    ready = true; if (!in || !out || !buf[1] || !raw || !quad || !tex[5].data) { test::log("film: no room, or no film"); over = true; }
}
}
bool between() { return scene::quarter >= 0 && scene::quarter < 3; }
bool on() { return test::value("film", 0); }
u32 ground() { return h.ground | 0xFF000000; }
void step(MiiParts& parts) {
    if (!ready) begin(parts);
    if (over) return;
    scene::quarter = (scene::quarter + 1) & 3; if (scene::quarter) return;
    if (!get(&h, sizeof h)) { over = true; std::fclose(out); out = nullptr; test::log("film: %d frames", count); test::stop(); return; }
    if (h.miis > 4 || h.groups > 24) { test::log("film: frame %d makes no sense", count); over = true; test::stop(); return; }
    get(actor, sizeof(Actor) * h.miis); get(group, sizeof(Group) * h.groups);
    int n = 0; for (u32 k = 0; k < h.groups; k++) n += group[k].quads * 4;
    if (n > MAXV) { test::log("film: frame %d has %d points", count, n); over = true; test::stop(); return; }
    get(raw, n * sizeof(Packed)); page ^= 1;
    for (int k = 0; k < n; k++) { const Packed& q = raw[k]; buf[page][k] = {{q.p[0] / 512.f, q.p[1] / 512.f, q.p[2] / 512.f}, {q.n[0] / 127.f, q.n[1] / 127.f, q.n[2] / 127.f}, q.u / 4096.f, q.v / 4096.f, q.c}; }
    GSPGPU_FlushDataCache(buf[page], n * sizeof(Vert));
    for (int k = 0; k < 4; k++) if (h.foot[k] >= 0 && h.foot[k] != shown[k] && feet) { shown[k] = h.foot[k]; std::fseek(feet, (long)shown[k] * (long)tex[k + 1].size, SEEK_SET); std::fread(tex[k + 1].data, 1, tex[k + 1].size, feet); C3D_TexFlush(&tex[k + 1]); }
    if (h.word >= 0 && h.word != spelt && word) { spelt = h.word; std::fseek(word, (long)spelt * (long)tex[5].size, SEEK_SET); std::fread(tex[5].data, 1, tex[5].size, word); C3D_TexFlush(&tex[5]); }
    for (u32 k = 0; k < h.miis; k++) {
        Actor& a = actor[k]; Mii& m = who[a.who];
        if (worn[a.who] != a.wear) { worn[a.who] = a.wear; m.wear((a.wear & 255) - 1, (a.wear >> 16 & 255) - 1, (a.wear >> 8 & 255) - 1, (a.wear >> 24 & 255) - 1); }
        m.act(-1); m.mood(Mii::IDLE); m.puppet = a.pose; m.mien = a.mien;
        for (int j = h.flags & 2 ? 90 : 2, c = h.flags >> 8; j--;) { m.when = c ? c * 2 + a.who * 61 - j : 0; m.update(); }        // 30 pictures of a game that runs at 60
        m.build();
    }
    Hall::clock = h.flags >> 8; count++;
}
void draw(Hall& hall) {
    Hall::lens = h.eye; Hall::empty = !(h.flags & 1); Hall::clear = h.flags & 4;
    hall.draw(0);
    C3D_Mtx one; Mtx_Identity(&one);
    int at = 0;
    auto groups = [&](bool late) {
        at = 0;
        for (u32 k = 0; k < h.groups; k++) {
            const Group& g = group[k]; const int nv = g.quads * 4;
            if ((g.lit >= 2) == late) {
                scene::Look l; l.tex = g.tex ? &tex[g.tex - 1] : nullptr; l.lit = g.lit == 1 ? .8f : 0; l.rim = 0;
                for (int q = 0; q < nv; q += 64000) scene::draw({buf[page] + at + q, quad, std::min(nv - q, 64000), std::min(nv - q, 64000) / 4 * 6}, one, l);
            }
            at += nv;
        }
    };
    groups(false);
    for (u32 k = 0; k < h.miis; k++) {
        const Actor& a = actor[k];
        C3D_Mtx m; Mtx_Identity(&m); Mtx_Translate(&m, a.p[0], a.p[1], a.p[2], true);
        Mtx_RotateY(&m, a.turn[1], true); Mtx_RotateZ(&m, a.turn[2], true); Mtx_RotateX(&m, a.turn[0], true); Mtx_Scale(&m, a.size[0], a.size[1], a.size[2]);
        Mii::stage = &m; who[a.who].draw({0, 0, 0}, .015f, 0); Mii::stage = nullptr;
    }
    groups(true);
}
void shoot() {
    static int n;
    const int every = test::value("record", 0);
    if (every) { if (!out) out = std::fopen("sdmc:/sandtris/out.bin", "wb"); if (n++ % every) return; }
    else if (!on() || over || !out) return;
    gspWaitForVBlank();                                                          // the chip has to be done with it
    for (int k = 0; k < 2; k++) gfx::append(out, every != 0);                      // now and then one comes out scrambled in the emulator, never two: trailer/ keeps the good one
}
}
#endif
