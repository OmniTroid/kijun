// expect: exit 0
// [namespace.udecl]/10, [basic.scope.scope]/4, [basic.lookup.general]/3, /4: the class B::x named by the
// using-declarator and the data member D::x do not correspond, so they do not conflict, and the search in
// D finds the data member, the class discarded; `struct D::x` finds the class ([basic.lookup.elab]/2)
struct B { struct x { int v; }; };
struct D : B {
  using B::x;
  int x = 2;
};
int main() {
  D d;
  struct D::x t{1};
  return d.x - 2 + t.v - 1;
}
