// expect: exit 7
// [namespace.udecl]/8, /11: B::f(int), considered as a member of D, corresponds to D::f(int), so neither
// using-declarator names it, and no declaration is named by both
struct B { int f(int) { return 1; } };
struct D : B { using B::f; using B::f; int f(int) { return 7; } };
int main() { D d; return d.f(0); }
