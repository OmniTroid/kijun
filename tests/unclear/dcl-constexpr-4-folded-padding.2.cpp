// docs/UNCLEAR.md: [dcl.constexpr]/4, [basic.indet]/1: the padding bits of an automatic constexpr object (S85).
// `return S{{}, 2};` aggregate-initializes the result object, the automatic constexpr variable.
// Run: as probe 1. Observed 2027-01-01: Clang 21.1.8 exit 7 at -O0 and -O2; GCC 16.2.0 exit 8 at -O0 (the stack's byte: GCC writes
// the member, not the padding), 7 at -O2; no sanitizer report; kijun: erroneous: read of an uninitialized object [basic.indet]/2.
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; };
constexpr S f() { return S{{}, 2}; }
int main() { constexpr S s = f(); return rd(&s) == 0 ? 7 : 8; }
