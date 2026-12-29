// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.core]/2: a constexpr variable initialized by a constexpr constructor whose invocation
// invokes a function that is not constexpr
inline int h() { return 1; }
struct S { int a; constexpr S(int x) : a(x == 0 ? h() : x) {} };
constexpr S s(0);
int main() { return 0; }
