// Probe of docs/UNCLEAR.md (S73). Run: clang++ -std=c++2c -pedantic-errors conv-array-1-implicit.2.cpp -o a.out && ./a.out; echo $? (and the same with g++; also -O2, -fsanitize=address,undefined through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31:
// clang++: accepted, exit 0 (-O0, -O2, no sanitizer report); g++: the same
// kijun: undefined ([conv.array]/1, [intro.object]/10, /13; tests/run/ub-implicit-object-decay-after-arithmetic.cpp): q + 3 needs
// an array of at least four ints at the start, an int[2] there would have the address of its first element
#include <new>
using A = int[2];
int main() { void* p = operator new(4 * sizeof(int)); int* q = static_cast<int*>(p); q[3] = 1; A* pa = static_cast<A*>(p); int* e = *pa; int r = e == nullptr; operator delete(p); return r; }
