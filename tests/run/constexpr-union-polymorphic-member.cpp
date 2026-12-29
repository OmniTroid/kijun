// expect: exit 2
// [expr.const.core]/2, [class.union.general]/2, [basic.start.static]/2 (S60; S56's dynInUnion stops lifted): a constexpr
// union whose active member is of a polymorphic class, its virtual calls, dynamic_cast and typeid in constant expressions,
// and a namespace-scope one constant-initialized, so the earlier dynamic initializer of y calls its virtual function
#include <typeinfo>
struct P { constexpr virtual int f() const { return 1; } };
struct Q : P { constexpr int f() const override { return 2; } };
union U { Q q; int i; constexpr U() : q() {} };
constexpr U u;
static_assert(u.q.f() == 2);
static_assert(static_cast<const P&>(u.q).f() == 2);
static_assert(dynamic_cast<const Q*>(static_cast<const P*>(&u.q)) == &u.q);
static_assert(typeid(static_cast<const P&>(u.q)) == typeid(Q));
constexpr int h() { return u.q.f(); }
static_assert(h() == 2);
int g();
int y = g();
U w;
int g() { return w.q.f(); }
int main() { return y == 2 && w.q.f() == 2 ? h() : 0; }
