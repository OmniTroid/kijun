// expect: undefined: a virtual function called through an object expression that refers to the complete object of the object under construction or destruction, not to it or a base class subobject of it [class.cdtor]/4
// [class.cdtor]/4: D : A, B; `(*this).f()` in D's g, called from B's destructor, is an explicit class
// member access whose object expression refers to D, the complete object of the B under destruction
// (MODEL.md 9.1 [I], `innermost`). The record D shares with A holds D, so the records do not show it;
// the construction states do (`checkSibling`). Clang's and GCC's binaries run D::f.
extern "C" int putchar(int);
struct D;
struct A { int a = 1; virtual void h() { putchar('a'); } };
struct B { virtual void f() { putchar('b'); } ~B(); };
struct D : A, B { void f() override { putchar('d'); } void g() { (*this).f(); } };
B::~B() { static_cast<D*>(this)->g(); }
int main() { { D d; } putchar('\n'); return 0; }
