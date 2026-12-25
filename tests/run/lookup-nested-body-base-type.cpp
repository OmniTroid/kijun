// expect: exit 2
// [class.mem.general]/7, [class.member.lookup]/4: the body of a member function of a class nested in
// D, a complete-class context, finds the member type T of D's base class through D's scope.
struct B { typedef int T; };
struct D : B {
  struct N { int f() { T t = 2; return t; } };
};
int main() { D::N n; return n.f(); }
