// Probe of docs/UNCLEAR.md (S71). Run: clang++ -std=c++2c -pedantic-errors -fsyntax-only basic-life-2-partly-reused.7.cpp (and the same with g++)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: rejected: static assertion expression is not an integral constant expression (note: placement new would change type of storage from 'int' to 'float')
// g++: rejected: non-constant condition for static assertion (the same cast note)
// kijun: ill-formed (the float's placement new-expression, [expr.const.core]/2)
#include <new>
struct P { int a; int b; };
constexpr int f() { P p{1, 2}; int* pa = &p.a; new (&p.b) float(1); return *pa; }
static_assert(f() == 1);
int main() {}
