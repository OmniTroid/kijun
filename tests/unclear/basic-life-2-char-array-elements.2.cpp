// Probe of docs/UNCLEAR.md (S80). Run: clang++ -std=c++2c -pedantic-errors basic-life-2-char-array-elements.2.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/basic-life-2-char-array-elements.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: rejected: "static assertion expression is not an integral constant expression"
// g++: rejected: "non-constant condition for static assertion"
// kijun: ill-formed ([expr.const.core]/2's placement new-expression bullet)
#include <new>
struct W { unsigned char c[4]; };
constexpr int f() { W w{}; new (&w.c) int(3); return w.c[0]; }
static_assert(f() == 3);
int main() { }
