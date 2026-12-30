// Probe of docs/UNCLEAR.md (S63). Run: clang++ -std=c++2c -pedantic-errors expr-delete-2-placement-new.3.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/expr-delete-2-placement-new.3.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; the binary aborts in free() ("free(): invalid pointer"), exit 134
// g++: accepted; the same, exit 134
// kijun: undefined ([expr.delete]/2: no non-array new-expression created an object with dynamic storage duration there)
#include <new>
int main() { int x; int* p = new (&x) int(3); delete p; return 0; }
