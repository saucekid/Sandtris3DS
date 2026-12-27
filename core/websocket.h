#pragma once
// The frames of a WebSocket (RFC 6455), as much of it as the online relay needs: bytes there, bytes back.
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace websocket {
enum Op { MORE = 0, TEXT = 1, BYTES = 2, CLOSE = 8, PING = 9, PONG = 10 };
constexpr size_t EXTRA = 8;                       // what a frame of ours adds at most
// One whole frame, masked as a client has to. n at most 65535; out has room for n + EXTRA.
inline size_t wrap(uint8_t* out, Op op, const uint8_t* p, size_t n, uint32_t mask) {
    size_t h = 0;
    out[h++] = (uint8_t)(0x80 | op);
    if (n < 126) out[h++] = (uint8_t)(0x80 | n); else { out[h++] = 0x80 | 126; out[h++] = (uint8_t)(n >> 8); out[h++] = (uint8_t)n; }
    uint8_t m[4];
    std::memcpy(m, &mask, 4);
    std::memcpy(out + h, m, 4); h += 4;
    for (size_t k = 0; k < n; k++) out[h + k] = p[k] ^ m[k & 3];
    return h + n;
}
struct Frame { Op op; const uint8_t* data; size_t size; };
// The first frame in n bytes from a server. How many bytes it took; 0: not all there yet; -1: not one, or longer than most.
inline int unwrap(const uint8_t* p, size_t n, size_t most, Frame& out) {
    if (n < 2) return 0;
    if (p[0] & 0x70 || p[1] & 0x80 || (p[1] & 127) == 127) return -1;
    size_t h = 2, z = p[1] & 127;
    if (z == 126) { if (n < 4) return 0; z = (size_t)p[2] << 8 | p[3]; h = 4; }
    if (z > most) return -1;
    if (n < h + z) return 0;
    out = {(Op)(p[0] & 15), p + h, z};
    return (int)(h + z);
}
}
