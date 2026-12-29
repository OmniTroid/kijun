// expect: ill-formed
// [expr.const.core]/2, [implimits]: 10,001 nested invocations exceed the depth of constexpr invocations (the policy's 512;
// Clang's and GCC's too) (S52)
constexpr int r(int x) { return x == 0 ? 0 : 1 + r(x - 1); }
static_assert(r(10000) == 10000);
int main() { return 0; }
