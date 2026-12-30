// Probe of docs/UNCLEAR.md (S69). Run: clang++ -std=c++2c -pedantic-errors expr-delete-2-placement-new.6.cpp -o a.out && ./a.out; echo $? (and the same with g++)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 3; -fsanitize=address reports nothing
// g++: the same
// kijun: exit 3 (reading (a), the sizes equal)
#include <new>
struct L2 { int a; int b; };
int main() { long* p = new long(1); L2* q = new (p) L2{1, 2}; int r = q->a + q->b; delete q; return r; }
