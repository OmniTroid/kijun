// Probe of docs/UNCLEAR.md (S62). Run: clang++ -std=c++2c -pedantic-errors basic-indet-1-placement-new-default.2.cpp && ./a.out; echo $? (also with -O2, and the same with g++);
// kijun: build/kijun run tests/unclear/basic-indet-1-placement-new-default.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: rejected: 4:15: error: static assertion expression is not an integral constant expression; 3:53: note: read of uninitialized object is not allowed in a constant expression
// g++: rejected: 4:19: error: non-constant condition for static assertion; 3:53: error: accessing 'i' outside its lifetime
// kijun: ill-formed (the read is undefined, [expr.const.core]/2)
// The same in a constant expression.
#include <new>
constexpr int f() { int i = 1; new (&i) int; return i; }
static_assert(f() == 1);
int main() { return f(); }
