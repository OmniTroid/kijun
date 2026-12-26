// expect: ill-formed
// [namespace.udecl]/8: B::f is named by two using-declarators that inhabit D's scope
struct B { int f() { return 1; } };
struct D : B {
  using B::f;
  using B::f;
};
int main() { return 0; }
