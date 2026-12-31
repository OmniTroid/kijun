// Probe of docs/UNCLEAR.md (S73). Run: clang++ -std=c++2c -pedantic-errors conv-array-1-implicit.1.cpp -o a.out && ./a.out; echo $? (and the same with g++; also -O2, -fsanitize=address,undefined through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31:
// clang++: accepted, exit 0 (-O0, -O2, no sanitizer report); g++: the same
// kijun: exit 0 (tests/run/implicit-object-decay.cpp): the choice for int[2], the maximal array of int[2]
#include <new>
using A = int[2];
int main() { A* pa = static_cast<A*>(operator new(2 * sizeof(int))); int* e = *pa; e[1] = 2; int r = e[1]; operator delete(pa); return r - 2; }
