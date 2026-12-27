#include "repairs.h"
#include "audio.h"
#include "lanes.h"
#include "limbs.h"
#include "scene.h"
#include "selftest.h"
#include <algorithm>
#include <cmath>

namespace { constexpr float DUCT = 5, SIGN = 180, HEAD = 34; }       // HEAD: the corners begin below the plates

void Repairs::open(u32 f) {
    limbs::prepare();
    fixed = f;
    if (known == ~0u) known = f;                  // only what is mended from now on gets a show
    t = going = 0;
    bed.fill(0x5A4D + pick);
    past.x = wants(); past.v = 0;
    for (int i = 0; i < N; i++) {
        Stall& s = stall[i];
        s = Stall();
        s.home = home(i);
        s.tied.x = f >> i & 1;
        s.x.x = s.toX = s.home; s.y.x = s.toY = 72;
        tag[i].x = known >> i & 1; tag[i].v = 0;
    }
    frame = {home(pick) - PITCH / 2 + 1, HEAD, PITCH - 2, Bed::FLOOR - HEAD};
}
void Repairs::move(bool chosen) {
    t++;
    const float was = past.x;
    past.go(wants(), .035f, .74f);
    for (int i = 0; i < N; i++) {
        Stall& s = stall[i];
        s.home = home(i); s.x.x += was - past.x; s.toX += was - past.x;
        const bool on = chosen && i == pick;
        s.t += 1 / 60.f;
        s.live.go(on, .05f, .74f);
        s.tied.go((fixed >> i & 1) && !on, .04f, .76f);
        if (on && !going) { s.n++; EXHIBIT[i].act(s, bed); }
        else {
            s.n = 0;
            s.toX = s.home; s.toY = on ? -46 : fixed >> i & 1 ? 50 : 72 + 5 * std::sin(i * 2.3f);                  // confirmed: it is off, and you after it
            if (s.nheld) bed.toss(s.x.x, s.y.x + 8, 0, .4f, s.held[--s.nheld]);
            if (!going && !(fixed >> i & 1) && (t + i * 37) % 132 < 13 && t % 4 == 0) bed.leak(s.x.x, s.y.x + 9);          // broken: it leaks
        }
        s.x.go(s.toX, .05f, .76f); s.y.go(s.toY, going ? .09f : .05f, .76f);
        if ((fixed & ~known) >> i & 1 && t > 50) { known |= 1 << i; snd::play(SFX_LATCH, .8f); }
        tag[i].go(fixed & known & 1 << i ? 1 : 0, .06f, .82f);
    }
    bed.step();
}
int Repairs::update(u32 down) {
    move(true);
    frame.go(home(pick) - PITCH / 2 + 1, HEAD, PITCH - 2, Bed::FLOOR - HEAD);
    if (going) return --going == 0 ? pick : NONE;
    const int was = pick;
    bool yes = down & (KEY_A | KEY_START), out = down & KEY_B;
    if (down & KEY_LEFT) pick = (pick + N - 1) % N;
    if (down & KEY_RIGHT) pick = (pick + 1) % N;
    if (touchPosition p; down & KEY_TOUCH && test::touch(p)) {
        if (p.py >= 214) (p.px < 160 ? yes : out) = true;                     // the strip with the buttons
        else if (p.py >= SIGN) yes = true;
        else { const int i = std::clamp((int)((p.px + past.x) / PITCH), 0, N - 1); yes = i == pick; pick = i; }
    }
    if (pick != was) snd::play(SFX_STEP, 1, 1.3f - .05f * pick);
    if (out) { snd::play(SFX_BACK); return BACK; }
    if (yes) { going = 18; snd::play(SFX_YES); }
    return NONE;
}
void Repairs::draw(const gfx::Picture& wall) const {
    using namespace limbs;
    gfx::picture(wall);
    gfx::wash(0, 90, 0x70402A06, 0x38402A06);                                  // further back than what hangs in front of it
    gfx::wash(90, 126, 0x38402A06, 0x60402A06);
    scene::flat(gfx::shaken());
    begin(false);
    cast = {9, -11, 318, 1.12f};
    for (int k = 0; k < N; k++) if (k != pick) EXHIBIT[k].draw(stall[k]);
    EXHIBIT[pick].draw(stall[pick]);
    const V3 duct[2] = {room(-12, DUCT, 262), room(332, DUCT, 262)};             // what they all hang out of
    limb(duct, 2, 2, 10, [](float) { return 8.6f; }, [](float) { return ENAMEL; }, .5f);
    for (int k = 0; k <= N; k++) put(collar, room(k * PITCH - past.x, DUCT, 262), 1.5708f, 0, 8.6f, .3f);
    cast = {};
    scene::end();
    gfx::over();
    bed.draw();
    gfx::wash(Bed::FLOOR + 6, 62, 0xB8402A06, 0x98402A06);                     // the name stands on something dark, whatever tile is behind it
    gfx::rect(0, Bed::FLOOR, 320, 2, 0xFFF0FAFA); gfx::rect(0, Bed::FLOOR + 2, 320, 4, 0xFF302408);         // the grate, that of the tank
    for (int k = 0; k < 32; k++) gfx::rect(k * 10 + 1, Bed::FLOOR + 2, 8, 3, k % 4 ? 0xFFB6BAAA : 0xFF3A3ADE);
    for (int i = 0; i < N; i++) if (tag[i].x > .02f) {
        const float x = std::round(home(i)), y = std::round(-6 + 21 * tag[i].x), w = gfx::width(FONT_TEXT, "FIXED", .8f) + 8, l = std::round(x - w / 2);
        gfx::rect(l + 5, y - 6, 1, 7, INK); gfx::rect(l + w - 6, y - 6, 1, 7, INK);
        gfx::rect(l + 1, y + 2, w, 14, 0x50281400); gfx::rect(l, y, w, 14, 0xFFF0FAFA); gfx::rect(l, y + 12, w, 2, 0xFF3CB450);
        gfx::text(FONT_TEXT, "FIXED", x, y + 1, gfx::INK, .5f, .8f);
    }
    frame.draw(t);
    const Exhibit& e = EXHIBIT[pick];
    const float k = std::min(.68f, 290 / gfx::width(FONT_BIG, e.name));
    gfx::label(FONT_BIG, e.name, 160, SIGN + 13 - 20 * k, gfx::WHITE, .5f, k);
    bar("\1FIGHT", "\2BACK", going ? 3 : 0);
}
