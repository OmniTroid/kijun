// expect: exit 0
// [expr.const.core]/2: an invocation of an undefined constexpr function is not a constant expression, so the
// initialization of `x`, before `f`'s definition, is dynamic ([basic.start.static]/2) and `g`, called first, reads its
// zero-initialized value ([dcl.constexpr]/1's example `small(2)`; MODEL.md 9.2 [I]: "undefined" at the point)
int g();
int y = g();
constexpr int f();
const int x = f();
constexpr int f() { return 1; }
int g() { return x; }
int main() { return y; }
