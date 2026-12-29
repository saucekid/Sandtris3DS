#include "save.h"
#include "gfx.h"
#include "selftest.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace gfx {
u16 swizX[512];
u32 swizY[2][256];
namespace {
C3D_RenderTarget *topT[2], *botT;
Picture atlas;
float eyeShift = 0, depth = 0;
float Z = 0;
bool shadowPass = false;
C2D_Font sys;
C2D_TextBuf words;
}

bool init() {
    gfxInitDefault();
    gfxSet3D(true);
    if (!C3D_Init(2 * C3D_DEFAULT_CMDBUF_SIZE) || !C2D_Init(4096)) return false;
    C2D_Prepare();
    topT[0] = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    topT[1] = C2D_CreateScreenTarget(GFX_TOP, GFX_RIGHT);
    botT = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    auto spread = [](int v) { return (v & 1) | (v & 2) << 1 | (v & 4) << 2; };
    for (int x = 0; x < 512; x++) swizX[x] = (u16)((x >> 3) * 64 + spread(x & 7));
    for (int y = 0; y < 256; y++) {
        swizY[0][y] = (u32)((y >> 3) * 128 * 8 + spread(y & 7) * 2);
        swizY[1][y] = (u32)((y >> 3) * 512 * 8 + spread(y & 7) * 2);
    }
    u8 region = CFG_REGION_USA;
    if (R_SUCCEEDED(cfguInit())) { CFGU_SecureInfoGetRegion(&region); cfguExit(); }
    sys = C2D_FontLoadSystem((CFG_Region)region);
    words = C2D_TextBufNew(512);
    return load(atlas, "romfs:/atlas.t3x");
}

void quit() { C2D_Fini(); C3D_Fini(); gfxExit(); }

u32 ground;
void beginFrame() { C2D_TextBufClear(words); C3D_FrameBegin(C3D_FRAME_SYNCDRAW); C2D_TargetClear(topT[0], test::value("logo", 0) == 1 ? 0xFF000000 : test::value("logo", 0) == 2 ? 0xFFFFFFFF : test::value("bare", 0) ? 0xFFFF00FF : ground ? ground : INK); C2D_TargetClear(botT, INK); }
void endFrame() { C3D_FrameEnd(0); }
float slider() { const int t = test::value("depth", -1); return t < 0 ? osGet3DSliderState() : t / 100.f; }
int eyes() { return slider() > 0.02f ? 2 : 1; }
void near(float px) { depth = px; }
void top(int eye) {
    float s = slider();
    Z = 0;
    eyeShift = s > 0.02f ? ((eye != 0) != (test::value("swap", 0) != 0) ? -s : s) * 0.5f : 0;
    depth = 0;
    if (eye) C2D_TargetClear(topT[1], INK);
    C2D_SceneBegin(topT[eye]);
}
void over() { Z = 0.99f; }
void band(float top, float bottom) { C2D_Flush(); C3D_SetScissor(GPU_SCISSOR_NORMAL, 240 - (u32)bottom, 0, 240 - (u32)top, 320); }
void above(float y) { C2D_Flush(); C3D_SetScissor(y < 240 ? GPU_SCISSOR_NORMAL : GPU_SCISSOR_DISABLE, 240 - (u32)std::max(0.f, y), 0, 240, 320); }
void under() { Z = 0; }
void clear() { Z = 0; C2D_Flush(); C3D_DepthTest(true, GPU_ALWAYS, GPU_WRITE_DEPTH); C2D_DrawRectSolid(0, 0, 0, 400, 240, 0xFF000000); C2D_Flush(); C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL); }
void from(float x) { C2D_Flush(); C3D_SetScissor(x > 0 ? GPU_SCISSOR_NORMAL : GPU_SCISSOR_DISABLE, 0, 0, 240, 320 - (u32)x); }      // the screens lie on their side, and are counted from the right
void bottom() { Z = 0; eyeShift = depth = 0; C2D_SceneBegin(botT); }

