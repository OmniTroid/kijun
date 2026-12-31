// Probe of docs/UNCLEAR.md (S75). Run: clang++ -std=c++2c -pedantic-errors basic-life-7-delete-after-reuse.1.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/basic-life-7-delete-after-reuse.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0; -fsanitize=address,undefined: no report
// g++: accepted; exit 0; -fsanitize=address,undefined: no report
// kijun: exit 0 (the array of unsigned char provides storage and stays within its lifetime; delete[] is defined)
#include <new>
int main() { unsigned char* b = new unsigned char[sizeof(int)]; int* p = new (b) int(3); int r = *p; delete[] b; return r - 3; }
