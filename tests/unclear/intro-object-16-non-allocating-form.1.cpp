// Probe of docs/UNCLEAR.md (S67). Run: clang++ -std=c++2c -pedantic-errors intro-object-16-non-allocating-form.1.cpp && ./a.out; echo $? (and the same with g++; also -O2);
// kijun: build/kijun run tests/unclear/intro-object-16-non-allocating-form.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 (-O0 and -O2)
// g++: accepted; exit 0 (-O0 and -O2)
// kijun: not in the reference yet (S67 to S69: an explicit call of the non-allocating form stopped; S70: the float write stops, a float
// created over the int taking its value from its object representation)
#include <new>
int main() { int x = 1; float* f = static_cast<float*>(operator new(sizeof(float), &x)); *f = 2.0f; return *f == 2.0f ? 0 : 1; }
