// expect: exit 3
// [basic.start.static]/2, [expr.dynamic.cast]/9: a reference with static storage duration bound by a dynamic_cast to a
// reference type that succeeds on a constexpr object is constant-initialized (S50; before, dynamic initialization)
#include <typeinfo>
struct B { virtual void g() const {} int b = 1; };
struct C { virtual void h() const {} int c = 2; };
struct D : B, C { int x = 3; };
int f();
int y = f();
constexpr D d{};
constexpr const B* pb = &d;
const D& rd = dynamic_cast<const D&>(*pb);
const C& rc = dynamic_cast<const C&>(*pb);
int f() { return (&rd == &d) + 2 * (&rc == static_cast<const C*>(&d)); }
int main() { return y; }