bool load(Picture& p, const char* path) {
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    p.t3x = Tex3DS_TextureImportStdio(f, &p.tex, nullptr, false);
    std::fclose(f);
    if (!p.t3x) return false;
    p.sub = Tex3DS_GetSubTexture(p.t3x, 0);
    C3D_TexSetFilter(&p.tex, GPU_LINEAR, GPU_LINEAR);
    return true;
}
#ifdef CHECKED
static void sane(const char* what, std::initializer_list<float> f) {
    static int said = 0;
    for (float q : f) { u32 b; std::memcpy(&b, &q, 4); if ((b >> 23 & 255) > 127 + 15 && said < 40) { said++; test::log("CHECK bad %s: %08lx", what, (unsigned long)b); } }
}
#else
#define sane(...) (void)0
#endif
void picture(const Picture& p, float x, float y, float alpha) {
    C2D_ImageTint t;
    C2D_AlphaImageTint(&t, alpha);
    C2D_DrawImageAt({const_cast<C3D_Tex*>(&p.tex), p.sub}, x + eyeShift * depth, y, Z, alpha < 1 ? &t : nullptr);
}
void patch(const Picture& p, float fx, float fy, float w, float h, float x, float y, float alpha, bool flip, bool dark) {
    const Tex3DS_SubTexture& a = *p.sub;
    const float du = (a.right - a.left) / a.width, dv = (a.bottom - a.top) / a.height;
    const Tex3DS_SubTexture s = {(u16)w, (u16)h, a.left + du * (flip ? fx + w : fx), a.top + dv * fy, a.left + du * (flip ? fx : fx + w), a.top + dv * (fy + h)};
    C2D_ImageTint t;
    if (dark) C2D_PlainImageTint(&t, (u32)(alpha * 255) << 24 | 0x281400, 1); else C2D_AlphaImageTint(&t, alpha);
    C2D_DrawImageAt({const_cast<C3D_Tex*>(&p.tex), &s}, x + eyeShift * depth, y, Z, &t);
}
bool open(Shot& s) {
    if (s.to) return true;
    if (!C3D_TexInitVRAM(&s.tex, 512, 256, GPU_RGBA5551)) return false;
    C3D_TexSetFilter(&s.tex, GPU_NEAREST, GPU_NEAREST);
    s.to = C3D_RenderTargetCreateFromTex(&s.tex, GPU_TEXFACE_2D, 0, -1);
    if (!s.to) C3D_TexDelete(&s.tex);
    return s.to;
}
void shoot(Shot& s) { C2D_Flush(); C2D_TargetClear(s.to, 0); C2D_SceneBegin(s.to); }
void slice(const Shot& s, float fx, float fy, float fw, float h, float x, float y, float w, u32 color, float much) {
    const Tex3DS_SubTexture q = {(u16)fw, (u16)h, fx / 512, 1 - fy / 256, (fx + fw) / 512, 1 - (fy + h) / 256};
    C2D_ImageTint t;
    C2D_PlainImageTint(&t, color, much);
    C2D_DrawImageAt({const_cast<C3D_Tex*>(&s.tex), &q}, x, y, Z, &t, w / fw, 1);
}
void drift(const Picture& p, float x, float y, float w, float h, float u, float v, u32 color) {
    C3D_Tex* tex = const_cast<C3D_Tex*>(&p.tex);
    C3D_TexSetWrap(tex, GPU_REPEAT, GPU_REPEAT);
    C3D_TexSetFilter(tex, GPU_NEAREST, GPU_NEAREST);
    const Tex3DS_SubTexture s = {(u16)w, (u16)h, u, v + h / tex->height, u + w / tex->width, v};
    C2D_ImageTint t;
    C2D_PlainImageTint(&t, color, 1);
    C2D_Flush();
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE, GPU_ZERO, GPU_ONE);
    C2D_DrawImageAt({tex, &s}, x + eyeShift * depth, y, Z, &t);
    C2D_Flush();
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
}
void dapple(const Picture& p, float x, float wide, int n, const float* top, float low, float fade, float u, float v, u32 color) {
    C3D_Tex* tex = const_cast<C3D_Tex*>(&p.tex);
    C3D_TexSetWrap(tex, GPU_REPEAT, GPU_REPEAT);
    C3D_TexSetFilter(tex, GPU_NEAREST, GPU_NEAREST);
    C2D_ImageTint in, full;
    C2D_PlainImageTint(&full, color, 1);
    C2D_PlainImageTint(&in, color, 1);
    C2D_SetImageTint(&in, C2D_TopLeft, color & 0xFFFFFF, 1);
    C2D_SetImageTint(&in, C2D_TopRight, color & 0xFFFFFF, 1);
    C2D_Flush();
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE, GPU_ZERO, GPU_ONE);
    for (int i = 0; i < n; i++) {
        const float a = std::floor(top[i]), m = std::min(low, a + fade), left = u + i * wide / tex->width;
        auto part = [&](float y0, float y1, const C2D_ImageTint& t) {
            if (y1 - y0 < 1) return;
            const Tex3DS_SubTexture s = {(u16)wide, (u16)(y1 - y0), left, v + (low - y0) / tex->height, left + wide / tex->width, v + (low - y1) / tex->height};
            C2D_DrawImageAt({tex, &s}, x + i * wide + eyeShift * depth, y0, Z, &t);
        };
        part(a, m, in);
        part(m, low, full);
    }
    C2D_Flush();
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
}
void tri(float x0, float y0, float x1, float y1, float x2, float y2, u32 c) { sane("triangle", {x0, y0, x1, y1, x2, y2}); float e = eyeShift * depth; C2D_DrawTriangle(x0 + e, y0, c, x1 + e, y1, c, x2 + e, y2, c, Z); }

