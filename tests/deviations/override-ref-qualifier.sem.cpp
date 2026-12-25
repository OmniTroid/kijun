// expect: ill-formed
// [basic.scope.scope]/3, [class.virtual]/2: D::f() and B::f() & correspond, exactly one having no
// ref-qualifier, so D::f overrides B::f, and /7 requires the same ref-qualifier.
struct B { virtual int f() & { return 1; } };
struct D : B { int f() { return 2; } };
int main() { D d; B& b = d; return b.f(); }
