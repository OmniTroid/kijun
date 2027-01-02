// expect: exit 0
// [namespace.udecl]/10, example (made to run, without its ill-formed lines; S93: with its static_cast to a
// pointer to function, which selects A::f, B::f(int) returning void as in the draft; name-independent
// declarations are not in the reference yet, so the first example is left out): each f is a function, so the
// using-declarations of B::f and A::f do not conflict, and f(3.5) selects B::f(double); B::g names both
// struct g and g(char), so g('a') calls the function and `struct g` finds the class; A::x hides
// struct B::x ([basic.lookup.general]/4), and the second using A::x names the same declaration
namespace A {
  int x;
  int f(int) { return 1; }
  int g;
  void h() { }
}

namespace B {
  int i;
  struct g { int m; };
  struct x { int n; };
  void f(int) { }
  int f(double) { return 3; }
  int g(char) { return 4; }             // OK, hides struct g
}

int func() {
  int i = 0;
  void f(char);
  using B::f;                           // OK, each f is a function
  using A::f;                           // OK, but interferes with B::f(int)
  if (static_cast<int(*)(int)>(f)(1) != 1) return 7;   // calls A::f
  if (f(3.5) != 3) return 1;            // calls B::f(double)
  using B::g;
  if (g('a') != 4) return 2;            // calls B::g(char)
  struct g g1;                          // g1 has class type B::g
  g1.m = 5;
  void h();
  using B::x;
  using A::x;                           // OK, hides struct B::x
  using A::x;                           // OK, does not conflict with previous using A::x
  x = 99;                               // assigns to A::x
  struct x x1;                          // x1 has class type B::x
  x1.n = 6;
  return i + g1.m + x1.n;
}

int main() {
  if (func() != 11) return 1;
  if (A::x != 99) return 2;
  return 0;
}
