// Probe of docs/UNCLEAR.md (S73). Run: clang++ -std=c++2c -pedantic-errors intro-object-14-subobject.4.cpp -o a.out && ./a.out; echo $? (and the same with g++; also -O2, -fsanitize=address,undefined through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31:
// clang++: accepted, exit 0 (-O0, -O2, no sanitizer report); g++: the same
// kijun: exit 0 (tests/run/implicit-object-revision-array-member.cpp): `q` points to the first element of the array member of an
// implicitly created T
#include <new>
struct T { int a[2]; int c; };
int main() { void* p = operator new(sizeof(T)); int* q = static_cast<int*>(p); *q = 4; T* t = static_cast<T*>(p); t->c = 3; t->a[1] = 2; int r = t->a[0] + t->a[1] + t->c; operator delete(p); return r - 9; }
