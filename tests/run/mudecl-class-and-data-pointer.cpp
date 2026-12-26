// expect: exit 5
// [namespace.udecl]/1, [basic.lookup.general]/4: `using B::x;` names B's data member and its member class;
// in D `x` is the data member and `struct x` the class, and `&D::x` has type `int B::*` ([namespace.udecl]/15)
struct B { int x = 3; struct x { int v; }; };
struct D : B { using B::x; int f() { struct x t{2}; return x + t.v; } };
int B::* pm = &D::x;
int main() { D d; return d.*pm + d.f() - 3; }
