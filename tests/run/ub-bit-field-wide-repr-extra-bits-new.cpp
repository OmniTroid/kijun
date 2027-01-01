// expect: undefined
// [class.bit]/1, [basic.indet]/1, /2, [obj.lifetime]/5 (S82; MODEL.md 9.1's S82 [I]): the extra bits of a bit-field wider than its
// type of an S a new-expression default-initialized keep the indeterminate values of its storage; a P created over it has them in
// its b, whose value is indeterminate, and the read of an int with an indeterminate value is undefined
#include <new>
struct S { int x : 40; char z[3]; };
struct P { int a; int b; };
int main() {
  S* s = new S;
  s->z[0] = 1; s->z[1] = 2; s->z[2] = 3;
  P* p = static_cast<P*>(operator new(sizeof(P), s));
  return p->b == 0x03020100 ? 0 : 1;
}
