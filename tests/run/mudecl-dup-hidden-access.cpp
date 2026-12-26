// expect: exit 7
// [namespace.udecl]/8, [namespace.udecl]/11, [class.access.general]/4: two using-declarators of different access would name A::f; it is
// hidden, and d.f(0) calls the public D::f
struct A { int f(int) { return 1; } };
struct B : A {};
struct D : B { private: using A::f; public: using B::f; int f(int) { return 7; } };
int main() { D d; return d.f(0); }
