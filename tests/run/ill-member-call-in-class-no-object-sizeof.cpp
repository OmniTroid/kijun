// expect: ill-formed
// [over.call.func]/3, [expr.prim.id.general]/4: in an unevaluated operand too, `f()` without `this`
// selects the non-static member function for a contrived object; only a non-static data member may be
// named without an object there
struct S { int f() { return 1; } static const int n = sizeof(f()); };
int main() { return S::n; }
