// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.init]/2, /3: the reference result points into the temporary a reference of the invoked
// function's body extends; that reference is a local of the function, so the temporary is not constexpr-referenceable
// from the point, and its storage ended with the call
constexpr const int& g() { const int& r = 4; return r; }
constexpr const int& x = g();
int main() { return 0; }
