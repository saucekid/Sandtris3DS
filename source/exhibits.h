#pragma once
// The nine limbs of the repairs menu. Each is one row of EXHIBIT: its words, what it does to the sand while it is chosen, and how
// it is drawn. To add a boss, add a row; the page (repairs.h) does not have to know.
#include "bed.h"
#include "fight.h"

struct Stall {                                    // where one of them hangs
    float home = 0;                               // the middle of its column
    Soft x, y;                                    // its end, on the lower screen
    float toX = 0, toY = 0;                       // where that is going
    Soft live, tied;                              // 1: chosen; 1: repaired, and rolled up out of the way
    int n = 0;                                    // frames since it was chosen
    float t = 0, v[4] = {};                       // seconds, and whatever it has to remember
    u8 held[150] = {};                            // sand it has inside
    int nheld = 0;
};
struct Exhibit {
    const char *name, *title, *a, *b;             // of the fight; what it is; what it does; how it is beaten
    void (*act)(Stall&, Bed&);                    // once a frame while it is chosen
    void (*draw)(const Stall&);
};
extern const Exhibit EXHIBIT[sand::BOSSES];
