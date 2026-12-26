// expect: ill-formed
// [namespace.udecl]/15, [expr.ref]/9: overload resolution selects A::x, named through the using-declarators
// of C and D; a using-declarator designates a base class member, not a subobject, and A is an ambiguous
// base class of D, so the conversion of the implied object argument is ill-formed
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
int f(D* d) {
  return d->x();    // error: overload resolution selects A::x, but A is an ambiguous base class
}
int main() { return 0; }
