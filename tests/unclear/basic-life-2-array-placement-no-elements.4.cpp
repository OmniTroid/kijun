// Probe of docs/UNCLEAR.md (S66). Run: clang++ -std=c++2c -pedantic-errors basic-life-2-array-placement-no-elements.4.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/basic-life-2-array-placement-no-elements.4.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 5
// g++: accepted; exit 5
// kijun: ill-formed: [expr.const.core]/2's bullet (catalogue constexpr-placement-new-array-no-elements)
#include <new>
constexpr int f() { int buf[2] = {1, 2}; int* p = new (buf) int[0]; return (p == buf) + 2 * buf[1]; }
static_assert(f() == 5);
int main() { return f(); }
