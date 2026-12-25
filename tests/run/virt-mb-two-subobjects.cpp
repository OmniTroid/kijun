// expect: exit 0
// [class.virtual]/2: D's f overrides A::f in both of D's A subobjects; a call through either A runs it
struct A { int v; virtual int f() { return 0; } };
struct B : A { };
struct C : A { };
struct D : B, C { int f() override { return B::v * 10 + C::v; } };
int main() {
  D d;
  d.B::v = 1;
  d.C::v = 2;
  A* p1 = static_cast<B*>(&d);
  A* p2 = static_cast<C*>(&d);
  return p1->f() == 12 && p2->f() == 12 ? 0 : 1;
}
