// expect: exit 0
// [basic.scope.pdecl]/4, [class.member.lookup]/3: the enumerator N is found through the base class
// before the using-declarator and through the using-declarator after it: one declaration, B::N, so
// the searches agree ([class.member.lookup]/6); a complete-class context sees the using-declarator
struct B { enum { N = 3 }; int x = 1; };
struct D : B {
  enum { a = N + 1 };
  using B::N;
  enum { b = N + 1 };
  int get() { return y + x; }
  int y = 2;
  using B::x;
};
int main() {
  D d;
  return int(D::a) == int(D::b) && d.get() == 3 ? 0 : 1;
}
