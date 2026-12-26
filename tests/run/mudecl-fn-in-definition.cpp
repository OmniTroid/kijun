// expect: exit 0
// [basic.scope.pdecl]/4, [class.mem.general]/7, [class.member.lookup]/3, /6: in D's definition, after D's
// f(char) and the using-declarator, D::f(0) finds both, as the complete class does; a default member
// initializer and a member function body, complete-class contexts, see them too
struct B { static int f(int) { return 1; } };
struct D : B {
  static int f(char) { return 10; }
  using B::f;
  enum { b = sizeof(D::f(0)) };
  int x = f(0) + f('c');
  int g() { return f(0) + f('c'); }
};
int main() {
  D d;
  return int(D::b) == sizeof(int) && d.x == 11 && d.g() == 11 ? 0 : 1;
}
