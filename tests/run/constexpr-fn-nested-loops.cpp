// expect: exit 5
// [expr.const.core]/2: nested loops and calls in a constant evaluation (S52)
constexpr int inner(int x) { int r = 0; for (int i = 0; i < x; ++i) { int t = i; while (t > 0) { r += t; --t; } } return r; }
constexpr int outer(int x) { int s = 0; for (int i = 1; i <= x; ++i) s += inner(i); return s; }
static_assert(outer(5) == 35);
int main() { return outer(3); }
