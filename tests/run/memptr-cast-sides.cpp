// expect: exit 15
// [expr.static.cast]/11 with several base classes: `int D::*` to `int C::*` for the second base C of
// `D : B, C`, applied to the C subobject of a D; implicitly back to `int D::*` it is the original
// member; a member of D's B base class subobject cast to `int B::*` is that member of B
struct B { int b; };
struct C { int c; };
struct D : B, C { int d; };
int main() {
  int C::* p = static_cast<int C::*>(&D::d);
  int B::* q = static_cast<int B::*>(static_cast<int D::*>(&B::b));
  D x{};
  C& cx = x;
  cx.*p = 3;
  return (x.d == 3) + ((int D::*)p == &D::d) * 2 + (q == &B::b) * 4 + (&(cx.*p) == &x.d) * 8;
}
