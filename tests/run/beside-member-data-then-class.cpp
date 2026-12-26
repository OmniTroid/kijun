// expect: exit 0
// [basic.scope.scope]/4: a member class after a data member of its name (before S31: not in the
// reference yet): `&S::x` and `x` in a member function find the data member, `struct x` the class, in a
// member function body and a default member initializer ([basic.lookup.elab]/1)
struct S {
  int x;
  struct x { int v; };
  int f() { struct x t{x}; return t.v; }
  int y = sizeof(struct x);
};
int S::* pm = &S::x;
int main() {
  S s{2};
  struct S::x t{3};
  return s.*pm + s.f() - 4 + t.v - 3 + s.y - (int)sizeof(int) + (int)sizeof(S) - 2 * (int)sizeof(int);
}
