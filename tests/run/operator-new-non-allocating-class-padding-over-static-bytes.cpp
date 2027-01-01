// expect: exit 7
// [obj.lifetime]/5, [basic.start.static]/2 (S84): an S created over a static array of unsigned char (zero-initialized) whose bytes 0
// and 4 were written later: its padding byte 1 is the array's element 1, zero
#include <new>
struct S { char a; int b; };
alignas(S) unsigned char buf[8];
int main() {
  buf[0] = 1; buf[4] = 2;
  S* q = static_cast<S*>(operator new(sizeof(S), &buf));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  return *p + 7;
}
