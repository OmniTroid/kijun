// expect: exit 0
// [class.member.lookup]/6, [namespace.udecl]/11: D::f(0) before the using-declarator finds D::f(int); the
// complete class's set is D::f(int) too, B::f(int) being hidden from the set using B::f names, so the two
// searches agree
struct B { static int f(int) { return 1; } };
struct D : B {
  static int f(int) { return 2; }
  enum { a = sizeof(D::f(0)) };
  using B::f;
};
int main() { return D::f(0) == 2 && D::a == sizeof(int) ? 0 : 1; }
