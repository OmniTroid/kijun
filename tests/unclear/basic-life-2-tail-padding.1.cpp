// Probe of docs/UNCLEAR.md (S74). Run: clang++ -std=c++2c -pedantic-errors basic-life-2-tail-padding.1.cpp -o a.out && ./a.out; echo $? (and the same with g++; also -O2, and -fsanitize=address,undefined through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31:
// clang++: accepted, exit 1, the old value of d.a (-O0, -O2; the sanitizers report nothing)
// g++: accepted, exit 1 (the same)
// kijun: not in the reference yet (partlyStop: d.B occupies its non-virtual size, 6 bytes, so the unsigned short in d.c, in B's tail padding, does not overlap it)
#include <new>
struct B { int a; short b; B() : a(1), b(2) {} };
struct D : B { short c; D() : c(3) {} };
int main() { static_assert(sizeof(D) == sizeof(B)); D d; new (&d.c) unsigned short(9); int r = d.a; new (&d) D; return r; }
