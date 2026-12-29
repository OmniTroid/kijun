// expect: exit 7
// [class.union.general]/2, [dcl.init.aggr]/5, /6: a designated initializer of a union member without scalars (an empty
// class) or of a member of class type initialized from `{}` makes that member active, not the first: constant
// evaluation reads the active member's zero values, copies keep it, and an assignment makes another member active
// ([class.union.general]/5) (S57; before, `{.s = {}}` was taken for its first member and `u.s.a` called a read of a
// non-active member)
struct E {};
struct S { int a; };
union U { int v; E e; S s; };
constexpr U ue = {.e = {}};
constexpr U us = {.s = {}};
constexpr U w = us;
static_assert(us.s.a == 0 && w.s.a == 0);
struct T { U u; int k; };
constexpr T t = {{.e = {}}, 2};
constexpr T t2 = t;
static_assert(t2.k == 2);
constexpr int g() { U x = {.e = {}}; x.v = 5; return x.v; }
static_assert(g() == 5);
int main() { return us.s.a + w.s.a + t2.k + g(); }
