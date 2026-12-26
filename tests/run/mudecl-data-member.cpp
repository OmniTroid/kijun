// expect: exit 0
// [namespace.udecl]/3, [class.member.lookup]/3: a using-declarator in D names the data member B::m;
// the search in D finds it, with D as the subobject, and d.m, p->m and m in a member function designate
// B's member of the base class subobject ([expr.ref]/9)
struct B { int m = 1; };
struct D : B {
  using B::m;
  int k = 7;
  int get() { return m; }
  void set(int v) { m = v; }
};
int main() {
  D d;
  if (d.m != 1) return 1;
  d.m = 2;
  if (d.B::m != 2) return 2;
  D* p = &d;
  p->m = p->m + 3;
  if (d.get() != 5) return 3;
  d.set(9);
  if (d.m != 9 || d.k != 7) return 4;
  return 0;
}
