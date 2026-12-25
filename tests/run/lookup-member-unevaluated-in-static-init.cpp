// expect: exit 4
// [expr.prim.id.general]/4: a non-static data member may be named without an object in an
// unevaluated operand; [class.member.lookup]/3: from the initializer of a static data member, which
// is not a complete-class context, lookup finds the members declared before it. Semantic analysis
// used to bind names in the member-specification with its own scope of the class, which held only
// static members and enumerators, and called this program ill-formed ('a' was not declared).
struct S { int a; static const int n = sizeof(a); };
int main() { return S::n; }
