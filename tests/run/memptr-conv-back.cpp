// expect: exit 7
// [conv.mem]/2 after [expr.static.cast]/11: a pointer to member of X referring to a member of D0
// converted to `int L::*` for the class L between them (`D0 : L`, `L : X`) refers to the original
// member, applied to the L subobject of a D0; and to D0 itself
struct X { int x; };
struct L : X { int l; };
struct D0 : L { int m; };
int main() {
  int X::* px = static_cast<int X::*>(&D0::m);
  int L::* pl = px;
  int D0::* pd = px;
  D0 d{};
  L& l = d;
  l.*pl = 2;
  return (d.m == 2) + (pd == &D0::m) * 2 + (pl == static_cast<int L::*>(&D0::m)) * 4;
}
