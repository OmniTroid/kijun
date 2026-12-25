// expect: exit 7
// [expr.cond]/7.4, [expr.type]/3: the second and third operands of types `int B::*` and `const int
// D::*` are converted to their composite pointer type `const int D::*` ([conv.mem]/2, [conv.qual])
struct B { int x; };
struct D : B { int y; };
int pick(bool c) {
  D d{};
  d.x = 1;
  d.y = 2;
  int B::* pb = &B::x;
  const int D::* pd = &D::y;
  const int D::* r = c ? pb : pd;
  return d.*(c ? pd : pb) * 0 + d.*r;
}
int main() { return pick(true) + pick(false) * 3; }
