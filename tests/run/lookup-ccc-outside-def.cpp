// expect: exit 10
// [basic.scope.class]/1: in a member function defined outside its class the parameters and the body
// are in the class scope, so the member type is found unqualified there; the return type before the
// declarator-id needs the qualification
struct C { typedef int T; T f(T); T k = 2; };
C::T C::f(T x) { T y = x; return y * k; }
int main() { C c; return c.f(5); }
