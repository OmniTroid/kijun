// expect: exit 31
// [expr.static.cast]/11: `int D::*` to `int B::*` for a base class B of D; cast back to `int D::*`
// ([expr.static.cast]/4, [conv.mem]/2) it points to the original member again. Applied to the B
// subobject of a D, the dynamic type of the object contains the member ([expr.mptr.oper]/4, the note
// of [expr.static.cast]/11); a cast of a pointer to a member of B itself refers to it as before
struct B { int x; };
struct D : B { int y; };
int main() {
  int B::* q = static_cast<int B::*>(&D::y);
  int D::* p = static_cast<int D::*>(q);
  D d{};
  B& b = d;
  b.*q = 6;
  int B::* r = static_cast<int B::*>(static_cast<int D::*>(&B::x));
  return (d.y == 6) + (p == &D::y) * 2 + (r == &B::x) * 4 + (q != &B::x) * 8 + (&(b.*q) == &d.y) * 16;
}
