// expect: exit 0
// [namespace.udecl]/11, [basic.scope.scope]/3, /4: B::operator=(int) & considered as a member of D has the
// object parameter D&, the same after removing references as D::operator=(int)'s, which has no
// ref-qualifier, so they correspond and the using-declarator does not name B's: d = 1 calls D's
struct B { int v = 0; B& operator=(int x) & { v = x; return *this; } };
struct D : B { using B::operator=; D& operator=(int x) { v = 100 + x; return *this; } };
int main() {
  D d;
  d = 1;
  return d.v == 101 ? 0 : 1;
}
