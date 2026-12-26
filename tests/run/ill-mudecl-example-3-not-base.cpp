// expect: ill-formed
// [namespace.udecl]/3: the nested-name-specifier of a using-declarator in a member-declaration names a
// class that is not a base class of the current class
struct B { int i; };
struct C { int f; };
struct D : B {
  using C::f;                   // error: C isn't a base of D
};
int main() { return 0; }
