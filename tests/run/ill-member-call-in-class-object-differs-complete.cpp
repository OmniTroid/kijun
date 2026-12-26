// expect: ill-formed (no diagnostic required)
// [class.member.lookup]/6, [expr.ref]/5: `s.f(1)` in the member-specification of S finds only
// `f(long)` from its point; from a complete-class context it also finds `f(int)`: ill-formed, no
// diagnostic required (GCC accepts it, exit 1; Clang rejects the access into S, catalogue
// member-access-in-class-definition)
struct S { int f(long) { return 1; } static S s; static inline int x = s.f(1); int f(int) { return 2; } };
S S::s;
int main() { return S::x; }
