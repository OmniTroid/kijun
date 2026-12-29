// expect: exit 21
// [expr.const.core]/2, [class.virtual]/2, [expr.call]/2: virtual calls on constexpr objects and on a local, the final
// overrider in the dynamic type, through a reference and a pointer to a base class, and a qualified call that is not virtual
// (S56; before, S52 to S55 stopped at the member call)
struct A { constexpr virtual int f() const { return 1; } };
struct B : A { constexpr int f() const override { return 2; } };
constexpr A a;
static_assert(a.f() == 1);
constexpr B b;
static_assert(b.f() == 2);
static_assert(static_cast<const A&>(b).f() == 2);
constexpr const A* pa = &b;
static_assert(pa->f() == 2);
constexpr int g() { B x; const A& r = x; return r.f() * 10 + r.A::f(); }
static_assert(g() == 21);
int main() { return g(); }
