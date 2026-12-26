// expect: exit 15
// [namespace.udecl]/8, [namespace.udecl]/11: every function of the overload set the two using-declarators would name is hidden
struct A { int f(int) { return 1; } int f(double) { return 2; } };
struct B : A {};
struct D : B { using A::f; using B::f; int f(int) { return 7; } int f(double) { return 8; } };
int main() { D d; return d.f(0) + d.f(0.0); }
