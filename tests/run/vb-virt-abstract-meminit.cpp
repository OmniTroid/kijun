// expect: exit 0
// [special]/7: the virtual base classes of an abstract class are not its potentially constructed
// subobjects, so A's and B's constructors may omit the mem-initializer of V, which has no default
// constructor ([class.base.init]/9, note), and B's implicit default constructor and C's defaulted one
// are not deleted ([class.default.ctor]/2); a mem-initializer of V in an abstract class's constructor is
// ignored during execution (/7), the most derived class's initializing V.
extern "C" int putchar(int);
struct V { V(int x) : v(x) { putchar('0' + x); } int v; };
struct A : virtual V { virtual int f() = 0; A() { putchar('a'); } };
struct B : virtual V { virtual int f() = 0; };
struct C : virtual V { virtual int f() = 0; C() = default; };
struct E : virtual V { virtual int f() = 0; E() : V(9) { putchar('e'); } };
struct D : A, B, C, E { D() : V(5) { putchar('d'); } int f() override { return v; } };
int main() {
  D d; A* a = &d; B* b = &d; C* c = &d; E* e = &d;
  putchar('\n');
  return a->f() + b->f() + c->f() + e->f() - 20;
}
