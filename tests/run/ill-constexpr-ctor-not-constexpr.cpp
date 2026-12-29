// expect: ill-formed
// [expr.const.core]/2: "an invocation of a non-constexpr function": a constructor not declared constexpr, invoked
// within the constant evaluation of a constexpr function's call
struct S { int v; S(int x) : v(x) {} };
constexpr int f() { S s(1); return s.v; }
static_assert(f() == 1);
int main() { return 0; }
