// docs/UNCLEAR.md: [class.copy.elision]/1, [class.copy.ctor]/15, [basic.indet]/1 (S85). The same call initializing an automatic
// variable that is not constexpr (r, where elision is permitted) and a constexpr one (c); bit 1 of the exit status: r's byte 0 is
// 0, bit 2: c's is. Run: as probe 1. Observed 2027-01-01: Clang 21.1.8 exit 3 at -O0 and -O2; GCC 16.2.0 exit 0 at -O0 (both bytes the
// stack's), 3 at -O2; no sanitizer report; kijun: erroneous: read of an uninitialized object [basic.indet]/2 (r's copy, as c's).
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; };
constexpr S f() { S s{{}, 2}; return s; }
int main() { S r = f(); constexpr S c = f(); return (rd(&r) == 0 ? 1 : 0) + (rd(&c) == 0 ? 2 : 0); }
