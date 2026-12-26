// expect: exit 7
// [namespace.udecl]/8, [namespace.udecl]/11, [class.virtual]/2: the hidden virtual function is overridden by D::f all the same
struct A { virtual int f(int) { return 1; } };
struct B : A {};
struct D : B { using A::f; using B::f; int f(int) override { return 7; } };
int main() { D d; A& a = d; return a.f(0); }
