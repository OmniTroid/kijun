// expect: exit 0
// [class.member.lookup]/6: the unqualified f(0) before the using-declarator finds B::f(int) through the
// base class; from a complete-class context it would find D::f(char) and B::f(int). Ill-formed, no
// diagnostic required: the parser's unqualified lookups are not compared with the complete class's
// (MODEL.md 14, [I]), and the program runs as Clang and GCC run it; D::f(0) is diagnosed
// (ill-mudecl-fn-in-definition-differs.cpp)
struct B { static int f(int) { return 1; } };
struct D : B {
  enum { a = sizeof(f(0)) };
  using B::f;
  static int f(char) { return 2; }
};
int main() { return D::a == sizeof(int) && D::f(0) == 1 ? 0 : 1; }
