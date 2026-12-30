// Probe of docs/UNCLEAR.md (S70). Run: clang++ -std=c++2c -pedantic-errors new-delete-placement-2-null.1.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/new-delete-placement-2-null.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 (-O0 and -O2; the sanitizers report nothing)
// g++: accepted; exit 0 (the same)
// kijun: exit 0 (the result is the null pointer value; no region, no object)
#include <new>
int main() { void* p = operator new(sizeof(int), static_cast<void*>(nullptr)); return p == nullptr ? 0 : 1; }
