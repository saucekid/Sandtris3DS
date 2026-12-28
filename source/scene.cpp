#include "scene.h"
#include "scene_shbin.h"
#include <algorithm>
#include <cstring>
#include "selftest.h"

namespace scene {
namespace {
DVLB_s* dvlb;
shaderProgram_s prog;
int uProj, uModel, uMap1, uMap2, uTint, uMood;
C3D_Tex white;
C3D_Mtx view;
constexpr int MAXV = 14000, MAXI = 44000;
Vert* dv[2];
u16* di[2];
int page = 0, nv = 0, ni = 0, top = 0, topI = 0;
bool open = false;
std::vector<void*> trash;                      // the GPU may still be drawing the last frame from these
void set4(int id, const float v[4]) { C3D_FVUnifSet(GPU_VERTEX_SHADER, id, v[0], v[1], v[2], v[3]); }
// A point that is no number, or far too large, can stop a console's graphics chip for good; an emulator just leaves it out. Looked
// at as bits, for the compiler has been told that every number is a real one.
bool sound(const float* f, int n) { for (int k = 0; k < n; k++) { u32 b; std::memcpy(&b, f + k, 4); if ((b >> 23 & 255) > 127 + 24) return false; } return true; }
#ifdef CHECKED
void inspect(const Mesh& m) {
    static int said = 0;
    const char* what = m.ni % 3 ? "count" : nullptr;
    int at = -1;
    for (int k = 0; k < m.nv && !what; k++) if (!sound(&m.v[k].p.x, 8)) what = "point", at = k;
    for (int k = 0; k < m.ni && !what; k++) if (m.i[k] >= m.nv) what = "corner", at = k;                 // one that is not a point of the shape
    if (what && said < 40) { said++; test::log("CHECK bad %s %d in a shape of %d points, %d corners", what, at, m.nv, m.ni); }
}
#endif
bool bind(const Mesh& m, const C3D_Mtx& world) {
    if (!sound(&world.m[0], 16)) { test::log("CHECK bad place for a shape of %d points", m.nv); return false; }
#ifdef CHECKED
    inspect(m);
#endif
    C3D_BufInfo* b = C3D_GetBufInfo();
    BufInfo_Init(b);
    BufInfo_Add(b, m.v, sizeof(Vert), 4, 0x3210);
    C3D_Mtx mv;
    Mtx_Multiply(&mv, &view, &world);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uModel, &mv);
    return true;
}
}

bool init() {
    dvlb = DVLB_ParseFile((u32*)scene_shbin, scene_shbin_size);
    shaderProgramInit(&prog);
    if (!dvlb || shaderProgramSetVsh(&prog, &dvlb->DVLE[0])) return false;
    auto u = [](const char* n) { return shaderInstanceGetUniformLocation(prog.vertexShader, n); };
    uProj = u("projection"); uModel = u("model"); uMap1 = u("map1"); uMap2 = u("map2"); uTint = u("tint"); uMood = u("mood");
    for (int k = 0; k < 2; k++) {
        dv[k] = (Vert*)linearAlloc(MAXV * sizeof(Vert));
        di[k] = (u16*)linearAlloc(MAXI * 2);
        if (!dv[k] || !di[k]) return false;
    }
    if (!C3D_TexInit(&white, 8, 8, GPU_RGBA8)) return false;
    std::memset(white.data, 0xFF, white.size);
    C3D_TexFlush(&white);
    return true;
}
void frame() { top = std::max(top, nv); topI = std::max(topI, ni); page ^= 1; nv = ni = 0; }
int most() { return top; }
int corners() { return topI; }

Mesh keep(const std::vector<Vert>& v, const std::vector<u16>& i) {
    Mesh m{(Vert*)linearAlloc(v.size() * sizeof(Vert)), (u16*)linearAlloc(i.size() * 2), (int)v.size(), (int)i.size()};
    if (!m.v || !m.i) { linearFree(m.v); linearFree(m.i); return {}; }              // never drawn, so it can go at once
    std::memcpy(m.v, v.data(), v.size() * sizeof(Vert));
    for (int k = 0; k < m.nv; k++) if (!sound(&m.v[k].p.x, 8)) { test::log("CHECK point %d of %d is no number", k, m.nv); m.v[k] = {m.v[k ? k - 1 : 0].p, {0, 1, 0}, 0, 0, m.v[k].c}; if (!k) m.v[k].p = {}; }
    std::memcpy(m.i, i.data(), i.size() * 2);
    GSPGPU_FlushDataCache(m.v, v.size() * sizeof(Vert));
    GSPGPU_FlushDataCache(m.i, i.size() * 2);
    return m;
}
void drop(Mesh& m) { for (void* p : {(void*)m.v, (void*)m.i}) if (p) trash.push_back(p); m = {}; }
void drop(C3D_Tex& t) { if (t.data) trash.push_back(t.data); t = {}; }
void sweep() { for (void* p : trash) linearFree(p); trash.clear(); }
Mesh fresh(int v, int i) {
    if (nv + v > MAXV || ni + i > MAXI) { test::log("3D is full: %d points and %d corners, no room for %d and %d", nv, ni, v, i); return {}; }
    Mesh m{dv[page] + nv, di[page] + ni, v, i};
    nv += v; ni += i;
    return m;
}

void trim(Mesh& m, int v, int i) {
    if (m.v && m.v + m.nv == dv[page] + nv && m.i + m.ni == di[page] + ni) { nv -= m.nv - v; ni -= m.ni - i; }
    m.nv = v; m.ni = i;
}

