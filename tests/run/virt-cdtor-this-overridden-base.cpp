// expect: exit 0
// [class.cdtor]/4, MODEL.md 14 [I]: D::f overrides A::f, the virtual function of B's primary base
// class A, which B does not override. From B's destructor, `f()` in D's g runs B's final overrider of
// A::f, which is A::f, as Clang and GCC do.
extern "C" int putchar(int);
struct D;
struct A { virtual void f() { putchar('a'); } };
struct B : A { virtual void h() { putchar('h'); } ~B(); };
struct D : B { void f() override { putchar('d'); } void g() { f(); } };
B::~B() { static_cast<D*>(this)->g(); }
int main() { { D d; d.g(); } putchar('\n'); return 0; }
