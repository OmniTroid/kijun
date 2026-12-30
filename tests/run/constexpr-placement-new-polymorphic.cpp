// expect: exit 2
// [expr.const.core]/2: a local object of a polymorphic class re-created in a constant evaluation without a destructor call
// ([basic.life]/6), a virtual call through a reference to its base class subobject calling the new object's final overrider
#include <new>
struct B { virtual constexpr int f() const { return 1; } };
struct D : B { constexpr int f() const override { return 2; } };
constexpr int f() { D d; new (&d) D; const B& b = d; return b.f(); }
static_assert(f() == 2);
int main() { return f(); }
