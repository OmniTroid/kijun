// expect: exit 0
// [expr.unary.op]/3: &D::m, where D names B::m by a using-declarator, has type int B::*, B being the
// class of which m is a member; it converts to int D::* ([conv.mem]/2)
struct B { int m = 1; int n = 2; };
struct D : B {
  using B::n;
  int k = 3;
};
int main() {
  int B::* p = &D::n;
  int D::* q = &D::n;
  D d;
  if (d.*p != 2) return 1;
  d.*q = 5;
  return d.n == 5 && p == &B::n ? 0 : 2;
}
