// expect: exit 6
// [class.member.lookup]/3, /4, [basic.lookup.general]/3, /4: in E, derived from D, `x` is found in D's scope,
// whose single search finds the class B::x named by the using-declarator and the data member D::x, and
// keeps the data member; `struct x` finds the class
struct B { struct x { int v; }; };
struct D : B { using B::x; int x = 2; };
struct E : D { int f() { struct x t{4}; return x + t.v; } };
int main() { E e; return e.f(); }
