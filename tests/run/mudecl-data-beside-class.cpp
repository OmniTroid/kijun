// expect: exit 10
// [namespace.udecl]/10, [basic.scope.scope]/4, [basic.lookup.general]/3, /4: `using B::x;` naming the data
// member `B::x` beside a member class `x` of D, before it or after it: the search in D replaces the
// using-declarator by `B::x` and discards the class, so `d.x` is `B::x`; `struct D::x` finds the class
struct B { int x = 3; };
struct D : B { struct x { int v; }; using B::x; };
struct E : B { using B::x; struct x { int v; }; };
int main() { D d; E e; struct D::x t{2}; struct E::x u{2}; return d.x + t.v + e.x + u.v; }
