// expect: exit 0
// [class.virtual]/2, /8, /9: a polymorphic class whose single base class has two base classes; a
// covariant return type whose class is the second base of the overrider's: the result is converted
// to that base class subobject ([conv.ptr]/3), whose address differs
struct A { int a; };
struct B { int b; };
struct C : A, B { int c; };
struct P { virtual B* get() { return 0; } virtual int f() { return 1; } };
struct D : P { C obj; C* get() override { return &obj; } int f() override { return 2; } };
struct E { int e; };
struct F : E, C { };
struct G : F { virtual int g() { return a + b + c + e; } };
int main() {
  D d;
  P* p = &d;
  B* pb = p->get();
  if (pb != static_cast<B*>(&d.obj) || (void*)pb == (void*)&d.obj) return 1;
  if (p->f() != 2) return 2;
  G g;
  g.a = 1; g.b = 2; g.c = 3; g.e = 4;
  return g.g() - 10;
}
