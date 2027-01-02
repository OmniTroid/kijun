// expect: ill-formed
// [dcl.init.ref]/5.2, [expr.static.cast]/5 (S90): a static_cast of an xvalue to an lvalue reference to non-const
struct S { int v; }; int main() { S s{1}; S& r = static_cast<S&>(static_cast<S&&>(s)); return r.v; }
