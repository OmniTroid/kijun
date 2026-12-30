// Probe of docs/UNCLEAR.md (S66). Run: clang++ -std=c++2c -pedantic-errors expr-delete-2-array-placement-new.1.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/expr-delete-2-array-placement-new.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; output c1c2c3c4d4d3, exit 5
// g++: accepted; output c1c2c3c4d4d3, exit 5
// kijun: output c1c2c3c4d4d3, exit 5 (delete[] q of the array new-expression's pointer, which designates the new array)
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('c'); putchar('0' + v); } ~S() { putchar('d'); putchar('0' + v); } };
int main() { S* q = new S[2]{S(1), S(2)}; S* p = new (q) S[2]{S(3), S(4)}; int r = q[1].v; delete[] q; return r + (p == q); }
