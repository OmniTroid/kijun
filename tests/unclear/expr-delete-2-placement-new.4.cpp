// Probe of docs/UNCLEAR.md (S67). Run: clang++ -std=c++2c -pedantic-errors expr-delete-2-placement-new.4.cpp && ./a.out; echo $? (and the same with g++; with -fsanitize=address through asan-run: clean);
// kijun: build/kijun run tests/unclear/expr-delete-2-placement-new.4.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; output cd, exit 0; AddressSanitizer reports nothing
// g++: accepted; output cd, exit 0; AddressSanitizer reports nothing
// kijun: output cd, exit 0 (reading (a): operator delete(void*, std::size_t) with p and sizeof(S), the preconditions holding)
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('c'); } ~S() { putchar('d'); } };
int main() { void* p = operator new(sizeof(S)); S* q = new (p) S(1); delete q; return 0; }
