// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [class.bit]/1, [basic.indet]/1, [obj.lifetime]/5 (S82; MODEL.md 9.1's S82 [I]): the extra bits of a bit-field wider than its type
// of an automatic S no store wrote keep the erroneous values its storage had when it was obtained; a P created over the S has them
// in the value representation of its b, whose value is erroneous, and its read erroneous behavior
#include <new>
struct S { int x : 40; char z[3]; };
struct P { int a; int b; };
int main() {
  S s;
  s.z[0] = 1; s.z[1] = 2; s.z[2] = 3;
  P* p = static_cast<P*>(operator new(sizeof(P), &s));
  return p->b == 0x03020100 ? 0 : 1;
}
