// Probe of docs/UNCLEAR.md (S80). Run: clang++ -std=c++2c -pedantic-errors basic-life-2-ended-storage-bytes.1.cpp && ./a.out; echo $? (and the same with g++; also -O2 and -fsanitize=address,undefined through asan-run);
// kijun: build/kijun run tests/unclear/basic-life-2-ended-storage-bytes.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0 at -O0 and -O2 (the int reads x's bytes, 1), the sanitizers reporting nothing
// g++: accepted; exit 0 at -O0, exit 255 at -O2 (the int reads 0: the storage of the object the pseudo-destructor call ended is dead), the sanitizers reporting nothing
// kijun: stops at the read (no rule gives the storage of an ended object values)
#include <new>
using I = int;
int main() { int x = 1; x.~I(); int* q = static_cast<int*>(operator new(sizeof(int), &x)); return *q - 1; }