static void piece(int id, float x, float y, float scale, const C2D_ImageTint* tint) { sane("sprite", {x, y, scale});
    const Rect& r = kRects[id];
    const Tex3DS_SubTexture s = {r.w, r.h, r.x / (float)ATLAS, 1 - r.y / (float)ATLAS, (r.x + r.w) / (float)ATLAS, 1 - (r.y + r.h) / (float)ATLAS};
    C2D_DrawImageAt({&atlas.tex, &s}, x + eyeShift * depth, y, Z, tint, scale, scale);
}
void sprite(int id, float x, float y, float scale, float alpha) {
    if (alpha >= 1) return piece(id, x, y, scale, nullptr);
    C2D_ImageTint t;
    C2D_AlphaImageTint(&t, alpha);
    piece(id, x, y, scale, &t);
}
void crisp(bool on) { C2D_Flush(); C3D_TexSetFilter(&atlas.tex, on ? GPU_NEAREST : GPU_LINEAR, on ? GPU_NEAREST : GPU_LINEAR); C3D_TexBind(0, &atlas.tex); }
void strip(int id, int from, float x, float y, float w, float h) {
    const Rect& r = kRects[id];
    if (y < 0) { const float skip = std::floor(-y / r.h) * r.h; y += skip; h -= skip; }
    h = std::min(h, 240 - y);
    for (; h > 0; y += r.h, h -= r.h) {
        const float k = std::min(h, (float)r.h), u = r.x + from % (r.w - (int)w + 1);
        const Tex3DS_SubTexture s = {(u16)w, (u16)k, u / ATLAS, 1 - r.y / (float)ATLAS, (u + w) / ATLAS, 1 - (r.y + k) / ATLAS};
        C2D_DrawImageAt({&atlas.tex, &s}, x + eyeShift * depth, y, Z);
    }
}
bool plain = false;
static float moved = 0;
float shaken() { return moved; }
void shake(float y) { sane("shake", {y}); moved = std::round(y); C2D_ViewReset(); if (y) C2D_ViewTranslate(0, std::round(y)); }
const C3D_Tex* letters() { return &atlas.tex; }
int face(int code) { return ::save.keys.swap && code < 3 ? 2 - code : code - 1; }
float width(int font, const char* s, float scale) {
    const Font& f = kFonts[font];
    float w = 0;
    for (const char* c = s; *c; c++) w += (*c < 32 ? kRects[SPR_SMALL_A + face(*c)].w + 1 : kRects[f.at[*c - 32]].w) + f.gap;
    return (w - f.gap) * scale;
}
void wash(float y, float h, u32 top, u32 low) { C2D_DrawRectangle(0, y, Z, 320, h, top, top, low, low); }
void shade(float w, float strength) {
    const u32 a = C2D_Color32f(.02f, .15f, .22f, strength), b = C2D_Color32f(.02f, .15f, .22f, 0);
    C2D_DrawRectangle(0, 0, Z, w, 240, a, b, a, b);
}
float text(int font, const char* s, float x, float y, u32 color, float anchor, float scale) {
    const Font& f = kFonts[font];
    const float w = width(font, s, scale);
    x -= w * anchor;
    C2D_ImageTint t;
    C2D_PlainImageTint(&t, color, 1);
    for (const char* c = s; *c; c++) {
        if (*c < 32) {                                                // a button, level with the middle of the letters
            const Rect& r = kRects[SPR_SMALL_A + face(*c)];
            if (!shadowPass) sprite(SPR_SMALL_A + face(*c), x, std::floor(y + (f.px * scale - r.h) / 2 + .5f));
            x += (r.w + 1 + f.gap) * scale;
            continue;
        }
        const int id = f.at[*c - 32];
        if (*c != ' ') piece(id, x, y, scale, &t);
        x += (kRects[id].w + f.gap) * scale;
    }
    return w;
}
float label(int font, const char* s, float x, float y, u32 color, float anchor, float scale) {
    const float d = font == FONT_HEAD || font == FONT_DEPTH || font == FONT_BIG ? 2 : 1;
    if (!plain) {
    shadowPass = true;
    text(font, s, x + d, y + d, (color & 0xFF000000) / 255 * 200 | (INK & 0xFFFFFF), anchor, scale);
    shadowPass = false;
    }
    return text(font, s, x, y, color, anchor, scale);
}
float name(const u16* s, float x, float y, float size, u32 color, float anchor, float most, bool only) {
    char u[64];
    size_t n = 0;
    bool latin = true;
    while (n < 10 && s[n]) { latin &= s[n] < 127 && s[n] >= 32; n++; }
    if (latin || !sys) {
        for (size_t i = 0; i < n; i++) { const u16 c = s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i]; u[i] = c == 32 || (c < 96 && c > 32 && kFonts[FONT_TEXT].at[c - 32]) ? (char)c : '.'; }
        u[n] = 0;
        const float w = width(FONT_TEXT, u), k = std::min(1.f, most / std::max(1.f, w));
        if (!only) (plain ? text : label)(FONT_TEXT, u, x, y + 1 + (1 - k) * 6, color, anchor, k);
        return w * k;
    }
    const ssize_t k = utf16_to_utf8((u8*)u, s, sizeof u - 1);
    if (!n || k <= 0) return 0;
    u[std::min<ssize_t>(k, sizeof u - 1)] = 0;
    C2D_Text t;
    C2D_TextFontParse(&t, sys, words, u);
    C2D_TextOptimize(&t);
    float w, h;
    float sc = size / 30;
    C2D_TextGetDimensions(&t, sc, sc, &w, &h);
    if (w > most) { y += h * (1 - most / w) * .5f; sc *= most / w; w = most; }
    if (!only) for (int p = plain; p < 2; p++) C2D_DrawText(&t, C2D_WithColor, x - w * anchor + eyeShift * depth + !p, y + !p, Z, sc, sc, p ? color : INK);
    return w;
}
void pile(int color, float x, float top, float bottom, float) { if (top < bottom) strip(SPR_SAND_1 + color - 1, (int)x * 5, x, top, 4, bottom - top); }
void rope(float x0, float x1, float y, float t, float phase, float size) {
    line(x0, y, x1, y, 1.5f, 0xFF38302A);
    int i = 0;
    for (float x = x0 - 4; x < x1; x += 9 * size, i++) {
        const float bob = 1.5f * std::sin(x * .02f + phase + t * 1.7f) + .8f * std::sin(x * .07f - t * 2.3f + phase * 2);
        rect(x + 3 * size, y + bob - size, 8 * size, 10 * size, 0x40342606);
        sprite((i / 3) % 2 ? SPR_BEAD_RED : SPR_BEAD_WHITE, x, y + bob - 5 * size, size);
    }
}
void rect(float x, float y, float w, float h, u32 c) { sane("rectangle", {x, y, w, h}); C2D_DrawRectSolid(x + eyeShift * depth, y, Z, w, h, c); }
void pane(float x0, float y0, float x1, float y1, float low0, float low1, u32 top, u32 low) { sane("pane", {x0, y0, x1, y1, low0, low1});
    const float e = eyeShift * depth;
    C2D_DrawTriangle(x0 + e, y0, top, x1 + e, y1, top, x0 + e, low0, low, Z);
    C2D_DrawTriangle(x1 + e, y1, top, x1 + e, low1, low, x0 + e, low0, low, Z);
}
void line(float x0, float y0, float x1, float y1, float thick, u32 c) { sane("line", {x0, y0, x1, y1, thick}); float e = eyeShift * depth; C2D_DrawLine(x0 + e, y0, c, x1 + e, y1, c, thick, Z); }

