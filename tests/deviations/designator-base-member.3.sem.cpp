// expect: exit 0
// [dcl.init.aggr]/4, /5: the lookup set of x in D has the declaration set {B::x}, a non-static data member,
// and the subobject set {D}, found through the using-declarator ([class.member.lookup]/3), D an aggregate
// base of itself: the designator .x designates B::x, whose associated element, the B base class subobject,
// is initialized from {.x = 1}
struct B { int x; };
struct D : B {
  using B::x;
  int y;
};
int main() {
  D d = { .x = 1 };
  return d.x == 1 && d.y == 0 ? 0 : 1;
}
