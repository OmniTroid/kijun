// expect: exit 7
// [expr.cast]/4: a pointer to member of an unambiguous non-virtual base class converts to one of a
// derived class, and a pointer to member of a derived class to one of such a base class, in the cast
// notation even if the base class is inaccessible ([conv.mem]/2, [expr.static.cast]/11)
struct B { int x; };
struct D : private B { int y; int get() { return x; } };
int main() {
  int D::* p = (int D::*)&B::x;
  int B::* q = (int B::*)&D::y;
  D d{};
  d.*p = 4;
  return (d.get() == 4) + ((int D::*)q == &D::y) * 2 + (q != 0) * 4;
}
