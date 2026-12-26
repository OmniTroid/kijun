// expect: exit 0
// [basic.scope.scope]/4, [basic.lookup.general]/4, [class.member.lookup]/3: a data member after a member
// class of its name (before S31: not in the reference yet); `s.x` and `p->x` find the data member, and
// `struct S::x` the class ([basic.lookup.elab]/2); the member class adds nothing to the layout
struct S { struct x { int v; }; int x; };
int main() {
  S s{2};
  S* p = &s;
  struct S::x t{3};
  return s.x + p->x - 4 + t.v - 3 + (int)sizeof(S) - (int)sizeof(int);
}
