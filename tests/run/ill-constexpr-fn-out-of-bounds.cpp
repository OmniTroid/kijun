// expect: ill-formed
// [expr.const.core]/2, [expr.add]/4, [expr.unary.op]/1: a subscript past the end of a constexpr array (S52)
constexpr int a[4] = {1, 2, 3, 4};
constexpr int f(int i) { return a[i]; }
static_assert(f(4) == 0);
int main() { return 0; }
