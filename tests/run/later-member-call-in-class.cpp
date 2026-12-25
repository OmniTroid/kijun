// expect: not in the reference yet
// [expr.ref]/5, [expr.prim.id.qual]: `S::f()` in the member-specification of S, in an unevaluated
// operand; overload resolution among the member functions of a class being defined is not in the
// reference yet
struct S { static int f(); static const int n = sizeof(S::f()); };
int main() { return S::n; }
