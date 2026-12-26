// expect: ill-formed
// [namespace.udecl]/8, /11: D::f(int) hides A::f(int) from both using-declarators, but A::f(double) is named
// by both
struct A { int f(int) { return 1; } int f(double) { return 2; } };
struct B : A {};
struct D : B { using A::f; using B::f; int f(int) { return 7; } };
int main() { D d; return d.f(0); }
