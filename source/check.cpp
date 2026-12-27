// The checked build (make dev=1 san=1): the compiler puts a test before every array access, cast, shift and division, and these
// are what it calls when one fails. Each place is written to log.txt once, and the game goes on.
#ifdef CHECKED
#include "selftest.h"
namespace {
struct Place { const char* file; u32 line, column; };
void tell(const char* what, const void* data, unsigned long value) {
    static struct { const char* file; u32 line, column; } seen[64];
    static int n = 0;
    const Place& p = *(const Place*)data;
    for (int i = 0; i < n; i++) if (seen[i].file == p.file && seen[i].line == p.line && seen[i].column == p.column) return;
    if (n < 64) seen[n++] = {p.file, p.line, p.column};
    test::log("CHECK %s: %s:%lu:%lu (%ld)", what, p.file, (unsigned long)p.line, (unsigned long)p.column, (long)value);
}
}
#define SAY(name, what, ...) extern "C" void __ubsan_handle_##name(void* d, void* v __VA_OPT__(,) __VA_ARGS__) { tell(what, d, (unsigned long)v); }
SAY(out_of_bounds, "index out of range")
SAY(type_mismatch_v1, "null or misaligned")
SAY(divrem_overflow, "division by zero", void*)
SAY(float_cast_overflow, "a number too large for its type")
SAY(shift_out_of_bounds, "shift too far", void*)
#endif
