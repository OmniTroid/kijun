// expect: ill-formed
// [class.member.lookup]/3: `s.a` in the member-specification of S, outside a complete-class context,
// is a search from its point, which finds only the members declared before it; `a` is declared later
// ([expr.ref]/5 allows the access in the definition of S, [basic.lookup.qual.general]/2)
struct S { static S s; static const int n = sizeof(s.a); int a; };
int main() { return S::n; }
