// [expr.const.core]/2, /9, [expr.typeid]/4: typeid of a reference parameter bound to `d`, an object not usable in constant
// expressions that the constant expression names (`f(d)`): its dynamic type is constexpr-unknown, so not a constant
// expression
#include <typeinfo>
struct A { constexpr virtual ~A() {} };
struct B : A { };
B d;
constexpr bool f(const A& a) { return typeid(a) == typeid(B); }
static_assert(f(d));
int main() { return 0; }
