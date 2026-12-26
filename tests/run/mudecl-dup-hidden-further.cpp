// expect: exit 9
// [namespace.udecl]/8, [namespace.udecl]/11: a further derived class whose own using-declarators would name D::f and the hidden A::f twice
struct A { int f(int) { return 1; } };
struct B : A {};
struct D : B { using A::f; using B::f; int f(int) { return 7; } };
struct E : D { using D::f; using B::f; int f(int) { return 2; } };
int main() { E e; D& d = e; return e.f(0) + d.f(0); }
