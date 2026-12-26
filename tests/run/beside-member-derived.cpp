// expect: exit 7
// [class.member.lookup]/3, /4, [basic.lookup.general]/4: a class derived from one whose data member hides a
// member class of its name: its search finds the data member, `struct x` the class, `struct D::x` too
// ([basic.lookup.elab]/2); a further derived class's own `x` hides the base's, `e.D::x` names it
struct B { int x = 3; struct x { int v; }; };
struct D : B { int g() { struct x t{2}; return x + t.v; } };
struct E : D { int x = 4; };
int main() { D d; E e; struct D::x t{0}; return d.x + d.g() + t.v - 5 + e.x + e.D::x - 3; }
