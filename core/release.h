#pragma once
// The note a server keeps about the newest version, and whether it is one for us. It comes from outside: nothing in it is believed
// before it has been looked at. Six lines of text:
//   sandtris release 1
//   version 1.1.0
//   size 35853248
//   sha256 <64 digits>
//   cia https://...
//   3dsx https://...
// and up to three lines of news:
//   note two new rooms
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace release {
constexpr uint32_t MOST = 128u << 20;             // no version of this game is bigger
struct Version { int a = 0, b = 0, c = 0; };
constexpr int NOTES = 3, WIDE = 28;
struct Release { Version v; int notes = 0; char note[NOTES][WIDE + 1] = {}; uint32_t size = 0; uint8_t sha[32] = {}; char cia[200] = "", dsx[200] = ""; };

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
inline bool read(const char* text, size_t n, Release& out) {
    Release r;
    int seen = 0, line = 0;
    if (!n || n > 2048 || text[n - 1] != '\n') return false;      // cut off on the way: half an address looks like one
    for (size_t i = 0; i < n; line++) {
        char s[256];
        size_t k = 0;
        while (i < n && text[i] != '\n') { if (k + 1 >= sizeof s || !text[i]) return false; s[k++] = text[i++]; }
        i++;
        if (k && s[k - 1] == '\r') k--;
        s[k] = 0;
        if (!line) { if (std::strcmp(s, "sandtris release 1")) return false; continue; }
        int which = -1;
        const char* v = std::strchr(s, ' ');
        if (!v) { if (k) return false; continue; }
        const size_t w = (size_t)(v++ - s);
        static constexpr const char* KEY[5] = {"version", "size", "sha256", "cia", "3dsx"};
        for (int q = 0; q < 5; q++) if (std::strlen(KEY[q]) == w && !std::memcmp(KEY[q], s, w)) which = q;
        if (w == 4 && !std::memcmp(s, "note", 4)) {      // for a screen that has only capitals
            const size_t z = std::strlen(v);
            if (r.notes == NOTES || !z || z > WIDE) return false;
            for (size_t q = 0; q <= z; q++) { const char c = v[q]; if (c && (c < 32 || c > 126)) return false; r.note[r.notes][q] = c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }
            r.notes++;
            continue;
        }
        if (which < 0) continue;                  // something a later version understands
        if (seen >> which & 1) return false;
        seen |= 1 << which;
        if (which == 0 && !version(v, r.v)) return false;
        if (which == 1) { int z = 0; const char* e = v; if (!number(e, (int)MOST, z) || *e || !z) return false; r.size = (uint32_t)z; }
        if (which == 2) {
            if (std::strlen(v) != 64) return false;
            for (int q = 0; q < 64; q++) {
                const int d = v[q] >= '0' && v[q] <= '9' ? v[q] - '0' : v[q] >= 'a' && v[q] <= 'f' ? v[q] - 'a' + 10 : -1;
                if (d < 0) return false;
                r.sha[q / 2] = (uint8_t)(r.sha[q / 2] << 4 | d);
            }
        }
        if (which == 3 && !place(v, r.cia)) return false;
        if (which == 4 && !place(v, r.dsx)) return false;
    }
    if (seen != 31) return false;
    out = r;
    return true;
}
}
