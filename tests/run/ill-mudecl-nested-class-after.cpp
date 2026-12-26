// expect: ill-formed
// [namespace.udecl]/10: the class B::N named by the using-declarator and the class D::N declared after
// it in the same class scope correspond and are different entities
struct B { struct N { }; };
struct D : B {
  using B::N;
  struct N { int v; };
};
int main() { return 0; }
