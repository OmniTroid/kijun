// expect: exit 0
// expect constexpr-steps 20: ill-formed
// [implimits], [expr.const.core]/2: a loop of 10 iterations evaluates more than 20 full-expressions; with the policy's
// count of full-expressions 20 (--constexpr-steps 20) the static_assert's condition would exceed it (S52, the policy's
// limit, not the draft's)
constexpr int f(int n) { int s = 0; for (int i = 0; i < n; ++i) s += i; return s; }
static_assert(f(10) == 45);
int main() { return 0; }
