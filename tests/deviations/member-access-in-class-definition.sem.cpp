// expect: exit 4
// [expr.ref]/5: `s.a` in the definition of S, where S is not complete, names the data member `a`
// declared before it ([class.member.lookup]/3), of type int, in an unevaluated operand of a
// `static const int` member's initializer ([class.static.data]/4, [expr.sizeof]/1)
struct S { int a; static S s; static const int n = sizeof(s.a); };
int main() { return S::n; }
