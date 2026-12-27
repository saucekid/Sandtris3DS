#include "net.h"
#include "selftest.h"
#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <malloc.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

namespace net {
namespace {
constexpr u32 GAME = 0x53414E44;                           // our own number on the air
constexpr char PASS[] = "sandtris one";
constexpr u8 CHANNEL = 1, SPEAKS = 1;
constexpr u32 ROOM = 0x7000;
struct Beacon { char magic[4]; u8 version, pad; u16 wins; u16 name[11]; u8 mii[92]; };

State now = IDLE;
const char* why = "";
char room[8] = "";
bool first = false, wireless = false, radio = false, sockets = false;
int tries = 0;

// ---- one slow thing at a time, off the main thread ----
Thread thread = nullptr;
volatile bool finished = true;
void (*job)() = nullptr;
volatile Result result = 0;
volatile bool giveUp = false;
void run(void*) { job(); finished = true; }
void settle() { if (thread) { threadJoin(thread, U64_MAX); threadFree(thread); thread = nullptr; } }
bool start(void (*f)()) {
    settle();
    job = f; finished = false; result = 0; giveUp = false;
    s32 p = 0x30;
    svcGetThreadPriority(&p, CUR_THREAD_HANDLE);
    thread = threadCreate(run, nullptr, 0x8000, p + 1, -2, false);
    if (!thread) finished = true;
    return thread;
}
void fail(const char* s) { now = FAILED; why = s; test::log("net failed: %s (%08lX)", s, (unsigned long)result); }

// ---- nearby ----
udsBindContext bind;
Beacon mine;
Found list[4], heardOf[4];                                 // shown; just picked up by the other thread
int nlist = 0, nheard = 0, target = 0;
bool made = false, joined = false;
bool openRadio() {
    if (radio) return true;
    result = udsInit(0x8000, nullptr);
    return radio = R_SUCCEEDED(result);
}
void dropRadio() {
    if (made) { udsDestroyNetwork(); udsUnbind(&bind); made = false; }
    if (joined) { udsDisconnectNetwork(); udsUnbind(&bind); joined = false; }
    if (radio) { udsExit(); radio = false; }
}
void doHost() {
    dropRadio();
    if (!openRadio()) return;
    udsNetworkStruct n;
    udsGenerateDefaultNetworkStruct(&n, GAME, 0, 2);
    result = udsCreateNetwork(&n, PASS, sizeof PASS, &bind, CHANNEL, ROOM);
    if (R_FAILED(result)) return;
    made = true;
    result = udsSetApplicationData(&mine, sizeof mine);
}
void doScan() {
    if (!openRadio()) return;
    constexpr size_t SIZE = 0x4000;
    void* tmp = std::malloc(SIZE);
    udsNetworkScanInfo* got = nullptr;
    size_t n = 0;
    result = tmp ? udsScanBeacons(tmp, SIZE, &got, &n, GAME, 0, nullptr, false) : -1;
    nheard = 0;
    if (R_SUCCEEDED(result)) for (size_t i = 0; i < n && nheard < 4; i++) {
        Beacon b;
        size_t size = 0;
        if (R_FAILED(udsGetNetworkStructApplicationData(&got[i].network, &b, sizeof b, &size)) || size != sizeof b || std::memcmp(b.magic, "SNDT", 4) || b.version != SPEAKS) continue;
        Found& f = heardOf[nheard++];
        std::memcpy(f.name, b.name, sizeof f.name); f.name[10] = 0;
        std::memcpy(f.mii, b.mii, sizeof f.mii);
        f.wins = b.wins;
        f.where = got[i].network;
    }
    std::free(got);
    std::free(tmp);
}
void doJoin() {
    result = udsConnectNetwork(&list[target].where, PASS, sizeof PASS, &bind, UDS_BROADCAST_NETWORKNODEID, UDSCONTYPE_Client, CHANNEL, ROOM);
    joined = R_SUCCEEDED(result);
}
void doDrop() { dropRadio(); }

struct Air : sand::Link {
    bool send(const u8* p, size_t n) override {
        const Result r = udsSendTo(first ? 2 : UDS_HOST_NETWORKNODEID, CHANNEL, UDS_SENDFLAG_Default, p, n);
        return R_SUCCEEDED(r);                             // "busy" is no different from lost on the way
    }
    int recv(u8* p, size_t cap) override {
        size_t n = 0;
        u16 from = 0;
        if (R_FAILED(udsPullPacket(&bind, p, cap, &n, &from))) return 0;
        if (n) return (int)n;
        udsConnectionStatus s;
        if (R_SUCCEEDED(udsGetConnectionStatus(&s)) && s.total_nodes < 2) return -1;
        return 0;
    }
} air;

// ---- through the server: 2 bytes length, then a letter and what goes with it ----
int sock = -1;
u32* soc = nullptr;
char address[64], request[16];
int portNo = 0;
u8 in[8192];
int nin = 0;
u8 out[16384];
int nout = 0;
struct Packet { u16 n; u8 d[sand::MTU]; } queue[24];
int qr = 0, qw = 0;
bool gone = false;
u64 heard = 0, spoke = 0;

void put(char kind, const void* p, size_t n) {
    if (nout + n + 3 > sizeof out) return;                 // the stream above sends it again
    out[nout++] = (u8)((n + 1) >> 8); out[nout++] = (u8)(n + 1); out[nout++] = (u8)kind;
    std::memcpy(out + nout, p, n); nout += n;
}
void doConnect() {
    if (!sockets) {
        soc = (u32*)memalign(0x1000, 0x40000);
        if (!soc || R_FAILED(socInit(soc, 0x40000))) { std::free(soc); soc = nullptr; why = "COULD NOT START THE NETWORK."; result = -1; return; }
        sockets = true;
    }
    addrinfo hints = {}, *res = nullptr;
    hints.ai_family = AF_INET; hints.ai_socktype = SOCK_STREAM;
    char port[8];
    std::snprintf(port, sizeof port, "%d", portNo);
    result = -1;
    if (getaddrinfo(address, port, &hints, &res) || !res) { why = "THAT SERVER ADDRESS WAS NOT FOUND."; return; }
    const int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) { freeaddrinfo(res); why = "COULD NOT START THE NETWORK."; return; }
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
    connect(s, res->ai_addr, res->ai_addrlen);
    freeaddrinfo(res);
    // Is it through? A console's SO_ERROR cannot be trusted, so look for data instead: none yet means connected.
    bool through = false;
    for (int i = 0; i < 160 && !through && !giveUp; i++) {
        svcSleepThread(50'000'000);
        pollfd p = {s, POLLOUT, 0};
        if (::poll(&p, 1, 0) <= 0 || !p.revents) continue;
        char c;
        const int k = ::recv(s, &c, 1, MSG_PEEK);
        if (k > 0 || (k < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))) through = p.revents & POLLOUT;
        else if (k == 0 || (errno != ENOTCONN && errno != EINPROGRESS && errno != EALREADY && errno != EINTR)) break;
    }
    if (!through) { closesocket(s); why = "THE SERVER DID NOT ANSWER."; return; }
    int one = 1;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
    sock = s;
    result = 0;
}
void hangUp() { if (sock >= 0) { closesocket(sock); sock = -1; } }

