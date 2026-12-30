// Probe of docs/UNCLEAR.md (S71). Run: clang++ -std=c++2c -pedantic-errors expr-delete-2-placement-new.9.cpp -o a.out && ./a.out; echo $? (and the same with g++; also -fsanitize=address through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 0; with -fsanitize=address: new-delete-type-mismatch; g++: the same
// kijun: undefined, [new.delete.single]/11 (tests/run/ub-implicit-object-delete-size-after-placement.cpp)
// expect: undefined
// [new.delete.single]/11 (S71): the int a placement new-expression created at the start of storage requested for two ints, deleted
// through a pointer converted before: operator delete(void*, std::size_t) gets sizeof(int), not the size requested, under every
// choice of implicitly created objects
#include <new>
int main() { void* p = operator new(2 * sizeof(int)); int* q = static_cast<int*>(p); *q = 1; new (p) int(2); delete q; return 0; }
