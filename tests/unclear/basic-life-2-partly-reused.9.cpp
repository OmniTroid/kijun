// Probe of docs/UNCLEAR.md (S74). Run: clang++ -std=c++2c -pedantic-errors basic-life-2-partly-reused.9.cpp -o a.out && ./a.out; echo $? (and the same with g++; also -O2, and -fsanitize=address,undefined through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31:
// clang++: accepted, exit 2, the old value of d.w (-O0, -O2; the sanitizers report nothing)
// g++: accepted, exit 2 (the same)
// kijun: not in the reference yet (partlyStop: d.w, outside the B created in d's base class subobject's storage, S74)
#include <new>
struct B { int v; };
struct D : B { int w; };
int main() { D d{}; d.w = 2; new (static_cast<B*>(&d)) B{3}; int r = d.w; new (&d) D{}; return r; }
