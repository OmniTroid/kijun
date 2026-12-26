// expect: ill-formed
// [namespace.udecl]/10: the data member D::x and B::x, named by a using-declaration after it in the
// same class scope, potentially conflict
struct B { int x; };
struct D : B {
  int x;
  using B::x;
};
int main() { return 0; }
