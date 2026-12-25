// expect: ill-formed (no diagnostic required)
// [class.member.lookup]/6: `s.x` in the definition of S ([expr.ref]/5) finds `B::x` from its point,
// the complete class `S::x`: ill-formed, no diagnostic required (GCC accepts it with exit 4; Clang
// rejects the access, catalogue `member-access-in-class-definition`)
struct B { int x; };
struct S : B { static S s; static const int n = sizeof(s.x); char x; };
int main() { return S::n; }
