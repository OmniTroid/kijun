// Probe of docs/UNCLEAR.md (S65). Run: clang++ -std=c++2c -pedantic-errors expr-new-30-aligned-placement-dealloc.3.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/expr-new-30-aligned-placement-dealloc.3.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, no diagnostic, exit 5
// g++: accepted, no diagnostic, exit 5
// kijun (S65): exit 5 (reading (b): well-formed, the storage leaked); reading (a) would make every such new-expression
// ill-formed, its matching deallocation function operator delete(void*, std::align_val_t) a usual one
#include <new>
int main() { int* p = new (std::align_val_t(16)) int(5); return *p; }
