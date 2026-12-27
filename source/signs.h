#pragma once
// What the menu has to say, on boards that hang from the hall's ceiling: a mosaic whose tiles turn over to spell the
// heading, an enamel plate on chains under it that spins to change, and a rubber tag for a record.
#include "scene.h"

class Signs {
public:
    bool init();
    void say(const char* title, const char* a, const char* b, const char* note, int depth = 0);      // starts the change if anything is different
    void update(bool down);                       // down: lowered into view, else winched up
    void build();
    void draw() const;                            // inside the hall's scene, with the sign up
private:
    static constexpr int COLS = 47, ROWS = 7;
    char title[16] = "", line[2][48] = {}, was[2][48] = {}, note[48] = "", nextNote[48] = "";
    u8 cell[ROWS][COLS] = {}, old[ROWS][COLS] = {};
    int t = 0, turned = 999;                      // frames since the heading changed
    int depth = 0, nextDepth = 0;                 // on a board of its own, beside the heading
    struct Spring { float x = 0, v = 0; void go(float to, float k, float c) { v += (to - x) * k; v *= c; x += v; } } low, sway, sway2, flip, tag, deep;
    scene::Mesh board, plate, link, tiles, words[2], label, tagBox, mark, markWord, number;
    C3D_Mtx boardM, plateM, tagM, markM;
    void spell(const char* s, u8 out[ROWS][COLS]) const;
};
scene::Mesh lettered(const char* s, int font, float most, u32 color);     // a line of lettering to keep, at most this wide, middle at 0
