// expect: not in the reference yet
// [namespace.udecl]/10, [basic.scope.scope]/4, [basic.lookup.general]/4: the class B::x named by the
// using-declarator and the data member D::x do not correspond, so they do not conflict, and the search in
// D finds the data member, the class discarded
struct B { struct x { int v; }; };
struct D : B {
  using B::x;
  int x = 2;
};
int main() {
  D d;
  return d.x - 2;
}
