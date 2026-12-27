#include "stream.h"

namespace sand {
namespace {
constexpr u8 MAGIC = 0x5D;
constexpr u32 HEAD = 11;                 // magic, ack, offset, length
void w32(u8* p, u32 v) { for (int i = 0; i < 4; i++) p[i] = (u8)(v >> (8 * i)); }
u32 r32(const u8* p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
}  // namespace

void Stream::reset(Link* l) {
    link = l;
    txBase = txNext = txEnd = rxRead = rxEnd = 0;
    ackDue = started = closed = broken = false;
    packetsOut = bytesOut = 0;
}

bool Stream::put(u8 type, const void* data, size_t n) {
    if (n > MSG_MAX || TX - (txEnd - txBase) < n + 3) return false;
    const u8 head[3] = {type, (u8)n, (u8)(n >> 8)};
    for (u8 b : head) tx[txEnd++ & (TX - 1)] = b;
    for (size_t i = 0; i < n; i++) tx[txEnd++ & (TX - 1)] = static_cast<const u8*>(data)[i];
    return true;
}

void Stream::packet(u32 from, u32 n) {
    u8 p[MTU];
    p[0] = MAGIC;
    w32(p + 1, rxEnd);
    w32(p + 5, from);
    p[9] = (u8)n;
    p[10] = (u8)(n >> 8);
    for (u32 i = 0; i < n; i++) p[HEAD + i] = tx[(from + i) & (TX - 1)];
    link->send(p, HEAD + n);
    packetsOut++;
    bytesOut += HEAD + n;
}

void Stream::update(u32 now) {
    if (!link || closed || broken) return;
    if (!started) { started = true; lastHeard = lastSent = lastProgress = now; }
    u8 p[1500];
    for (int k = 0; k < 32; k++) {
        int n = link->recv(p, sizeof p);
        if (n < 0) { closed = true; return; }
        if (n == 0) break;
        if ((u32)n < HEAD || p[0] != MAGIC) continue;
        u32 ack = r32(p + 1), from = r32(p + 5), len = p[9] | p[10] << 8;
        if (len != (u32)n - HEAD || ack - txBase > txEnd - txBase) continue;   // damaged, or older than what we know
        lastHeard = now;
        if (ack != txBase) { txBase = ack; lastProgress = now; if ((s32)(txNext - txBase) < 0) txNext = txBase; }
        if (len) ackDue = true;
        u32 skip = rxEnd - from;
        if (skip >= len || skip > RX) continue;            // a repeat, or a hole before it
        if (len - skip > RX - (rxEnd - rxRead)) continue;  // no room: it will be sent again
        for (u32 i = skip; i < len; i++) rx[rxEnd++ & (RX - 1)] = p[HEAD + i];
    }
    if (txBase == txNext) lastProgress = now;
    else if (now - lastProgress > 200) { txNext = txBase; lastProgress = now; }
    constexpr u32 ROOM = MTU - HEAD;
    if (txNext != txEnd && now - lastSent >= 45) {
        // little is outstanding: send all of it again with the new part, so one lost packet costs nothing
        if (txEnd - txBase <= ROOM) txNext = txBase;
        for (int k = 0; k < 4 && txNext != txEnd; k++) {
            u32 n = txEnd - txNext < ROOM ? txEnd - txNext : ROOM;
            packet(txNext, n);
            txNext += n;
        }
        lastSent = now;
        ackDue = false;
    } else if (ackDue ? now - lastSent >= 45 : now - lastSent >= 400) {
        packet(txNext, 0);
        lastSent = now;
        ackDue = false;
    }
}

bool Stream::get(u8& type, const u8*& data, size_t& n) {
    if (broken || rxEnd - rxRead < 3) return false;
    u32 len = rx[(rxRead + 1) & (RX - 1)] | rx[(rxRead + 2) & (RX - 1)] << 8;
    if (len > MSG_MAX) { broken = true; return false; }
    if (rxEnd - rxRead < 3 + len) return false;
    type = rx[rxRead & (RX - 1)];
    for (u32 i = 0; i < len; i++) msg[i] = rx[(rxRead + 3 + i) & (RX - 1)];
    rxRead += 3 + len;
    data = msg;
    n = len;
    return true;
}

}  // namespace sand
