// Probe of docs/UNCLEAR.md (S71). Run: clang++ -std=c++2c -pedantic-errors basic-life-2-partly-reused.4.cpp -o a.out && ./a.out; echo $? (and the same with g++; also -O2, and -fsanitize=address,undefined through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 1 (-O0, -O2; the sanitizers report nothing)
// g++: accepted, exit 1 (the same)
// kijun: not in the reference yet (a placement new-expression into storage of an object of a class with base classes, S69's stop); since S74 not in the reference yet at d.b (partlyStop: d.B does not overlap the float)
#include <new>
struct B { int b; };
struct D : B { int d; };
int main() { D d{}; d.b = 1; new (&d.d) float(1.5f); int r = d.b; new (&d) D{}; return r; }
