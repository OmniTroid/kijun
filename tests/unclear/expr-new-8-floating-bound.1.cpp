// Probe of docs/UNCLEAR.md (S64). Run: clang++ -std=c++2c -pedantic-errors expr-new-8-floating-bound.1.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/expr-new-8-floating-bound.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 1 (no exception: -0.5 truncated to 0, an array of no elements)
// g++: rejected, error: expression in new-declarator must have integral or enumeration type
// kijun (S65): exit 2 (std::bad_array_new_length: -0.5 is less than zero before its conversion)
#include <new>
int main() { double d = -0.5; try { int* p = new int[d]; delete[] p; return 1; } catch (std::bad_alloc&) { return 2; } }
