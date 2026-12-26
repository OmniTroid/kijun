// expect: exit 0
// [namespace.udecl]/3, /11, /12: a member using-declaration naming a member function of a base class, overloaded with D::f(char)
struct B { int f(int) { return 1; } };
struct D : B { using B::f; int f(char) { return 2; } };
int main() { D d; return d.f(1) - 1; }
