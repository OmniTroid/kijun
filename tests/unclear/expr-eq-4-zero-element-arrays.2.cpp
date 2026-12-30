// Probe of docs/UNCLEAR.md (S64). Run: clang++ -std=c++2c -pedantic-errors expr-eq-4-zero-element-arrays.2.cpp (and g++);
// kijun: build/kijun run tests/unclear/expr-eq-4-zero-element-arrays.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: rejected, error: static assertion expression is not an integral constant expression (note: comparison against pointer '&{*new int[0]#1}[0]' that points past the end of a complete object has unspecified value)
// g++: rejected, error: non-constant condition for static assertion (it "refers to a result of 'operator new'")
// kijun: ill-formed (the result of an equality operator it evaluates is unspecified, [expr.const.core]/2, [expr.eq]/4)
constexpr bool f() { int* p = new int[0]; int* q = new int[0]; bool b = p != q; delete[] p; delete[] q; return b; }
static_assert(f());
int main() { return 0; }
