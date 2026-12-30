// Probe of docs/UNCLEAR.md (S70). Run: clang++ -std=c++2c -pedantic-errors intro-object-14-non-allocating-region.1.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/intro-object-14-non-allocating-region.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 (-O0 and -O2; the sanitizers report nothing)
// g++: accepted; exit 0 (the same)
// kijun: exit 0 (the empty set: the result is &x, the region x's storage)
#include <new>
int main() { int x = 1; int* p = static_cast<int*>(operator new(sizeof(int), &x)); *p = 5; return x == 5 && p == &x ? 0 : 1; }
