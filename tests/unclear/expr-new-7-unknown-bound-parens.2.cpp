// Probe of docs/UNCLEAR.md (S64). Run: clang++ -std=c++2c -pedantic-errors expr-new-7-unknown-bound-parens.2.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/expr-new-7-unknown-bound-parens.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: rejected, error: cannot determine allocated array size from initializer
// g++: accepted, output x (no constructor or destructor runs: an array of no elements), exit 0
// kijun (S65): output x, exit 0, an array of no elements (reading (a))
extern "C" int putchar(int);
struct S { S() { putchar('c'); } ~S() { putchar('d'); } };
int main() { S* p = new S[](); delete[] p; putchar('x'); return 0; }
