// expect: exit 0
// [expr.call]/2, [class.virtual]/2: the final overrider runs with `this` pointing to its own subobject
// (the Itanium adjustment through the virtual base offset): called through the shared V or through C,
// which overrides neither, A::f and B::g read A's and B's members; in Da, B::g is the final overrider
// for VB1a's V.
extern "C" int putchar(int);
struct V { char v = 'v'; virtual char f() { return v; } virtual char g() { return v; } };
struct A : virtual V { char a = 'a'; char f() override { return a; } };
struct B : virtual V { char b = 'b'; char g() override { return b; } };
struct C : virtual V { char c = 'c'; };
struct D : C, A, B { char d = 'd'; };
struct VB1a : virtual V { };
struct Da : VB1a, B { };
int main() {
  D d; V* pv = &d; C* pc = &d;
  putchar(pv->f()); putchar(pv->g()); putchar(pc->f()); putchar(pc->g()); putchar(d.f()); putchar(d.g());
  Da da; VB1a* p = &da; putchar(p->g()); putchar(p->f());
  putchar('\n'); return 0;
}
