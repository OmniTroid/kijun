// Probe of docs/UNCLEAR.md (S67). Run: clang++ -std=c++2c -pedantic-errors intro-object-14-pointer-before-placement.1.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address);
// kijun: build/kijun run tests/unclear/intro-object-14-pointer-before-placement.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 4 (-O0 and -O2); AddressSanitizer reports nothing
// g++: accepted; exit 4 (-O0 and -O2); AddressSanitizer reports nothing
// kijun: exit 4 (S68; S67 stopped): the pointer to the storage's start designates the new S, which transparently replaces the implicit one
#include <new>
struct S { int v; };
int main() { void* p = operator new(sizeof(S)); S* r = static_cast<S*>(p); new (p) S{4}; int x = r->v; operator delete(p); return x; }
