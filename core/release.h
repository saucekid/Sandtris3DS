#pragma once
// The note about the newest version, and whether it is one for us. It comes from outside: nothing in it is believed before it has been
// looked at. Lines of text:
//   sandtris release 2
//   version 1.2.0
//   cia 35853248 <64 digits of its SHA-256> https://...
//   3dsx 35853248 <64 digits> https://...
// up to three lines of news:
//   note two new rooms
// and last the signature of all that stands above it, without which none of it counts:
//   sign <512 digits>
#include "signature.h"
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace release {
constexpr uint32_t MOST = 128u << 20;             // no version of this game is bigger
struct Version { int a = 0, b = 0, c = 0; };
constexpr int NOTES = 3, WIDE = 28;
struct File { uint32_t size = 0; uint8_t sha[32] = {}; char url[200] = ""; };
struct Release { Version v; int notes = 0; char note[NOTES][WIDE + 1] = {}; File cia, dsx; };

inline bool number(const char*& s, int most, int& out) {
    if (*s < '0' || *s > '9') return false;
    if (*s == '0' && s[1] >= '0' && s[1] <= '9') return false;
    int n = 0;
    while (*s >= '0' && *s <= '9') { n = n * 10 + (*s++ - '0'); if (n > most) return false; }
    out = n;
    return true;
}
inline bool version(const char* s, Version& v) { Version q; if (!number(s, 99, q.a) || *s++ != '.' || !number(s, 99, q.b) || *s++ != '.' || !number(s, 99, q.c) || *s) return false; v = q; return true; }
inline int order(const Version& p, const Version& q) { return p.a != q.a ? p.a - q.a : p.b != q.b ? p.b - q.b : p.c - q.c; }      // above 0: p is the newer one

inline bool place(const char* s, char (&out)[200]) {      // an address over a safe line, with nothing odd in it
    const size_t n = std::strlen(s);
    if (n < 12 || n >= sizeof out || std::strncmp(s, "https://", 8)) return false;
    for (size_t i = 0; i < n; i++) if (s[i] <= 32 || s[i] > 126 || s[i] == '@' || s[i] == '\\') return false;
    std::memcpy(out, s, n + 1);
    return true;
}
inline int digit(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
inline bool digits(const char* s, uint8_t* out, int bytes) {
    for (int k = 0; k < bytes; k++) { const int a = digit(s[2 * k]), b = a < 0 ? -1 : digit(s[2 * k + 1]); if (b < 0) return false; out[k] = (uint8_t)(a << 4 | b); }
    return true;
}
inline bool file(const char* s, File& out) {
    File f;
    int z = 0;
    if (!number(s, (int)MOST, z) || !z || *s++ != ' ' || !digits(s, f.sha, 32) || s[64] != ' ' || !place(s + 65, f.url)) return false;
    f.size = (uint32_t)z;
    out = f;
    return true;
}
// Whether the last line is a good signature of the others. Then n is how much of the text there is without it.
inline bool genuine(const char* text, size_t& n, const uint8_t (&key)[KEY]) {
    constexpr size_t L = 5 + 2 * KEY;
    if (n < 1 || n > 4096 || text[n - 1] != '\n') return false;
    const size_t m = n - (n > 1 && text[n - 2] == '\r' ? 2 : 1);
    if (m <= L || text[m - L - 1] != '\n' || std::memcmp(text + m - L, "sign ", 5)) return false;
    uint8_t sign[KEY];
    if (!digits(text + m - 2 * KEY, sign, KEY) || !signedBy(key, text, m - L, sign)) return false;
    n = m - L;
    return true;
}
inline bool read(const char* text, size_t n, Release& out) {
    Release r;
    int seen = 0, line = 0;
    if (!n || n > 2048 || text[n - 1] != '\n') return false;      // cut off on the way: half an address looks like one
    for (size_t i = 0; i < n; line++) {
        char s[320];
        size_t k = 0;
        while (i < n && text[i] != '\n') { if (k + 1 >= sizeof s || !text[i]) return false; s[k++] = text[i++]; }
        i++;
        if (k && s[k - 1] == '\r') k--;
        s[k] = 0;
        if (!line) { if (std::strcmp(s, "sandtris release 2")) return false; continue; }
        const char* v = std::strchr(s, ' ');
        if (!v) { if (k) return false; continue; }
        const size_t w = (size_t)(v++ - s);
        if (w == 4 && !std::memcmp(s, "note", 4)) {      // for a screen that has only capitals
            const size_t z = std::strlen(v);
            if (r.notes == NOTES || !z || z > WIDE) return false;
            for (size_t q = 0; q <= z; q++) { const char c = v[q]; if (c && (c < 32 || c > 126)) return false; r.note[r.notes][q] = c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }
            r.notes++;
            continue;
        }
        int which = -1;
        static constexpr const char* WORD[3] = {"version", "cia", "3dsx"};
        for (int q = 0; q < 3; q++) if (std::strlen(WORD[q]) == w && !std::memcmp(WORD[q], s, w)) which = q;
        if (which < 0) continue;                  // something a later version understands
        if (seen >> which & 1) return false;
        seen |= 1 << which;
        if (which == 0 ? !version(v, r.v) : !file(v, which == 1 ? r.cia : r.dsx)) return false;
    }
    if (seen != 7) return false;
    out = r;
    return true;
}
}
