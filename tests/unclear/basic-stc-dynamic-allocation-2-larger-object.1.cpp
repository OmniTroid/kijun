// Probe of docs/UNCLEAR.md (S67). Run: clang++ -std=c++2c -pedantic-errors basic-stc-dynamic-allocation-2-larger-object.1.cpp && ./a.out; echo $? (and the same with g++; with -fsanitize=address through asan-run: heap-buffer-overflow);
// kijun: build/kijun run tests/unclear/basic-stc-dynamic-allocation-2-larger-object.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 1 (-O0 and -O2); AddressSanitizer: heap-buffer-overflow at the store
// g++: accepted; exit 1 (-O0 and -O2); AddressSanitizer: heap-buffer-overflow at the store
// kijun: not in the reference yet (a placement new-expression of an object larger than the storage stops)
#include <new>
int main() { void* p = operator new(2); long* q = new (p) long(1); long r = *q; operator delete(p); return static_cast<int>(r); }
