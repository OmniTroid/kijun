// Probe of docs/UNCLEAR.md (S73). Run: clang++ -std=c++2c -pedantic-errors intro-object-14-subobject.3.cpp -o a.out && ./a.out; echo $? (and the same with g++; also -O2, -fsanitize=address,undefined through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31:
// clang++: accepted, exit 0 (-O0, -O2, no sanitizer report); g++: the same
// kijun: exit 0 (tests/run/implicit-object-decay-revised.cpp): `q` points to the first element of the first element of an
// implicitly created int[2][2]
#include <new>
using A = int[2];
int main() { void* p = operator new(4 * sizeof(int)); int* q = static_cast<int*>(p); *q = 5; A* pa = static_cast<A*>(p); int* e = *pa; e[1] = 2; int r = e[0] + e[1] + *q; operator delete(p); return r - 12; }
