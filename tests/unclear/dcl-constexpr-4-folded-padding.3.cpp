// docs/UNCLEAR.md: [dcl.constexpr]/4, [basic.indet]/1: the padding bits of an automatic constexpr object (S85).
// `e{}` aggregate-initializes the empty union member of an automatic constexpr W{}.
// Run: as probe 1. Observed 2027-01-01: Clang 21.1.8 exit 7 at -O0 and -O2; GCC 16.2.0 exit 86 at -O0 (the stack's byte; 2 in an
// earlier run), 7 at -O2; no sanitizer report; kijun: erroneous: read of an uninitialized object [basic.indet]/2.
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; constexpr U() : e{} {} };
struct W { U u; };
int main() { constexpr W w{}; return rd(&w) + 7; }
