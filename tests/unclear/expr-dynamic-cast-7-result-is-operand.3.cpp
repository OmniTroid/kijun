// Probe of docs/UNCLEAR.md (S75). Run: clang++ -std=c++2c -pedantic-errors expr-dynamic-cast-7-result-is-operand.3.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/expr-dynamic-cast-7-result-is-operand.3.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 (nothing observes it)
// g++: accepted; exit 0
// kijun: undefined ([expr.dynamic.cast]/7: no object of type S)
struct S { int v; };
int main() {
  int i = 0;
  S* p = static_cast<S*>(static_cast<void*>(&i));   // points to i ([expr.static.cast]/12)
  S* q = dynamic_cast<S*>(p);   // /3: the result is p; /7, if it applies: undefined (no object of type S)
  return q ? 0 : 1;
}
