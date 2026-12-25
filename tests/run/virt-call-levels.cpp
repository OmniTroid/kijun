// expect: exit 4
// [expr.call]/2: a virtual call runs the final overrider in the dynamic type of the object expression,
// through a reference, a pointer and `this` ([class.mfct.non.static]/2), across three levels of
// derivation with an intermediate class C that does not override ([class.virtual]/2); /16: a
// qualified-id suppresses the mechanism
extern "C" int putchar(int);
struct A { virtual int f() { return 1; } int g() { return f(); } };
struct B : A { int f() override { return 2; } };
struct C : B { };
struct D : C { int f() { return 4; } };
int main() {
  B b; A& a = b; D d; A* p = &d; C c;
  int r = a.f() * 1000 + p->f() * 100 + c.f() * 10 + d.g();
  return r == 2424 ? (a.A::f() + b.A::f() + d.C::f()) : 99;
}
