// Probe of docs/UNCLEAR.md (S61). Run: clang++ -std=c++2c -pedantic-errors stmt-dcl-2-pseudo-destructor-block-exit.2.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/stmt-dcl-2-pseudo-destructor-block-exit.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: rejected, error: static assertion expression is not an integral constant expression
// g++: rejected, error: non-constant condition for static assertion
// kijun: exit 0
// The same in a constant expression.
using I = int;
constexpr int f() { int i = 1; i.~I(); return 0; }
static_assert(f() == 0);
int main() { return f(); }
