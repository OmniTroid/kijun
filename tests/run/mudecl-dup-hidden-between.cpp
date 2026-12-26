// expect: exit 7
// [namespace.udecl]/8, [namespace.udecl]/11: the hiding function declared between the two using-declarators
struct A { int f(int) { return 1; } };
struct B : A {};
struct D : B { using A::f; int f(int) { return 7; } using B::f; };
int main() { D d; return d.f(0); }
