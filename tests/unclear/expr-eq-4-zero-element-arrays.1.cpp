// Probe of docs/UNCLEAR.md (S64). Run: clang++ -std=c++2c -pedantic-errors expr-eq-4-zero-element-arrays.1.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/expr-eq-4-zero-element-arrays.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 1
// g++: accepted, exit 1
// kijun: unspecified: comparison of a pointer past the end of a complete object with the address of another complete object [expr.eq]/4
int main() { int* p = new int[0]; int* q = new int[0]; bool b = p != q; delete[] p; delete[] q; return b ? 1 : 2; }
