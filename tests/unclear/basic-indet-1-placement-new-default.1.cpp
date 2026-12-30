// Probe of docs/UNCLEAR.md (S62). Run: clang++ -std=c++2c -pedantic-errors basic-indet-1-placement-new-default.1.cpp && ./a.out; echo $? (also with -O2, and the same with g++);
// kijun: build/kijun run tests/unclear/basic-indet-1-placement-new-default.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 1 at -O0 and -O2 (the old value)
// g++: accepted; exit 1 at -O0, exit 0 at -O2 (the value treated as indeterminate)
// kijun: undefined ([basic.indet]/2: read of an indeterminate value)
// [basic.indet]/1, [expr.new]/10, /24: the int created by `new (&i) int` has dynamic storage duration and no initialization;
// its storage held the int 1, which nothing replaced.
#include <new>
int main() { int i = 1; new (&i) int; return i; }
