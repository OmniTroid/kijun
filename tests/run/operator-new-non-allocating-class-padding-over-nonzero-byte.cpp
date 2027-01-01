// expect: exit 12
// [obj.lifetime]/5, [intro.object]/13 (S84; MODEL.md 9.1's S84 [D] on Repr.Pad.byte, docs/UNCLEAR.md's [obj.lifetime]/5 entry; was
// later-): the padding byte 1 of an S created over an array of unsigned char whose byte 1 is 5 holds 5 by reading (a); Clang and GCC
// read 5 too
#include <new>
struct S { char a; int b; };
int main() {
  alignas(S) unsigned char buf[8] = {1, 5, 0, 0, 2, 0, 0, 0};
  S* q = static_cast<S*>(operator new(sizeof(S), &buf));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  return *p + 7;
}
