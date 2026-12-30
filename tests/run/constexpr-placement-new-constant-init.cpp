// expect: exit 15
// [basic.start.static]/2: a namespace-scope variable whose initializer calls a constexpr function that destroys a local
// object and creates it again by a placement new-expression is constant-initialized, so an earlier dynamic initializer
// already reads its value
#include <new>
struct S { int v; constexpr S(int x) : v(x) {} };
constexpr int f() { S s(1); s.~S(); new (&s) S(5); return s.v; }
int g();
int early = g();
int z = f();
constexpr int y = f();
int g() { return z; }
int main() { return early + y + z; }
