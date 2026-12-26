// expect: exit 0
// [namespace.udecl]/12, [expr.call]/7, [expr.ref]/9: the function stays the base class's, and this is
// converted to its class's subobject: the second base class B, not at offset 0, and the virtual base V
struct A { int a = 1; };
struct B { int b = 3; int get() { return b; } int set(int x) { b = x; return b; } };
struct V { int v = 7; int vget() { return v; } };
struct D : A, B, virtual V {
  using B::get;
  using B::set;
  using V::vget;
  int d = 9;
};
struct E : D { };
int main() {
  D d;
  if (d.get() != 3 || d.set(5) != 5 || d.b != 5 || d.a != 1 || d.vget() != 7) return 1;
  E e;
  D* p = &e;
  if (p->get() != 3 || p->vget() != 7 || e.vget() != 7) return 2;
  return 0;
}
