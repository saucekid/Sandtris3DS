#pragma once
// A reliable, ordered stream of small messages over a link that may lose, repeat or delay packets.
#include "board.h"

namespace sand {

struct Link {
    virtual ~Link() = default;
    virtual bool send(const u8* p, size_t n) = 0;       // one packet, at most MTU bytes
    virtual int recv(u8* p, size_t cap) = 0;            // bytes of one packet, 0 none waiting, -1 closed for good
};

constexpr size_t MTU = 1200;
constexpr size_t MSG_MAX = 40000;                        // a snapshot of the busiest board fits

class Stream {
public:
    void reset(Link* l);
    bool put(u8 type, const void* data, size_t n);       // false: the buffer is full (the other side is gone)
    void update(u32 nowMs);                              // receive, acknowledge, send
    bool get(u8& type, const u8*& data, size_t& n);      // next whole message; data is valid until the next get/update
    u32 silentFor(u32 nowMs) const { return nowMs - lastHeard; }
    bool closed = false, broken = false;                 // the link ended; the other side sent nonsense
    u32 packetsOut = 0, bytesOut = 0;

private:
    static constexpr u32 TX = 1 << 16, RX = 1 << 16;     // powers of two
    Link* link = nullptr;
    u8 tx[TX], rx[RX], msg[MSG_MAX];
    u32 txBase = 0, txNext = 0, txEnd = 0;               // acknowledged up to; sent up to; written up to
    u32 rxRead = 0, rxEnd = 0;
    u32 lastHeard = 0, lastSent = 0, lastProgress = 0;
    bool ackDue = false, started = false;
    void packet(u32 from, u32 n);
};

}  // namespace sand
