// expect: exit 6
// [expr.const.core]/2, [class.union.general]/5, [basic.life]/1 (S60): within a constant evaluation a union member of a
// polymorphic class, its virtual call, and another member made active by assignment; a class result whose union holds one,
// an array of such unions, and a class with an anonymous union member of a polymorphic class
struct P { constexpr virtual int f() const { return 1; } };
struct Q : P { constexpr int f() const override { return 2; } };
union U { Q q; int i; constexpr U() : q() {} constexpr ~U() {} };
constexpr int h() { U u; int r = u.q.f(); u.i = 4; return r + u.i; }
static_assert(h() == 6);
union V { Q q; int i; };
struct A { V a[2]; constexpr A() : a{} {} };
constexpr A x;
static_assert(x.a[1].q.f() == 2);
struct X { union { Q q; int i; }; constexpr X() : q() {} constexpr ~X() {} };
constexpr X ax;
static_assert(ax.q.f() == 2);
constexpr U make() { return U(); }
constexpr U mu = make();
static_assert(mu.q.f() == 2);
int main() { return h() + x.a[0].q.f() + ax.q.f() + mu.q.f() - 6; }
