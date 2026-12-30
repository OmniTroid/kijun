// Probe of docs/UNCLEAR.md (S71). Run: clang++ -std=c++2c -pedantic-errors basic-life-2-partly-reused.5.cpp -o a.out && ./a.out; echo $? (and the same with g++; also -O2, and -fsanitize=address,undefined through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 1 (-O0, -O2; the sanitizers report nothing)
// g++: accepted, exit 1 (the same)
// kijun: not in the reference yet (the readings differ: partlyStop)
#include <new>
struct P { int a; int b; };
int main() { P p{1, 2}; int* pa = &p.a; new (&p.b) float(1); int r = *pa; new (&p) P{1, 2}; return r; }
