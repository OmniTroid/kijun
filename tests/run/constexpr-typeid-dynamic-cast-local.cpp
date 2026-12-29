// expect: exit 0
// [expr.typeid]/4, [expr.dynamic.cast]/8, /9, [class.cdtor]/5, [expr.const.core]/2: typeid and dynamic_cast on objects
// created within the evaluation: of `*this` in a base class's constructor (the constructor's class), of the complete
// object (its class), a cast to void*, down and across, and a failed cast to a pointer type (null)
#include <typeinfo>
struct A { constexpr virtual ~A() {} bool inA; constexpr A(); };
struct C { constexpr virtual ~C() {} };
struct B : A, C { constexpr B() {} };
struct E : A { constexpr E() {} };
constexpr A::A() : inA(typeid(*this) == typeid(A)) {}
constexpr bool f() { B b; A& r = b; return b.inA && typeid(r) == typeid(B) && typeid(r) != typeid(A); }
static_assert(f());
constexpr bool g() {
  B b; A* p = &b;
  return dynamic_cast<B*>(p) == &b && dynamic_cast<void*>(p) == &b && dynamic_cast<C*>(p) == static_cast<C*>(&b) &&
         dynamic_cast<E*>(p) == nullptr && &dynamic_cast<C&>(*p) == static_cast<C*>(&b);
}
static_assert(g());
int main() { return f() && g() ? 0 : 1; }
