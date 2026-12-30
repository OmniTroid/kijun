// Probe of docs/UNCLEAR.md (S65). Run: clang++ -std=c++2c -pedantic-errors expr-new-8-floating-bound.4.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/expr-new-8-floating-bound.4.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 0 (a non-null pointer: -0.5 truncated to 0, an array of no elements)
// g++: rejected, error: expression in new-declarator must have integral or enumeration type
// kijun (S65): exit 1 (the null pointer value: -0.5 is invalid, and the nothrow form gives null, [expr.new]/8.2.1)
#include <new>
int main() { double d = -0.5; int* p = new (std::nothrow) int[d]; return p == nullptr; }
