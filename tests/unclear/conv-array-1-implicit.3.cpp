// Probe of docs/UNCLEAR.md (S74). Run: clang++ -std=c++2c -pedantic-errors conv-array-1-implicit.3.cpp -o a.out && ./a.out; echo $? (and the same with g++; also -O2, and -fsanitize=address,undefined through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31:
// clang++: accepted, exit 0 (-O0, -O2; the sanitizers report nothing)
// g++: accepted, exit 0 (the same)
// kijun: exit 0 (tests/run/operator-new-non-allocating-decay.cpp): the view's choice for int[2], the maximal array of int[2] in w.c
#include <new>
using A = int[2];
struct W { int pad; unsigned char c[8]; };
int main() { W w; A* pa = static_cast<A*>(operator new(sizeof(A), w.c)); int* e = *pa; e[0] = 1; e[1] = 2; return e[0] + e[1] - 3; }
