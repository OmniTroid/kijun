// docs/UNCLEAR.md: [class.copy.elision]/1, [class.copy.ctor]/14, [basic.indet]/1: the padding of the result object of a constexpr
// call whose return statement copies a local (S85). `S s = S(); return s;` initializing an automatic constexpr variable.
// Run: as dcl-constexpr-4-folded-padding.1.cpp. Observed 2027-01-01: Clang 21.1.8 and GCC 16.2.0 exit 7 at -O0 and -O2 (byte 0),
// no sanitizer report; kijun: erroneous: read of an uninitialized object [basic.indet]/2 (no elision, the copy leaves the
// variable's erroneous padding).
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; };
constexpr S f() { S s = S(); return s; }
int main() { constexpr S s = f(); return rd(&s) == 0 ? 7 : 8; }
