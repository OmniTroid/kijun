// expect: exit 0
// [namespace.udecl]/3: the example without using C::f and the pack expansion: f('c') in D::f(int)
// calls B::f(char), named by the using-declarator, and g('c') in D::g(int) calls D::g(int)
struct B {
  int f(char) { return 1; }
  enum E { e };
  union { int x; };
};
struct D : B {
  using B::f;                   // OK, B is a base of D
  using B::e;                   // OK, e is an enumerator of base B
  using B::x;                   // OK, x is a union member of base B
  int f(int) { return f('c') + 10; }       // calls B::f(char)
  int g(int n) { return n == 0 ? 0 : g('c' - 'c'); }   // recursively calls D::g(int)
};
int main() {
  D d;
  return d.f(0) == 11 && d.g(1) == 0 ? 0 : 1;
}
