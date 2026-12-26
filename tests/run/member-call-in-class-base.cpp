// expect: exit 10
// [class.member.lookup]/4, [class.access.base]/5, [class.protected]/1: `D::g()` and `g()` in the
// definition of D call the protected static member function of its base class B, which is complete
// ([class.derived.general]/2); a static member function needs no conversion of an object
// ([over.match.funcs.general]/4)
struct B { protected: static int g() { return 5; } };
struct D : B { static inline int x = D::g() + g(); };
int main() { return D::x; }
