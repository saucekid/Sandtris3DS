#include "save.h"
#include "basins.h"
#include "board.h"
#include "clubhouse.h"
#include "selftest.h"
#include "stick.h"
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <sys/stat.h>

Save save;
club::Game game;
namespace {
constexpr u32 MAGIC = 0x53444E31;
constexpr const char *PATH = "sdmc:/sandtris/save.bin", *TEMP = "sdmc:/sandtris/save.new", *OLD = "sdmc:/sandtris/save.old";
static_assert(offsetof(Save, locker) == 196, "this is where the first saves ended: nothing may move before it");
void defaults() {
    std::memset(&save, 0, sizeof save);
    save.magic = MAGIC; save.size = sizeof save;
    save.music = 4; save.effects = 5; save.port = 29470; save.keys.first();
}
void put(const char* path, const void* data, size_t n) { if (FILE* f = std::fopen(path, "wb")) { std::fwrite(data, 1, n, f); std::fclose(f); } }
}
void loadSave() {
    static u8 file[4096];
    defaults();
    bool found = false;
    for (const char* path : {PATH, TEMP}) if (FILE* f = std::fopen(path, "rb")) {      // the new one alone means the last save stopped halfway
        const size_t n = std::fread(file, 1, sizeof file, f);
        std::fclose(f);
        const bool ok = saved::unpack(file, n, MAGIC, &save, sizeof save);
        if (!found && (!ok || n != sizeof save)) put(OLD, file, n);                    // from another version, or damaged: it is about to be written over
        found = true;
        if (ok) { if (n != sizeof save) test::log("save of %u bytes taken over", (unsigned)n); break; }
        test::log("save file was not usable, starting afresh");
        defaults();
    }
    save.server[sizeof save.server - 1] = 0;
    if (save.music > 5) save.music = 4;
    if (save.effects > 5) save.effects = 5;
    if (save.skill > 2) save.skill = 0;
    if (save.drained || save.best[0] || save.best[1] || save.wins || save.losses) save.taught = 1;      // from before there was a first swim
    if (!save.locker.ready) save.locker.first(save.drained);
    save.locker.tidy();
    save.club.tidy();
    save.keys.tidy(stick::second());
    save.locker.found = (u8)save.club.secrets(); save.locker.tidy();
    save.club.today(theDay());
#ifdef SELFTEST
    if (test::value("fresh", 0)) save.taught = 0;
    if (const int w = test::value("rich", 0)) { static constexpr s32 HAS[2][5] = {{0, 42568, 13310, 58582, 81400}, {0, 391250, 88400, 152300, 61200}}; for (int c = 1; c < 5; c++) save.locker.sand[c] = HAS[w > 1][c]; }
    if (const int b = test::value("own", 0)) for (int i = 0; i < locker::THINGS; i++) if (i % 3 == b % 3 && locker::COST[i].a) save.locker.get(i);
    for (int r = 0; r < locker::ROWS; r++) { char k[4] = {'o', 'n', (char)('0' + r), 0}; if (const int w = test::value(k, 0)) save.locker.on(r) = (s8)(locker::FIRST[r] + w - 1), save.locker.get(save.locker.on(r)), save.locker.odd = 0; }
    if (const int n = test::value("sewn", 0)) { save.club.badges = save.club.more = 0; for (int i = 0; i < n; i++) save.club.set(i * 7 % club::BADGES); save.club.looked(); }
    if (const int n = test::value("newly", 0)) for (int b = 0; b < club::BADGES; b++) if (b >= n - 1 && b < n + 1) save.club.set(b);
    for (int p = 0; p < 3; p++) { char k[4] = {'d', 'o', (char)('0' + p), 0}; if (const int w = test::value(k, 0)) { save.club.done[p] = save.club.goal(p) * w / 100; if (w > 99) save.club.paid |= 1 << p; } }
    if (const int n = test::value("found", 0)) save.club.badges |= (u32)n << club::OLD, save.locker.found = (u8)n;
    for (const auto& [name, row] : {std::pair{"along", (int)locker::ALONG}, {"line", (int)locker::LINES}}) if (const int n = test::value(name, 0)) save.locker.get(locker::FIRST[row] + n), save.locker.on(row) = (s8)(locker::FIRST[row] + n);
    if (const int n = test::value("hat", 0)) save.locker.get(locker::FIRST[locker::HATS] + n), save.locker.on(locker::HATS) = (s8)(locker::FIRST[locker::HATS] + n), save.locker.on(locker::HEAD) = -1, save.locker.odd = 0;
    if (const int n = test::value("odd", 0)) save.club.badges |= 1u << (club::OLD + n - 1), save.locker.found |= (u8)(1 << (n - 1)), save.locker.odd = 0, save.locker.put(n - 1);
    if (const int n = test::value("holes", 0)) save.club.holes = n;
#endif
}
void bank(sand::Board& b) {
    game.drained(b.by);
    for (int c = 1; c < 5; c++) save.drained += b.by[c];
    save.locker.earn(b.by);
    std::memset(b.by, 0, sizeof b.by);
}
bool redress = false;
club::Known known() { return {save.drained, save.chain, save.biggest, save.wins, save.fixed, solved::count()}; }
void settle() { const u32 was = save.club.secrets(); news::add(club::settle(save.club, save.locker, game, known())); redress |= was != save.club.secrets(); }
void found(int s) { club::Report r; if (save.club.find(s, save.locker, r)) news::add(r), redress = true, storeSave(); }
void eraseSave() {
    save.sum = saved::sum((const u8*)&save, offsetof(Save, sum));
    put(OLD, &save, sizeof save);                  // a copy stays on the card, in case it was a little brother
    Save s = save;
    defaults();
    save.music = s.music; save.effects = s.effects; save.skill = s.skill; save.hasMii = s.hasMii; save.mii = s.mii; save.port = s.port; save.keys = s.keys;
    std::memcpy(save.server, s.server, sizeof save.server);
    save.locker.first(0); save.locker.tidy();
    save.club.tidy(); save.club.today(theDay());
    save.taught = 1;                               // whoever erases knows how to play
    game = {};
    redress = true;
    solved::forget();
    storeSave();
}
// The card takes a tenth of a second, which is six frames: another thread writes, from a copy of its own.
namespace {
Thread writer = nullptr;
LightLock lock;
LightEvent dirty, written;
volatile bool ending = false;
Save next;
void put(const Save& s) {
    mkdir("sdmc:/sandtris", 0777);
    FILE* f = std::fopen(TEMP, "wb");             // written beside the old one, so a flat battery cannot cost both
    if (!f) return;
    const bool ok = std::fwrite(&s, sizeof s, 1, f) == 1;
    if (std::fclose(f) == 0 && ok) { std::remove(PATH); std::rename(TEMP, PATH); }
}
void writes(void*) {
    static Save mine;
    for (;;) {
        LightEvent_Wait(&dirty);
        if (ending) return;
        LightLock_Lock(&lock); mine = next; LightLock_Unlock(&lock);
        put(mine); solved::store();
        LightLock_Lock(&lock);
        if (!std::memcmp(&mine, &next, sizeof mine)) LightEvent_Signal(&written);      // else there is a newer one, and it has been signalled
        LightLock_Unlock(&lock);
    }
}
}
void storeSave() {
    if (test::value("who", 0) || test::value("foe", 0) || test::value("level", 0) || test::value("rich", 0) || test::value("own", 0) || test::value("sewn", 0) || test::value("newly", 0) || test::value("do0", 0) || test::value("do1", 0) || test::value("holes", 0) || test::value("won", 0)) return;             // a borrowed Mii, or a win that was given away, is not kept
    save.sum = saved::sum((const u8*)&save, offsetof(Save, sum));
    if (!writer) {
        LightLock_Init(&lock); LightEvent_Init(&dirty, RESET_ONESHOT); LightEvent_Init(&written, RESET_STICKY);
        s32 p = 0x30;
        svcGetThreadPriority(&p, CUR_THREAD_HANDLE);
        ending = false;
        writer = threadCreate(writes, nullptr, 0x4000, p + 1, -2, false);
        if (!writer) { put(save); solved::store(); return; }
    }
    LightLock_Lock(&lock);
    next = save; LightEvent_Clear(&written);
    LightLock_Unlock(&lock);
    LightEvent_Signal(&dirty);
}
void finishSave() {
    if (!writer) return;
    LightEvent_Wait(&written);
    ending = true;
    LightEvent_Signal(&dirty);
    threadJoin(writer, U64_MAX);
    threadFree(writer);
    writer = nullptr;
    solved::store();                              // in case it came while the last was being written
}
