#pragma once
// Scripted runs for the emulator (make dev=1). sdmc:/sandtris/test.txt is played on game time, the game saves its own
// screenshots, and done.txt says it has finished. tools/shots.ps1 writes the script and collects the pictures.
//   wait 60      frames            press a       one frame     hold left 20    frames
//   touch 160 60 10                bot 2         the computer plays (0-2, -1 off)
//   shot name                      set key value                quit
#include <3ds.h>

namespace test {
#ifdef SELFTEST
void init();
void frame();                    // after hidScanInput
u32 down();
u32 held();
bool touch(touchPosition& t);
void stick(s16& x, s16& y);       // lean 60 0 30: the stick at 60, 0 for 30 frames
int bot();
int value(const char* key, int otherwise);
const char* wantShot();
void tookShot();
void log(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
bool finished();
void stop();                     // a film is over
#else
inline void init() {}
inline void frame() {}
inline u32 down() { return hidKeysDown(); }
inline u32 held() { return hidKeysHeld(); }
inline bool touch(touchPosition& t) { hidTouchRead(&t); return hidKeysHeld() & KEY_TOUCH; }
inline void stick(s16&, s16&) {}
inline int bot() { return -1; }
inline int value(const char*, int otherwise) { return otherwise; }
inline const char* wantShot() { return nullptr; }
inline void tookShot() {}
inline void log(const char*, ...) {}
inline bool finished() { return false; }
#endif
}
