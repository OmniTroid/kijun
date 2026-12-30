// Probe of docs/UNCLEAR.md (S64). Run: clang++ -std=c++2c -pedantic-errors expr-new-7-unknown-bound-parens.1.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/expr-new-7-unknown-bound-parens.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: rejected, error: cannot determine allocated array size from initializer
// g++: accepted, exit 0
// kijun: not in the reference yet (the bound of an array of unknown bound initialized by '()')
int main() { int* p = new int[](); delete[] p; return 0; }
