// expect: exit 0
// [dcl.init.aggr]/1, [class.mem.general]/4: a using-declaration declares no member, so D is the
// aggregate it is without it: its elements are B and y, and its layout is unchanged
struct B { int x; };
struct D : B {
  using B::x;
  int y;
};
struct E : B { int y; };
int main() {
  D d = { { 1 }, 2 };
  if (d.x != 1 || d.y != 2) return 1;
  if (sizeof(D) != sizeof(E)) return 2;
  D e = { .y = 4 };
  return e.y == 4 && e.x == 0 ? 0 : 3;
}
