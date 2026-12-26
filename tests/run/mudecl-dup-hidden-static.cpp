// expect: exit 15
// [namespace.udecl]/8, [namespace.udecl]/11, [basic.scope.scope]/4: a static member function hiding a non-static one, and a non-static one
// hiding a static one (the same parameter-type-list; one is static, so the object parameters are not compared)
struct A { int f(int) { return 1; } static int g(int) { return 2; } };
struct B : A {};
struct D : B { using A::f; using B::f; static int f(int) { return 7; }
               using A::g; using B::g; int g(int) { return 8; } };
int main() { D d; return D::f(0) + d.g(0); }
