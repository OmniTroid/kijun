// expect: exit 12
// [expr.const.core]/2, [dcl.init.ref]/5, [class.temporary]/6: constexpr functions with parameters of reference type:
// bound to a constexpr global, to a local of the evaluation (modified through the reference), and to the temporary the
// argument materializes, destroyed at the end of the full-expression containing the call; its lifetime began within the
// evaluation, so reading it is constant (S53; before, a stop)
constexpr int g = 4;
constexpr int f(const int& r) { return r + 1; }
constexpr void inc(int& r) { ++r; }
constexpr int twice(const int& r) { return r + r; }
constexpr int h() { int x = 3; inc(x); inc(x); return x + f(g) + twice(1); }
static_assert(f(3) == 4);
static_assert(f(g) == 5);
static_assert(twice(1 + 2) == 6);
static_assert(h() == 12);
int main() { return h() + twice(1) - 2 + f(0) - 1; }
