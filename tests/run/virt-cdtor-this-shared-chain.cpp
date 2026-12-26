// expect: exit 0
// [class.cdtor]/4, MODEL.md 14 [I]: E : D : B share one record of the dynamic type. D's destructor and
// then B's call E's g, whose `f()` is `(*this).f()` for the E: the record holds D, then B, and the
// call runs D's final overrider of the function E::f overrides (D::f), then B's (B::f), as Clang and
// GCC do.
extern "C" int putchar(int);
struct E;
struct B { virtual void f() { putchar('b'); } virtual ~B(); };
struct D : B { void f() override { putchar('d'); } ~D(); };
struct E : D { void f() override { putchar('e'); } void g() { f(); } };
D::~D() { static_cast<E*>(this)->g(); }
B::~B() { static_cast<E*>(this)->g(); }
int main() { { E e; e.g(); } putchar('\n'); return 0; }
