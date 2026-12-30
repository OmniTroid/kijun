// expect: exit 0
// [class.cdtor]/4, [class.dtor]/16 (S61): an explicit call of a virtual destructor through a pointer to the base class runs the
// final overrider, `D`'s destructor; the virtual calls in the destructors call the final overrider in the class whose
// destructor runs
extern "C" int putchar(int);
struct B { virtual void f() { putchar('B'); } virtual ~B() { f(); } };
struct D : B { void f() { putchar('D'); } ~D() { f(); } };
union U { D d; int i; U() : d() {} ~U() {} };
int main() { U u; B* p = &u.d; p->~B(); putchar('|'); u.i = 0; return u.i; }
