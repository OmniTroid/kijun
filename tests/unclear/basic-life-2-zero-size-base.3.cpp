// Probe of docs/UNCLEAR.md (S74). Run: clang++ -std=c++2c -pedantic-errors basic-life-2-zero-size-base.3.cpp -o a.out && ./a.out; echo $? (and the same with g++; also -O2, and -fsanitize=address,undefined through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31:
// clang++: accepted, exit 0 (-O0, -O2; the sanitizers report nothing)
// g++: accepted, exit 0 (the same)
// kijun: not in the reference yet (partlyStop: a float over d.v at the empty base class subobject's address does not reuse its storage)
#include <new>
struct E { int f() const { return 4; } };
struct D : E { int v; };
int main() { D d; d.v = 1; new (&d.v) float(1.5f); int r = static_cast<E&>(d).f(); new (&d) D; return r - 4; }
