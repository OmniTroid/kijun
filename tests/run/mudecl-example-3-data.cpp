// expect: exit 0
// [namespace.udecl]/3: the example without B::f: e, an enumerator of a member enumeration of the base
// B, and x, a member of an anonymous union of B, named in D
struct B {
  enum E { e };
  union { int x; };
};
struct D : B {
  using B::e;                   // OK, e is an enumerator of base B
  using B::x;                   // OK, x is a union member of base B
  int get() { return x + e; }
};
int main() {
  D d;
  d.x = 4;
  if (d.get() != 4) return 1;
  if (D::e != 0) return 2;
  d.B::x = 5;
  return d.x == 5 ? 0 : 3;
}
