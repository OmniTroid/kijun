// expect: exit 7
// [namespace.udecl]/8, [namespace.udecl]/11: A::f named through two base classes that share the virtual base A, hidden by D::f
struct A { int f(int) { return 1; } };
struct B1 : virtual A {};
struct B2 : virtual A {};
struct D : B1, B2 { using B1::f; using B2::f; int f(int) { return 7; } };
int main() { D d; return d.f(0); }
