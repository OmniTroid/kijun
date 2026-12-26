// expect: ill-formed
// [namespace.udecl]/1, [basic.lookup.general]/1: the lookup for the using-declarator finds nothing
struct B { int x; };
struct D : B {
  using B::y;
};
int main() { return 0; }
