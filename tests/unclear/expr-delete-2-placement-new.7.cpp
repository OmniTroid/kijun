// Probe of docs/UNCLEAR.md (S69). Run: clang++ -std=c++2c -pedantic-errors expr-delete-2-placement-new.7.cpp -o a.out && ./a.out; echo $? (and the same with g++)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 2; -fsanitize=address reports new-delete-type-mismatch
// g++: the same
// kijun: undefined, [new.delete.single]/11 (4 bytes against 8)
#include <new>
int main() { long* p = new long(1); int* q = new (p) int(2); int r = *q; delete q; return r; }
