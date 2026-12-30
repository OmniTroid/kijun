// Probe of docs/UNCLEAR.md (S66). Run: clang++ -std=c++2c -pedantic-errors basic-life-2-array-placement-no-elements.2.cpp && ./a.out; echo $? (and the same with g++);
// kijun: build/kijun run tests/unclear/basic-life-2-array-placement-no-elements.2.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; output cc=dd, exit 0
// g++: accepted; output cc=dd, exit 0
// kijun: output cc=dd, exit 0 (buf's elements keep their lifetimes and are destroyed at block exit)
#include <new>
extern "C" int putchar(int);
struct S { int v; S() : v(0) {} S(int x) : v(x) { putchar('c'); } ~S() { putchar('d'); } };
int n = 0;
int main() { { S buf[2] = {S(1), S(2)}; S* p = new (buf) S[n]; putchar(p == buf ? '=' : '!'); } return 0; }
