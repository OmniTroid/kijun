// expect: exit 7
// [obj.lifetime]/5 (S84; familyPadAt): an S created over an R an earlier non-allocating call created over an automatic array, whose y is
// 0: S's padding byte 1 is R's y (a value bit of the old object), then a byte of S's own padding, which an unsigned char created over
// it reads from S's region allocation (before S84 its padding was not known)
#include <new>
struct S { char a; int b; };
struct R { char x; char y; short z; int w; };
int main() {
  alignas(S) unsigned char buf[8] = {1, 0, 0, 0, 2, 0, 0, 0};
  R* r = static_cast<R*>(operator new(sizeof(R), &buf));
  S* q = static_cast<S*>(operator new(sizeof(S), r));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  return *p + 7;
}
