// docs/UNCLEAR.md, [class.bit]/1, [basic.types.general]/2: the extra bits of a bit-field wider than its type after a store (S82).
// clang++ -std=c++2c class-bit-1-extra-bits-after-store.1.cpp && ./a.out   (also -O2)
//   Clang 21.1.8: warnings "width of bit-field 'x' (40 bits) exceeds the width of its type; value will be truncated to 32 bits";
//   prints "0 240 0" at -O0 and -O2 (stores write zero into the extra bits)
// g++ -std=c++2c class-bit-1-extra-bits-after-store.1.cpp && ./a.out
//   GCC 16.2.0: "warning: width of 'S::x' exceeds its type"; prints "255 255 0" at -O0, "255 255 85" at -O2 (stores leave them)
#include <cstdio>
#include <cstring>
struct S { int x : 40; char z[3]; };
struct C { unsigned char c : 12; char z; };
__attribute__((noinline)) int f1() { S s; std::memset(&s, 0xFF, sizeof s); s.x = 5; return ((unsigned char*)&s)[4]; }
__attribute__((noinline)) int f2() { C c; std::memset(&c, 0xFF, sizeof c); c.c = 5; return ((unsigned char*)&c)[1]; }
__attribute__((noinline)) int f3() { S s; std::memset(&s, 0xFF, sizeof s); S t{3, {0, 0, 0}}; s = t; return ((unsigned char*)&s)[4]; }
int main() { std::printf("%d %d %d\n", f1(), f2(), f3()); }
