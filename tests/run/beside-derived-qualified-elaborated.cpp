// expect: exit 0
// [basic.lookup.elab]/2, [class.member.lookup]/4: `struct D::T`, type-only, finds no type declared in D,
// whose data member T is not one, and so the base class's member class
struct S { struct T { int v; }; };
struct D : S { int T; };
int main() { struct D::T t{0}; D d{}; return t.v + d.T; }
