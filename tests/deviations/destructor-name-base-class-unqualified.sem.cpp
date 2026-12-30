// expect: ill-formed
// [basic.lookup.qual.general]/4 (S61): `E.~B()` for an object expression of class `D` derived from `B`: the member-qualified
// type-name `B` denotes `B` under both of its lookups, not `D`, its lookup context, so it does not name `D`'s destructor
struct B { B() {} ~B() {} };
struct D : B { D() {} ~D() {} };
union U { D d; int i; U() : d() {} ~U() {} };
int main() { U u; u.d.~B(); u.i = 0; return 0; }
