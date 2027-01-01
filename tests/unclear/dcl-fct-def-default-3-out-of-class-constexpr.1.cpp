// Probe of docs/UNCLEAR.md (S86). Run: clang++ -std=c++2c -pedantic-errors -fsyntax-only dcl-fct-def-default-3-out-of-class-constexpr.1.cpp (and the same with g++);
// kijun: build/kijun run tests/unclear/dcl-fct-def-default-3-out-of-class-constexpr.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2027-01-01 (diagnostics' line numbers count without these six header lines):
// clang++: rejected: 4:15: error: static assertion expression is not an integral constant expression (note: non-constexpr constructor 'S' cannot be used in a constant expression)
// g++: rejected: 4:19: error: non-constant condition for static assertion
// kijun: ill-formed: line 4: ... it invokes a non-constexpr function ([expr.const.core]/2) ([dcl.pre]/13)
struct S { int x = 3; S(); };
S::S() = default;
constexpr int f() { S s; return s.x; }
static_assert(f() == 3);
int main() { return 0; }
