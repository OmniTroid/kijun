// expect: ill-formed
// [over.call.func]/3, [expr.prim.this]/4, /6: the unqualified `f()` in a static data member's initializer
// has no `this`; overload resolution with a contrived object selects the non-static member function
// `f`, so the call is ill-formed
struct S { int f() { return 1; } static inline int x = f(); };
int main() { return S::x; }
