// Probe of docs/UNCLEAR.md (S67). Run: clang++ -std=c++2c -pedantic-errors intro-object-14-zero-objects.1.cpp && ./a.out; echo $? (and the same with g++; also -O2);
// kijun: build/kijun run tests/unclear/intro-object-14-zero-objects.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 3 (-O0 and -O2)
// g++: accepted; exit 3 (-O0 and -O2)
// kijun: exit 3 (two distinct non-null pointer values, each the start of storage holding no object)
int main() { void* p = operator new(0); void* q = operator new(0); bool b = p != q && p && q; operator delete(p); operator delete(q); return b ? 3 : 4; }
