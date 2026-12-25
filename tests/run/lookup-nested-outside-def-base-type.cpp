// expect: exit 3
// [basic.scope.class]/1: after the declarator-id D::N::f the scopes of N and of D are searched, D's
// with its base class B.
struct B { typedef int T; };
struct D : B { struct N { int f(); }; };
int D::N::f() { T t = 3; return t; }
int main() { D::N n; return n.f(); }
