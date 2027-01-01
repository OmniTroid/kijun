// docs/UNCLEAR.md, [conv.prom]/5: the values of a bit-field wider than its type (S82).
// clang++ -std=c++2c -pedantic-errors conv-prom-5-wide-bit-field.1.cpp && ./a.out   (also -O2)
//   Clang 21.1.8: accepted (warnings -Wbitfield-width only), exit 0 at -O0 and -O2
// g++ -std=c++2c -pedantic-errors conv-prom-5-wide-bit-field.1.cpp && ./a.out
//   GCC 16.2.0: accepted ("width of 'S::x' exceeds its type" warnings), exit 0 at -O0 and -O2
// kijun (both tools): exit 0
struct S { int x : 40; unsigned u : 40; unsigned short us : 20; unsigned char uc : 12; long l : 70; };
constexpr int f(int) { return 1; } constexpr int f(unsigned) { return 2; } constexpr int f(long) { return 3; }
constexpr S s{};
static_assert(f(+s.x) == 1 && f(+s.u) == 2 && f(+s.us) == 1 && f(+s.uc) == 1 && f(+s.l) == 3);
static_assert(sizeof(s.u + 0) == 4 && (s.us - 65536 < 0));
int main() { S t{}; return f(+t.x) + f(+t.u) + f(+t.us) + f(+t.uc) + f(+t.l) == 8 ? 0 : 1; }
