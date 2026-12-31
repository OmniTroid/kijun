// Probe of docs/UNCLEAR.md (S73). Run: clang++ -std=c++2c -pedantic-errors basic-life-2-partly-reused.8.cpp -o a.out && ./a.out; echo $? (and the same with g++; also -O2, -fsanitize=address,undefined through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31:
// clang++: accepted, exit 2 (the old value; -O0, -O2, no sanitizer report); g++: the same
// kijun: not in the reference yet (partlyStop: the third element of the array S71 made, whose lifetime ended because the float
// reused part of its storage, is a subobject whose storage was not reused; tests/run/later-implicit-object-placement-class-element-not-reused.cpp)
#include <new>
struct X { int a; int b; };
int main() { void* p = operator new(4 * sizeof(X)); X* x = new (p) X{1, 2}; X* z = x + 2; z->a = 2; new (x + 1) float(1.5f); int r = z->a; operator delete(p); return r; }
