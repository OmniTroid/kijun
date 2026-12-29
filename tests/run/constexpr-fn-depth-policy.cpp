// expect: exit 0
// expect constexpr-depth 8: ill-formed
// [implimits], [expr.const.core]/2: 9 nested invocations of constexpr functions; with the policy's depth of constexpr
// invocations 8 (--constexpr-depth 8) the static_assert's condition would exceed it and is not a constant expression
// (S52, the policy's limit, not the draft's; the compilers' default is 512)
constexpr int r(int x) { return x == 0 ? 0 : 1 + r(x - 1); }
static_assert(r(8) == 8);
int main() { return 0; }
