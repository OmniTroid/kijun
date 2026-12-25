// expect: exit 4
// [expr.ref]/5, /8: a reference member in the definition of its class: `s.r` is an lvalue of type int
struct S { int& r; static S s; static const int n = sizeof(s.r); };
int main() { return S::n; }
