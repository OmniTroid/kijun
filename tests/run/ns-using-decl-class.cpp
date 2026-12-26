// expect: exit 0
// [namespace.udecl]/3, /12: a using-declaration in a class, a member-declaration naming a member function called as a member of D
struct B { int f() { return 0; } };
struct D : B { using B::f; };
int main() { D d; return d.f(); }
