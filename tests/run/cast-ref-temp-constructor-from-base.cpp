// expect: exit 3
// [expr.static.cast]/2 converts an lvalue of a base class only; for a prvalue /5's `const D& t(B{1})` applies, by
// D's converting constructor ([dcl.init.ref]/5.4.1)
struct B { int b; };
struct D : B { int d; D(const B& x) : B(x), d(2) {} };
int main() { const D& r = static_cast<const D&>(B{1}); return r.b + r.d; }
