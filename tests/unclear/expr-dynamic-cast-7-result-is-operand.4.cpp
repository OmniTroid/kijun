// Probe of docs/UNCLEAR.md (S75). Run: clang++ -std=c++2c -pedantic-errors expr-dynamic-cast-7-result-is-operand.4.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/expr-dynamic-cast-7-result-is-operand.4.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 (nothing observes it)
// g++: accepted; exit 0
// kijun: undefined ([expr.dynamic.cast]/7)
struct B { virtual ~B() {} };
int main() {
  B bs[1];
  B* dp = dynamic_cast<B*>(bs + 1);   // [ub:expr.dynamic.cast.pointer.lifetime]'s example: undefined
  return dp ? 0 : 1;
}