bool Canvas::init(int tw, int th, int w_, int h_) {
    w = w_; h = h_;
    if (!C3D_TexInit(&tex, tw, th, GPU_RGBA5551)) return false;
    C3D_TexSetFilter(&tex, GPU_NEAREST, GPU_NEAREST);
    clear();
    return true;
}
void Canvas::clear() { std::memset(tex.data, 0, tex.size); flush(); }
void canvas(const Canvas& c, int fx, int fy, int fw, int fh, float x, float y) {
    const float tw = c.tex.width, th = c.tex.height;
    const Tex3DS_SubTexture s = {(u16)fw, (u16)fh, fx / tw, 1 - fy / th, (fx + fw) / tw, 1 - (fy + fh) / th};
    C2D_DrawImageAt({const_cast<C3D_Tex*>(&c.tex), &s}, x + eyeShift * depth, y, Z, nullptr, 1, 1);
}
void canvas(const Canvas& c, float x, float y, float scale) { sane("canvas", {x, y, scale});
    const Tex3DS_SubTexture s = {(u16)c.w, (u16)c.h, 0, 1, c.w / (float)c.tex.width, 1 - c.h / (float)c.tex.height};
    C2D_DrawImageAt({const_cast<C3D_Tex*>(&c.tex), &s}, x + eyeShift * depth, y, Z, nullptr, scale, scale);
}

