// Probe of docs/UNCLEAR.md (S86). Run: clang++ -std=c++2c -pedantic-errors -fsyntax-only dcl-fct-def-default-3-out-of-class-constexpr.3.cpp (and the same with g++);
// kijun: build/kijun run tests/unclear/dcl-fct-def-default-3-out-of-class-constexpr.3.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2027-01-01 (diagnostics' line numbers count without these six header lines):
// clang++: rejected: 3:13: error: constexpr variable cannot have non-literal type 'const S' (note: 'S' is not literal because its destructor is not constexpr)
// g++: rejected: 3:13: error: the type 'const S' of 'constexpr' variable 'g' is not literal
// kijun: ill-formed: line 3: the constexpr variable 'g' does not have a literal type ([dcl.constexpr]/6, [basic.types.general]/9)
struct S { int x = 8; ~S(); };
S::~S() = default;
constexpr S g;
int main() { return 0; }
