// Probe of docs/UNCLEAR.md (S75). Run: clang++ -std=c++2c -pedantic-errors expr-dynamic-cast-7-result-is-operand.2.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/expr-dynamic-cast-7-result-is-operand.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 (the static_assert-declaration holds: reading (b), or no check)
// g++: accepted; exit 0 (the same)
// kijun: ill-formed: the condition is not a constant expression (the dynamic_cast is undefined)
#include <new>
struct B { int v; };
constexpr bool f() { B b{1}; b.~B(); B* q = dynamic_cast<B*>(&b); new (&b) B{2}; return q == &b; }
static_assert(f());
int main() { return 0; }
