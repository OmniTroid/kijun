// expect: not in the reference yet
// [namespace.udecl]/3: a member using-declaration naming a member function of a base class
struct B { int f(int) { return 1; } };
struct D : B { using B::f; int f(char) { return 2; } };
int main() { D d; return d.f(1) - 1; }
