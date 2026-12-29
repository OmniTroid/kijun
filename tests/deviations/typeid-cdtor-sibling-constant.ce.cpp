// [class.cdtor]/5, [expr.const.core]/2: in B's constructor, run for D's base class subobject, typeid of a glvalue that refers
// to its sibling A, neither B nor a base of B: undefined, so not a constant expression
#include <typeinfo>
struct A { constexpr virtual ~A() {} constexpr A() {} };
struct B { bool r; constexpr B(A* a) : r(typeid(*a) == typeid(A)) {} constexpr virtual ~B() {} };
struct D : A, B { constexpr D() : B(this) {} };
constexpr bool g() { D d; return d.r; }
static_assert(g());
int main() { return 0; }
