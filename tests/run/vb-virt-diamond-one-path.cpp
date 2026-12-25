// expect: exit 0
// [class.virtual]/2: the final overrider of V::f for the V subobject that D's A and B share
// ([class.mi]/6) is A::f, which overrides it; V::f, reached through B, is not, the V subobject being a
// base class subobject of A's. So a call through V*, A*, B* and D& runs A::f ([expr.call]/2), and V::g
// is its own final overrider; two pointers to the shared subobject compare equal ([expr.eq]/3). The
// table has one entry for the shared subobject (MODEL.md 14 [I]).
extern "C" int putchar(int);
struct V { virtual char f() { return 'v'; } virtual char g() { return 'w'; } int v = 1; };
struct A : virtual V { char f() override { return 'a'; } int a = 2; };
struct B : virtual V { int b = 3; };
struct D : A, B { int d = 4; };
int main() {
  D d;
  V* pv = &d; A* pa = &d; B* pb = &d; D& rd = d;
  putchar(pv->f()); putchar(pa->f()); putchar(pb->f()); putchar(rd.f());
  putchar(pv->g()); putchar(pb->g());
  V* pv2 = pb; V* pv3 = pa;
  putchar(pv2 == pv3 ? 'y' : 'n');
  putchar(pv2->f());
  putchar('\n');
  return pb->v + pb->b + rd.d - 8;
}
