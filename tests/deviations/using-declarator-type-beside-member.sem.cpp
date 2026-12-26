// expect: exit 0
// [namespace.udecl]/10, [basic.scope.scope]/4, [basic.lookup.general]/4: `using B::x;` naming the member
// class B::x after the data member D::x: they do not correspond, so they do not conflict, and the search in
// D finds the data member, the class discarded
struct B { struct x { int v; }; };
struct D : B {
  int x = 2;
  using B::x;
};
int main() {
  D d;
  struct D::x t{1};
  return d.x - 2 + t.v - 1;
}
