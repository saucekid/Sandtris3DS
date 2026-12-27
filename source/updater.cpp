#include "updater.h"
#include "release_key.h"
#include "selftest.h"
#include "sockets.h"
#include <3ds.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <curl/curl.h>
#include <fcntl.h>
#include <malloc.h>
#include <sys/socket.h>
#include <sys/statvfs.h>
#include <unistd.h>
#ifndef UPDATE_URL
#define UPDATE_URL ""
#endif
namespace updater {
namespace {
constexpr char TEMP[] = "sdmc:/sandtris/update.tmp";      // a .cia waits here until it is installed
constexpr size_t PIECE = 0x20000;
std::atomic<int> now{OFF}, doing{IDLE}, permille{0}, percent{0}, turn{0};      // turn: work of an earlier one is not wanted any more
std::atomic<const char*> trouble{""}, silence{"CANNOT CONNECT"};      // what went wrong with fetching, and with looking
std::atomic<int> code{0};
std::atomic<bool> ready{false}, over{false};
Thread thread = nullptr;
release::Release found_;
char words[12] = "", self_[256] = "", beside[264] = "";
bool homebrew = false;

struct Task { int turn; bool fetch; Thread before; };
bool stale(int t) { return t != turn; }

// ---- the road: curl and mbedTLS, as the console's own web service cannot talk to GitHub any more
struct Load { CURL* c; int turn; char* text; size_t cap, n; FILE* f; u32 size, had; bool wrong; release::Sha256 sum; bool first; };
size_t take(char* p, size_t one, size_t k, void* to) {
    Load& l = *(Load*)to;
    k *= one;
    long status = 0;
    curl_easy_getinfo(l.c, CURLINFO_RESPONSE_CODE, &status);
    if (l.text) {
        if (status != 200 || l.n + k > l.cap) return 0;
        std::memcpy(l.text + l.n, p, k); l.n += k;
        return k;
    }
    if (l.first && l.had && status == 200) { if (std::fseek(l.f, 0, SEEK_SET)) return 0; l.had = 0; l.sum = {}; }      // it did not want to go on from the middle
    l.first = false;
    if ((status != 200 && status != 206) || k > l.size - l.had) { l.wrong = status == 200 || status == 206; return 0; }
    if (std::fwrite(p, 1, k, l.f) != k) { trouble = "SD CARD ERROR"; l.wrong = true; return 0; }
    l.sum.add(p, k);
    l.had += k;
    permille = (int)((u64)l.had * 1000 / l.size);
    return k;
}
int watch(void* to, curl_off_t, curl_off_t, curl_off_t, curl_off_t) { return stale(((Load*)to)->turn); }
// 48 K was the fastest on a New 3DS; from 64 K on a console's connections break in the middle of the greeting (measured by 3dsDL). An emulator takes anything.
int wide(void*, curl_socket_t s, curlsocktype) { int n = 0xC000; setsockopt(s, SOL_SOCKET, SO_RCVBUF, &n, sizeof n); return CURL_SOCKOPT_OK; }
bool road(const char* url, Load& l) {
    l.c = curl_easy_init();
    l.first = true;
    if (!l.c) return false;
    const char* safe = "https";
#ifdef SELFTEST
    if (test::value("local", 0)) safe = "http,https";
#endif
    curl_easy_setopt(l.c, CURLOPT_URL, url);
    curl_easy_setopt(l.c, CURLOPT_PROTOCOLS_STR, safe);
    curl_easy_setopt(l.c, CURLOPT_REDIR_PROTOCOLS_STR, safe);
    curl_easy_setopt(l.c, CURLOPT_USERAGENT, "sandtris/" VERSION);
    curl_easy_setopt(l.c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(l.c, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(l.c, CURLOPT_FAILONERROR, 1L);
    // Who answers is not asked: the console has no list of authorities, and its clock is often wrong. What counts is the signature of the
    // note, and the note has the checksum of the file.
    curl_easy_setopt(l.c, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(l.c, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(l.c, CURLOPT_CONNECTTIMEOUT, 30L);      // the greeting counts too, and an Old 3DS works at it for seconds while the game goes on
    curl_easy_setopt(l.c, CURLOPT_HTTP_VERSION, (long)CURL_HTTP_VERSION_1_1);
    curl_easy_setopt(l.c, CURLOPT_LOW_SPEED_LIMIT, 512L);
    curl_easy_setopt(l.c, CURLOPT_LOW_SPEED_TIME, 20L);
    curl_easy_setopt(l.c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(l.c, CURLOPT_BUFFERSIZE, 0x8000L);
    curl_easy_setopt(l.c, CURLOPT_SOCKOPTFUNCTION, wide);
    curl_easy_setopt(l.c, CURLOPT_WRITEFUNCTION, take);
    curl_easy_setopt(l.c, CURLOPT_WRITEDATA, &l);
    curl_easy_setopt(l.c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(l.c, CURLOPT_XFERINFOFUNCTION, watch);
    curl_easy_setopt(l.c, CURLOPT_XFERINFODATA, &l);
    if (l.had) curl_easy_setopt(l.c, CURLOPT_RESUME_FROM_LARGE, (curl_off_t)l.had);
#ifdef SELFTEST
    static char told[CURL_ERROR_SIZE]; told[0] = 0; curl_easy_setopt(l.c, CURLOPT_ERRORBUFFER, told);
    if (test::value("loud", 0)) { curl_easy_setopt(l.c, CURLOPT_VERBOSE, 1L); curl_easy_setopt(l.c, CURLOPT_DEBUGFUNCTION, +[](CURL*, curl_infotype k, char* p, size_t n, void*) { if (k <= CURLINFO_HEADER_OUT) test::log("curl: %.*s", (int)n - 1, p); return 0; }); }
#endif
    const CURLcode k = curl_easy_perform(l.c);
    long status = 0;
    curl_easy_getinfo(l.c, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_cleanup(l.c);
#ifdef SELFTEST
    test::log("update: curl %d (%s), status %ld, %lu bytes", (int)k, told, status, (unsigned long)(l.text ? l.n : l.had));
#endif
    code = k == CURLE_HTTP_RETURNED_ERROR ? (int)status : (int)k;
    return k == CURLE_OK;
}

// ---- looking
void look(int t) {
    static char text[4097];
    Load l = {nullptr, t, text, sizeof text - 1, 0, nullptr, 0, 0, false, {}, true};
    const char* url = UPDATE_URL;
    u8 key[release::KEY];
    std::memcpy(key, release::OURS, sizeof key);
#ifdef SELFTEST
    if (test::value("local", 0)) { url = "http://127.0.0.1:8123/sandtris.txt"; if (FILE* f = std::fopen("sdmc:/sandtris/test-key.bin", "rb")) { if (std::fread(key, 1, sizeof key, f) != sizeof key) test::log("update: no test key"); std::fclose(f); } }
#endif
    int to = FAILED;
    code = 0;
    release::Version mine;
    release::Release r;
    // The connection may still be coming up when the game has just been started, and a first try can go wrong.
    for (int k = 0; k < 100 && !sockets::wifi() && !stale(t); k++) svcSleepThread(100'000'000);
    bool got = false;
    for (int go = 0; go < 3 && !got && !stale(t) && (!go || code < 100); go++) {
        for (int k = 0; go && k < 20 && !stale(t); k++) svcSleepThread(100'000'000);
        l.n = 0;
        got = road(url, l);
    }
    silence = got ? "BAD ANSWER" : sockets::wifi() ? "CANNOT CONNECT" : "NO WI-FI";
    if (got) {
        size_t n = l.n;
        const u64 a = svcGetSystemTick();
        const bool good = release::genuine(text, n, key);
        test::log("update: the note is %s (%.1f ms)", good ? "ours" : "not ours", (svcGetSystemTick() - a) / (float)CPU_TICKS_PER_MSEC);
        if (good && release::version(VERSION, mine) && release::read(text, n, r)) {
            to = release::order(r.v, mine) > 0 ? NEWER : SAME;
            found_ = r;
            std::snprintf(words, sizeof words, "%d.%d.%d", r.v.a, r.v.b, r.v.c);
        }
    }
    now = to;
}

// ---- fetching and installing
bool whole(const char* path, const release::File& want, int t) {      // read back from the card: what counts is what lies there. A .cia is checked again while it is installed
    const int f = ::open(path, O_RDONLY);         // not a FILE: that would read it in bites of a kilobyte
    u8* b = (u8*)memalign(0x1000, PIECE);
    bool ok = f >= 0 && b;
    release::Sha256 h;
    u32 n = 0;
    [[maybe_unused]] u64 sums = 0;
    while (ok && !stale(t)) { const ssize_t k = ::read(f, b, PIECE); if (k <= 0) break; const u64 a = svcGetSystemTick(); h.add(b, (size_t)k); sums += svcGetSystemTick() - a; n += (u32)k; percent = (int)((u64)n * 100 / want.size); }
    test::log("update: %.1f s of it for the checksum", sums / (float)SYSCLOCK_ARM11);
    if (f >= 0) ::close(f);
    std::free(b);
    u8 is[32];
    h.end(is);
    return ok && n == want.size && !std::memcmp(is, want.sha, 32);
}
bool ours(const char* path) {                     // a .cia of another title would leave this one as it is, and be a stranger on the HOME Menu
    u8 h[0x20], id[8] = {};
    u64 me = 0, it = 0;
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    auto word = [&](int k) { return (u32)h[k] | (u32)h[k + 1] << 8 | (u32)h[k + 2] << 16 | (u32)h[k + 3] << 24; };
    auto up = [](u32 n) { return (n + 63) & ~63u; };
    const bool ok = std::fread(h, 1, sizeof h, f) == sizeof h && !std::fseek(f, up(word(0)) + up(word(8)) + up(word(12)) + 0x18C, SEEK_SET) && std::fread(id, 1, 8, f) == 8;
    std::fclose(f);
    for (u8 b : id) it = it << 8 | b;
    return ok && R_SUCCEEDED(APT_GetProgramID(&me)) && me == it;
}
// Over the version that is running, which stays whole until the last moment: it is never deleted first.
bool install(const char* path, const release::File& want) {
    const int f = ::open(path, O_RDONLY);
    u8* b = (u8*)memalign(0x1000, PIECE);
    Handle to = 0;
    Result r = f >= 0 && b ? amInit() : -1;
    const bool am = R_SUCCEEDED(r);
    if (am) r = AM_StartCiaInstall(MEDIATYPE_SD, &to);
    if (R_SUCCEEDED(r)) {
        release::Sha256 h;
        u64 at = 0;
        while (R_SUCCEEDED(r)) {
            const ssize_t k = ::read(f, b, PIECE);
            if (k <= 0) break;
            u32 put = 0;
            h.add(b, (size_t)k);
            r = FSFILE_Write(to, &put, at, b, (u32)k, FS_WRITE_FLUSH);
            if (R_SUCCEEDED(r) && put != (u32)k) r = -1;
            at += (u32)k;
            percent = (int)(at * 99 / want.size);
        }
        u8 is[32];
        h.end(is);
        if (R_SUCCEEDED(r) && (at != want.size || std::memcmp(is, want.sha, 32))) r = -1;
        if (R_FAILED(r)) AM_CancelCIAInstall(to); else r = AM_FinishCiaInstall(to);
    }
    test::log("update: installed, %08lx", (unsigned long)r);
    if (am) amExit();
    if (f >= 0) ::close(f);
    std::free(b);
    return R_SUCCEEDED(r);
}
void fetch(int t) {
    const release::File want = file();
    const char* path = homebrew ? beside : TEMP;
    char url[200];
    std::snprintf(url, sizeof url, "%s", want.url);
#ifdef SELFTEST
    if (test::value("local", 0)) std::snprintf(url, sizeof url, "http://127.0.0.1:8123/%s", std::strrchr(want.url, '/') + 1);
#endif
    auto broke = [&](const char* w) { std::remove(path); if (!stale(t)) { trouble = w; doing = BROKE; } };
    struct statvfs s;
    if (!statvfs("sdmc:/", &s) && (u64)s.f_bavail * s.f_frsize < (u64)want.size * (homebrew ? 1 : 2) + 0x400000) return broke("NOT ENOUGH SPACE ON SD CARD");      // twice: the file, and what is installed from it
    Load l = {nullptr, t, nullptr, 0, 0, std::fopen(path, "wb"), want.size, 0, false, {}, true};
    if (!l.f) return broke("SD CARD ERROR");
    std::setvbuf(l.f, nullptr, _IOFBF, 0x10000);
    trouble = "";
    bool all = false;
    [[maybe_unused]] const u64 began = svcGetSystemTick();
    for (int go = 0; go < 5 && !all && !l.wrong && !stale(t); go++) {        // where the line broke it goes on
        for (int k = 0; go && k < 20 && !stale(t); k++) svcSleepThread(100'000'000);
        road(url, l), all = !stale(t) && !l.wrong && l.had == want.size;      // all of it is all of it, however the line was closed; the checksum has the last word
    }
    const bool kept = !std::fflush(l.f) && !fsync(fileno(l.f));
    if (std::fclose(l.f) || !kept) all = false, trouble = "SD CARD ERROR";
    test::log("update: fetched in %.1f s", (svcGetSystemTick() - began) / (float)SYSCLOCK_ARM11);
    if (stale(t)) return broke("");
    if (!all) return broke(trouble.load()[0] ? trouble.load() : l.wrong ? "THE FILE IS DAMAGED" : "THE CONNECTION WAS LOST");
    doing = CHECKING;
    u8 is[32];
    l.sum.end(is);
    if (std::memcmp(is, want.sha, 32)) return broke("THE FILE IS DAMAGED");
    if (homebrew) {
        const u64 a = svcGetSystemTick();
        if (!whole(path, want, t)) return broke("THE FILE IS DAMAGED");
        test::log("update: read back in %.1f s", (svcGetSystemTick() - a) / (float)SYSCLOCK_ARM11);
        int k = CHECKING; if (doing.compare_exchange_strong(k, GOT)) ready = true; else std::remove(path);
        return;
    }
    percent = 0;
    if (!ours(path)) return broke("NOT FOR THIS INSTALLATION");
    if (int k = CHECKING; stale(t) || !doing.compare_exchange_strong(k, PLACING)) { std::remove(path); return; }      // from here on nobody can stop it
    svcSleepThread(700'000'000);                  // the music is read from the version that will be replaced: it has gone quiet by then
    if (!install(path, want)) return broke("INSTALLATION FAILED");
    std::remove(path);
    percent = 100;
    ready = true;
    doing = GOT;
}
void work(void* p) {
    const Task t = *(Task*)p;
    delete (Task*)p;
    if (t.before) { threadJoin(t.before, U64_MAX); threadFree(t.before); }
    if (stale(t.turn)) return;
    static bool tidy = false;                     // what an earlier start left behind when the battery ran out
    if (!tidy) { tidy = true; std::remove(TEMP); if (homebrew && beside[0]) std::remove(beside); }
    if (sockets::take()) {
        if (t.fetch) fetch(t.turn); else look(t.turn);
        sockets::give();
    } else if (t.fetch) { if (!stale(t.turn)) trouble = "COULD NOT START THE NETWORK", doing = BROKE; }
    else silence = "NETWORK ERROR", code = 0, now = FAILED;
}
bool begin(bool fetch) {
    s32 p = 0x30;
    svcGetThreadPriority(&p, CUR_THREAD_HANDLE);
    Task* t = new Task{++turn, fetch, thread};
    Thread n = threadCreate(work, t, 0x20000, std::min<s32>(0x3F, p + 1), -2, false);
    if (!n) { delete t; return false; }
    thread = n;
    return true;
}
}
void init(const char* s) {
    homebrew = envIsHomebrew();
#ifdef SELFTEST
    if (test::value("dsx", 0)) homebrew = true, s = "/3ds/sandtris-try.3dsx";      // the emulator does not say where it found one
#endif
    test::log("update: running from %s, homebrew %d", s ? s : "?", homebrew);
    if (!homebrew || !s) return;
    const char* root = !std::strncmp(s, "sdmc:/", 6) ? "" : s[0] == '/' ? "sdmc:" : nullptr;      // some loaders leave the card out
    const size_t n = std::strlen(s);
    if (!root || n < 7 || n > 240 || strcasecmp(s + n - 5, ".3dsx")) return;                      // sent over from a PC: there is no file to replace
    std::snprintf(self_, sizeof self_, "%s%s", root, s);
    std::snprintf(beside, sizeof beside, "%s.new", self_);
}
void start() {
    if ((!UPDATE_URL[0] && !test::value("local", 0)) || now == LOOKING || doing != IDLE) return;
    now = LOOKING;
    if (!begin(false)) now = FAILED;
}
void stop() {
    if (!ready) { ++turn; if (doing != IDLE) doing = IDLE; }
    if (thread && R_SUCCEEDED(threadJoin(thread, 3'000'000'000))) { threadFree(thread); thread = nullptr; }      // one that still waits for an answer ends with the game
    aptSetSleepAllowed(true); aptSetHomeAllowed(true);
    if (ready && !homebrew) aptSetChainloaderToSelf();
#ifdef SELFTEST
    if (test::value("jump", 0)) aptSetChainloaderToSelf();                  // only the way back
#endif
}
void settle() {
    if (!ready || !homebrew) return;
    char old[264];
    std::snprintf(old, sizeof old, "%s.old", self_);
    std::remove(old);
    if (std::rename(self_, old)) { std::remove(beside); return; }
    if (std::rename(beside, self_)) std::rename(old, self_); else std::remove(old);
}
State state() {
    if (const int k = test::value("update", -1); k >= 0) {               // as if there were a server
        if (k == NEWER && !words[0]) { std::snprintf(words, sizeof words, "1.3.0"); found_.cia.size = found_.dsx.size = 36'400'000; found_.notes = 2; std::strcpy(found_.note[0], "2 NEW ROOMS"); std::strcpy(found_.note[1], "BUG FIXES"); }
        return (State)k;
    }
    return (State)now.load();
}
const release::Release& found() { return found_; }
const release::File& file() { return homebrew ? found_.dsx : found_.cia; }
const char* newest() { return words; }
bool restarts() { return !homebrew || test::value("cia", 0); }
#ifdef SELFTEST
namespace { u64 since = 0; bool acting() { return test::value("fetch", 0); } }      // set fetch 4: a rehearsal, that many thousandths a frame; set breaks 400: and there it goes wrong
#else
namespace { bool acting() { return false; } }
#endif
bool canGet() { return acting() || (state() == NEWER && (!homebrew || self_[0])); }
void get() {
    if (!canGet() || (doing != IDLE && doing != BROKE)) return;
    permille = percent = 0; trouble = "";
    doing = GOING;
#ifdef SELFTEST
    if (acting()) { since = osGetTime(); return; }
#endif
    if (!begin(true)) trouble = "NOT ENOUGH MEMORY", doing = BROKE;
}
void drop() {
    for (int k = doing; k != PLACING && k != GOT;) if (doing.compare_exchange_strong(k, IDLE)) { ++turn; return; }
}
Job job() {
#ifdef SELFTEST
    if (acting() && doing != IDLE && doing != BROKE && doing != GOT) {
        const int k = (int)((osGetTime() - since) * test::value("fetch", 0) / 17);
        permille = std::min(k, 1000);
        if (k >= test::value("breaks", 99999)) trouble = "THE CONNECTION WAS LOST", doing = BROKE;
        else if (k >= 2200) doing = GOT; else if (k >= 1200) percent = (k - 1200) / 10, doing = PLACING; else if (k >= 1000) doing = CHECKING;
    }
#endif
    return (Job)doing.load();
}
int part() { return permille; }
int placed() { return percent; }
const char* why() { return trouble; }
const char* silent() { return silence; }
int error() { return test::value("error", code); }
void tend() {
    static bool awake = false, held = false;
    const int j = doing;
    const bool a = j == GOING || j == CHECKING || j == PLACING || j == GOT, h = j == PLACING || (j == GOT && !homebrew);
    if (a != awake) awake = a, aptSetSleepAllowed(!a);
    if (h != held) held = h, aptSetHomeAllowed(!h);
}
void close() { over = true; }
bool closing() { return over; }
}
