// expect: exit 7
// [expr.const.core]/2 (S66): the same for an array of a class with a constexpr constructor and destructor
#include <new>
struct S { int v; constexpr S(int x) : v(x) {} constexpr ~S() {} };
constexpr int f() { S buf[2] = {S(1), S(2)}; S* p = new (buf) S[2]{S(3), S(4)}; return p[1].v + buf[0].v; }
static_assert(f() == 7);
int main() { return f(); }
