// Probe of docs/UNCLEAR.md (S75). Run: clang++ -std=c++2c -pedantic-errors basic-life-8-typeid-unevaluated.1.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/basic-life-8-typeid-unevaluated.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0
// g++: accepted; exit 0
// kijun: exit 0 (the operand is unevaluated: reading (a))
#include <new>
#include <typeinfo>
struct B { int v; };
int main() {
  B d{1};
  d.~B();
  const std::type_info& t = typeid(d);   // [expr.typeid]/5: an unevaluated operand
  new (&d) B{2};
  return t == typeid(B) ? 0 : 1;
}
