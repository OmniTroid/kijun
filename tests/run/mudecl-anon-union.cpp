// expect: exit 0
// [namespace.udecl]/3, [class.union.anon]/1: a using-declarator in D names x, a member of an anonymous
// union of B: d.x designates that member of B's anonymous union member
struct B {
  int a = 1;
  union { int x; float y; };
};
struct D : B {
  using B::x;
  int get() { return x; }
};
int main() {
  D d;
  d.x = 3;
  if (d.get() != 3) return 1;
  d.y = 1.5f;
  return d.y == 1.5f && d.a == 1 ? 0 : 2;
}
