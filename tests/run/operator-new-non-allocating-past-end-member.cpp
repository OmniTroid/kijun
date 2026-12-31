// expect: exit 0
// [intro.object]/13, /14, /16, [new.delete.placement]/2 (S77; before, not in the reference yet): the pointer argument is past the
// end of `p.a` ([basic.compound]/3: it represents the address of `p.b` and points to no object), so the empty set gives the write
// no defined behavior; the int implicitly created in the region exactly overlays the storage of `p.b`, of its type, whose
// containing object is within its lifetime: it is `p.b`'s corresponding direct subobject ([intro.object]/2, MODEL.md 9.1's S77 [I],
// docs/UNCLEAR.md), so `p.b` designates it
#include <new>
struct P { int a; int b; };
int main() {
  P p{1, 2};
  int* q = static_cast<int*>(operator new(sizeof(int), &p.a + 1));
  *q = 5;
  return p.b - 5;
}
