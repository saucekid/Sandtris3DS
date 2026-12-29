#pragma once
// Drawing: two screens, the top one once per eye. Positions are pixels from the top left of a screen.
#include <3ds.h>
#include <citro2d.h>
#include "atlas.h"

namespace gfx {
constexpr u32 WHITE = 0xFFF0FCFA, SOFT = 0xFFE4ECBC, INK = 0xFF342606;     // ABGR
bool init();
void quit();

void beginFrame();
void endFrame();
float slider();                          // the 3D slider, 0 to 1; the self-test can hold it (set depth 100)
int eyes();                              // 2 with the 3D slider up
void top(int eye);                       // draw on the top screen for this eye from now on
void bottom();
const C3D_Tex* letters();                // the texture kRects points into
void near(float px);                     // how far in front of the screen the next things are, at full slider

struct Picture { C3D_Tex tex; const Tex3DS_SubTexture* sub = nullptr; Tex3DS_Texture t3x = nullptr; };
bool load(Picture& p, const char* path);
void patch(const Picture& p, float fx, float fy, float w, float h, float x, float y, float alpha, bool flip = false, bool dark = false);      // a piece of it, somewhere else; mirrored, or only its shadow
void picture(const Picture& p, float x = 0, float y = 0, float alpha = 1);
// A photograph of what is drawn on the lower screen, to be drawn again bent.
struct Shot { C3D_Tex tex; C3D_RenderTarget* to = nullptr; };
bool open(Shot& s);                       // room for one, in the graphics memory; false: there is none
void shoot(Shot& s);                      // what follows goes into it, until bottom()
void slice(const Shot& s, float fx, float fy, float fw, float h, float x, float y, float w, u32 color, float much);      // a strip of it, w wide instead of fw, tinted
void drift(const Picture& p, float x, float y, float w, float h, float u, float v, u32 color);   // tiled, added as light
void dapple(const Picture& p, float x, float wide, int n, const float* top, float low, float fade, float u, float v, u32 color);      // the same under a moving surface: n columns, each from its own top, coming in over fade pixels
void tri(float x0, float y0, float x1, float y1, float x2, float y2, u32 color);
void from(float x);                       // on the lower screen: nothing that follows is drawn left of this; 0 ends it
void under();                            // and again behind the 3D that is still to come
void clear();                                     // forgets how near everything drawn so far is, and what comes next starts from the back again
void over();                             // what follows goes in front of the 3D drawn so far
void crisp(bool on);                      // enlarged sprites keep hard pixels
void sprite(int id, float x, float y, float scale = 1, float alpha = 1);
void strip(int id, int from, float x, float y, float w, float h);      // a column cut from a sprite, repeated downwards
float text(int font, const char* s, float x, float y, u32 color = WHITE, float anchor = 0, float scale = 1);   // returns its width
float label(int font, const char* s, float x, float y, u32 color = WHITE, float anchor = 0, float scale = 1);  // with a shadow, for over pictures
// In any of these strings \1..\12 (octal) stand for the buttons A B X Y L R, the control pad, its left and right, START and SELECT.
// \1 always says yes and \2 always goes back: when the menus have A and B the other way round, so do their pictures.
int face(int code);                        // which picture a code stands for, from 0: add it to SPR_BIG_A or SPR_SMALL_A
float width(int font, const char* s, float scale = 1);
void wash(float y, float h, u32 top, u32 low);                // the whole width of the lower screen, from one colour to another
void shade(float w, float strength);      // darkens the left of the screen, softly, so words can be read over a picture
float name(const u16* s, float x, float y, float size, u32 color = WHITE, float anchor = 0, float most = 999, bool only = false);     // any language, in the console's font; no wider than `most`. How wide it is; only: just that
void pile(int color, float x, float top, float bottom, float t);     // 4 pixels of loose sand, up to top
void rope(float x0, float x1, float y, float t, float phase = 0, float size = 1);    // a lane rope across the screen
float shaken();                            // by how much just now
void shake(float y);                       // everything flat from here on is moved by this much; 0 puts it back
extern bool plain;                        // labels without their shadow
void rect(float x, float y, float w, float h, u32 color);
void pane(float x0, float y0, float x1, float y1, float low0, float low1, u32 top, u32 low);      // a slab with a sloping top and bottom, from one colour to another
void line(float x0, float y0, float x1, float y1, float thick, u32 color);

// A picture the processor writes, pixel by pixel. 5551, laid out the way the GPU reads it.
struct Canvas {
    C3D_Tex tex;
    int w = 0, h = 0;
    bool init(int texW, int texH, int w, int h);
    u16* data() const { return (u16*)tex.data; }
    void clear();
    void flush() { C3D_TexFlush(&tex); }
};
void canvas(const Canvas& c, float x, float y, float scale = 1);
void band(float top, float bottom);               // of the lower screen only what lies between; `above(240)` ends it
void above(float y);                              // of the lower screen only what is higher than this; 240: all of it again
void canvas(const Canvas& c, int fx, int fy, int fw, int fh, float x, float y);      // a piece of it
extern u16 swizX[512];
extern u32 swizY[2][256];    // offset of a pixel: swizX[x] + swizY[wide][y]; wide is 1 for 512 pixel textures

bool save(const char* path);             // both screens, for the self-test
#ifdef SELFTEST
extern u32 ground;                       // behind everything, if not 0
void append(FILE* f, bool both);         // the same, one picture after another into one file
#endif
}