void pump() {
    if (sock < 0) return;
    const u64 t = osGetTime();
    if (t - spoke > 4000) { put('K', "", 0); spoke = t; }
    while (nout) {
        const int n = ::send(sock, out, nout, 0);
        if (n > 0) { std::memmove(out, out + n, nout - n); nout -= n; spoke = t; continue; }
        if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) gone = true;
        break;
    }
    for (int k = 0; k < 8 && nin < (int)sizeof in; k++) {
        const int n = ::recv(sock, in + nin, sizeof in - nin, 0);
        if (n > 0) { nin += n; heard = t; continue; }
        if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) gone = true;
        break;
    }
    if (t - heard > 15000) gone = true;
    int at = 0;
    while (nin - at >= 2) {
        const int n = in[at] << 8 | in[at + 1];
        if (n < 1 || n > (int)sand::MTU + 1) { gone = true; break; }
        if (nin - at < n + 2) break;
        const u8* p = in + at + 3;
        const int len = n - 1;
        switch (in[at + 2]) {
        case 'W': std::snprintf(room, sizeof room, "%.*s", std::min(len, 6), p); if (now != READY) now = WAITING; break;
        case 'P': first = len > 0 && *p == '0'; now = READY; break;
        case 'E': if (now != READY) fail(len && *p == 'C' ? "NO ROOM HAS THAT CODE." : len && *p == 'V' ? "THE SERVER WANTS A NEWER GAME." : "THE SERVER IS FULL. TRY AGAIN SOON."); break;
        case 'L': gone = true; break;
        case 'D': if ((qw + 1) % 24 != qr) { queue[qw].n = (u16)len; std::memcpy(queue[qw].d, p, len); qw = (qw + 1) % 24; } break;
        default: break;
        }
        at += n + 2;
    }
    std::memmove(in, in + at, nin - at);
    nin -= at;
    if (gone && now != READY && now != FAILED) fail("THE SERVER HUNG UP.");
}
struct Wire : sand::Link {
    bool send(const u8* p, size_t n) override { if (gone) return false; put('D', p, n); return true; }
    int recv(u8* p, size_t cap) override {
        if (qr == qw) return gone ? -1 : 0;
        const int n = std::min<int>(queue[qr].n, cap);
        std::memcpy(p, queue[qr].d, n);
        qr = (qr + 1) % 24;
        return n;
    }
} wire;
enum { NOTHING, HOST, SCAN, JOIN, CONNECT, DROP } doing = NOTHING;
}

