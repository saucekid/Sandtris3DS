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
    permille = std::max<int>(permille, (int)((u64)l.had * 1000 / l.size));      // never back, should it have to begin again
    return k;
}
int watch(void* to, curl_off_t, curl_off_t, curl_off_t, curl_off_t) { return stale((int)(intptr_t)to); }
// 48 K was the fastest on a New 3DS; from 64 K on a console's connections break in the middle of the greeting (measured by 3dsDL). An emulator takes anything.
int wide(void*, curl_socket_t s, curlsocktype) { int n = 0xC000; setsockopt(s, SOL_SOCKET, SO_RCVBUF, &n, sizeof n); return CURL_SOCKOPT_OK; }
CURL* prepare(const char* url, int t) {
    CURL* c = curl_easy_init();
    if (!c) return nullptr;
    const char* safe = "https";
#ifdef SELFTEST
    if (test::value("local", 0)) safe = "http,https";
#endif
    curl_easy_setopt(c, CURLOPT_URL, url);
    curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, safe);
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS_STR, safe);
    curl_easy_setopt(c, CURLOPT_USERAGENT, "sandtris/" VERSION);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
    // Who answers is not asked: the console has no list of authorities, and its clock is often wrong. What counts is the signature of the
    // note, and the note has the checksum of the file.
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 30L);      // the greeting counts too, and an Old 3DS works at it for seconds while the game goes on
    curl_easy_setopt(c, CURLOPT_HTTP_VERSION, (long)CURL_HTTP_VERSION_1_1);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 512L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 20L);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_BUFFERSIZE, 0x10000L);
    curl_easy_setopt(c, CURLOPT_SOCKOPTFUNCTION, wide);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, watch);
    curl_easy_setopt(c, CURLOPT_XFERINFODATA, (void*)(intptr_t)t);
    return c;
}
bool road(const char* url, Load& l) {
    l.c = prepare(url, l.turn);
    l.first = true;
    if (!l.c) return false;
    curl_easy_setopt(l.c, CURLOPT_WRITEFUNCTION, take);
    curl_easy_setopt(l.c, CURLOPT_WRITEDATA, &l);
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

// ---- the big file, over several lines at once. One line can only have as much under way as its small buffer holds, so the way there and back sets
// its speed; four together have four times as much. (So does 3dsDL.) What arrives is not in order: the checksum is taken from the card afterwards.
constexpr int LINES = 4;
constexpr u32 EDGE = 0x10000, BITE = 0x20000;     // pieces begin on a cluster of the card, and so do most writes
struct Lines;
struct Line { Lines* of; CURL* c; u8* b; u32 from, size, had, kept, was; u64 due; bool finished() const { return had == size; } };
struct Lines { int f = -1; u32 size = 0; Line line[LINES] = {}; bool card = false, refused = false; };      // card: it could not be written; refused: this server does not hand out parts
bool put(Line& l) {
    if (!l.kept) return true;
    Lines& a = *l.of;
    const off_t at = l.from + l.had - l.kept;
    const bool ok = ::lseek(a.f, at, SEEK_SET) == at && ::write(a.f, l.b, l.kept) == (ssize_t)l.kept;
    l.kept = 0;
    if (!ok) a.card = true;
    return ok;
}
size_t piece(char* p, size_t one, size_t k, void* to) {
    Line& l = *(Line*)to;
    Lines& a = *l.of;
    k *= one;
    long status = 0;
    curl_easy_getinfo(l.c, CURLINFO_RESPONSE_CODE, &status);
    if (status != 206 || k > l.size - l.had) { a.refused = true; return 0; }
    for (size_t n = 0; n < k;) {
        const size_t m = std::min<size_t>(k - n, BITE - l.kept);
        std::memcpy(l.b + l.kept, p + n, m);
        l.kept += m; l.had += m; n += m;
        if ((l.kept == BITE || l.finished()) && !put(l)) return 0;
    }
    u64 had = 0;
    for (const Line& q : a.line) had += q.had;
    permille = (int)(had * 1000 / a.size);
    return k;
}
bool lines(const char* url, const char* path, u32 size, int t, bool& card) {
    Lines a;
    a.size = size;
    a.f = ::open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    CURLM* m = curl_multi_init();
    bool ok = a.f >= 0 && m && !::ftruncate(a.f, size);      // all of its room at once: the parts are written side by side
    const u32 step = (size / LINES + EDGE - 1) & ~(EDGE - 1);
    for (int i = 0; i < LINES; i++) {
        Line& l = a.line[i];
        l.of = &a; l.from = std::min(size, i * step); l.size = std::min(size, (i + 1) * step) - l.from;
        l.b = (u8*)memalign(0x1000, BITE);
        ok = ok && l.b;
    }
    static char far[2048];                        // where the first was sent on to: the others go there straight away
    far[0] = 0;
    int breaks = 0, dry = 0;                      // dry: broken one after the other without a grain in between
    auto all = [&] { for (const Line& l : a.line) if (!l.finished()) return false; return true; };
    auto hang = [&](Line& l) { if (l.c) curl_multi_remove_handle(m, l.c), curl_easy_cleanup(l.c), l.c = nullptr; };
    while (ok && !stale(t) && !a.card && !a.refused && !all()) {
        for (Line& l : a.line) {
            if (l.c || l.finished() || osGetTime() < l.due || (!far[0] && &l != a.line)) continue;
            l.c = prepare(far[0] && !breaks ? far : url, t);      // an address that was handed on does not last for ever
            if (!l.c) { ok = false; break; }
            l.was = l.had;
            char part[32];
            std::snprintf(part, sizeof part, "%lu-%lu", (unsigned long)(l.from + l.had), (unsigned long)(l.from + l.size - 1));
            curl_easy_setopt(l.c, CURLOPT_RANGE, part);
            curl_easy_setopt(l.c, CURLOPT_WRITEFUNCTION, piece);
            curl_easy_setopt(l.c, CURLOPT_WRITEDATA, &l);
            curl_easy_setopt(l.c, CURLOPT_PRIVATE, &l);
            if (curl_multi_add_handle(m, l.c) != CURLM_OK) { curl_easy_cleanup(l.c); l.c = nullptr; ok = false; break; }
        }
        int busy = 0, left = 0;
        if (!ok || curl_multi_perform(m, &busy) != CURLM_OK) { ok = false; break; }
        if (const char* u; !far[0] && a.line[0].had && curl_easy_getinfo(a.line[0].c, CURLINFO_EFFECTIVE_URL, &u) == CURLE_OK && u) std::snprintf(far, sizeof far, "%s", std::strlen(u) < sizeof far ? u : url);
        while (CURLMsg* w = curl_multi_info_read(m, &left)) if (w->msg == CURLMSG_DONE) {
            Line* l = nullptr;
            const CURLcode k = w->data.result;
            curl_easy_getinfo(w->easy_handle, CURLINFO_PRIVATE, &l);
            hang(*l);
            put(*l);
            if (l->finished()) continue;
            test::log("update: a line broke at %lu of %lu, curl %d", (unsigned long)l->had, (unsigned long)l->size, (int)k);
            code = (int)k;
            l->due = osGetTime() + 2000;          // it goes on from there
            dry = l->had > l->was ? 0 : dry + (k == CURLE_HTTP_RETURNED_ERROR ? 2 : 1);
            if (++breaks > 16 || dry > 4) ok = false;
        }
        if (ok && !all()) curl_multi_poll(m, nullptr, 0, 100, nullptr);
    }
    ok = ok && !stale(t) && !a.card && !a.refused && all();
    for (Line& l : a.line) hang(l), std::free(l.b);
    if (m) curl_multi_cleanup(m);
    if (a.f >= 0) { if (ok && fsync(a.f)) a.card = true, ok = false; if (::close(a.f)) ok = false; }
    card = a.card;
    test::log("update: %d lines %s%s, broken %d times", LINES, ok ? "brought it" : "did not", a.refused ? " (no parts here)" : "", breaks);
    return ok;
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
    trouble = "";
    [[maybe_unused]] const u64 began = svcGetSystemTick();
    bool card = false;
    const bool split = !test::value("alone", 0) && lines(url, path, want.size, t, card);
    bool all = split;
    Load l = {};
    if (stale(t)) return broke("");
    if (card) return broke("SD CARD ERROR");
    if (split) test::log("update: fetched in %.1f s", (svcGetSystemTick() - began) / (float)SYSCLOCK_ARM11);
    else {                                        // the old way: one line, from the front to the back
        l = {nullptr, t, nullptr, 0, 0, std::fopen(path, "wb"), want.size, 0, false, {}, true};
        if (!l.f) return broke("SD CARD ERROR");
        std::setvbuf(l.f, nullptr, _IOFBF, 0x10000);
        for (int go = 0; go < 5 && !all && !l.wrong && !stale(t); go++) {        // where the line broke it goes on
            for (int k = 0; go && k < 20 && !stale(t); k++) svcSleepThread(100'000'000);
            road(url, l), all = !stale(t) && !l.wrong && l.had == want.size;      // all of it is all of it, however the line was closed; the checksum has the last word
        }
        const bool kept = !std::fflush(l.f) && !fsync(fileno(l.f));
        if (std::fclose(l.f) || !kept) all = false, trouble = "SD CARD ERROR";
        test::log("update: one line fetched it in %.1f s", (svcGetSystemTick() - began) / (float)SYSCLOCK_ARM11);
    }
    if (stale(t)) return broke("");
    if (!all) return broke(trouble.load()[0] ? trouble.load() : l.wrong ? "THE FILE IS DAMAGED" : "THE CONNECTION WAS LOST");
    doing = CHECKING;
    if (!split) {                                 // in parts it has not been summed up yet
        u8 is[32];
        l.sum.end(is);
        if (std::memcmp(is, want.sha, 32)) return broke("THE FILE IS DAMAGED");
    }
    if (homebrew || split) {                      // before anything is installed: a .cia that is thrown out halfway can take the installed game with it (an emulator does that)
        const u64 a = svcGetSystemTick();
        if (!whole(path, want, t)) return broke("THE FILE IS DAMAGED");
        test::log("update: read back in %.1f s", (svcGetSystemTick() - a) / (float)SYSCLOCK_ARM11);
    }
    if (homebrew) {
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
    bool isNew = false;
    Thread n = R_SUCCEEDED(APT_CheckNew3DS(&isNew)) && isNew ? threadCreate(work, t, 0x20000, std::min<s32>(0x3F, p + 1), 2, false) : nullptr;      // a New 3DS has a core that nothing else uses, if it is let in there
    if (!n) n = threadCreate(work, t, 0x20000, std::min<s32>(0x3F, p + 1), -2, false);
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