#ifdef SELFTEST
void append(FILE* f, bool both) {
    static u8* pool[6]; static int turn;                                        // the emulator remembers what it last wrote to a place
    for (int k = 0; k < (both ? 2 : 1); k++) {
        C3D_RenderTarget* t = k ? botT : topT[0];
        const u16 w = t->frameBuf.width, h = t->frameBuf.height; const u32 n = w * h * 3;
        u8*& b = pool[turn = (turn + 1) % 6];
        if (!b) b = (u8*)linearAlloc(400 * 240 * 3);
        std::memset(b, 0, n); GSPGPU_FlushDataCache(b, n);
        C3D_SyncDisplayTransfer((u32*)t->frameBuf.colorBuf, GX_BUFFER_DIM(w, h), (u32*)b, GX_BUFFER_DIM(w, h), GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8));
        GSPGPU_InvalidateDataCache(b, n);
        std::fwrite(b, 1, n, f);
    }
}
#endif
bool save(const char* path) {
    FILE* f = std::fopen(path, "wb");
    if (!f) return false;
    for (C3D_RenderTarget* t : {topT[0], botT}) {
        u16 d[2] = {t->frameBuf.width, t->frameBuf.height};
        u32 n = d[0] * d[1] * 3;
        u8* b = (u8*)linearAlloc(n);
        C3D_SyncDisplayTransfer((u32*)t->frameBuf.colorBuf, GX_BUFFER_DIM(d[0], d[1]), (u32*)b, GX_BUFFER_DIM(d[0], d[1]),
                                GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8));
        GSPGPU_InvalidateDataCache(b, n);
        std::fwrite(d, 2, 2, f);
        std::fwrite(b, 1, n, f);
        linearFree(b);
    }
    std::fclose(f);
    return true;
}
}
