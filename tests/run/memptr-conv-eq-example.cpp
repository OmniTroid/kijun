// expect: exit 2
// [expr.eq]/5, the second example with data members: `pdl` and `pdr` refer to the members of the two
// different B subobjects of a D, `pb` and `pl` to the same member of the same subobject of a
// hypothetical L once converted to their composite pointer type `int L::*` ([expr.type]/3)
struct B { int f; };
struct L : B { };
struct R : B { };
struct D : L, R { };
int main() {
  int B::* pb = &B::f;
  int L::* pl = pb;
  int R::* pr = pb;
  int D::* pdl = pl;
  int D::* pdr = pr;
  bool x = (pdl == pdr);   // false
  bool y = (pb == pl);     // true
  return x + y * 2;
}
