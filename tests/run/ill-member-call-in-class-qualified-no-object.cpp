// expect: ill-formed
// [over.call.func]/3, [expr.prim.id.general]/4: `S::f()` naming a non-static member function in a
// static data member's initializer, in an unevaluated operand, has no object
struct S { int f() { return 1; } static const int n = sizeof(S::f()); };
int main() { return S::n; }
