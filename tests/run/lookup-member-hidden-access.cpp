// expect: exit 63
// [class.member.lookup]/3, /5, [expr.ref]: the name after `.` or `->` is looked up in the class of
// the object expression, where D::m hides B::m; after a nested-name-specifier, in the class it
// nominates ([class.qual]/1). [expr.unary.op]/3: `&D::k` names B::k, a member of B, so it has type
// `int B::*`. [over.match.funcs.general]/1: the candidates of d.f(0) are the member functions of
// the lookup set, D::f only, which B::f(int) would match better.
struct B { int m = 1; int k = 3; static const int s = 4; int f() { return 1; } int f(int) { return 2; } };
struct D : B { int m = 2; int f(long) { return 3; } };
int main() {
  D d;
  int r = 0;
  if (d.m == 2 && d.B::m == 1) r += 1;
  int B::* pk = &D::k;
  if (d.*pk == 3) r += 2;
  if (d.f(0) == 3) r += 4;
  if (d.B::f(0) == 2 && d.B::f() == 1) r += 8;
  D* p = &d;
  if (p->m == 2 && p->B::m == 1 && p->k == 3) r += 16;
  if (D::s == 4 && d.s == 4 && d.B::s == 4) r += 32;
  return r;
}
