// expect: ill-formed
// [expr.dynamic.cast]/10, [expr.const.core]/2: a failed dynamic_cast to a reference type throws an exception of a type
// that would match a handler of type std::bad_cast; the construction of the exception object, which the evaluation does
// not destroy, makes the initializer of the constexpr reference not a constant expression ([dcl.constexpr]/6; S50)
#include <typeinfo>
struct B { virtual void g() const {} };
struct D : B { };
struct E : B { };
constexpr E e{};
constexpr const B* pe = &e;
constexpr const D& rd = dynamic_cast<const D&>(*pe);
int main() { return 0; }
