// Probe of docs/UNCLEAR.md (S66). Run: clang++ -std=c++2c -pedantic-errors expr-delete-2-array-placement-new.3.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/expr-delete-2-array-placement-new.3.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: rejected: error: static assertion expression is not an integral constant expression; note: placement new would change type of storage from 'int' to 'int[2]'
// g++: accepted; exit 4
// kijun: exit 4 (the array delete expression of p deallocates the storage the evaluation allocated)
#include <new>
constexpr int f() { int* q = new int[2]{1, 2}; int* p = new (q) int[2]{3, 4}; int v = p[1]; delete[] p; return v; }
static_assert(f() == 4);
int main() { return f(); }
