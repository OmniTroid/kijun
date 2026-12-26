// expect: exit 12
// [expr.ref]/5, [over.call.func]/2: `s.g()` in the definition of S, where S is not complete, calls the
// member function `g` declared before it ([class.member.lookup]/3), in unevaluated operands of a
// `static const int` member's initializer ([expr.sizeof]/1)
struct S { int g() { return 2; } static S s; static const int n = sizeof(s.g()) + sizeof(s.g() + 1L); };
S S::s;
int main() { return S::n; }
