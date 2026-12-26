// expect: not in the reference yet
// [namespace.udecl]/3: a using-declaration in a class, a member-declaration
struct B { int f() { return 0; } };
struct D : B { using B::f; };
int main() { D d; return d.f(); }
