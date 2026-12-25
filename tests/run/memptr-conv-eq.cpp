// expect: exit 63
// [expr.eq]/5, [expr.type]/3: `int B::*` and `int D::*` compare in their composite pointer type `int
// D::*`, the base class's operand converted ([conv.mem]/2), qualification-combined; a null pointer
// constant converts to the other operand's type ([conv.mem]/1), and the null member pointer value
// converts to the null member pointer value
struct B { int x; int z; };
struct D : B { int y; };
int main() {
  int B::* pb = &B::x;
  const int D::* pd = &D::x;
  int B::* nb = 0;
  int D::* nd = nb;
  return (pb == pd) + (&D::y != pb) * 2 + (&B::z != pd) * 4 + (nd == 0) * 8 + (nd != pb) * 16 + (nullptr == nd) * 32;
}
