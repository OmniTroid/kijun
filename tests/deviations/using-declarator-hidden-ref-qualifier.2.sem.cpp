// expect: exit 0
// [namespace.udecl]/11, [basic.scope.scope]/3, /4: B::k() const, considered as a member of D, corresponds to
// D::k() const & (exactly one without a ref-qualifier, const D& and const D& after removing references), so
// using B::k does not name it and c.k() calls D::k() const &
struct B { int k() const { return 4; } };
struct D : B {
  using B::k;
  int k() const & { return 14; }
};
int main() {
  D d;
  const D& c = d;
  return d.k() == 14 && c.k() == 14 ? 0 : 1;
}
