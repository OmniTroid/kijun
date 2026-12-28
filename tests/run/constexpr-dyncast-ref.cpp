// expect: exit 0
// [expr.dynamic.cast]/2, /9, /10: dynamic_cast to an lvalue reference type that succeeds, on a glvalue of a constexpr
// object, is a constant expression, and a constexpr reference it binds is usable in constant expressions (S50)
#include <typeinfo>
struct B { virtual void g() const {} int b = 1; };
struct C { virtual void h() const {} int c = 2; };
struct D : B, C { int x = 3; };
constexpr D d{};
constexpr const B* pb = &d;
static_assert(&dynamic_cast<const D&>(*pb) == &d);
static_assert(dynamic_cast<const C&>(*pb).c == 2);
constexpr const D& rd = dynamic_cast<const D&>(*pb);
constexpr const C& rc = dynamic_cast<const C&>(static_cast<const B&>(d));
static_assert(rd.x == 3 && &rc == static_cast<const C*>(&d));
int main() { return &rd == &d && rc.c == 2 ? 0 : 1; }
