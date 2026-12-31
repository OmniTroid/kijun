// Probe of docs/UNCLEAR.md (S75). Run: clang++ -std=c++2c -pedantic-errors basic-life-8-typeid-unevaluated.2.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/basic-life-8-typeid-unevaluated.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0
// g++: accepted; exit 0
// kijun: exit 0
#include <new>
#include <typeinfo>
struct B { int v; };
constexpr bool f() { B b{1}; b.~B(); bool r = typeid(b) == typeid(B); new (&b) B{2}; return r; }
static_assert(f());
int main() { return 0; }
