// expect: exit 0
// [class.cdtor]/4, its example without the undefined call: B's constructor, run for D's B subobject,
// calls V::f (B's final overrider of it, not A's or D's) and B::g, also through a V* to the V subobject
// that D's A and B share (`v` is a base of B), whose record of the dynamic type holds B then (MODEL.md
// 14 [I], the Itanium construction virtual table of B-in-D); after the bases, D's.
extern "C" int putchar(int);
struct V { virtual char f() { return 'v'; } virtual char g() { return 'w'; } };
struct A : virtual V { virtual char f() { return 'a'; } };
struct B : virtual V {
  virtual char g() { return 'b'; }
  B(V* v, A* a) { putchar(f()); putchar(g()); putchar(v->g()); putchar(v->f()); (void)a; }
};
struct D : A, B {
  virtual char f() { return 'F'; }
  virtual char g() { return 'G'; }
  D() : B((A*)this, this) { putchar(f()); V* v = this; putchar(v->g()); }
};
int main() { D d; putchar('\n'); return 0; }
