// expect: exit 4
// [basic.lookup.qual.general]/3, [class.member.lookup]/3: `S::a`, named in the member-specification
// of S before S is complete, finds the members declared before it; [class.union.anon]/1: the names
// of the members of an anonymous union member are bound in the class scope; [expr.prim.id.general]/4:
// a non-static data member named in an unevaluated operand, which gives its type
struct S { union { int a; char b; }; static const int n = sizeof(S::a); };
int main() { return S::n; }
