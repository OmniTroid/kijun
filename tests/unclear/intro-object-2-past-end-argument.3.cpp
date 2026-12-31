// Probe of docs/UNCLEAR.md (S77). Run: clang++ -std=c++2c -pedantic-errors intro-object-2-past-end-argument.3.cpp -o a.out && ./a.out; echo $?
// (and the same with g++, at -O0 and -O2, and with -fsanitize=address,undefined through asan-run)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-31: clang++ and g++ accepted, exit 5 at -O0 and -O2, no
// sanitizer report. kijun: exit 5 (the int created is p.b's corresponding direct subobject, MODEL.md 9.1's S77 [I]).
// The non-allocating form at a pointer past the end of a member: is the int implicitly created there `p.b`?
#include <new>
struct P { int a; int b; };
int main() {
  P p{1, 2};
  int* q = static_cast<int*>(operator new(sizeof(int), &p.a + 1));
  *q = 5;
  return p.b;
}
