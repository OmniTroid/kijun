// expect: exit 0
// [class.member.lookup]/3, [namespace.udecl]/12: E finds D's set, D's own functions and those D's
// using-declarator names, with D as the implicit object parameter's class
struct B {
  int f(int) { return 1; }
  int f(char) { return 2; }
};
struct D : B {
  using B::f;
  int f(int) { return 3; }
  int f(double) { return 4; }
};
struct E : D {
  int g() { return f(0) * 100 + f('a') * 10 + f(0.5); }
};
int main() {
  E e;
  if (e.f(0) != 3 || e.f('a') != 2 || e.f(0.5) != 4) return 1;
  return e.g() == 324 ? 0 : 2;
}
