// expect: exit 0
// [expr.ref]/9, [class.access.base]/6: `d.B::f()` names f in B, whose A is unambiguous, and D
// converts to B; `this` is the A of the B subobject; a static member function is found through
// either subobject ([class.member.lookup]/8)
struct A { int v; int f() { return v; } static int s() { return 7; } };
struct B : A { };
struct C : A { };
struct D : B, C { int g() { return B::f() * 10 + C::f(); } };
int main() {
  D d;
  d.B::v = 1;
  d.C::v = 2;
  if (d.B::f() != 1 || d.C::f() != 2) return 1;
  if (d.g() != 12) return 2;
  return d.s() - 7;
}
