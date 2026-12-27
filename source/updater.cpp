#include "updater.h"
#include "selftest.h"
#include <3ds.h>
#include <algorithm>
#include <atomic>
#include <cstdlib>
#ifndef UPDATE_URL
#define UPDATE_URL ""
#endif
namespace updater {
namespace {
constexpr u64 PATIENCE = 6'000'000'000;           // six seconds for each step
std::atomic<int> now{OFF};
std::atomic<bool> enough{false};
Thread thread = nullptr;
release::Release found_;
char words[12] = "";

bool allowed(const char* u) {
#ifdef SELFTEST
    if (!std::strncmp(u, "http://127.0.0.1:", 17)) return true;
#endif
    return !std::strncmp(u, "https://", 8);
}
// The whole of a short text, over at most three turns of the road.
int fetch(const char* from, char* out, u32 cap) {
    char url[512];
    std::snprintf(url, sizeof url, "%s", from);
    for (int hop = 0; hop < 4 && !enough; hop++) {
        httpcContext c;
        if (!allowed(url) || R_FAILED(httpcOpenContext(&c, HTTPC_METHOD_GET, url, 1))) return -1;
        httpcAddRequestHeaderField(&c, "User-Agent", "sandtris");
        u32 status = 0, got = 0;
        int n = -1;
        bool on = false;
        if (R_SUCCEEDED(httpcBeginRequest(&c)) && R_SUCCEEDED(httpcGetResponseStatusCodeTimeout(&c, &status, PATIENCE))) {
            if (status == 200) { if (R_SUCCEEDED(httpcReceiveDataTimeout(&c, (u8*)out, cap, PATIENCE)) && R_SUCCEEDED(httpcGetDownloadSizeState(&c, &got, nullptr))) n = (int)std::min(got, cap); }      // more than fits is an error, too
            else if (status >= 301 && status <= 308) { char to[512] = ""; if (R_SUCCEEDED(httpcGetResponseHeader(&c, "Location", to, sizeof to - 1))) { std::memcpy(url, to, sizeof url); on = true; } }
        }
        httpcCloseContext(&c);
        test::log("update: %lu, %d bytes", (unsigned long)status, n);
        if (!on) return n;
    }
    return -1;
}
void look(void*) {
    static char text[2048];
    int to = FAILED;
    if (R_SUCCEEDED(httpcInit(0))) {
        const int n = fetch(UPDATE_URL, text, sizeof text);
        release::Version mine;
        release::Release r;
        if (n > 0 && release::version(VERSION, mine) && release::read(text, (size_t)n, r)) {
            to = release::order(r.v, mine) > 0 ? NEWER : SAME;
            found_ = r;
            std::snprintf(words, sizeof words, "%d.%d.%d", r.v.a, r.v.b, r.v.c);
        }
        httpcExit();
    }
    now = to;
}
}
void start() {
    if (!UPDATE_URL[0] || now == LOOKING) return;
    if (thread) { threadJoin(thread, U64_MAX); threadFree(thread); thread = nullptr; }
    now = LOOKING;
    s32 p = 0x30;
    svcGetThreadPriority(&p, CUR_THREAD_HANDLE);
    thread = threadCreate(look, nullptr, 0x4000, p + 1, -2, false);
    if (!thread) now = FAILED;
}
void stop() {
    enough = true;
    if (thread && R_SUCCEEDED(threadJoin(thread, 300'000'000))) { threadFree(thread); thread = nullptr; }      // one that still waits for an answer ends with the game
}
#ifdef SELFTEST
namespace { Job job_ = IDLE; int part_ = 0; u64 since = 0; }
bool canGet() { return test::value("fetch", 0); }                         // set fetch 4: that many thousandths a frame; set breaks 400: and there it goes wrong
void get() { if (canGet() && job_ != GOING) job_ = GOING, part_ = 0, since = osGetTime(); }
void drop() { job_ = IDLE; }
int part() { return part_; }
Job job() {
    if (job_ == GOING) {
        part_ = (int)std::min<u64>(1000, (osGetTime() - since) * test::value("fetch", 0) / 17);
        if (part_ >= test::value("breaks", 9999)) job_ = BROKE; else if (part_ == 1000) job_ = GOT;
    }
    return job_;
}
#else
bool canGet() { return false; }
void get() {}
void drop() {}
int part() { return 0; }
Job job() { return IDLE; }
#endif
State state() {
    if (const int k = test::value("update", -1); k >= 0) {               // as if there were a server
        if (k == NEWER && !words[0]) { std::snprintf(words, sizeof words, "1.2.0"); found_.size = 36'400'000; found_.notes = 2; std::strcpy(found_.note[0], "2 NEW ROOMS"); std::strcpy(found_.note[1], "BUG FIXES"); }
        return (State)k;
    }
    return (State)now.load();
}
const release::Release& found() { return found_; }
const char* newest() { return words; }
}
