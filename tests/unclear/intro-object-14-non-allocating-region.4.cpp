// Probe of docs/UNCLEAR.md (S76). Run: clang++ -std=c++2c -pedantic-errors intro-object-14-non-allocating-region.4.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/intro-object-14-non-allocating-region.4.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 7 (-O0 and -O2; the sanitizers report nothing): d.w, in B's tail padding (sizeof(D) == 8), keeps its value
// g++: accepted; exit 7 (the same)
// kijun: stops at the write through f: the region (sizeof(B), 8 bytes at d's base class subobject) covers d.w, which the maximal array of float (two) would end, one float not
#include <new>
struct B { B() {} int v; char c; };
struct D : B { char w; };
int main() { D d; d.w = 7; float* f = static_cast<float*>(operator new(sizeof(B), static_cast<B*>(&d))); *f = 1.0f; return sizeof(D) == 8 ? d.w : 100; }
