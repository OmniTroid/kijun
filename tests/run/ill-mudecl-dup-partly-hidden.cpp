// expect: ill-formed
// [namespace.udecl]/8, [namespace.udecl]/11: only A::f(int) is hidden; A::f(double) is named by both
struct A { int f(int) { return 1; } int f(double) { return 2; } };
struct D : A { using A::f; using A::f; int f(int) { return 7; } };
int main() { D d; return d.f(0); }
