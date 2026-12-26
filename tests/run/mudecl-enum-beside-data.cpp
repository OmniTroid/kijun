// expect: exit 4
// [basic.lookup.general]/4: `using B::E;` naming a member enumeration beside a data member `E` of D: the
// data member is found, `enum D::E` the enumeration, `D::b` its enumerator through D's base
struct B { enum E { a, b }; };
struct D : B { using B::E; int E = 3; };
int main() { D d; enum D::E e = D::b; return d.E + e; }
