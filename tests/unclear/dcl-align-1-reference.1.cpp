// Probe of docs/UNCLEAR.md (S77). Run: clang++ -std=c++2c -pedantic-errors dcl-align-1-reference.1.cpp -o a.out && ./a.out; echo $? (and g++)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0, 2026-12-31: both accepted, print "32 16 3", exit 0. kijun: stops (the header and the
// reference both outside the subset).
#include <cstdio>
int g = 1;
alignas(16) int& r = g;
struct S { char c; alignas(16) int& m; };
int main() { int x = 2; S s{'a', x}; printf("%zu %zu %d\n", sizeof(S), alignof(S), r + s.m); }
