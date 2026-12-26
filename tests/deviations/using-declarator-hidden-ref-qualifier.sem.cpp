// expect: exit 0
// [namespace.udecl]/11, [basic.scope.scope]/3, /4: B::g() &, considered as a member of D, corresponds to
// D::g() (exactly one without a ref-qualifier, D& and D& after removing references), so using B::g does
// not name it and d.g() calls D::g()
struct B { int g() & { return 2; } };
struct D : B {
  using B::g;
  int g() { return 12; }
};
int main() {
  D d;
  return d.g() == 12 ? 0 : 1;
}
