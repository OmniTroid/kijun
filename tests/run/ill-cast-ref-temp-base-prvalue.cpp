// expect: ill-formed
// [expr.static.cast]/2 converts an lvalue of a base class only; for the prvalue B{1}, /5's `const D& t(B{1})` needs
// a conversion to D, and D has no constructor taking a B ([dcl.init.ref]/5.4.1)
struct B { int b; };
struct D : B { int d; };
int main() { const D& r = static_cast<const D&>(B{1}); return r.b; }
