// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [obj.lifetime]/5, [basic.indet]/1, /2 (S84): an S created over an automatic array of unsigned char whose bytes 1 to 3 were never
// written: its padding keeps their erroneous values; initializing c from the unsigned char created over byte 1 is allowed, the
// comparison is erroneous behavior (Clang -O0 and -O2 exit 8, GCC 7: the stack's bytes)
#include <new>
struct S { char a; int b; };
int main() {
  alignas(S) unsigned char buf[8];
  buf[0] = 1; buf[4] = 2; buf[5] = 0; buf[6] = 0; buf[7] = 0;
  S* q = static_cast<S*>(operator new(sizeof(S), &buf));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  unsigned char c = *p;
  return c == 0 ? 7 : 8;
}
