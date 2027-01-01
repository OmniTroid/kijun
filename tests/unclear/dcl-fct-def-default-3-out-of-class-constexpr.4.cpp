// Probe of docs/UNCLEAR.md (S86). Run: clang++ -std=c++2c -pedantic-errors -fsyntax-only dcl-fct-def-default-3-out-of-class-constexpr.4.cpp (and the same with g++);
// kijun: build/kijun run tests/unclear/dcl-fct-def-default-3-out-of-class-constexpr.4.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2027-01-01 (diagnostics' line numbers count without these six header lines):
// clang++: rejected: 3:28: error: constexpr variable 'b' must be initialized by a constant expression (note: non-constexpr constructor 'S' cannot be used in a constant expression)
// g++: rejected: 3:31: error: call to non-'constexpr' function 'S::S(const S&)'
// kijun: ill-formed: line 3: the constexpr variable 'b' is not constant-initializable: it invokes a non-constexpr function ([expr.const.core]/2) ([dcl.constexpr]/6)
struct S { int x; constexpr S() : x(4) {} S(const S&); };
S::S(const S&) = default;
constexpr S a; constexpr S b(a);
int main() { return b.x; }
