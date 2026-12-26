// expect: exit 4
// [expr.ref]/5, [class.member.lookup]/3, [over.call.func]/3: `S::f()` in the member-specification of
// S, in an unevaluated operand ([expr.sizeof]/1), calls the static member function declared before it,
// whose record is bound at its point of declaration ([basic.scope.pdecl]/1); the implied object
// argument is a contrived object, there being no `this` ([expr.prim.this]/4, /6)
struct S { static int f(); static const int n = sizeof(S::f()); };
int main() { return S::n; }
