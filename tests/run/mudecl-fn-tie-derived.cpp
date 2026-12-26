// expect: exit 0
// [over.match.funcs.general]/4, [over.ics.rank]: with using B::f the implicit object parameter of
// B::f(long) is a reference to D, so d.f(1L) and d.f(1.0) choose between B::f(long) and D::f(double) by
// the argument alone; for g the implicit object parameters, D& for B::g and const D& for D::g, decide
struct B { int f(long) { return 1; } int g(int) { return 3; } };
struct D : B {
  using B::f;
  using B::g;
  int f(double) { return 2; }
  int g(int) const { return 4; }
};
int main() {
  D d;
  if (d.f(1L) != 1) return 1;
  if (d.f(1.0) != 2) return 2;
  if (d.g(0) != 3) return 3;   // B::g, non-const object: identity beats the const conversion
  const D& c = d;
  return c.g(0) == 4 ? 0 : 4;
}
