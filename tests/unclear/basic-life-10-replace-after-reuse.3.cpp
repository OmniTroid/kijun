// Probe of docs/UNCLEAR.md (S69). Run: clang++ -std=c++2c -pedantic-errors -fsyntax-only basic-life-10-replace-after-reuse.3.cpp (and the same with g++)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: rejected: static assertion expression is not an integral constant expression
// g++: rejected: non-constant condition for static assertion
// kijun: ill-formed (the float's placement new-expression, [expr.const.core]/2)
#include <new>
constexpr int f() { int i = 0; new (&i) float(1.5f); new (&i) int(2); return i; }
static_assert(f() == 2);
int main() {}
