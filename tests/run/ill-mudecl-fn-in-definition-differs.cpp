// expect: ill-formed (no diagnostic required)
// [class.member.lookup]/6: the search for f in D::f(0) before the using-declarator finds B::f(int) through
// the base class; from a complete-class context it finds D::f(char) and B::f(int)
struct B { static int f(int) { return 1; } };
struct D : B {
  enum { a = sizeof(D::f(0)) };
  using B::f;
  static int f(char) { return 2; }
};
int main() { return 0; }
