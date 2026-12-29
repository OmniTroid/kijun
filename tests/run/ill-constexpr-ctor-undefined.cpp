// expect: ill-formed
// [expr.const.core]/2: "an invocation of an undefined constexpr function": a constexpr constructor whose definition
// follows the point of the static_assert-declaration
struct S { int v; constexpr S(int x); };
constexpr int f() { S s(1); return s.v; }
static_assert(f() == 1);
constexpr S::S(int x) : v(x) {}
int main() { return 0; }
