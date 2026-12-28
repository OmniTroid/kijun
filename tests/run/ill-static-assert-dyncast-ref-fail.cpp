// expect: ill-formed
// [expr.dynamic.cast]/10, [expr.const.core]/2, [dcl.pre]/13: the condition of a static_assert-declaration that evaluates a
// failed dynamic_cast to a reference type, which throws, is not a constant expression (S50)
#include <typeinfo>
struct B { virtual void g() const {} int b = 1; };
struct D : B { };
static_assert(dynamic_cast<const D&>(static_cast<const B&>(B{})).b == 1);
int main() { return 0; }