#ifdef SELFTEST
int quarter = -1;
#endif
void camera(const C3D_Mtx& v, float fovY, float aspect, float n, float f, float eye, float focus, float lift) {
    if (!open) {
        open = true;
        C2D_Flush();
        C3D_BindProgram(&prog);
        C3D_AttrInfo* a = C3D_GetAttrInfo();
        AttrInfo_Init(a);
        AttrInfo_AddLoader(a, 0, GPU_FLOAT, 3);
        AttrInfo_AddLoader(a, 1, GPU_FLOAT, 3);
        AttrInfo_AddLoader(a, 2, GPU_FLOAT, 2);
        AttrInfo_AddLoader(a, 3, GPU_UNSIGNED_BYTE, 4);
        C3D_AlphaTest(true, GPU_GREATER, 8);
        C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
    }
    view = v;
    C3D_Mtx p;
    Mtx_PerspStereoTilt(&p, fovY, aspect, n, f, eye, focus, true);
    for (int k = 0; k < 4; k++) p.r[0].c[k] += lift * p.r[3].c[k];                     // the screens lie on their side: x is up
#ifdef SELFTEST
    if (quarter >= 0) for (int k = 0; k < 4; k++) { p.r[0].c[k] = 2 * p.r[0].c[k] + (quarter & 2 ? 1 : -1) * p.r[3].c[k]; p.r[1].c[k] = 2 * p.r[1].c[k] + (quarter & 1 ? 1 : -1) * p.r[3].c[k]; }
#endif
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProj, &p);
}
void flat(float down) {
    C3D_Mtx v;
    Mtx_Identity(&v);
    camera(v, 2 * std::atan(120 / 320.f), 320 / 240.f, 150, 340, 0, 320, (20 - down) / 120);
    band(true);
}
void band(bool upper) { upper ? C3D_DepthMap(true, -.44f, .53f) : C3D_DepthMap(true, -1.0f, 0.0f); }

void draw(const Mesh& m, const C3D_Mtx& world, const Look& l) {
    if (!m.ni || !bind(m, world)) return;
    static const float none[4] = {};
    set4(uMap1, none); set4(uMap2, none); set4(uTint, l.tint);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uMood, l.lit, l.rim, l.shine, 0);
    if (l.wipe) { C3D_DepthMap(true, 0, 0); C3D_DepthTest(true, GPU_ALWAYS, GPU_WRITE_DEPTH); }
    else C3D_DepthTest(true, l.shadow ? GPU_GREATER : GPU_GEQUAL, GPU_WRITE_ALL);          // flattened shapes darken a spot only once
    C3D_TexBind(0, const_cast<C3D_Tex*>(l.tex ? l.tex : &white));
    C3D_TexEnv* e = C3D_GetTexEnv(0);
    C3D_TexEnvInit(e);
    C3D_TexEnvSrc(e, C3D_RGB, l.flat ? GPU_PRIMARY_COLOR : GPU_TEXTURE0, GPU_PRIMARY_COLOR);
    C3D_TexEnvFunc(e, C3D_RGB, l.flat ? GPU_REPLACE : GPU_MODULATE);
    C3D_TexEnvSrc(e, C3D_Alpha, GPU_TEXTURE0, GPU_PRIMARY_COLOR);
    C3D_TexEnvFunc(e, C3D_Alpha, GPU_MODULATE);
    for (int k = 1; k < 6; k++) C3D_TexEnvInit(C3D_GetTexEnv(k));
    C3D_CullFace(l.cull);
    C3D_DrawElements(GPU_TRIANGLES, m.ni, C3D_UNSIGNED_SHORT, m.i);
}

void tiles(const Mesh& m, const C3D_Mtx& world, const C3D_Tex* joint, const C3D_Tex* color, const C3D_Tex* water, const float map1[4], const float map2[4], float bright, float alpha, float wet) {
    if (!bind(m, world)) return;
    set4(uMap1, map1); set4(uMap2, map2);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, bright, bright, bright, alpha);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uMood, 0, 0, 0, 0);
    C3D_TexBind(0, const_cast<C3D_Tex*>(joint)); C3D_TexBind(1, const_cast<C3D_Tex*>(color)); C3D_TexBind(2, const_cast<C3D_Tex*>(water));
    C3D_TexEnv* e = C3D_GetTexEnv(0);
    C3D_TexEnvInit(e);
    C3D_TexEnvSrc(e, C3D_RGB, GPU_TEXTURE0, GPU_TEXTURE1);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE);
    C3D_TexEnvSrc(e, C3D_Alpha, GPU_PRIMARY_COLOR);
    C3D_TexEnvFunc(e, C3D_Alpha, GPU_REPLACE);
    e = C3D_GetTexEnv(1);
    C3D_TexEnvInit(e);
    C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_PRIMARY_COLOR);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE);
    e = C3D_GetTexEnv(2);
    C3D_TexEnvInit(e);
    const u32 k = (u32)(wet * 255);
    C3D_TexEnvColor(e, k * 9 / 10 | k << 8 | k << 16);
    C3D_TexEnvSrc(e, C3D_RGB, GPU_TEXTURE2, GPU_CONSTANT, GPU_PREVIOUS);
    C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_ALPHA, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_MULTIPLY_ADD);
    for (int i = 3; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i));
    C3D_CullFace(GPU_CULL_NONE);
    C3D_DrawElements(GPU_TRIANGLES, m.ni, C3D_UNSIGNED_SHORT, m.i);
}

void end() {
    if (!open) return;
    open = false;
    GSPGPU_FlushDataCache(dv[page], nv * sizeof(Vert));
    GSPGPU_FlushDataCache(di[page], ni * 2);
    band(false);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    for (int k = 1; k < 3; k++) C3D_TexBind(k, &white);                    // never null: citro3d reads it first, and a console stops there
    C2D_Prepare();
}
}
