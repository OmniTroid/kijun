// expect: exit 10
// expect constexpr-depth 8: ill-formed
// [expr.const.core]/2, [implimits]: the invocations of constructors count among the recursive constexpr function
// invocations of a constant evaluation (the policy's constexprDepth, 512; `--constexpr-depth 8` makes the static_assert's
// eleven nested invocations exceed it)
struct N { int v; constexpr N(int k) : v(k == 0 ? 0 : N(k - 1).v + 1) {} };
static_assert(N(10).v == 10);
int main() { return N(10).v; }
