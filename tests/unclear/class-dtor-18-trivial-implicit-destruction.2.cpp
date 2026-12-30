// Probe of docs/UNCLEAR.md (S61). Run: clang++ -std=c++2c -pedantic-errors class-dtor-18-trivial-implicit-destruction.2.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/class-dtor-18-trivial-implicit-destruction.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: rejected, error: static assertion expression is not an integral constant expression
// g++: rejected, error: non-constant condition for static assertion
// kijun: ill-formed: line 5: the condition of the static_assert-declaration is not a constant expression: an operation it evaluates would have undefined or erroneous behavior ([expr.const.core]/2): an object w
// [class.dtor]/14, /18, [basic.life]/11, [expr.const.core]/2: the same in a constant expression, where an undefined operation
// makes it not a constant expression.
struct S { int v = 1; };
constexpr int f() { S s; s.~S(); return 0; }
static_assert(f() == 0);
int main() { return f(); }
