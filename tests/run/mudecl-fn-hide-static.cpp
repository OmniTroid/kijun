// expect: exit 0
// [namespace.udecl]/11, [basic.scope.scope]/4: a static member function and a non-static one with the
// same parameter-type-list correspond (the object parameters are compared only if both are non-static),
// so D's static f(int) hides B::f(int) const, and B's static g(int) is hidden by D::g(int)
struct B {
  int f(int) const { return 1; }
  static int g(int) { return 2; }
  int g(long) { return 3; }
};
struct D : B {
  using B::f;
  static int f(int) { return 4; }
  using B::g;
  int g(int) { return 5; }
};
int main() {
  D d;
  const D& c = d;
  if (c.f(0) != 4 || D::f(0) != 4) return 1;
  if (d.g(0) != 5 || d.g(0L) != 3) return 2;
  return 0;
}
