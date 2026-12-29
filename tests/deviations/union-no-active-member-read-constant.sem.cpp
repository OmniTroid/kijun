// expect: ill-formed
// [expr.const.core]/2: the class result's union has no active member, so reading `v.i` is an lvalue-to-rvalue conversion
// of a non-active member (S57)
struct A { union { int i; long l; }; int k; constexpr A() : k(1) {} };
constexpr A f() { A a; return a; }
constexpr A v = f();
static_assert(v.i == 0);
int main() { return 0; }
