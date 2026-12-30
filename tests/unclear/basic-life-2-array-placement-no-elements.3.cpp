// Probe of docs/UNCLEAR.md (S66). Run: clang++ -std=c++2c -pedantic-errors basic-life-2-array-placement-no-elements.3.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/basic-life-2-array-placement-no-elements.3.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: rejected: error: static assertion expression is not an integral constant expression; note: destroying object 'buf[0].v' whose lifetime has already ended
// g++: accepted; exit 5
// kijun: ill-formed: [expr.const.core]/2's bullet (no object is transparently replaceable by an array of no elements)
#include <new>
struct S { int v; constexpr S() : v(0) {} constexpr S(int x) : v(x) {} constexpr ~S() {} };
constexpr int f() { S buf[2] = {S(1), S(2)}; S* p = new (buf) S[0]; return (p == buf) + 2 * buf[1].v; }
static_assert(f() == 5);
int main() { return f(); }
