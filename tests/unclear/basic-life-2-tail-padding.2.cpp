// Probe of docs/UNCLEAR.md (S74). Run: clang++ -std=c++2c -pedantic-errors basic-life-2-tail-padding.2.cpp -o a.out && ./a.out; echo $? (and the same with g++; also -O2, and -fsanitize=address,undefined through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31:
// clang++: rejected, "static assertion expression is not an integral constant expression"
// g++: rejected, "non-constant condition for static assertion"
// kijun: ill-formed (the placement new-expression: an object of another type, [expr.const.core]/2.20.2.1)
#include <new>
struct B { int a; short b; constexpr B() : a(1), b(2) {} };
struct D : B { short c; constexpr D() : c(3) {} };
constexpr int g() { D d; new (&d.c) unsigned short(9); int r = d.a; new (&d) D; return r; }
static_assert(g() == 1);
int main() {}
