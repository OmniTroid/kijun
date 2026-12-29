// expect: ill-formed
// [expr.const.core]/2, [implimits]: 2,000,000 iterations exceed the count of full-expressions evaluated within a core
// constant expression (the policy's 1,048,576; Clang's -fconstexpr-steps, GCC's -fconstexpr-loop-limit) (S52)
constexpr int f(int n) { int s = 0; for (int i = 0; i < n; ++i) s += 1; return s; }
static_assert(f(2000000) == 2000000);
int main() { return 0; }
