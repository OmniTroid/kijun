// expect: exit 41
// [class.union.anon]/1: the names of the members of an anonymous union member are bound in the class
// scope at its declaration, so an unqualified name finds them in the member-specification before
// the class is complete ([class.member.lookup]/3); [expr.prim.id.general]/4: in an unevaluated
// operand. Both implementations called this ill-formed ('x' was not declared) before S12.
struct S { union { int x; char c; }; static const int n = sizeof(x) * 10 + sizeof(c); };
int main() { return S::n; }
