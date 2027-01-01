// Probe of docs/UNCLEAR.md's [obj.lifetime]/5 entry (S84): an S created over a T that an earlier non-allocating call created over an
// automatic array (the padding byte read from T's region allocation). Same commands. Observed 2027-01-01: clang 21.1.8 and GCC
// 16.2.0 exit 7 everywhere, no sanitizer report. kijun: exit 7.
#include <new>
struct S { char a; int b; };
struct T { char a; int b; };
int main() {
  alignas(S) unsigned char buf[8] = {1, 0, 0, 0, 2, 0, 0, 0};
  T* r = static_cast<T*>(operator new(sizeof(T), &buf));
  S* q = static_cast<S*>(operator new(sizeof(S), r));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  return *p + 7;
}
