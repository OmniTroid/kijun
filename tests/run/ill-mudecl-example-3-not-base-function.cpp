// expect: ill-formed
// [namespace.udecl]/3: the example's using C::f, naming the member function C::f of a class that is not a
// base class of D
struct B { void f(char) { } };
struct C { int f() { return 0; } };
struct D : B {
  using B::f;
  using C::f;                   // error: C isn't a base of D
};
int main() { return 0; }
