// expect: exit 0
// [namespace.udecl]/11, [basic.scope.scope]/3, /4: whether a base member function, considered as a
// member of D, corresponds to one of D's depends on their object parameters: B::f() const and D::f()
// do not correspond (const D& and D&, both without a ref-qualifier), so both are candidates; B::h() &&
// and D::h() & do not (D&& and D&). B::g() & beside D::g() and B::k() const beside D::k() const &, which
// correspond (exactly one without a ref-qualifier, the same type after removing references) and so are
// hidden, are the probes of the catalogue entry using-declarator-hidden-ref-qualifier (GCC calls the calls
// ambiguous)
struct B {
  int f() const { return 1; }
  int h() && { return 3; }
};
struct D : B {
  using B::f;
  int f() { return 11; }
  using B::h;
  int h() & { return 13; }
};
int main() {
  D d;
  const D& c = d;
  if (d.f() != 11 || c.f() != 1) return 1;
  if (d.h() != 13 || D().h() != 3) return 3;
  return 0;
}
