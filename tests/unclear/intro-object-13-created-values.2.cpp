// Probe of docs/UNCLEAR.md (S76). Run: clang++ -std=c++2c -pedantic-errors intro-object-13-created-values.2.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/intro-object-13-created-values.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 (-O0 and -O2; the sanitizers report nothing): the int's value is the bytes' (0)
// g++: accepted; exit 0 (the same)
// kijun: stops at the read of *p (the int's value would come from the zero bytes)
#include <new>
int main() { unsigned char* b = new unsigned char[sizeof(int)](); int* p = static_cast<int*>(operator new(sizeof(int), b)); int r = *p; delete[] b; return r; }
