// Probe of docs/UNCLEAR.md (S83), the created class's own padding. Run: clang++ -std=c++2c -pedantic-errors -O0 (and -O2)
// obj-lifetime-5-created-padding.1.cpp -o a.out && ./a.out; echo $? (and g++). Observed 2027-01-01: clang 21.1.8 and GCC 16.2.0 exit 7 at -O0
// and -O2, no sanitizer report (the padding byte 1 of the created S is buf[1], 0). kijun: a stop (MODEL.md 9.4's S81 [D]).
#include <new>
struct S { char a; int b; };
int main() {
  alignas(S) unsigned char buf[8] = {1, 0, 0, 0, 2, 0, 0, 0};
  S* q = static_cast<S*>(operator new(sizeof(S), &buf));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  return *p + 7;
}
