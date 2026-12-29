// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.init]/2, /3: a constexpr reference bound to the reference result of a call, which
// designates a local of the function whose call has ended: an object with automatic storage duration that is not
// constexpr-referenceable at the point ([dcl.ref]/6: the binding itself is defined, MODEL.md 9.2)
constexpr const int& f() { int x = 1; const int& q = x; return q; }
constexpr const int& r = f();
int main() { return 0; }
