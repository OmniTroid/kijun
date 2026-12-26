// expect: exit 0
// [namespace.udecl]/15: the example's other calls: C::x(int) and D::x(double) are selected unambiguously
struct A { int x() { return 0; } };
struct B : A { };
struct C : A {
  using A::x;
  int x(int) { return 1; }
};
struct D : B, C {
  using C::x;
  int x(double) { return 2; }
};
int main() {
  D d;
  return d.x(1) == 1 && d.x(1.5) == 2 ? 0 : 1;
}
