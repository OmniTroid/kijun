// expect: exit 7
// [basic.start.static]/2, [expr.const.core]/2, [class.dtor]/16 (S61): a namespace-scope object whose constexpr constructor destroys
// a variant member explicitly and makes another member active is constant-initialized, before an earlier dynamic initializer
// reads it
struct S { int v; constexpr S() : v(1) {} constexpr ~S() {} };
union U { S s; int i; constexpr U() : s() {} constexpr ~U() {} };
struct W { U u; int k; constexpr W() : k(2) { u.s.~S(); u.i = 5; } constexpr ~W() {} };
int g();
int y = g();
W w;
int g() { return w.u.i + w.k; }
int main() { return y; }
