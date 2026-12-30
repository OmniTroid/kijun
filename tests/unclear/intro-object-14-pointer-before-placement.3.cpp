// Probe of docs/UNCLEAR.md (S67). Run: clang++ -std=c++2c -pedantic-errors intro-object-14-pointer-before-placement.3.cpp && ./a.out; echo $? (and the same with g++; also -O2);
// kijun: build/kijun run tests/unclear/intro-object-14-pointer-before-placement.3.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 4 (-O0 and -O2)
// g++: accepted; exit 4 (-O0 and -O2)
// kijun: exit 4 (the conversion after the placement new-expression gives a pointer to the new object)
#include <new>
struct S { int v; ~S() {} };
int main() { void* p = operator new(sizeof(S)); new (p) S{4}; S* r = static_cast<S*>(p); int x = r->v; r->~S(); operator delete(p); return x; }
