// expect: undefined: a virtual call during destruction of a function that the class under destruction does not have [class.cdtor]/4
// [class.cdtor]/4, MODEL.md 14 [I]: from B's destructor, `f()` in D's g calls D::f, which overrides no
// function of B: B, whose destructor set the record D shares, has no final overrider for it. Clang's
// and GCC's binaries read past B's virtual table here (on this host they crash); neither diagnoses it.
extern "C" int putchar(int);
struct D;
struct B { virtual void h() { putchar('h'); } ~B(); };
struct D : B { virtual void f() { putchar('d'); } void g() { f(); } };
B::~B() { static_cast<D*>(this)->g(); }
int main() { { D d; } putchar('\n'); return 0; }
