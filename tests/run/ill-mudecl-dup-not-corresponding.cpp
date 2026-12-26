// expect: ill-formed
// [namespace.udecl]/8, [namespace.udecl]/11, [basic.scope.scope]/3: A::f() const does not correspond to D::f(), so both name it
struct A { int f() const { return 1; } };
struct D : A { using A::f; using A::f; int f() { return 6; } };
int main() { D d; return d.f(); }
