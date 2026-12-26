// expect: exit 7
// [namespace.udecl]/8, [namespace.udecl]/11: the hiding function declared before both using-declarators
struct A { int f(int) { return 1; } };
struct B : A {};
struct D : B { int f(int) { return 7; } using A::f; using B::f; };
int main() { D d; return d.f(0); }
