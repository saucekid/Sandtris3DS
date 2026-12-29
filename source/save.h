#pragma once
// What is kept between games: sdmc:/sandtris/save.bin.
#include <3ds.h>
#include "purse.h"
#include "club.h"
#include "keys.h"
namespace sand { class Board; }

struct Save {
    u32 magic, size;
    u8 music, effects, hasMii, skill;             // skill: the last computer player chosen
    s32 best[2];                                  // endless, three minutes
    s32 chain, biggest, drained;
    u16 wins, losses, port, fixed;                   // fixed: a bit for each boss that has been repaired
    char server[64];
    MiiData mii;
    locker::Kept locker;                          // the kiosk. Whatever comes later goes after this
    club::Kept club;                              // badges and today's plan
    s32 deepest;                                  // the depth you got to in Endless; 0 before the first swim that was counted
    s32 taught;                                   // the first swim has been done, or passed over
    keys::Kept keys;                              // what the buttons do
    u32 sum;                                      // last: checks everything before it
};
extern Save save;
void loadSave();                                  // starts afresh if there is none, or it is damaged
void storeSave();                                 // on another thread: the game goes on
void finishSave();                                // before the end: waits until the last one is on the card
void eraseSave();                                 // everything played for. Settings, the server and your Mii stay
void bank(sand::Board& b);                         // what was drained there goes into the purse; asking twice pays once
void found(int secret);                           // one of club::Secret happened
extern bool redress;                             // what your Mii wears has changed while nobody looked
extern club::Game game;                           // what the player is doing in the one that is on
club::Known known();                              // what the badges that count look at
void settle();                                    // after bank(): badges, today's plan, and what they pay. Says so on cards
