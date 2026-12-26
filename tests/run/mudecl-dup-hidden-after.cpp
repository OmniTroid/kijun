// expect: exit 7
// [namespace.udecl]/8, [namespace.udecl]/11: A::f(int), considered as a member of D, corresponds to D::f(int),
// declared after both using-declarators, so neither names it and no declaration is named by both
struct A { int f(int) { return 1; } };
struct B : A {};
struct D : B { using A::f; using B::f; int f(int) { return 7; } };
int main() { D d; return d.f(0); }
