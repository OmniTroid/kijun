// expect: ill-formed (no diagnostic required)
// [class.member.lookup]/6, [namespace.udecl]/11: D::f(0) between the using-declarator and D's f(int)
// finds B::f(int) through it; from a complete-class context the set it names leaves B::f(int) out, hidden
// by D::f(int)
struct B { static int f(int) { return 1; } };
struct D : B {
  using B::f;
  enum { a = sizeof(D::f(0)) };
  static int f(int) { return 2; }
};
int main() { return 0; }
