// expect: exit 0
// [class.bit]/1, [basic.types.general]/2, [intro.object]/13, [obj.lifetime]/5 (S82; MODEL.md 9.1's S82 [I]): the extra bits of a
// bit-field wider than its type are padding bits: no store to it has written them, so they keep the padding state of the storage,
// zero for static storage duration ([basic.start.static]/2) and after a zero-initialization ([dcl.init.general]/5: "its padding
// bits are initialized to zero bits"); a P created over the S reads them in its b (byte 4, with z's three bytes, little-endian)
#include <new>
struct S { int x : 40; char z[3]; };
struct P { int a; int b; };
S s;
int main() {
  static_assert(sizeof(S) == 8 && sizeof(P) == 8);
  s.z[0] = 1; s.z[1] = 2; s.z[2] = 3;
  P* p = static_cast<P*>(operator new(sizeof(P), &s));
  int r = p->b != 0x03020100 ? 1 : 0;
  new (&s) S;   // an S again, whose destruction at termination [basic.life]/11 allows
  S t = S();
  t.z[0] = 4; t.z[1] = 5; t.z[2] = 6;
  P* q = static_cast<P*>(operator new(sizeof(P), &t));
  r += q->b != 0x06050400 ? 2 : 0;
  new (&t) S;   // an S again before block exit ([basic.life]/11)
  return r;
}
