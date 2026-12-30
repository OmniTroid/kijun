// Probe of docs/UNCLEAR.md (S69). Run: clang++ -std=c++2c -pedantic-errors intro-object-2-past-end-argument.1.cpp -o a.out && ./a.out; echo $? (and the same with g++)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 8
// g++: accepted, exit 8
// kijun: exit 8 (the new int is s.b's corresponding direct subobject)
#include <new>
struct S { int a[2]; int b; };
int main() { S s{{1, 2}, 3}; int* p = new (s.a + 2) int(4); return *p + s.b; }
