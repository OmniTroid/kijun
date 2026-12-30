// Probe of docs/UNCLEAR.md (S64). Run: clang++ -std=c++2c -pedantic-errors expr-new-8-floating-bound.2.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/expr-new-8-floating-bound.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 2 (std::bad_alloc thrown)
// g++: rejected, error: expression in new-declarator must have integral or enumeration type
// kijun (S65): exit 2 (std::bad_array_new_length, a std::bad_alloc: the size bullet, reading (a))
#include <new>
int main() { double d = 1e30; try { int* p = new int[d]; delete[] p; return 1; } catch (std::bad_alloc&) { return 2; } }
