// expect: exit 0
// [class.cdtor]/4: a virtual call from a constructor or destructor, through `this` or through a V* to
// the shared V subobject, runs the final overrider in the class whose constructor or destructor runs:
// V's in V's, A's in A's (as a base class subobject of D and as a complete object), V's in B's, D's in
// D's; in destruction the reverse ([class.dtor]/13: D, B, A, then V last).
extern "C" int putchar(int);
struct V { virtual char f() { return 'v'; } V() { putchar(f()); } virtual ~V() { putchar(f()); } };
struct A : virtual V {
  char f() override { return 'a'; }
  A() { putchar(f()); V* p = this; putchar(p->f()); }
  ~A() { V* p = this; putchar(p->f()); }
};
struct B : virtual V {
  B() { putchar(f()); V* p = this; putchar(p->f()); }
  ~B() { V* p = this; putchar(p->f()); putchar(f()); }
};
struct D : A, B {
  char f() override { return 'd'; }
  D() { putchar(f()); V* p = this; putchar(p->f()); }
  ~D() { B* p = this; putchar(p->f()); }
};
int main() {
  { D d; putchar('|'); }
  putchar('\n');
  { A a; putchar('|'); }
  putchar('\n');
  { B b; putchar('|'); }
  putchar('\n');
  return 0;
}
