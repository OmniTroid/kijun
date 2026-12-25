// expect: exit 0
// [class.cdtor]/4: during the construction and destruction of each base class subobject, a
// virtual call through it runs the final overrider in the class whose constructor or destructor
// runs; after the bases, D's; the records of both bases' subobjects are set by D's constructor and
// destructor ([class.base.init]/15, [class.dtor]/13)
extern "C" int putchar(int);
struct A { virtual char f() { return 'a'; } A() { putchar(f()); } virtual ~A() { putchar(f()); } };
struct B { virtual char g() { return 'b'; } B() { putchar(g()); } virtual ~B() { putchar(g()); } };
struct D : A, B {
  char f() override { return 'F'; }
  char g() override { return 'G'; }
  D() { putchar(f()); putchar(g()); B* pb = this; putchar(pb->g()); }
  ~D() { A* pa = this; putchar(pa->f()); }
};
int main() {
  { D d; putchar('|'); B* pb = &d; putchar(pb->g()); putchar('|'); }
  putchar('\n');
  return 0;
}
