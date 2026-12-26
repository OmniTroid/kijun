// expect: exit 0
// [namespace.udecl]/12, [over.match.funcs.general]/4, [over.ics.rank]/3.2.6: with using B::f in D, the
// implicit object parameter of B::f() is D&, so for an object of class E derived from D, B::f() and
// D::f() const both convert E to D, and the binding without const is better; were it B&, D::f() const
// would win by /4.4
struct B { int f() { return 1; } };
struct D : B {
  using B::f;
  int f() const { return 2; }
};
struct E : D { };
int main() {
  E e;
  const E& c = e;
  if (e.f() != 1) return 1;
  if (c.f() != 2) return 2;
  return 0;
}
