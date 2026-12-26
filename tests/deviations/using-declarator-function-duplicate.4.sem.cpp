// expect: ill-formed
// [namespace.udecl]/8, /11, [basic.scope.scope]/3: A::f() const does not correspond to D::f(), whose object
// parameters differ, so both using-declarators name it
struct A { int f() const { return 1; } };
struct B : A {};
struct D : B { using A::f; using B::f; int f() { return 6; } };
int main() { D d; return d.f(); }
