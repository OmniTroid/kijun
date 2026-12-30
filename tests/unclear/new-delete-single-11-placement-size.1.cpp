// Probe of docs/UNCLEAR.md (S67). Run: clang++ -std=c++2c -pedantic-errors new-delete-single-11-placement-size.1.cpp && ./a.out; echo $? (and the same with g++; the program replaces the sized and unsized operator delete to print the size passed);
// kijun: build/kijun run tests/unclear/new-delete-single-11-placement-size.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; output 4, exit 0 (the sized operator delete called with sizeof(S), not 100)
// g++: accepted; output 4, exit 0
// kijun: not in the reference yet (<cstdlib> stops; a program's replacement of a deallocation function would stop too)
#include <new>
#include <cstdlib>
extern "C" int putchar(int);
void operator delete(void* p, std::size_t n) noexcept { putchar('0' + static_cast<int>(n)); std::free(p); }
void operator delete(void* p) noexcept { putchar('u'); std::free(p); }
struct S { int v; S(int x) : v(x) {} ~S() {} };
int main() { void* p = operator new(100); S* q = new (p) S(1); delete q; return 0; }
