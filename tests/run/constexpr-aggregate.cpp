// expect: exit 40
// [dcl.constexpr]/6 (its example `constexpr pixel ur = { 1294, 1024 };`), [expr.const.init]/7: constexpr
// aggregates, designated initializers, nested arrays, a union's active member, a base class subobject; their
// scalars usable in constant expressions (enumerators)
struct pixel { int x, y; };
constexpr pixel ur = { 1294, 1024 };
struct P { int x, y; };
constexpr P q{.x = 1, .y = 2};
union U { int a; char c; };
constexpr U u = {5};
constexpr U v{.c = 3};
struct A { int x; };
struct C { A a[2]; int y; };
constexpr C c = {{{1}, {2}}, 3};
struct D : A { int d; };
constexpr D d{{6}, 7};
enum E { e1 = q.y + u.a + v.c, e2 = c.a[1].x + c.y, e3 = d.x + d.d };   // 10, 5, 13
int main() { return ur.x - 1294 + e1 + e2 + e3 + (ur.y == 1024) + 11; }
