// expect: exit 127
// [class.nest]/2, [class.pre]/3, [class.mfct]/2, [class.static.data]/3, [basic.scope.class]/1,
// [class.access.general]/5: nested classes, their member functions and static data members
// defined outside the enclosing class
extern "C" int putchar(int);
struct Enclose {
  struct Inner {
    static int x;
    void f(int i);
    Inner();
    ~Inner();
    int v;
  };
  class I1;
  class I2;
  class I1 { public: int a = 1; };
  static int base;
};
int Enclose::Inner::x = 1;
int Enclose::base = 100;
void Enclose::Inner::f(int i) { v = i + base; }     // Enclose::base, from the enclosing class scope
Enclose::Inner::Inner() : v(4) { putchar('c'); }
Enclose::Inner::~Inner() { putchar('d'); }
class Enclose::I2 { public: int b = 2; I1 one; };
class A {
  class P { public: int p = 6; };
  static P make();
  P keep;
public:
  int get();
};
A::P A::make() { return P(); }                      // [class.access.general]/5: A::P in A::make
int A::get() { return make().p + keep.p; }
int main() {
  int r = 0;
  {
    Enclose::Inner in;
    if (in.v == 4) r += 1;
    in.f(5);
    if (in.v == 105 && Enclose::Inner::x == 1) r += 2;
  }
  putchar('\n');
  Enclose::I2 two;
  if (two.b == 2 && two.one.a == 1) r += 4;
  A a;
  if (a.get() == 12) r += 8;
  struct Enclose::I1 one;
  if (one.a == 1) r += 16;
  Enclose::I2* p = &two;
  if (p->one.a + p->b == 3) r += 32;
  if (sizeof(Enclose::I2) == 2 * sizeof(int)) r += 64;
  return r;
}
