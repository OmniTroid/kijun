// Probe of docs/UNCLEAR.md (S67). Run: clang++ -std=c++2c -pedantic-errors expr-delete-2-placement-new.5.cpp && ./a.out; echo $? (and the same with g++; with -fsanitize=address: new-delete-type-mismatch);
// kijun: build/kijun run tests/unclear/expr-delete-2-placement-new.5.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; output cd, exit 0; AddressSanitizer: new-delete-type-mismatch (the size of the deallocated type, 4 bytes, against 100 allocated)
// g++: accepted; output cd, exit 0; AddressSanitizer: new-delete-type-mismatch
// kijun: output cd, then undefined by [new.delete.single]/11 (the size argument 4 is not the 100 operator new was passed)
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('c'); } ~S() { putchar('d'); } };
int main() { void* p = operator new(100); S* q = new (p) S(1); delete q; return 0; }
