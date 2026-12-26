// expect: exit 13
// [namespace.udecl]/8, [namespace.udecl]/11, [basic.scope.scope]/3: cv- and ref-qualifiers decide the correspondence: A::f() const is hidden
// by D::f() const and A::g() & by D::g() &
struct A { int f() const { return 1; } int g() & { return 2; } };
struct B : A {};
struct D : B { using A::f; using B::f; int f() const { return 6; }
               using A::g; using B::g; int g() & { return 7; } };
int main() { D d; return d.f() + d.g(); }
