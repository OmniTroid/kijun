// expect: exit 0
// [basic.scope.scope]/4, [class.mem.general]/21: member classes beside data members of their names add no
// subobjects; the data members keep their order in aggregate initialization ([dcl.init.aggr]/3) and the
// class the size of one without the member classes
struct S { char a; struct a2 { double d; }; struct x { long v[4]; }; int x; char c; };
struct R { char a; int x; char c; };
int main() {
  S s{1, 2, 3};
  return (int)sizeof(S) - (int)sizeof(R) + s.a - 1 + s.x - 2 + s.c - 3;
}
