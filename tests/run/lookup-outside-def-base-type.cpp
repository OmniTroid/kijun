// expect: exit 10
// [basic.scope.class]/1, [class.member.lookup]/4: after the declarator-id D::f, the parameter types
// and the body find the member type T of the base class B.
struct B { typedef int T; };
struct D : B { int f(T a); static int s; };
int D::f(T a) { T b = 4; return a + b; }
int D::s = sizeof(T);
int main() { D d; return d.f(2) + D::s; }
