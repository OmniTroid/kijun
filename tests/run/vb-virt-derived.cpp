// expect: exit 0
// [class.virtual]/2 for classes derived from a diamond: E : D, virtual V has one V subobject, whose
// entry E's table takes from D's (A::f, B::g) and from its own virtual base-specifier (V's, overridden
// there, V's subobject being a base class subobject of A's and B's); F overrides g for it; G : F, Z adds
// a non-virtual V of its own, with Z::f and V::g.
extern "C" int putchar(int);
struct V { char v = 'v'; virtual char f() { return v; } virtual char g() { return 'g'; } };
struct A : virtual V { char a = 'a'; char f() override { return a; } };
struct B : virtual V { char b = 'b'; char g() override { return b; } };
struct D : A, B { };
struct E : D, virtual V { char e = 'e'; };
struct F : E { char g() override { return 'F'; } };
struct Z : V { char f() override { return 'z'; } };
struct G : F, Z { };
int main() {
  E e; V* p = &e; putchar(p->f()); putchar(p->g()); B* pb = &e; putchar(pb->f());
  F f; p = &f; putchar(p->f()); putchar(p->g()); A* pa = &f; putchar(pa->g());
  G g; p = (F*)&g; putchar(p->f()); putchar(p->g()); p = (Z*)&g; putchar(p->f()); putchar(p->g());
  putchar('\n'); return 0;
}
