// expect: exit 0
// [expr.cond]/4, /7, [expr.type]/4: with operands of a class and of each of two base classes, the
// result is of the base class, the derived object converted to its base class subobject
struct X { int x; };
struct Y { int y; };
struct D : X, Y { };
int g = 1;
int main() {
  D d;
  d.x = 3;
  d.y = 4;
  Y other;
  other.y = 9;
  Y* p = g ? &d : &other;
  Y& r = g ? other : d;
  X* q = !g ? (X*)0 : &d;
  return p->y + r.y + q->x - 16;
}
