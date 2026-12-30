// Probe of docs/UNCLEAR.md (S70). Run: clang++ -std=c++2c -pedantic-errors intro-object-14-non-allocating-region.3.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/intro-object-14-non-allocating-region.3.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 (-O0 and -O2; the sanitizers report nothing)
// g++: accepted; exit 0 (the same)
// kijun: exit 0 (an int created in the region within the array of unsigned char)
#include <new>
struct W { int pad; unsigned char c[4]; };
int main() { W w; int* p = static_cast<int*>(operator new(sizeof(int), w.c)); *p = 3; return *p == 3 ? 0 : 1; }
