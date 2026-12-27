// expect: ill-formed
// [expr.static.cast]/5, [dcl.init.ref]/5.2: a reference to non-const does not bind to a class prvalue
struct S { int v; };
int main() { S& r = static_cast<S&>(S{1}); return r.v; }
