// Probe of docs/UNCLEAR.md (S75). Run: clang++ -std=c++2c -pedantic-errors expr-dynamic-cast-7-result-is-operand.1.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/expr-dynamic-cast-7-result-is-operand.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 (nothing observes it)
// g++: accepted; exit 0 (nothing observes it)
// kijun: undefined ([expr.dynamic.cast]/7, [basic.life]/7)
#include <new>
struct B { virtual ~B() {} };
int main() {
  B d;
  B* p = &d;
  p->~B();
  B* q = dynamic_cast<B*>(p);   // [expr.dynamic.cast]/3: the result is p; [basic.life]/7, /7 of the cast: undefined
  new (&d) B;
  return q ? 0 : 1;
}
