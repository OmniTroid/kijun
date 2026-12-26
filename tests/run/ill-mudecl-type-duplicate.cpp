// expect: ill-formed
// [namespace.udecl]/8: the member type B::T named by two using-declarators of the same class scope
struct B { typedef int T; };
struct D : B {
  using B::T;
  using B::T;
};
int main() { return 0; }
