// expect: exit 0
// [basic.scope.pdecl]/4, [class.member.lookup]/3, /6: in D's definition, before the using-declarator,
// f is found in the base class B, after it in D's scope: the same declaration, B::f, so both agree with
// the search from a complete-class context; the body of g, a complete-class context, sees it too
struct B { static int f(int) { return 1; } };
struct D : B {
  enum { a = sizeof(f(0)) };
  using B::f;
  enum { b = sizeof(f(0)) };
  int g() { return f(0); }
};
int main() {
  D d;
  return int(D::a) == int(D::b) && d.g() == 1 ? 0 : 1;
}
