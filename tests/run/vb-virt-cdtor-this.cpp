// expect: exit 0
// [class.cdtor]/4, MODEL.md 14 [I]: D : virtual B, B not nearly empty, so D has a record of the dynamic
// type of its own. B's destructor, run after D's members and non-virtual bases ([class.dtor]/13), sets
// only B's: `f()` in D's g, called from it through a pointer kept by D's constructor, runs D's final
// overrider D::f, as Clang and GCC do.
extern "C" int putchar(int);
struct D;
D* dp;
struct B { int x = 1; virtual void f() { putchar('b'); } ~B(); };
struct D : virtual B { D() { dp = this; } void f() override { putchar('d'); } void g() { f(); } };
B::~B() { dp->g(); }
int main() { { D d; } putchar('\n'); return 0; }
