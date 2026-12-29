// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.init]/2, /3: the result of the initializer points to a local of a function whose call
// has ended, an object with automatic storage duration that is not constexpr-referenceable at the point
constexpr int* leak() { int x = 1; return &x; }
constexpr int* p = leak();
int main() { return 0; }