void host(const u16* name, const u8* mii, u16 wins) {
    close(); settle();
    std::memset(&mine, 0, sizeof mine);
    std::memcpy(mine.magic, "SNDT", 4);
    mine.version = SPEAKS; mine.wins = wins;
    std::memcpy(mine.name, name, 20);
    std::memcpy(mine.mii, mii, sizeof mine.mii);
    wireless = first = true;
    now = WORKING; doing = HOST;
    if (!start(doHost)) fail("LOCAL WIRELESS IS NOT AVAILABLE.");
}
void scan() {
    if (now == WORKING) return;
    if (doing == DROP) settle();
    wireless = true; first = false;
    now = WORKING; doing = SCAN;
    if (!start(doScan)) fail("LOCAL WIRELESS IS NOT AVAILABLE.");
}
int found() { return nlist; }
const Found& at(int i) { return list[i]; }
void join(int i) {
    settle();
    target = std::clamp(i, 0, 3);
    now = WORKING; doing = JOIN;
    if (!start(doJoin)) fail("COULD NOT JOIN.");
}
void online(const char* server, int port, const char* want) {
    close(); settle();
    std::snprintf(address, sizeof address, "%s", server);
    std::snprintf(request, sizeof request, "%s", want);
    portNo = port;
    nin = nout = qr = qw = 0;
    gone = wireless = first = false;
    room[0] = 0;
    now = WORKING; doing = CONNECT;
    if (!start(doConnect)) fail("COULD NOT START THE NETWORK.");
}
void update() {
    if (finished && doing != NOTHING) {
        settle();
        const auto was = doing;
        doing = NOTHING;
        if (was == HOST) { if (R_FAILED(result)) fail("LOCAL WIRELESS IS NOT AVAILABLE."); else now = WAITING; }
        if (was == SCAN) { nlist = nheard; std::copy(heardOf, heardOf + nheard, list); if (R_FAILED(result) && !nlist && ++tries > 3) fail("LOCAL WIRELESS IS NOT AVAILABLE."); else { if (R_SUCCEEDED(result)) tries = 0; now = IDLE; } }
        if (was == JOIN) { if (joined) now = READY; else fail("THAT GAME HAS JUST CLOSED."); }
        if (was == CONNECT) {
            if (R_FAILED(result)) fail(why);
            else {
                heard = spoke = osGetTime();
                char hello[24];
                const int n = std::snprintf(hello, sizeof hello, "SNDT%d %s", SPEAKS, request);
                put('H', hello, n);
            }
        }
    }
    if (now == WAITING && wireless && made) {
        udsConnectionStatus s;
        if (R_SUCCEEDED(udsGetConnectionStatus(&s)) && s.total_nodes >= 2) { udsSetNewConnectionsBlocked(true, true, false); now = READY; }
    }
    if (!wireless && doing == NOTHING) pump();
}
State state() { return now; }
const char* trouble() { return why; }
const char* code() { return room; }
bool hosting() { return first; }
sand::Link* link() { return now == READY ? wireless ? (sand::Link*)&air : &wire : nullptr; }
void close() {
    giveUp = true;
    settle();
    doing = NOTHING;
    hangUp();
    nlist = 0; tries = 0;
    now = IDLE;
    if (radio) { doing = DROP; if (!start(doDrop)) dropRadio(); }
}
void quit() { close(); settle(); if (sockets) { socExit(); std::free(soc); sockets = false; } }
}
