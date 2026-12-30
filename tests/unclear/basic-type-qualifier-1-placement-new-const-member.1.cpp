// Probe of docs/UNCLEAR.md (S62). Run: clang++ -std=c++2c -pedantic-errors basic-type-qualifier-1-placement-new-const-member.1.cpp && ./a.out; echo $? (also with -O2, and the same with g++);
// kijun: build/kijun run tests/unclear/basic-type-qualifier-1-placement-new-const-member.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 6 at -O0 and -O2
// g++: accepted; exit 6 at -O0 and -O2
// kijun: undefined ([dcl.type.cv]/4: modification of a const object)
// [basic.type.qualifier]/1, [intro.object]/2, [dcl.type.cv]/4: an int created in the storage of the const member s.c, then
// modified through the pointer the new-expression gives.
#include <new>
struct S { const int c; int k; };
int main() { S s{1, 2}; int* p = new (const_cast<int*>(&s.c)) int(5); *p = 6; return s.c; }
