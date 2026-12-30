// Probe of docs/UNCLEAR.md (S67). Run: clang++ -std=c++2c -pedantic-errors intro-object-14-zero-objects.2.cpp && ./a.out; echo $? (and the same with g++; also -O2);
// kijun: build/kijun run tests/unclear/intro-object-14-zero-objects.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 0
// g++: accepted; exit 0
// kijun: exit 0
int main() { void* p = operator new(4); void* q = p; bool b = p == q; operator delete(q); return b ? 0 : 1; }
