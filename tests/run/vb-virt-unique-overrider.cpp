// expect: exit 0
// [class.virtual]/2, the examples of /14 and /15: Okay::f is the final overrider of A::f, VB1::f and
// VB2::f; in Da, VB2::f is the final overrider for the shared A subobject, so a call through VB1a*
// runs it, with `this` adjusted to Da's VB2. And the first example of /2 without its
// using-declaration: C : B, virtual A has B::f as the final overrider for its one A subobject, which
// a qualified call A::f bypasses ([class.virtual]/16).
extern "C" int putchar(int);
struct A { virtual char f() { return 'A'; } };
struct VB1 : virtual A { char f() { return '1'; } };
struct VB2 : virtual A { char c = '2'; char f() { return c; } };
struct Okay : VB1, VB2 { char f() { return 'O'; } };
struct VB1a : virtual A { };
struct Da : VB1a, VB2 { };
struct B : virtual A { char f() { return 'B'; } };
struct C : B, virtual A { };
int main() {
  Da da; VB1a* p = &da; putchar(p->f());
  Okay o; A* pa = &o; VB1* p1 = &o; VB2* p2 = &o; putchar(pa->f()); putchar(p1->f()); putchar(p2->f());
  C c; putchar(c.f()); putchar(c.A::f()); pa = &c; putchar(pa->f());
  putchar('\n'); return 0;
}
