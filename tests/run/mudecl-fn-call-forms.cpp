// expect: exit 0
// [namespace.udecl]/12, [over.call.func]/2, /3, [class.virtual]/16: calls of a function named by a
// using-declarator: unqualified, d.f(), p->f(), d.D::f(), D::f() and B::f() in D's members, and from a
// static member function of D a static one with the contrived object
struct B {
  int f(int x) { return x + 1; }
  static int s(int x) { return x + 2; }
};
struct D : B {
  using B::f;
  using B::s;
  int f() { return 100; }
  int g() { return f(1) + D::f(2) + B::f(3) + this->f(4) + f(); }
  static int st() { return s(5) + D::s(6); }
};
int main() {
  D d;
  D* p = &d;
  if (d.f(1) != 2 || p->f(1) != 2 || d.D::f(1) != 2 || p->D::f() != 100) return 1;
  if (d.g() != 2 + 3 + 4 + 5 + 100) return 2;
  if (D::st() != 7 + 8 || d.s(0) != 2 || D::s(1) != 3) return 3;
  return 0;
}
