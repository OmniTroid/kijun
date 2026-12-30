// Probe of docs/UNCLEAR.md (S69). Run: clang++ -std=c++2c -pedantic-errors intro-object-2-past-end-argument.2.cpp -o a.out && ./a.out; echo $? (and the same with g++)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: rejected: static assertion expression is not an integral constant expression
// g++: rejected: non-constant condition for static assertion
// kijun: ill-formed ([expr.const.core]/2: the placement argument, past the end of s.a, points to no object transparently replaceable by the new one)
#include <new>
struct S { int a[2]; int b; };
constexpr int f() { S s{{1, 2}, 3}; new (s.a + 2) int(4); return s.b; }
static_assert(f() == 4);
int main() {}
