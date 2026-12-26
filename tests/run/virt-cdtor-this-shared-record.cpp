// expect: exit 0
// [class.cdtor]/4, MODEL.md 14 [I]: B's destructor calls D's g ([class.cdtor]/4's first sentence:
// member functions can be called during destruction), whose `f()` is `(*this).f()` for the D
// ([class.mfct.non.static]/2), not an explicit class member access, so /4's undefined case does not
// apply. D shares the record of the dynamic type of its primary base class B, which B's destructor set:
// the call runs B's final overrider of B::f, the function D::f overrides, as Clang and GCC do. Before
// S20 both tools stopped here with an internal error.
extern "C" int putchar(int);
struct D;
struct B { virtual void f() { putchar('b'); } ~B(); };
struct D : B { void f() override { putchar('d'); } void g() { f(); } };
B::~B() { static_cast<D*>(this)->g(); }
int main() { { D d; } putchar('\n'); return 0; }
