// Probe of docs/UNCLEAR.md (S69). Run: clang++ -std=c++2c -pedantic-errors basic-life-10-replace-after-reuse.1.cpp -o a.out && ./a.out; echo $? (and the same with g++)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 2
// g++: accepted, exit 2
// kijun: exit 2 (reading (a): `i` designates the new int)
#include <new>
int main() { int i = 0; float* f = new (&i) float(1.5f); if (*f < 1) return 9; new (&i) int(2); return i; }
