// expect: exit 10
// [basic.lookup.general]/3, /4: two using-declarators of D, one naming a member class of B1 and one a data
// member of B2, in either order: the search in D finds both, replaced, and keeps the data member
struct B1 { struct x { int v; }; };
struct B2 { int x = 3; };
struct D : B1, B2 { using B1::x; using B2::x; };
struct E : B1, B2 { using B2::x; using B1::x; };
int main() { D d; E e; struct D::x t{2}; struct E::x u{2}; return d.x + t.v + e.x + u.v; }
