// Probe of docs/UNCLEAR.md (S63). Run: clang++ -std=c++2c -pedantic-errors expr-delete-2-placement-new.1.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/expr-delete-2-placement-new.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; output cdcd, exit 2
// g++: accepted; output cdcd, exit 2
// kijun: output cdcd, exit 2 (q points to the object created in the storage of dynamic storage duration)
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('c'); } ~S() { putchar('d'); } };
int main() { S* p = new S(1); p->~S(); S* q = new (p) S(2); int v = q->v; delete q; return v; }
