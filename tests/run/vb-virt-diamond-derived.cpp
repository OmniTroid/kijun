// expect: exit 0
// [class.virtual]/2: A::f and B::f both override V::f for the shared V subobject, and D::f overrides
// both, so it is the one final overrider there and for the A and B subobjects; a qualified call is not
// virtual ([class.virtual]/16). In a complete A or B, V's final overrider is A::f or B::f.
extern "C" int putchar(int);
struct V { virtual char f() { return 'v'; } };
struct A : virtual V { char f() override { return 'a'; } };
struct B : virtual V { char f() override { return 'b'; } };
struct D : A, B { char f() override { return 'd'; } };
struct E : virtual V { };
struct F : A, E { };
int main() {
  D d; V* pv = &d; A* pa = &d; B* pb = &d;
  putchar(pv->f()); putchar(pa->f()); putchar(pb->f()); putchar(d.f()); putchar(d.V::f()); putchar(d.A::f());
  putchar('|');
  A a; V* q = &a; putchar(q->f());
  B b; q = &b; putchar(q->f());
  F f; E* pe = &f; q = pe; putchar(pe->f()); putchar(q->f());
  putchar('\n');
  return 0;
}
