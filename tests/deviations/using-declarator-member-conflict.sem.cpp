// expect: ill-formed
// [namespace.udecl]/10, [basic.scope.scope]/4, /6: B::x named by the using-declaration in D and the data
// member D::x declared after it correspond and denote different entities
struct B { int x; };
struct D : B {
  using B::x;
  int x;
};
int main() { return 0; }
