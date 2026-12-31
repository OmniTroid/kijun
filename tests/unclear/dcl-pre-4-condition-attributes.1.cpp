// Probe of docs/UNCLEAR.md (S79). Run: clang++ -std=c++2c -pedantic-errors dcl-pre-4-condition-attributes.1.cpp -o a.out && ./a.out; echo $?
// (and g++, at -O0 and -O2). Observed with clang version 21.1.8 and g++ (GCC) 16.2.0, 2026-12-31: both accepted, print "0 0 0 0 0", exit 1:
// the leading alignment-specifier of each condition-declaration aligns the decision variable. kijun: the header is outside the subset;
// tests/run/alignas-condition.cpp has the same declarations.
#include <cstdio>
int main() {
  int n = 0;
  if (alignas(64) int i = 1) { std::printf("%lu ", (unsigned long)&i % 64); n += i; }
  while (alignas(64) char c = 0) {}
  for (int k = 0; alignas(64) int j = 2 - k; ++k) std::printf("%lu ", (unsigned long)&j % 64);
  if (int m alignas(64) = 1) std::printf("%lu ", (unsigned long)&m % 64);
  switch (alignas(32) int s = 1) { case 1: std::printf("%lu ", (unsigned long)&s % 32); }
  std::printf("\n");
  return n;
}
