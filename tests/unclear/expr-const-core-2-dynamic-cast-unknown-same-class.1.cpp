// Probe of docs/UNCLEAR.md (S75). Run: clang++ -std=c++2c -pedantic-errors expr-const-core-2-dynamic-cast-unknown-same-class.1.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/expr-const-core-2-dynamic-cast-unknown-same-class.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0
// g++: accepted; exit 0
// kijun: exit 0 (the bullet read for the run-time check only)
struct S { constexpr int f() { return 1; } int v; };
void g(S& s) { static_assert(dynamic_cast<S&>(s).f() == 1); }   // s's dynamic type is constexpr-unknown ([expr.const.core]/9)
int main() { return 0; }
