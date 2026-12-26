// expect: exit 0
// [class.cdtor]/4, MODEL.md 14 [I]: D : A, B with A its primary base class, so B, a secondary base
// class, has a record of the dynamic type of its own. B's destructor sets only that one; the record D
// shares with A still holds D, whose destruction is under way ([class.dtor]/13), so `f()` in D's g,
// called from B's destructor, runs D's final overrider D::f, as Clang and GCC do (the reference
// follows the records, as the Itanium virtual table pointers do).
extern "C" int putchar(int);
struct D;
struct A { int a = 1; virtual void h() { putchar('a'); } };
struct B { virtual void f() { putchar('b'); } ~B(); };
struct D : A, B { void f() override { putchar('d'); } void g() { f(); } };
B::~B() { static_cast<D*>(this)->g(); }
int main() { { D d; } putchar('\n'); return 0; }
