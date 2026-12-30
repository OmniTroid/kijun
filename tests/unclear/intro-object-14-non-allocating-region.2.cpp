// Probe of docs/UNCLEAR.md (S70). Run: clang++ -std=c++2c -pedantic-errors intro-object-14-non-allocating-region.2.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/intro-object-14-non-allocating-region.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 (-O0 and -O2; the sanitizers report nothing)
// g++: accepted; exit 0 (the same)
// kijun: not in the reference yet (a float created over x would take its value from x's object representation)
#include <new>
int main() { int x = 1065353216; float* f = static_cast<float*>(operator new(sizeof(float), &x)); return *f == 1.0f ? 0 : 1; }
