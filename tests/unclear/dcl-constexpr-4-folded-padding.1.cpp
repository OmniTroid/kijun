// docs/UNCLEAR.md: [dcl.constexpr]/4, [basic.indet]/1: the padding bits of an automatic constexpr object (S85).
// Byte 0 of an automatic constexpr S whose user-provided constexpr constructor leaves its empty member default-initialized.
// Run: clang++ -std=c++2c -pedantic-errors -O0 (and -O2, and -fsanitize=address,undefined through asan-run) THIS.cpp && ./a.out; echo $?
//      g++ the same. kijun: build/kijun run THIS.cpp
// Observed 2027-01-01: Clang 21.1.8 exit 7 at -O0 and -O2 (the byte 0), GCC 16.2.0 exit 7 at -O0 and -O2, no sanitizer report;
// kijun: erroneous: read of an uninitialized object [basic.indet]/2 (reading (a)).
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; constexpr S() : k(2) {} };
int main() { constexpr S s; return rd(&s) == 0 ? 7 : 8; }
