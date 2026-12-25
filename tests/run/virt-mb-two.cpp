// expect: exit 0
// [class.virtual]/2: a function of D that corresponds to virtual functions of two base classes
// overrides both; each base class subobject has its final overrider, called through a pointer to
// either base with `this` adjusted to D ([expr.call]/2)
struct A { int a = 1; virtual int f() { return a; } virtual int g() { return 10; } };
struct B { int b = 2; virtual int f() { return b; } virtual int h() { return 20; } };
struct D : A, B { int d = 3; int f() override { return d * 100 + a * 10 + b; } };
int main() {
  D d;
  A* pa = &d;
  B* pb = &d;
  if (pa->f() != 312 || pb->f() != 312) return 1;
  if (pa->g() != 10 || pb->h() != 20) return 2;
  if (d.A::f() != 1 || d.B::f() != 2) return 3;
  return 0;
}
